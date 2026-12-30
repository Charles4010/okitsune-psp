/* message.c - text window with MV-style control codes, choices, numbers */
#include "message.h"
#include "input.h"
#include "font.h"
#include "gfx.h"
#include "game.h"
#include "audio.h"
#include "standing.h"

void ui_window(int x, int y, int w, int h, u8 a);   /* title.c 9-slice @Window skin */
void ui_cursor(int x, int y, int w, int h, u8 a);   /* title.c skin selection cursor */

#define FONT_SCALE fbits(0x3F520000u)   /* 13.125px = original 28px at 480/1024 */
#define LINE_H 17
#define WIN_PAD 8

/* Window.png text palette sampled at 96+(n%8)*12+6, 144+(n/8)*12+6. */
static const u8 msg_pal[32][3] = {
    {246,242,239}, {237,106,118}, {255,120,76}, {255,231,78},
    {57,156,255}, {138,239,117}, {141,170,244}, {183,141,244},
    {192,192,192}, {47,69,128}, {201,70,77}, {136,173,49},
    {62,154,222}, {160,152,255}, {223,151,101}, {0,0,0},
    {246,242,239}, {214,202,100}, {177,34,37}, {32,32,64},
    {137,76,92}, {205,130,77}, {64,128,192}, {188,220,209},
    {82,125,113}, {136,173,49}, {128,128,255}, {237,123,106},
    {66,88,53}, {158,153,70}, {80,66,117}, {108,83,139},
};

typedef struct {
    char *lines[8];
    int nlines;
    int bg;          /* 0 normal, 1 dim, 2 transparent */
    int pos;         /* 0 top, 1 middle, 2 bottom */
    int state;       /* 0 idle, 1 typing/showing, 2 waiting input, 3 done */
    int page_start;  /* first line of current page */
    int wait_input;  /* 0 auto-close, 1 wait for confirm */
    int wait_timer;
    int auto_frames; /* countdown for auto-advance when wait_input == 0 */
    int char_count;
    char speaker[64];
    int align[8];
    int reveal;       /* visible characters shown on this page */
    int reveal_total;
    int color_idx;    /* current \C[n] text color (0..31) */
} MsgWin;

static MsgWin mw;
static f32 win_x = 0, win_y = 0, win_w = 0, win_h = 0;

/* choices */
typedef struct {
    char *choices[8];
    int n;
    int cancel_type;  /* 0 disallow, 1 = branch n, 2 = branch n+1 */
    int index;
    int state;        /* 0 idle, 1 active, 2 done */
    int pos;          /* 102 choicePositionType: 0 left,1 center,2 right */
    int bg;           /* 102 choiceBackground: 0 window skin,1 dim */
} ChoiceWin;
static ChoiceWin cw;

/* number input */
typedef struct {
    int digits;
    int value;
    int state;
} NumWin;
static NumWin nw;

static int gold_window = 0;
static int msg_hidden = 0;   /* MessageWindowHidden: Square toggles the window */
static int ff_hold = 0;      /* frames Circle has been held (fast-forward) */
static int ff_tick = 0;      /* page-advance timer while holding Circle */

/* In-game key prompts were written for the PC original.  Show the PSP
   buttons that perform the same actions:
     Shift -> Square (attack/dash, and hide/show message window)
     X/Esc -> Cross (cancel; on the map opens the item/change screen)
     C     -> Cross (change menu is the map item menu on PSP)
     V     -> R (warp-jewel shortcut; see mapscene.c)
     confirm key -> Circle;  Ctrl/control wording -> Square (hide window) */
static void msg_psp_keys(char *dst, size_t cap, const char *src) {
    static const struct { const char *from, *to; } rep[] = {
        { "shift键", "□键" }, { "控制键", "□键" }, { "确定键", "○键" },
        { "X键", "×键" }, { "C键", "×键" }, { "V键", "R键" },
    };
    size_t o = 0;
    while (*src && o + 1 < cap) {
        int matched = 0;
        for (int i = 0; i < (int)(sizeof(rep) / sizeof(rep[0])); i++) {
            size_t fl = strlen(rep[i].from), tl = strlen(rep[i].to);
            if (strncmp(src, rep[i].from, fl) == 0 && o + tl + 1 <= cap) {
                memcpy(dst + o, rep[i].to, tl); o += tl; src += fl; matched = 1; break;
            }
        }
        if (!matched) dst[o++] = *src++;
    }
    dst[o] = 0;
}

/* Choices may start with MV text codes such as \I[35]本殿前.  The PSP choice
   window draws plain text, so strip control codes and localize key names. */
static void msg_choice_clean(char *dst, size_t cap, const char *src) {
    char tmp[256];
    msg_psp_keys(tmp, sizeof(tmp), src);
    size_t o = 0;
    const char *p = tmp;
    while (*p && o + 1 < cap) {
        if (*p == '\\') {
            p++;
            if (!*p) break;
            if (*p >= 'A' && *p <= 'Z' && p[1] == '[') {
                p += 2;
                while (*p && *p != ']') p++;
                if (*p == ']') p++;
            } else p++;
            continue;
        }
        dst[o++] = *p++;
    }
    dst[o] = 0;
}

static int msg_line_has_visible(const char *s);
static f32 msg_visible_width(const char *s);
static int msg_page_reveal_total(int start);
static int msg_extract_speaker(char *s, char *out, int cap);
static int msg_align_trim(char *s);

void msg_init(void) {
    memset(&mw, 0, sizeof(mw));
    memset(&cw, 0, sizeof(cw));
    memset(&nw, 0, sizeof(nw));
    gold_window = 0;
    msg_hidden = 0; ff_hold = 0; ff_tick = 0;
}

void msg_force_close(void) {
    for (int i = 0; i < mw.nlines; i++) { free(mw.lines[i]); mw.lines[i] = NULL; }
    mw.nlines = 0;
    mw.speaker[0] = 0;
    standing_message_closed();
    mw.state = 0;
    cw.state = 0;
    nw.state = 0;
    gold_window = 0;
    msg_hidden = 0; ff_tick = 0;
}

void msg_show(const char **lines, int nlines, int bg, int pos) {
    flog("msg_show nlines=%d bg=%d pos=%d first='%s'\n", nlines, bg, pos, nlines > 0 ? lines[0] : "");
    for (int i = 0; i < mw.nlines; i++) { free(mw.lines[i]); mw.lines[i] = NULL; }
    mw.nlines = 0;
    mw.speaker[0] = 0;
    for (int i = 0; i < 8; i++) mw.align[i] = 0;
    msg_hidden = 0;

    for (int i = 0; i < nlines && i < 12; i++) {
        size_t cap = strlen(lines[i]) * 2 + 16;
        char *s = xmalloc(cap);
        msg_psp_keys(s, cap, lines[i]);
        if (!mw.speaker[0]) (void)msg_extract_speaker(s, mw.speaker, sizeof(mw.speaker));
        int al = msg_align_trim(s);
        if (!msg_line_has_visible(s)) { free(s); continue; }
        if (mw.nlines < 8) {
            mw.lines[mw.nlines] = s;
            mw.align[mw.nlines] = al;
            mw.nlines++;
        } else free(s);
    }
    mw.bg = bg;
    mw.pos = pos;
    mw.state = 1;
    mw.page_start = 0;
    mw.wait_input = 0;
    mw.wait_timer = 0;
    mw.char_count = 0;
    mw.reveal = 0;
    mw.reveal_total = msg_page_reveal_total(0);
    mw.color_idx = 0;
    /* LL_StandingPictureMV reads all standing-picture codes when a message starts. */
    standing_parse_lines((const char *const *)mw.lines, mw.nlines);
}

int msg_busy(void) {
    return mw.state != 0 || cw.state != 0 || nw.state != 0 || gold_window;
}

int msg_typing(void) { return mw.state == 1; }



/* ---- display text helpers: control-code skipping, speaker, alignment ---- */
static int cp_is_ws(u32 cp) {
    return cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == 0x3000;
}

static int msg_skip_escape(const char *s, int i) {
    char c = s[i + 1];
    if (!c) return i + 1;
    if (c == 'S' || c == 'F' || c == 'M' || c == 'A') {
        const char *e = strchr(s + i + 2, ']');
        if (e) return (int)(e - s) + 1;
        return (int)strlen(s);
    }
    if (c == 'c' || c == 'C' || c == 'v' || c == 'V' || c == 'n' || c == 'N' ||
        c == 'P' || c == 'I' || c == '[') {
        if (s[i + 2] == '[') {
            const char *e = strchr(s + i + 3, ']');
            if (e) return (int)(e - s) + 1;
        }
        return i + 2;
    }
    return i + 2;
}

static int msg_line_has_visible(const char *s) {
    int i = 0;
    while (s[i]) {
        if (s[i] == '\\') { i = msg_skip_escape(s, i); continue; }
        u32 cp;
        utf8_next(s, &i, &cp);
        if (!cp_is_ws(cp)) return 1;
    }
    return 0;
}

static int msg_visible_count(const char *s) {
    int i = 0, n = 0;
    while (s[i]) {
        if (s[i] == '\\') { i = msg_skip_escape(s, i); continue; }
        u32 cp;
        utf8_next(s, &i, &cp);
        if (cp != '\n' && cp != '\r') n++;
    }
    return n;
}

static f32 msg_visible_width(const char *s) {
    int i = 0;
    f32 w = 0;
    while (s[i]) {
        if (s[i] == '\\') {
            if (s[i + 1] == '#') { i += 2; continue; } /* alignment code: no width */
            if (s[i + 1] == 'I' || s[i + 1] == 'i') {
                int j = i + 2;
                while (s[j] && s[j] != ']') j++;
                if (s[j] == ']') j++;
                w += fbits(0x41870000u);
                i = j;
                continue;
            }
            i = msg_skip_escape(s, i);
            continue;
        }
        u32 cp;
        utf8_next(s, &i, &cp);
        if (cp != '\n' && cp != '\r') w += font_advance(cp) * FONT_SCALE;
    }
    return w;
}

static int msg_page_reveal_total(int start) {
    int n = 0;
    for (int i = start; i < mw.nlines && i < start + MSG_ROWS; i++)
        n += msg_visible_count(mw.lines[i]);
    return n;
}

/* Remove a leading <name> prefix from a message line, returning the speaker.
   Original events use "\n<   狐白>..."; the real Window_Message name box
   renders the name separately. */
static int msg_extract_speaker(char *s, char *out, int cap) {
    int i = 0;
    u32 cp;
    while (s[i]) {
        if (s[i] == '\\') { i = msg_skip_escape(s, i); continue; }
        int j = i;
        int adv = utf8_next(s, &j, &cp);
        (void)adv;
        if (cp_is_ws(cp)) { i = j; continue; }
        if (cp != '<') return 0;
        i = j;
        break;
    }
    if (!s[i]) return 0;
    char *e = strchr(s + i, '>');
    if (!e) return 0;
    int n = (int)(e - (s + i));
    if (n > cap - 1) n = cap - 1;
    memcpy(out, s + i, n);
    out[n] = 0;
    char *p = out;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (p != out) memmove(out, p, strlen(p) + 1);
    int len = (int)strlen(out);
    while (len > 0 && (out[len - 1] == ' ' || out[len - 1] == '\t')) out[--len] = 0;
    memmove(s, e + 1, strlen(e + 1) + 1);
    p = s;
    while (*p == '\n' || *p == '\r' || *p == ' ' || *p == '\t') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    return 1;
}

/* Detect leading \# / \_ alignment (aligncenter.js) and strip the padding
   whitespace; then the line can be drawn left/centre/right like the original. */
static int msg_align_trim(char *s) {
    int i = 0, align = 0;
    while (s[i]) {
        if (s[i] == '\\') {
            if (s[i + 1] == '#') { align = 1; i += 2; break; }
            if (s[i + 1] == '_') { align = 2; i += 2; break; }
            i = msg_skip_escape(s, i);
            continue;
        }
        u32 cp;
        int j = i;
        utf8_next(s, &j, &cp);
        if (!cp_is_ws(cp)) return 0;
        i = j;
    }
    if (!align) return 0;
    while (s[i]) {
        if (s[i] == '\\') break;
        u32 cp;
        int st = i;
        int j = i;
        utf8_next(s, &j, &cp);
        if (!cp_is_ws(cp)) { i = st; break; }
        i = j;
    }
    memmove(s, s + i, strlen(s + i) + 1);
    return align;
}

/* count displayable chars of a line up to end (excluding control codes) */
static int count_wait_frames(const char *s) {
    int total = 0;
    for (const char *p = s; *p; p++) {
        if (*p == '\\' && p[1]) {
            if (p[1] == '.') total += 15;
            else if (p[1] == '|') total += 60;
            p++;
        }
    }
    return total;
}

void msg_update(void) {
    /* MessageWindowHidden (triggerButton=shift, disableInChoice, disableSwitchId=2):
       Square toggles the message window while a dialogue is waiting; portraits
       stay visible.  It is disabled while a choice window is open. */
    if (mw.state != 0 && cw.state == 0 && !sw_get(2) && input_trigger(PSP_CTRL_SQUARE))
        msg_hidden = !msg_hidden;
    if (cw.state != 0) msg_hidden = 0;
    if (input_held(PSP_CTRL_CIRCLE)) { if (ff_hold < 600) ff_hold++; }
    else { ff_hold = 0; ff_tick = 0; }
    int ff = ff_hold > 24;   /* hold Circle ~0.4s to fast-forward dialogue */
    if (mw.state == 1) {
        /* Original Window_Message reveals one character per frame; a
           confirm during reveal fast-forwards the rest of the page. */
        if (input_trigger(PSP_CTRL_CIRCLE) || input_trigger(PSP_CTRL_CROSS) || ff)
            mw.reveal = mw.reveal_total;
        else if (mw.reveal < mw.reveal_total)
            mw.reveal++;
        if (mw.reveal < mw.reveal_total) return;
        mw.state = 2;
        mw.wait_input = 1;
        /* \^ in the LAST page removes the final input wait */
        int last = mw.nlines > 0 ? mw.nlines - 1 : 0;
        if (last < mw.nlines && strchr(mw.lines[last], '\\')) {
            const char *p = mw.lines[last];
            while ((p = strchr(p, '\\')) != NULL) {
                if (p[1] == '^') mw.wait_input = 0;
                p += 2;
            }
        }
        /* waits from \. and \| on the current page */
        mw.wait_timer = 0;
        for (int i = mw.page_start; i < mw.nlines && i < mw.page_start + MSG_ROWS; i++)
            mw.wait_timer += count_wait_frames(mw.lines[i]);
        mw.auto_frames = 40;
        flog("msg_ready reveal=%d/%d wait_input=%d nlines=%d\n",
             mw.reveal, mw.reveal_total, mw.wait_input, mw.nlines);
        return;
    }
    if (mw.state == 2) {
        if (cw.state) return;   /* choice window owns the input while it is shown */
        if (mw.wait_timer > 0) {
            if (ff) mw.wait_timer = 0;
            else { mw.wait_timer--; return; }
        }
        int do_advance = 0;
        if (!mw.wait_input) {
            /* auto-advance after a short pause */
            if (mw.auto_frames > 0) mw.auto_frames--;
            if (mw.auto_frames <= 0) do_advance = 1;
        } else if (input_trigger(PSP_CTRL_CIRCLE) || input_trigger(PSP_CTRL_CROSS)) {
            do_advance = 1;
            ff_tick = 0;
        } else if (ff) {
            /* BANIO's fast-forward tutorial: holding the confirm button
               rapidly advances pages (roughly 12 pages/second). */
            if (++ff_tick >= 5) { ff_tick = 0; do_advance = 1; }
        }
        if (!do_advance) return;
        {
            /* count physical (wrapped) rows of the current page */
            int avail = (int)(win_w - WIN_PAD * 2 - 16);
            if (avail < 8) avail = 8;
            int phys = 0;
            int i = mw.page_start;
            while (i < mw.nlines) {
                int wpx = (int)msg_visible_width(mw.lines[i]);
                int rows = (wpx + avail - 1) / avail;
                if (rows < 1) rows = 1;
                if (phys + rows > MSG_ROWS && i > mw.page_start) break;
                phys += rows;
                i++;
                if (phys >= MSG_ROWS) break;
            }
            if (i < mw.nlines) {
                mw.page_start = i;
                mw.state = 1;
                mw.reveal = 0;
                mw.reveal_total = msg_page_reveal_total(mw.page_start);
                audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0);
                return;
            }
            mw.state = 0;
            msg_hidden = 0;
            standing_message_closed();
            for (int j = 0; j < mw.nlines; j++) { free(mw.lines[j]); mw.lines[j] = NULL; }
            mw.nlines = 0;
            audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0);
        }
    }
}

/* draw text with wrapping; returns y for the next line */
static f32 msg_draw_text_line(const char *s, f32 x, f32 y, f32 max_x, u8 r, u8 g, u8 b,
                              f32 *out_y, int *reveal) {
    int i = 0;
    if (mw.color_idx < 0 || mw.color_idx > 31) mw.color_idx = 0;
    r = msg_pal[mw.color_idx][0]; g = msg_pal[mw.color_idx][1]; b = msg_pal[mw.color_idx][2];
    u32 cp;
    int adv;
    f32 cur = x;
    char tmp[32];
    while (s[i]) {
        if (reveal && *reveal <= 0) break;   /* typewriter stops here */
        if (s[i] == '\\' && s[i + 1]) {
            char c = s[i + 1];
            if (c == 'c' || c == 'C') {
                int n = 0, j = i + 3;
                while (s[j] >= '0' && s[j] <= '9') { n = n * 10 + (s[j] - '0'); j++; }
                if (s[j] == ']') j++;
                i = j;
                if (n < 0 || n > 31) n = 0;
                mw.color_idx = n;
                r = msg_pal[n][0]; g = msg_pal[n][1]; b = msg_pal[n][2];
                continue;
            } else if (c == 'n' || c == 'N' || c == 'P') {
                int n = 0, j = i + 3;
                while (s[j] >= '0' && s[j] <= '9') { n = n * 10 + (s[j] - '0'); j++; }
                if (s[j] == ']') j++;
                i = j;
                if (n >= 1 && n <= game.party_n) {
                    int w = text_width(game.party[n - 1].name) * FONT_SCALE;
                    if (cur + w > max_x && cur > x) {
                        cur = x;
                        y += LINE_H;
                        if (out_y) *out_y = y;
                    }
                    font_draw(game.party[n - 1].name, cur, y, r, g, b, 255, FONT_SCALE);
                    cur += w;
                    if (reveal && *reveal > 0) (*reveal)--;
                }
                continue;
            } else if (c == 'v' || c == 'V') {
                int n = 0, j = i + 3;
                while (s[j] >= '0' && s[j] <= '9') { n = n * 10 + (s[j] - '0'); j++; }
                if (s[j] == ']') j++;
                i = j;
                snprintf(tmp, sizeof(tmp), "%d", var_get(n));
                int w = text_width(tmp) * FONT_SCALE;
                if (cur + w > max_x && cur > x) {
                    cur = x;
                    y += LINE_H;
                    if (out_y) *out_y = y;
                }
                font_draw(tmp, cur, y, r, g, b, 255, FONT_SCALE);
                cur += w;
                if (reveal && *reveal > 0) (*reveal)--;
                continue;
            } else if (c == 'G') {
                i += 2;
                snprintf(tmp, sizeof(tmp), "%d%s", game.gold, sys.currency);
                int w = text_width(tmp) * FONT_SCALE;
                if (cur + w > max_x && cur > x) {
                    cur = x;
                    y += LINE_H;
                    if (out_y) *out_y = y;
                }
                font_draw(tmp, cur, y, r, g, b, 255, FONT_SCALE);
                cur += w;
                if (reveal && *reveal > 0) (*reveal)--;
                continue;
            } else if (c == 'I') {
                /* MV \\I[n]: inline IconSet icon (32px at 1024 -> 15px here). */
                int n = 0, j = i + 2;
                if (s[j] == '[') j++;
                while (s[j] >= '0' && s[j] <= '9') { n = n * 10 + (s[j] - '0'); j++; }
                if (s[j] == ']') j++;
                i = j;
                if (n >= 1) {
                    Tex *it = tex_get("system/IconSet");
                    if (it) {
                        int ic = n - 1, col = ic % 16, row = ic / 16;
                        f32 iw = fbits(0x41700000u);
                        draw_quad_tex(it, cur, y + fbits(0x3F800000u), iw, iw,
                                      (f32)col / fbits(0x41800000u), (f32)row / fbits(0x41800000u),
                                      (f32)(col + 1) / fbits(0x41800000u), (f32)(row + 1) / fbits(0x41800000u),
                                      255, 255, 255, 255);
                    }
                    cur += fbits(0x41870000u);
                }
                continue;
            } else if (c == '$') {
                i += 2;
                gold_window = 1;
                continue;
            } else if (c == '\\') {
                if (cur + 8 * FONT_SCALE > max_x && cur > x) {
                    cur = x;
                    y += LINE_H;
                    if (out_y) *out_y = y;
                }
                font_draw("\\", cur, y, r, g, b, 255, FONT_SCALE);
                cur += 8 * FONT_SCALE;
                if (reveal && *reveal > 0) (*reveal)--;
                i += 2;
                continue;
            } else if (c == '.' || c == '|' || c == '!' || c == '^' || c == '>' || c == '<' ||
                       c == '{' || c == '}') {
                i += 2;
                continue;
            } else if (c == 'S' || c == 'F' || c == 'M') {
                /* plugin text codes: \SE[n], \FF[x], \MM[x] -> skip to ] */
                int j = i + 2;
                while (s[j] && s[j] != ']') j++;
                if (s[j] == ']') j++;
                i = j;
                continue;
            } else if (c == '#') {
                i += 2;
                continue;
            } else if (c == '[') {
                int j = i + 2;
                while (s[j] && s[j] != ']') j++;
                if (s[j] == ']') j++;
                i = j;
                continue;
            } else {
                adv = utf8_next(s, &i, &cp);
                (void)adv;
                continue;
            }
        }
        utf8_next(s, &i, &cp);
        if (cp == '\n') {
            cur = x;
            y += LINE_H;
            if (out_y) *out_y = y;
            continue;
        }
        if (cur + font_advance(cp) * FONT_SCALE > max_x && cur > x) {
            cur = x;
            y += LINE_H;
            if (out_y) *out_y = y;
        }
        char cb[8];
        int k = 0;
        u32 c2 = cp;
        if (c2 < 0x80) { cb[k++] = (char)c2; }
        else if (c2 < 0x800) { cb[k++] = (char)(0xC0 | (c2 >> 6)); cb[k++] = (char)(0x80 | (c2 & 0x3F)); }
        else if (c2 < 0x10000) { cb[k++] = (char)(0xE0 | (c2 >> 12)); cb[k++] = (char)(0x80 | ((c2 >> 6) & 0x3F)); cb[k++] = (char)(0x80 | (c2 & 0x3F)); }
        else { cb[k++] = (char)(0xF0 | (c2 >> 18)); cb[k++] = (char)(0x80 | ((c2 >> 12) & 0x3F)); cb[k++] = (char)(0x80 | ((c2 >> 6) & 0x3F)); cb[k++] = (char)(0x80 | (c2 & 0x3F)); }
        cb[k] = 0;
        font_draw(cb, cur, y, r, g, b, 255, FONT_SCALE);
        cur += font_advance(cp) * FONT_SCALE;
        if (reveal && *reveal > 0) (*reveal)--;
    }
    if (out_y) *out_y = y;
    return cur;
}

static void msg_dim_band(f32 x, f32 y, f32 w, f32 h) {
    /* Window_Base.showBackgroundDimmer: 8px gradient at top and bottom,
       rgba(0,0,0,0.6) in the middle (padding = 8 at 480 scale). */
    const f32 g = 8;
    for (int i = 0; i < 8; i++) {
        u8 a = (u8)(153 * i / 7);
        fill_rect(x, y + i, w, 1, 0, 0, 0, a);
    }
    fill_rect(x, y + g, w, h - 2 * g, 0, 0, 0, 153);
    for (int i = 0; i < 8; i++) {
        u8 a = (u8)(153 * (7 - i) / 7);
        fill_rect(x, y + h - g + i, w, 1, 0, 0, 0, a);
    }
}

static void msg_pause_arrow(f32 cx, f32 y) {
    /* The small cream "next" triangle at the bottom centre of Window_Message. */
    int ix = (int)cx, iy = (int)y;
    for (int k = 0; k < 8; k++) {
        int half = 7 - k;
        fill_rect((f32)(ix - half - 1), (f32)(iy + k - 1), (f32)(half * 2 + 3), fbits(0x3F800000u), 60, 48, 34, 220);
    }
    for (int k = 0; k < 7; k++) {
        int half = 6 - k;
        fill_rect((f32)(ix - half), (f32)(iy + k), (f32)(half * 2 + 1), fbits(0x3F800000u), 250, 238, 207, 255);
    }
}

void msg_draw(void) {
    if (mw.state == 0 && cw.state == 0 && nw.state == 0 && !gold_window) return;
    if (msg_hidden && cw.state == 0 && nw.state == 0) return;  /* Shift/Square hide */
    /* Original Window_Message: full width, exactly 4 rows tall.  At the
       480x272 target this is 480 x 84 with a 17px line pitch. */
    win_x = 0;
    win_w = SCREEN_W;
    win_h = MSG_ROWS * LINE_H + WIN_PAD * 2;
    if (mw.pos == 0) win_y = 0;
    else if (mw.pos == 1) win_y = (SCREEN_H - win_h) / 2;
    else win_y = SCREEN_H - win_h;
    if (mw.state) {
        if (mw.bg == 0) {
            /* beige system/Window.png 9-slice, same as title/menu windows */
            ui_window((int)win_x, (int)win_y, (int)win_w, (int)win_h, 255);
        } else if (mw.bg == 1) {
            msg_dim_band(win_x, win_y, win_w, win_h);
        }
    }
    if (mw.state) {
        if (mw.speaker[0]) {
            /* Window_NameBox text.  r8: use the native 13.125px strike instead
               of the legacy 10px path.  On real hardware the legacy atlas
               pages were the only reason font0..9 (8-10 x 256 KB) were still
               loaded during map exploration; with both strikes in RAM the heap
               ran out on map3.  The name is short, so 13.125px still fits the
               name box and matches the dialogue glyphs. */
            f32 ns = FONT_SCALE;
            f32 nx = fbits(0x421C0000u), ny = win_y - fbits(0x41A00000u);
            for (int oy = -1; oy <= 1; oy++)
                for (int ox = -1; ox <= 1; ox++)
                    if (ox || oy) font_draw(mw.speaker, nx + ox, ny + oy, 56, 44, 32, 220, ns);
            font_draw(mw.speaker, nx, ny, 255, 248, 232, 255, ns);
        }
        /* Original pause/next sign: shown on every waiting page. */
        if (mw.state == 2 && mw.wait_input) {
            msg_pause_arrow(win_x + win_w / 2, win_y + win_h - 18);
        }
        int left = mw.reveal;
        /* original glyph ascent puts the text 5px lower at 1024 scale than
           our bitmap font's baseline at y=win_y+WIN_PAD. */
        f32 ty = win_y + WIN_PAD + fbits(0x40160000u);
        int avail = (int)(win_w - WIN_PAD * 2 - 16);
        if (avail < 8) avail = 8;
        int rows_used = 0;
        for (int i = mw.page_start; i < mw.nlines; i++) {
            int wpx = (int)msg_visible_width(mw.lines[i]);
            int rows = (wpx + avail - 1) / avail;
            if (rows < 1) rows = 1;
            if (rows_used + rows > MSG_ROWS) break;
            f32 lx = win_x + WIN_PAD;
            f32 lw = msg_visible_width(mw.lines[i]);
            if (mw.align[i] == 1) lx = win_x + (win_w - lw) * fbits(0x3F000000u);
            else if (mw.align[i] == 2) lx = win_x + win_w - WIN_PAD - lw;
            f32 next_y = ty;
            msg_draw_text_line(mw.lines[i], lx, ty,
                               win_x + win_w - WIN_PAD, 255, 255, 255, &next_y, &left);
            ty = next_y + LINE_H;
            rows_used += rows;
            if (left <= 0) break;
        }
    }
    if (gold_window) {
        fill_rect(win_x + 8, win_y - 22, 140, 20, 0, 0, 40, 220);
        char tmp[48];
        snprintf(tmp, sizeof(tmp), "%d %s", game.gold, sys.currency);
        font_draw(tmp, win_x + 14, win_y - 18, 255, 255, 0, 255, FONT_SCALE);
    }
    if (cw.state) {
        /* MV Window_ChoiceList geometry (102): width=maxChoiceWidth + padding*2,
           height=fittingHeight(rows), right/center/left by pos, placed directly
           above the message window when messageY >= screen center.  With
           background=0 it uses the regular Window skin. */
        const f32 gs = fbits(0x3EF00000u);
        f32 maxw = fbits(0x42C00000u) * gs;
        for (int i = 0; i < cw.n; i++) {
            f32 ciw = text_width(cw.choices[i]) * FONT_SCALE + fbits(0x41400000u) * gs;
            if (ciw > maxw) maxw = ciw;
        }
        f32 bw = maxw + fbits(0x42100000u) * gs;
        if (bw > SCREEN_W) bw = SCREEN_W;
        f32 bh = (f32)(cw.n + 1) * fbits(0x42100000u) * gs;
        f32 bx = (cw.pos == 0) ? fbits(0x00000000u) : ((cw.pos == 1) ? (SCREEN_W - bw) / fbits(0x40000000u) : SCREEN_W - bw);
        f32 by = (win_y >= SCREEN_H / fbits(0x40000000u)) ? (win_y - bh) : (win_y + win_h);
        int ibx = (int)bx, iby = (int)by, ibw = (int)bw, ibh = (int)bh;
        if (cw.bg == 0) ui_window(ibx, iby, ibw, ibh, 255);
        else if (cw.bg == 1) fill_rect(bx, by, bw, bh, 0, 0, 0, 153);
        for (int i = 0; i < cw.n; i++) {
            int ry = iby + (int)(fbits(0x41900000u) * gs) + i * (int)(fbits(0x42100000u) * gs);
            if (i == cw.index)
                ui_cursor(ibx + (int)(fbits(0x41900000u) * gs), ry, ibw - 2 * (int)(fbits(0x41900000u) * gs), (int)(fbits(0x42100000u) * gs), 255);
            font_draw(cw.choices[i], ibx + (int)(fbits(0x41C00000u) * gs), ry, 246, 242, 239, 255, FONT_SCALE);
        }
        Tex *paw = tex_get("system/Menu_Cursor");
        if (paw && cw.index >= 0 && cw.index < cw.n) {
            int py = iby + (int)(fbits(0x41900000u) * gs) + cw.index * (int)(fbits(0x42100000u) * gs) - 3;
            draw_quad(paw, (f32)(ibx - 12), (f32)py, 20, 20, 255, 255, 255, 255);
        }
    }
    if (nw.state) {
        fill_rect(win_x, win_y + win_h + 2, 120, 22, 0, 0, 40, 220);
        char tmp[16];
        snprintf(tmp, sizeof(tmp), "%0*d", nw.digits, nw.value);
        font_draw(tmp, win_x + 8, win_y + win_h + 5, 255, 255, 255, 255, FONT_SCALE);
    }
}

static void choice_update(void) {
    if (cw.n <= 0) { cw.state = 0; return; }
    if (mw.state == 1) return;   /* let typewriter finish before accepting choice input */
    if (input_repeat(PSP_CTRL_UP)) {
        cw.index = (cw.index + cw.n - 1) % cw.n;
        audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0);
    }
    if (input_repeat(PSP_CTRL_DOWN)) {
        cw.index = (cw.index + 1) % cw.n;
        audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0);
    }
    if (input_trigger(PSP_CTRL_CIRCLE)) {
        cw.state = 2;
    }
    if (input_trigger(PSP_CTRL_CROSS) && cw.cancel_type == -1) {
        /* disallow cancel: nothing */
    } else if (input_trigger(PSP_CTRL_CROSS)) {
        cw.index = cw.cancel_type;   /* branch index, or -2 for When Cancel */
        cw.state = 2;
    }
}

int msg_choice(const char **choices, int n, int cancel_type, int default_idx, int pos, int bg) {
    if (cw.state == 0) {
        for (int i = 0; i < cw.n; i++) { free(cw.choices[i]); cw.choices[i] = NULL; }
        cw.n = n > 8 ? 8 : n;
        for (int i = 0; i < cw.n; i++) {
            char tmp[256];
            msg_choice_clean(tmp, sizeof(tmp), choices[i]);
            cw.choices[i] = xstrdup(tmp);
        }
        cw.cancel_type = cancel_type;
        cw.index = default_idx >= 0 ? default_idx : 0;
        if (cw.index >= cw.n) cw.index = cw.n - 1;
        cw.pos = pos; cw.bg = bg;
        cw.state = 1;
        return -1;
    }
    choice_update();
    if (cw.state == 2) {
        int r = cw.index;
        cw.state = 0;
        return r;
    }
    return -1;
}

static void number_update(void) {
    if (input_repeat(PSP_CTRL_UP)) { nw.value = (nw.value + 1) % 10; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
    if (input_repeat(PSP_CTRL_DOWN)) { nw.value = (nw.value + 9) % 10; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
    if (input_repeat(PSP_CTRL_LEFT)) {
        nw.value = (nw.value / 10 + ((nw.value % 10 + 9) % 10)) % 100000;
    }
    if (input_trigger(PSP_CTRL_CIRCLE)) nw.state = 2;
    if (input_trigger(PSP_CTRL_CROSS)) { nw.value = 0; nw.state = 2; }
}

int msg_number(int digits) {
    if (nw.state == 0) {
        nw.digits = digits > 0 && digits < 7 ? digits : 4;
        nw.value = 0;
        nw.state = 1;
        return -1;
    }
    number_update();
    if (nw.state == 2) {
        int v = nw.value;
        nw.state = 0;
        return v;
    }
    return -1;
}

void msg_gold_window(void) {
    gold_window = 1;
}
