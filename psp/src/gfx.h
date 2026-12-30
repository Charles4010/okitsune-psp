/* gfx.h - GU rendering, texture cache, drawing primitives */
#ifndef OK_GFX_H
#define OK_GFX_H
#include "common.h"

/* Cumulative rendering counters/timers (sampled by the main loop for perf logs) */
extern u32 gfx_st_flushes, gfx_st_texsw, gfx_st_verts;
extern u32 gfx_st_flush_us, gfx_st_dcache_us, gfx_st_drawarray_us;
extern u32 gfx_st_finish_us, gfx_st_sync_us, gfx_st_vblank_us, gfx_st_swap_us;

typedef struct {
    char *name;        /* logical name */
    u32 vram;          /* texture base (texel pointer) */
    u32 clut;          /* palette pointer (256 x u32 ABGR) */
    u16 w, h;          /* pixel dims */
    u16 cellw, cellh;
    u16 cols, rows;
    u16 mv_w, mv_h;    /* original MV dims */
    u8 fmt;            /* 0=T8,1=4444,2=8888 */
    u8 is_vram;        /* pixel data lives in VRAM (fmt 0/1) */
    u32 vram_size;     /* bytes reserved in the VRAM allocator */
    u8 in_use;
    u32 size;
    u32 mem;           /* heap bytes owned by this cached texture */
    u32 used_frame;    /* gfx_frame in which it was last requested */
    u32 pxraw;         /* malloc base for free() */
    u32 clraw;
    struct { u8 r, g, b, a; } pal[256];
    u32 last_use;
} Tex;

typedef struct {
    u8 r, g, b, a;
} RGBA;

typedef struct ImgEnt {
    char *name;
    char **pieces;          /* physical filenames, allocated per entry */
    int npieces;
    u16 cellw, cellh, mv_w, mv_h;
    u16 *pc0, *pr0;         /* piece grid offsets: x in 512px cols, y in 128px rows */
} ImgEnt;

void gfx_init(void);
void gfx_begin(void);
void gfx_end(void);           /* swap buffers */
void gfx_flush(void);
void gfx_set_texfilter(int linear);
void gfx_ytransform(f32 cy, f32 s);     /* scale all following quads vertically about cy */
void gfx_ytransform_off(void);
void gfx_world_begin(f32 sx, f32 sy);   /* scale world-space quads (map/parallax/chars) */
void gfx_world_end(void);               /* back to native screen coordinates for UI */
void gfx_clear(u8 r, u8 g, u8 b);

Tex *tex_get(const char *logical);          /* resolve via imgidx or direct file; LRU upload */
Tex *tex_get_piece(const char *logical, int piece);
typedef struct ImgEnt ImgEnt;
ImgEnt *tex_img_ent(const char *logical);
void tex_release_all(void);
void tex_invalidate(const char *logical);

void draw_quad_tex(Tex *t, f32 x, f32 y, f32 w, f32 h,
                   f32 u0, f32 v0, f32 u1, f32 v1,
                   u8 r, u8 g, u8 b, u8 a);
void draw_quad(Tex *t, f32 x, f32 y, f32 w, f32 h, u8 r, u8 g, u8 b, u8 a);
void fill_rect(f32 x, f32 y, f32 w, f32 h, u8 r, u8 g, u8 b, u8 a);
void draw_frame(f32 x, f32 y, f32 w, f32 h, u8 r, u8 g, u8 b, u8 a); /* border only */
void draw_line(f32 x0, f32 y0, f32 x1, f32 y1, u8 r, u8 g, u8 b, u8 a);

/* whole-screen overlays */
f32 get_fade(void);           /* 0..1 blackness */
void set_fade(f32 v);
void set_fade_white(f32 v);
void set_tint(int r, int g, int b, int gray);
void gfx_apply_tint_overlay(void);
void set_flash(u8 r, u8 g, u8 b, u8 a);
void set_shake(f32 power);
void gfx_apply_screen_effects(f32 shake_x, f32 shake_y); /* draw tint/flash/fade quads */

extern int gfx_frame;

#endif
