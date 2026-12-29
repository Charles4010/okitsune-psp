/* font.c - 16px CJK bitmap font with cached T8 atlas pages */
#include "gfx.h"
#include "font.h"

typedef struct {
    u32 cp;
    u16 page, slot, adv;
} Glyph;

static Glyph *glyphs = NULL;
static int glyph_count = 0;

static int glyph_cmp(const void *a, const void *b) {
    u32 ca = ((const Glyph *)a)->cp, cb = ((const Glyph *)b)->cp;
    return ca < cb ? -1 : (ca > cb ? 1 : 0);
}

static int file_read(const char *path, u8 **out, u32 *sz) {
    int fd = ok_io_open(path, PSP_O_RDONLY, 0777);
    if (fd < 0) return -1;
    u32 s = sceIoLseek32(fd, 0, PSP_SEEK_END);
    sceIoLseek32(fd, 0, PSP_SEEK_SET);
    u8 *b = xmalloc(s);
    if (sceIoRead(fd, b, s) != (int)s) { sceIoClose(fd); free(b); return -1; }
    sceIoClose(fd);
    *out = b; *sz = s;
    return 0;
}

void font_init(void) {
    u8 *b;
    u32 sz;
    char fp[256];
    snprintf(fp, sizeof(fp), "%sfont/font.bin", g_data_path);
    if (file_read(fp, &b, &sz) != 0) return;
    u32 p = 5;
    u32 n = rd32(b + p); p += 4;
    glyphs = xcalloc(sizeof(Glyph) * n);
    for (u32 i = 0; i < n; i++) {
        glyphs[i].cp = rd32(b + p);
        glyphs[i].page = rd16(b + p + 4);
        glyphs[i].slot = rd16(b + p + 6);
        glyphs[i].adv = rd16(b + p + 8);
        p += 10;
    }
    glyph_count = n;
    free(b);
    qsort(glyphs, glyph_count, sizeof(Glyph), glyph_cmp);
}

static Tex *font_page(int p) {
    if (p < 0 || p >= 64) return NULL;
    char fn[32];
    snprintf(fn, sizeof(fn), "font%d", p);
    /* Do not pin a raw Tex pointer: the LRU cache may evict an unused page.
       tex_get() is a cheap hash lookup and reloads it on demand. */
    return tex_get(fn);
}

static Glyph *find_glyph(u32 cp) {
    Glyph key;
    key.cp = cp;
    return (Glyph *)bsearch(&key, glyphs, glyph_count, sizeof(Glyph), glyph_cmp);
}

int utf8_char_width(u32 cp) {
    if (cp < 0x80) return 1;
    /* wide ranges */
    if (cp >= 0x1100 && cp <= 0x115F) return 2;
    if (cp >= 0x2E80 && cp <= 0xA4CF) return 2;
    if (cp >= 0xAC00 && cp <= 0xD7A3) return 2;
    if (cp >= 0xF900 && cp <= 0xFAFF) return 2;
    if (cp >= 0xFE30 && cp <= 0xFE4F) return 2;
    if (cp >= 0xFF00 && cp <= 0xFF60) return 2;
    if (cp >= 0xFFE0 && cp <= 0xFFE6) return 2;
    if (cp >= 0x20000 && cp <= 0x2FFFD) return 2;
    if (cp >= 0x30000 && cp <= 0x3FFFD) return 2;
    return 1;
}

int utf8_next(const char *s, int *i, u32 *cp) {
    const u8 *p = (const u8 *)(s + *i);
    if (p[0] < 0x80) {
        *cp = p[0];
        *i += 1;
        return utf8_char_width(*cp);
    } else if ((p[0] & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
        *cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
        *i += 2;
        return utf8_char_width(*cp);
    } else if ((p[0] & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
        *cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
        *i += 3;
        return utf8_char_width(*cp);
    } else if ((p[0] & 0xF8) == 0xF0) {
        *cp = ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
        *i += 4;
        return utf8_char_width(*cp);
    }
    *cp = '?';
    *i += 1;
    return 1;
}

int font_advance(u32 cp) {
    Glyph *gl = find_glyph(cp);
    if (gl) return gl->adv;
    gl = find_glyph('?');
    return gl ? gl->adv : utf8_char_width(cp) * 8;
}

int text_width(const char *s) {
    int i = 0, w = 0;
    u32 cp;
    while (s[i]) {
        utf8_next(s, &i, &cp);
        w += font_advance(cp);
    }
    return w;
}

/* draw text; x,y = top-left. Units: 8px half-advances. scale: 8.8 fixed of 16px glyph size */
void font_draw(const char *s, f32 x, f32 y, u8 r, u8 g, u8 b, u8 a, f32 scale) {
    int i = 0;
    u32 cp;
    f32 cur = x;
    while (s[i]) {
        int adv = utf8_next(s, &i, &cp);
        if (cp == '\n') {
            cur = x;
            y += fbits(0x41800000u) * scale;
            continue;
        }
        if (cp == 0x3000 || cp == 0x00A0) {
            /* The bundled font has no real fullwidth-space glyph (it would
               render as a missing-glyph box); just advance the cursor. */
            cur += font_advance(cp) * scale;
            continue;
        }
        Glyph *gl = find_glyph(cp);
        if (!gl) gl = find_glyph('?');
        if (gl) {
            static int fdbg = 0;
            if (fdbg == 0) { fdbg = 1; flog("fd glyph cp=%x page=%d slot=%d\n", (unsigned)gl->cp, gl->page, gl->slot); }
            Tex *t = font_page(gl->page);
            if (fdbg == 1) { fdbg = 2; flog("fd font_page t=%p\n", t); }
            if (t) {
                int col = gl->slot % 16, row = gl->slot / 16;
                int tw = t->w, th = t->h;
                f32 gs = fbits(0x41800000u) * scale;
                f32 u0 = col * fbits(0x41800000u) / tw;
                f32 v0 = row * fbits(0x41800000u) / th;
                f32 u1 = u0 + fbits(0x41800000u) / tw;
                f32 v1 = v0 + fbits(0x41800000u) / th;
                if (fdbg == 2) { fdbg = 3; flog("fd2 slot=%d tw=%d th=%d u0=%d v0=%d u1=%d v1=%d\n", gl->slot, tw, th,
                    (int)(u0 * (f32)tw), (int)(v0 * (f32)th), (int)(u1 * (f32)tw), (int)(v1 * (f32)th)); }
                /* Canvas drawText() draws proportional punctuation at its natural
                   advance (not a full 28px em square), so scale narrow glyphs to
                   their per-glyph advance too. CJK advance=16 => gs unchanged. */
                f32 gw = (f32)font_advance(cp) * scale;
                if (gw < fbits(0x3F800000u)) gw = fbits(0x3F800000u);
                draw_quad_tex(t, cur, y, gw, gs, u0, v0, u1, v1, r, g, b, a);
            }
        }
        cur += font_advance(cp) * scale;
    }
}

void font_draw_rect(const char *s, f32 x, f32 y, f32 w, f32 h,
                    u8 r, u8 g, u8 b, u8 a, f32 scale, int align) {
    int tw = text_width(s);
    f32 sx = x;
    if (align == 1) sx = x + (w - tw * scale) / fbits(0x40000000u);
    else if (align == 2) sx = x + w - tw * scale;
    font_draw(s, sx, y + (h - fbits(0x41800000u) * scale) / fbits(0x40000000u), r, g, b, a, scale);
}
