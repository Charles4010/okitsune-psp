/* font.c - bitmap CJK fonts.
 *
 * Two strikes ship in data/font/font.bin:
 *   - legacy "OKFNT" table: 16px glyphs in 16x16 cells of the RGBA8888 pages
 *     font0..N.tex.  Historical path, used for every requested em size except
 *     13.125px (menus 0.8/0.9/1.0, battle 0.85/0.9, title 0.625/1.4, 10px
 *     speaker name).  Unchanged so those screens do not regress.
 *   - "OKF13" extension: native 13.125px strike (original 28px@1024 text
 *     downsampled by 480/1024), per-glyph bitmaps in font13_0..N.tex.
 *     When the requested em is 13.125px (FONT_SCALE = 13.125/16), glyphs are
 *     blitted 1:1 at integer pixels: no runtime scaling, no sampling blur,
 *     natural width for ASCII/digits/punctuation, full glyph height (the
 *     legacy atlas clips the glyphs to their 16px cells + squeezes narrow
 *     glyphs to their advance, which made "147 钱" narrow and muddy).
 *
 * Advances stay in the legacy 16px-em units (CJK = 16), because callers
 * compute layout as text_width(s) * FONT_SCALE.  At FONT_SCALE the cursor
 * still steps 13.125px per CJK glyph; only the rasterisation is native.
 */
#include "gfx.h"
#include "font.h"

typedef struct {
    u32 cp;
    u16 page, slot, adv;
} Glyph;

typedef struct {
    u32 cp;
    u16 page, x, y, w, h, adv;
    s16 xoff, yoff;      /* 1/16 px offset of the bitmap from the pen origin */
} Glyph13;

static Glyph *glyphs = NULL;
static int glyph_count = 0;
static Glyph13 *glyphs13 = NULL;
static int glyph13_count = 0;

static int glyph_cmp(const void *a, const void *b) {
    u32 ca = ((const Glyph *)a)->cp, cb = ((const Glyph *)b)->cp;
    return ca < cb ? -1 : (ca > cb ? 1 : 0);
}

static int glyph13_cmp(const void *a, const void *b) {
    u32 ca = ((const Glyph13 *)a)->cp, cb = ((const Glyph13 *)b)->cp;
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
    if (glyphs) { free(glyphs); glyphs = NULL; glyph_count = 0; }
    if (glyphs13) { free(glyphs13); glyphs13 = NULL; glyph13_count = 0; }
    snprintf(fp, sizeof(fp), "%sfont/font.bin", g_data_path);
    if (file_read(fp, &b, &sz) != 0) return;
    if (sz < 9 || memcmp(b, "OKFNT", 5) != 0) { free(b); return; }
    u32 p = 5;
    u32 n = rd32(b + p); p += 4;
    if (p + n * 10u > sz) { free(b); return; }
    glyphs = xcalloc(sizeof(Glyph) * n);
    for (u32 i = 0; i < n; i++) {
        glyphs[i].cp = rd32(b + p);
        glyphs[i].page = rd16(b + p + 4);
        glyphs[i].slot = rd16(b + p + 6);
        glyphs[i].adv = rd16(b + p + 8);
        p += 10;
    }
    glyph_count = (int)n;
    /* Optional native 13.125px extension.  An old font.bin without it keeps
       working: font_draw() simply uses the legacy scaled path for every size. */
    if (p + 9 <= sz && memcmp(b + p, "OKF13", 5) == 0) {
        u32 n13 = rd32(b + p + 5);
        p += 9;
        if (n13 > 0 && p + n13 * 20u <= sz) {
            glyphs13 = xcalloc(sizeof(Glyph13) * n13);
            for (u32 i = 0; i < n13; i++) {
                glyphs13[i].cp = rd32(b + p);
                glyphs13[i].page = rd16(b + p + 4);
                glyphs13[i].x = rd16(b + p + 6);
                glyphs13[i].y = rd16(b + p + 8);
                glyphs13[i].w = rd16(b + p + 10);
                glyphs13[i].h = rd16(b + p + 12);
                glyphs13[i].xoff = (s16)rd16(b + p + 14);
                glyphs13[i].yoff = (s16)rd16(b + p + 16);
                glyphs13[i].adv = rd16(b + p + 18);
                p += 20;
            }
            glyph13_count = (int)n13;
            flog("font: legacy=%d native13=%d\n", glyph_count, glyph13_count);
        }
    }
    free(b);
    qsort(glyphs, glyph_count, sizeof(Glyph), glyph_cmp);
    if (glyphs13) qsort(glyphs13, glyph13_count, sizeof(Glyph13), glyph13_cmp);
}

static Tex *font_page(int p) {
    if (p < 0 || p >= 64) return NULL;
    char fn[32];
    snprintf(fn, sizeof(fn), "font%d", p);
    /* Do not pin a raw Tex pointer: the LRU cache may evict an unused page.
       tex_get() is a cheap hash lookup and reloads it on demand. */
    return tex_get(fn);
}

static Tex *font_page13(int p) {
    if (p < 0 || p >= 64) return NULL;
    char fn[32];
    snprintf(fn, sizeof(fn), "font13_%d", p);
    return tex_get(fn);
}

static Glyph *find_glyph(u32 cp) {
    Glyph key;
    key.cp = cp;
    return (Glyph *)bsearch(&key, glyphs, glyph_count, sizeof(Glyph), glyph_cmp);
}

static Glyph13 *find_glyph13(u32 cp) {
    Glyph13 key;
    if (!glyphs13) return NULL;
    key.cp = cp;
    return (Glyph13 *)bsearch(&key, glyphs13, glyph13_count, sizeof(Glyph13), glyph13_cmp);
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

/* True when the caller's 16px-em scale asks for the native 13.125px strike
   (FONT_SCALE = 13.125/16 = 0x3F520000).  Neighbouring menu/battle scales
   (0.8 -> 12.8px, 0.85 -> 13.6px, 0.9 -> 14.4px) stay on the legacy path. */
static int use_native13(f32 scale) {
    if (!glyphs13 || glyph13_count <= 0) return 0;
    f32 em = fbits(0x41800000u) * scale;   /* 16 * scale */
    return em > fbits(0x41500000u) && em < fbits(0x4155999Au);   /* 13.0 .. 13.35px */
}

/* Native 13.125px glyph: blit the bitmap 1:1 at integer pixel coordinates.
   The pen origin sits where the legacy renderer anchors PIL's "la" text:
   x at the cursor, y at glyph top = y_arg - 2px (scaled).  xoff/yoff are the
   trimmed bitmap's offset from that origin in 1/16 pixels. */
static void draw_glyph13(Glyph13 *gl, f32 cur, f32 y, u8 r, u8 g, u8 b, u8 a, f32 scale) {
    Tex *t = font_page13(gl->page);
    if (!t) return;
    const f32 inv16 = fbits(0x3D800000u);   /* 1/16 */
    const f32 half = fbits(0x3F000000u);
    f32 anchor_y = y - fbits(0x40000000u) * scale;   /* legacy cell origin is y-2 texels */
    f32 fx = cur + (f32)gl->xoff * inv16;
    f32 fy = anchor_y + (f32)gl->yoff * inv16;
    int ix = (int)floorf(fx + half);
    int iy = (int)floorf(fy + half);
    f32 u0 = (f32)gl->x / (f32)t->w;
    f32 v0 = (f32)gl->y / (f32)t->h;
    f32 u1 = (f32)(gl->x + gl->w) / (f32)t->w;
    f32 v1 = (f32)(gl->y + gl->h) / (f32)t->h;
    draw_quad_tex(t, (f32)ix, (f32)iy, (f32)gl->w, (f32)gl->h, u0, v0, u1, v1, r, g, b, a);
}

/* draw text; x,y = top-left. Units: 16 = one em (16px legacy glyph cell).
   scale: 16px-em scale; 13.125/16 selects the native 13.125px strike. */
void font_draw(const char *s, f32 x, f32 y, u8 r, u8 g, u8 b, u8 a, f32 scale) {
    int i = 0;
    u32 cp;
    f32 cur = x;
    int native = use_native13(scale);
    while (s[i]) {
        int adv = utf8_next(s, &i, &cp);
        (void)adv;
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
        if (native) {
            if (cp == ' ') { cur += font_advance(cp) * scale; continue; }
            Glyph13 *g13 = find_glyph13(cp);
            if (!g13) g13 = find_glyph13('?');
            if (g13 && g13->w > 0 && g13->h > 0) {
                draw_glyph13(g13, cur, y, r, g, b, a, scale);
                cur += font_advance(cp) * scale;
                continue;
            }
            /* no native bitmap for this codepoint: fall through to legacy so
               nothing can disappear (e.g. U+221E in the current data set). */
        }
        Glyph *gl = find_glyph(cp);
        if (!gl) gl = find_glyph('?');
        if (gl) {
            Tex *t = font_page(gl->page);
            if (t) {
                int col = gl->slot % 16, row = gl->slot / 16;
                int tw = t->w, th = t->h;
                f32 gs = fbits(0x41800000u) * scale;
                f32 u0 = col * fbits(0x41800000u) / tw;
                f32 v0 = row * fbits(0x41800000u) / th;
                f32 u1 = u0 + fbits(0x41800000u) / tw;
                f32 v1 = v0 + fbits(0x41800000u) / th;
                /* Legacy cell: Canvas drawText() draws proportional
                   punctuation at its natural advance (not a full 28px em
                   square), so narrow glyphs are squeezed to their per-glyph
                   advance too.  Kept as-is for menu/title/battle scales. */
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
