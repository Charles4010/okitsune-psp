/* itemui.c - original RPG Maker MV Scene_Item layout for the PSP port.
 *
 * The original game (1024x576) uses the stock MV Scene_Item with
 * TMItemCategoryEx limited to "物品 / 重要物品":
 *   - Window_Help      : (0,0,1024,108)   two 36px lines, padding 18
 *   - Window_ItemCategory: (0,108,1024,72) two centred tabs, spacing 12
 *   - Window_ItemList  : (0,180,1024,396) two columns, spacing 48,
 *                        470x36 cells, 32px icons, count " : N" right aligned
 * The windows use system/Window over the still-visible map.  All geometry
 * below is the 0.46875x / 0.47222x PSP version of those rectangles; text uses
 * the same 13.125px glyphs as the dialogue windows. */
#include "itemui.h"
#include "game.h"
#include "data.h"
#include "input.h"
#include "font.h"
#include "gfx.h"
#include "audio.h"
#include "mapscene.h"
#include "battle.h"

#define FONT_SCALE fbits(0x3F520000u)   /* 13.125 / 16 */
#define LINE_H 17
#define WIN_PAD 8

/* 480x272 layout (original coordinates scaled by 15/32 x, 17/36 y) */
#define WIN_HELP_Y      0
#define WIN_HELP_H      51
#define WIN_CAT_Y       51
#define WIN_CAT_H       34
#define WIN_ITEM_Y      85
#define WIN_ITEM_H      187

#define CAT_ROW_Y       59
#define CAT_TEXT_Y      61
#define CAT_COL_W       229
#define CAT_COL_STEP    234
#define CAT_CENTER0     123
#define CAT_CENTER1     357

#define ITEM_ROW_Y      93
#define ITEM_TEXT_Y     95
#define ITEM_COL_W      220
#define ITEM_COL_STEP   243
#define ITEM_ROWS       10
#define ITEM_CURSOR_X   8
#define ICON_X0         9
#define ICON_X1         252
#define ICON_Y0         94
#define ICON_SIZE       15
#define NAME_X0         25
#define NAME_X1         268
#define NUM_RIGHT0      226
#define NUM_RIGHT1      469

#define HELP_TEXT_X     11
#define HELP_TEXT_Y     10
#define HELP_TEXT_W     458
#define PAW_SIZE        16

#define NORMAL_R 246
#define NORMAL_G 242
#define NORMAL_B 239

/* ------------------------------------------------------------ window skin */
/* Draw a source rectangle from the 128x128 Window skin (the data pack stores
   the 192x192 original at 2/3 size) using pixel coordinates. */
static void win_patch(Tex *s, int dx, int dy, int dw, int dh,
                      int sx, int sy, int sw, int sh, u8 a) {
    if (!s || dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
    draw_quad_tex(s, (f32)dx, (f32)dy, (f32)dw, (f32)dh,
                  (f32)sx / (f32)s->w, (f32)sy / (f32)s->h,
                  (f32)(sx + sw) / (f32)s->w, (f32)(sy + sh) / (f32)s->h,
                  255, 255, 255, a);
}

/* MV Window: backdrop (source 0,0 96x96 stretched, then 0,96 tiles repeated
   at 96px) + 9-slice frame (source 96,0 96x96, 24px corners).  The PSP skin
   is 2/3 of that: backdrop 64x64, frame 64x64, 16px corners.  Target border
   is 24 * 0.46875 = 11px and the backdrop tile step is 96 * 0.46875 = 45px. */
static void mv_window(int x, int y, int w, int h) {
    Tex *s = tex_get("system/Window");
    if (!s || w <= 0 || h <= 0) {
        fill_rect((f32)x, (f32)y, (f32)w, (f32)h, 36, 32, 44, 220);
        return;
    }
    int m = 2;
    int bx = x + m, by = y + m, bw = w - 2 * m, bh = h - 2 * m;
    if (bw > 0 && bh > 0) {
        /* semi-transparent beige backdrop.  BB_WindowSelector3 sets
           Window1 Opacity = 220 for the default skin (the MV default is 192). */
        win_patch(s, bx, by, bw, bh, 0, 0, 64, 64, 220);
        /* subtle dark pattern from the bottom-left skin block */
        for (int ty = 0; ty < bh; ty += 45) {
            for (int tx = 0; tx < bw; tx += 45) {
                int tw = 45, th = 45;
                if (tx + tw > bw) tw = bw - tx;
                if (ty + th > bh) th = bh - ty;
                int sw = (tw * 64 + 22) / 45;
                int sh = (th * 64 + 22) / 45;
                if (sw > 64) sw = 64;
                if (sh > 64) sh = 64;
                win_patch(s, bx + tx, by + ty, tw, th, 0, 64, sw, sh, 220);
            }
        }
    }
    int b = 11;   /* 24 design px */
    if (w < 2 * b || h < 2 * b) {
        fill_rect((f32)x, (f32)y, (f32)w, (f32)h, 208, 198, 174, 220);
        return;
    }
    /* edges: source left 16/32/16, top 16/32/16 of the 64x64 frame block */
    win_patch(s, x + b, y, w - 2 * b, b, 64 + 16, 0, 32, 16, 255);
    win_patch(s, x + b, y + h - b, w - 2 * b, b, 64 + 16, 48, 32, 16, 255);
    win_patch(s, x, y + b, b, h - 2 * b, 64, 16, 16, 32, 255);
    win_patch(s, x + w - b, y + b, b, h - 2 * b, 64 + 48, 16, 16, 32, 255);
    /* corners */
    win_patch(s, x, y, b, b, 64, 0, 16, 16, 255);
    win_patch(s, x + w - b, y, b, b, 64 + 48, 0, 16, 16, 255);
    win_patch(s, x, y + h - b, b, b, 64, 48, 16, 16, 255);
    win_patch(s, x + w - b, y + h - b, b, b, 64 + 48, 48, 16, 16, 255);
}

/* MV selection cursor: 9-slice of the 48x48 (32x32 here) cursor block at
   source (96,96) => (64,64) in the 2/3 skin; 4px corners => 2px here. */
static void mv_cursor(int x, int y, int w, int h) {
    Tex *s = tex_get("system/Window");
    if (!s) return;
    if (w < 4 || h < 4) { fill_rect((f32)x, (f32)y, (f32)w, (f32)h, 240, 228, 205, 190); return; }
    int b = 2;
    win_patch(s, x + b, y + b, w - 2 * b, h - 2 * b, 64 + 3, 64 + 3, 26, 26, 255);
    win_patch(s, x + b, y, w - 2 * b, b, 64 + 3, 64, 26, 3, 255);
    win_patch(s, x + b, y + h - b, w - 2 * b, b, 64 + 3, 64 + 29, 26, 3, 255);
    win_patch(s, x, y + b, b, h - 2 * b, 64, 64 + 3, 3, 26, 255);
    win_patch(s, x + w - b, y + b, b, h - 2 * b, 64 + 29, 64 + 3, 3, 26, 255);
    win_patch(s, x, y, b, b, 64, 64, 3, 3, 255);
    win_patch(s, x + w - b, y, b, b, 64 + 29, 64, 3, 3, 255);
    win_patch(s, x, y + h - b, b, b, 64, 64 + 29, 3, 3, 255);
    win_patch(s, x + w - b, y + h - b, b, b, 64 + 29, 64 + 29, 3, 3, 255);
}

static void mv_paw(int x, int y) {
    Tex *paw = tex_get("system/Menu_Cursor");
    if (paw) draw_quad(paw, (f32)x, (f32)y, (f32)PAW_SIZE, (f32)PAW_SIZE, 255, 255, 255, 255);
}

/* ---------------------------------------------------------------- text */
static void text_at(const char *s, int x, int y, u8 r, u8 g, u8 b, u8 a) {
    font_draw(s, (f32)x, (f32)y, r, g, b, a, FONT_SCALE);
}

/* align: 0 left, 1 centre, 2 right inside [x, x+w) */
static void text_align(const char *s, int x, int y, int w, int align,
                       u8 r, u8 g, u8 b, u8 a) {
    f32 tw = (f32)text_width(s) * FONT_SCALE;
    f32 dx = (f32)x;
    if (align == 1) dx += ((f32)w - tw) / fbits(0x40000000u);
    else if (align == 2) dx += (f32)w - tw;
    font_draw(s, dx, (f32)y, r, g, b, a, FONT_SCALE);
}

/* Draw wrapped help text one glyph at a time (font_draw itself does not
   wrap).  Only the first two lines fit in Window_Help, like the original. */
static void draw_wrapped(const char *s, int x, int y, int max_w, int max_lines) {
    int i = 0;
    u32 cp;
    int line = 0;
    f32 cx = (f32)x;
    f32 cy = (f32)y;
    while (s[i] && line < max_lines) {
        if (s[i] == '\n') { i++; line++; cx = (f32)x; cy += (f32)LINE_H; continue; }
        utf8_next(s, &i, &cp);
        if (cp == 0x3000 || cp == 0x00A0) { cx += (f32)font_advance(cp) * FONT_SCALE; continue; }
        char cb[8];
        int k = 0;
        if (cp < 0x80) cb[k++] = (char)cp;
        else if (cp < 0x800) { cb[k++] = (char)(0xC0 | (cp >> 6)); cb[k++] = (char)(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { cb[k++] = (char)(0xE0 | (cp >> 12)); cb[k++] = (char)(0x80 | ((cp >> 6) & 0x3F)); cb[k++] = (char)(0x80 | (cp & 0x3F)); }
        else { cb[k++] = (char)(0xF0 | (cp >> 18)); cb[k++] = (char)(0x80 | ((cp >> 12) & 0x3F)); cb[k++] = (char)(0x80 | ((cp >> 6) & 0x3F)); cb[k++] = (char)(0x80 | (cp & 0x3F)); }
        cb[k] = 0;
        f32 cw = (f32)font_advance(cp) * FONT_SCALE;
        if (cx + cw > (f32)(x + max_w) && cx > (f32)x) {
            line++;
            cy += (f32)LINE_H;
            cx = (f32)x;
            if (line >= max_lines) break;
        }
        font_draw(cb, cx, cy, NORMAL_R, NORMAL_G, NORMAL_B, 255, FONT_SCALE);
        cx += cw;
    }
}

/* ---------------------------------------------------------------- items */
typedef struct {
    Item *it;
    int count;
} ItemRow;

/* Original Window_ItemList.includes(): 'item' = itypeId 1, 'keyItem' =
   itypeId 2.  itypeId 3 (quest/placeholder entries) is not shown at all. */
static int collect_items(int tab, ItemRow *rows, int max_rows) {
    int n = 0;
    for (int i = 0; i < n_items && n < max_rows; i++) {
        Item *it = &items[i];
        if (!it || !it->name || !it->name[0]) continue;
        int want = tab == 0 ? 1 : 2;
        if (it->itype != want) continue;
        int cnt = (it->id < MAX_ITEMS) ? game.items[it->id] : 0;
        if (cnt <= 0) continue;
        rows[n].it = it;
        rows[n].count = cnt;
        n++;
    }
    return n;
}

static void draw_icon(int icon_index, int x, int y) {
    if (icon_index <= 0) return;
    Tex *ic = tex_get("system/IconSet");
    if (!ic) return;
    int col = icon_index % 16, row = icon_index / 16;
    f32 u0 = (f32)(col * 32) / (f32)ic->w;
    f32 v0 = (f32)(row * 32) / (f32)ic->h;
    f32 u1 = (f32)((col + 1) * 32) / (f32)ic->w;
    f32 v1 = (f32)((row + 1) * 32) / (f32)ic->h;
    draw_quad_tex(ic, (f32)x, (f32)y, (f32)ICON_SIZE, (f32)ICON_SIZE,
                  u0, v0, u1, v1, 255, 255, 255, 255);
}

/* Use a consumable like the port's other menus did, but leave key items and
   non-menu items alone (original Scene_Item plays the buzzer for those). */
static int use_item_at(ItemRow *row) {
    Item *it = row ? row->it : NULL;
    if (!it) return 0;
    int usable = (it->occasion == 0 || it->occasion == 2) && it->consumable && it->itype != 2;
    if (!usable) {
        audio_se_play("Buzzer1", fbits(0x3F000000u), 0);
        return 0;
    }
    int did = 0;
    if (game.party_n > 0) {
        PartyMember *m = &game.party[0];
        f32 v = 0;
        formula_eval(it->formula, m, NULL, &v);
        if (it->dmg_type == 2) {
            m->hp += (int)v;
            if (m->hp > m->maxhp) m->hp = m->maxhp;
            did = 1;
        } else if (it->dmg_type == 4) {
            m->mp += (int)v;
            if (m->mp > m->maxmp) m->mp = m->maxmp;
            did = 1;
        }
    }
    if (!did) {
        audio_se_play("Buzzer1", fbits(0x3F000000u), 0);
        return 0;
    }
    if (it->consumable) item_remove(it->id, 1);
    audio_se_play("Item3", fbits(0x3F000000u), 0);
    return 1;
}

/* ---------------------------------------------------------------- scene */
void item_scene(void) {
    int tab = 0;          /* 0 = 物品, 1 = 重要物品 */
    int cat = 0;          /* selected category tab */
    int sel = 0;          /* selected item in the current category */
    int list_active = 0;  /* 0 = category window active, 1 = item list active */
    int top_row = 0;

    /* Scene_Item is a blocking overlay: the map (and its name banner) is no
       longer updated while it is open.  Hide the banner so it cannot remain
       frozen behind the translucent help window. */
    mapscene_hide_mapname();

    for (;;) {
        input_poll();
        ItemRow rows[64];
        int total = collect_items(tab, rows, 64);
        if (total <= 0) { sel = 0; top_row = 0; }
        else {
            if (sel >= total) sel = total - 1;
            if (sel < 0) sel = 0;
        }
        int row = sel / 2;
        if (row < top_row) top_row = row;
        if (row >= top_row + ITEM_ROWS) top_row = row - ITEM_ROWS + 1;
        if (top_row < 0) top_row = 0;

        /* background: the original Scene_Item keeps the map + HUD visible
           behind the translucent windows */
        mapscene_draw();

        gfx_set_texfilter(1);   /* smooth UI skin, icons and paw */
        mv_window(0, WIN_HELP_Y, SCREEN_W, WIN_HELP_H);
        mv_window(0, WIN_CAT_Y, SCREEN_W, WIN_CAT_H);
        mv_window(0, WIN_ITEM_Y, SCREEN_W, WIN_ITEM_H);

        /* category cursor (selected tab stays highlighted while list active) */
        mv_cursor(ITEM_CURSOR_X + cat * CAT_COL_STEP, CAT_ROW_Y, CAT_COL_W, 17);

        /* item list cursor */
        if (list_active && total > 0) {
            int c = sel % 2;
            int r = sel / 2 - top_row;
            mv_cursor(ITEM_CURSOR_X + c * ITEM_COL_STEP, ITEM_ROW_Y + r * 17, ITEM_COL_W, 17);
        }

        /* icons */
        for (int rr = 0; rr < ITEM_ROWS; rr++) {
            for (int cc = 0; cc < 2; cc++) {
                int idx = (top_row + rr) * 2 + cc;
                if (idx >= total) continue;
                draw_icon(rows[idx].it->icon,
                          cc == 0 ? ICON_X0 : ICON_X1,
                          ICON_Y0 + rr * 17);
            }
        }
        gfx_set_texfilter(0);   /* glyphs are drawn 1:1: keep them nearest */

        /* help text (only once the item list is active, as in MV) */
        if (list_active && total > 0) {
            const char *desc = rows[sel].it->desc ? rows[sel].it->desc : "";
            draw_wrapped(desc, HELP_TEXT_X, HELP_TEXT_Y, HELP_TEXT_W, 2);
        }

        /* category labels: centres of the two 488px columns */
        const char *lab0 = sys.commands[4] && sys.commands[4][0] ? sys.commands[4] : "物品";
        const char *lab1 = sys.commands[14] && sys.commands[14][0] ? sys.commands[14] : "重要物品";
        text_align(lab0, CAT_CENTER0 - CAT_COL_W / 2, CAT_TEXT_Y, CAT_COL_W, 1,
                   NORMAL_R, NORMAL_G, NORMAL_B, 255);
        text_align(lab1, CAT_CENTER1 - CAT_COL_W / 2, CAT_TEXT_Y, CAT_COL_W, 1,
                   NORMAL_R, NORMAL_G, NORMAL_B, 255);

        /* item names + right-aligned ": count" */
        for (int rr = 0; rr < ITEM_ROWS; rr++) {
            for (int cc = 0; cc < 2; cc++) {
                int idx = (top_row + rr) * 2 + cc;
                if (idx >= total) continue;
                Item *it = rows[idx].it;
                int ty = ITEM_TEXT_Y + rr * 17;
                int nx = cc == 0 ? NAME_X0 : NAME_X1;
                int nr = cc == 0 ? NUM_RIGHT0 : NUM_RIGHT1;
                text_align(it->name, nx, ty, nr - nx, 0, NORMAL_R, NORMAL_G, NORMAL_B, 255);
                char num[16];
                snprintf(num, sizeof(num), "%d", rows[idx].count);
                int w2 = (int)((f32)text_width("00") * FONT_SCALE);
                text_align(":", nx, ty, nr - nx - w2, 2, NORMAL_R, NORMAL_G, NORMAL_B, 255);
                text_align(num, nx, ty, nr - nx, 2, NORMAL_R, NORMAL_G, NORMAL_B, 255);
            }
        }

        /* paw cursor: follows the active window's selected row */
        gfx_set_texfilter(1);
        if (!list_active) {
            mv_paw(0, CAT_ROW_Y - 2);
        } else if (total > 0) {
            int c = sel % 2;
            int r = sel / 2 - top_row;
            mv_paw(0, ITEM_ROW_Y + r * 17 - 2);
        }
        gfx_set_texfilter(0);

        gfx_end();

        /* ---- input ---- */
        if (!list_active) {
            if (input_repeat(PSP_CTRL_LEFT) || input_repeat(PSP_CTRL_LTRIGGER)) {
                if (cat != 0) { cat = 0; tab = 0; sel = 0; top_row = 0; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
            }
            if (input_repeat(PSP_CTRL_RIGHT) || input_repeat(PSP_CTRL_RTRIGGER)) {
                if (cat != 1) { cat = 1; tab = 1; sel = 0; top_row = 0; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
            }
            if (input_trigger(PSP_CTRL_CIRCLE)) {
                audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0);
                list_active = 1;
            } else if (input_trigger(PSP_CTRL_CROSS)) {
                audio_se_play("Cancel1", fbits(0x3ECCCCCDu), 0);
                return;
            }
        } else {
            int old = sel;
            if (input_repeat(PSP_CTRL_LEFT)) { if (sel > 0) sel--; }
            if (input_repeat(PSP_CTRL_RIGHT)) { if (sel < total - 1) sel++; }
            if (input_repeat(PSP_CTRL_UP)) { if (sel >= 2) sel -= 2; }
            if (input_repeat(PSP_CTRL_DOWN)) { if (sel + 2 < total) sel += 2; }
            if (sel != old) audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0);

            if (input_trigger(PSP_CTRL_CIRCLE)) {
                if (total > 0) use_item_at(&rows[sel]);
                /* item may have been consumed; loop refreshes the list */
            } else if (input_trigger(PSP_CTRL_CROSS)) {
                audio_se_play("Cancel1", fbits(0x3ECCCCCDu), 0);
                list_active = 0;
            }
        }
    }
}
