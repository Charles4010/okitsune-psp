/* anim.c - RPG Maker MV "Show Animation" (event code 212) playback.
 *
 * Reference: www/js/rpg_sprites.js Sprite_Animation (MV 1.6.x).
 *   rate 4: one animation frame every 4 game ticks,
 *   duration = frames.length * 4 + 1,
 *   cell = [pattern, x, y, scale%, rotation, mirror, opacity, blend],
 *   pattern < 100 -> animation1 sheet, >= 100 -> animation2 sheet (pattern-100),
 *   sx = pattern % 5 * 192, sy = floor((pattern % 100) / 5) * 192,
 *   position 0=head / 1=center / 2=feet / 3=screen,
 *   timings[] flashScope 2 = full-screen color flash.
 *
 * The map world is 683x384 (the original 1024x576 framing at 2/3 scale), so
 * MV pixel offsets become world pixels * 2/3.  Cells are 192 MV px = 128
 * world px at scale 100%.  Code 212 always targets characters (mirror=false),
 * but the animation-level mirror transform is implemented too.
 *
 * Drawing happens inside mapscene's gfx_world_begin()/end() pass, after the
 * characters and the upper tile layer (so flames cover the house like MV's
 * effects container).  Cells are submitted with a small immediate GU quad so
 * arbitrary rotation, per-cell additive blending and mirrored UVs work; before
 * and after the custom draw the gfx.c texture cache state is flushed and
 * re-synchronised with three zero-alpha quads (see anim_draw_world).
 */
#include "anim.h"
#include "mapscene.h"
#include "gfx.h"

#define ANIM_VERSION 1
#define ANIM_VIEW_W 683
#define ANIM_VIEW_H 384
#define ANIM_CELL_MV 192
#define ANIM_RATE 4
#define ANIM_MAX_INST 16

/* GCC 15 psp (single-float) miscompiles decimal float literals; build every
   constant from its IEEE-754 bit pattern like the rest of the engine. */
#define F_TWO_THIRDS    fbits(0x3F2AAAABu)   /* 2/3 */
#define F_HALF          fbits(0x3F000000u)   /* 0.5 */
#define F_ONE_HUNDREDTH fbits(0x3C23D70Au)   /* 0.01 */
#define F_DEG2RAD       fbits(0x3C8EFA35u)   /* pi/180 */

typedef struct {
    u16 id;
    u32 off;
} AnimIndex;

typedef struct {
    u32 off;
    u16 id;
    u8  position;
    u16 nframes, ntims;
    u16 hue1, hue2;
    u16 name_len, a1_len, a2_len;
    u32 name_off, a1_off, a2_off, tim_off, frames_off;
} DefView;

typedef struct {
    u8  active;
    u8  mirror;
    u16 anim_id;
    u32 rec_off;
    u16 nframes;
    u16 tick;        /* updates done; MV _duration at tick start = duration - tick */
    u16 duration;    /* nframes * 4 + 1 */
    u16 cur_frame;
    u16 sf_dur;      /* remaining ticks of screen flash */
    u8  sf_r, sf_g, sf_b, sf_a;
    int cid;
} AnimInst;

static u8 *anim_data;
static u32 anim_size;
static AnimIndex *anim_idx;
static int anim_n;
static int anim_tried;
static AnimInst anim_inst[ANIM_MAX_INST];
static u32 anim_cells_total, anim_frames_total;
static int anim_log_plays;
static int anim_unknown_logs;

/* ------------------------------------------------------------------ load */
static int anim_read_file(const char *path, u8 **out, u32 *outsz) {
    int fd = ok_io_open(path, PSP_O_RDONLY, 0777);
    if (fd < 0) return -1;
    int sz = (int)sceIoLseek32(fd, 0, PSP_SEEK_END);
    if (sz < 0) {
        /* disc0: lseek(END) unsupported -> read incrementally (as gfx.c). */
        u32 cap = 65536, len = 0;
        u8 *buf = (u8 *)malloc(cap);
        if (!buf) { sceIoClose(fd); return -1; }
        for (;;) {
            if (len == cap) {
                cap *= 2;
                u8 *nb = (u8 *)realloc(buf, cap);
                if (!nb) { free(buf); sceIoClose(fd); return -1; }
                buf = nb;
            }
            int r = sceIoRead(fd, buf + len, (int)(cap - len));
            if (r <= 0) break;
            len += (u32)r;
        }
        sceIoClose(fd);
        *out = buf;
        *outsz = len;
        return 0;
    }
    sceIoLseek32(fd, 0, PSP_SEEK_SET);
    u8 *buf = (u8 *)malloc((u32)sz ? (u32)sz : 1u);
    if (!buf) { sceIoClose(fd); return -1; }
    int got = 0;
    while (got < sz) {
        int r = sceIoRead(fd, buf + got, sz - got);
        if (r <= 0) break;
        got += r;
    }
    sceIoClose(fd);
    if (got != sz) { free(buf); return -1; }
    *out = buf;
    *outsz = (u32)sz;
    return 0;
}

static int anim_def_view(u32 off, DefView *v) {
    if (!anim_data || off + 18u > anim_size) return 0;
    const u8 *p = anim_data + off;
    v->off = off;
    v->id = rd16(p);
    v->position = p[2];
    v->nframes = rd16(p + 4);
    v->ntims = rd16(p + 6);
    v->hue1 = rd16(p + 8);
    v->hue2 = rd16(p + 10);
    u32 l1 = rd16(p + 12), l2 = rd16(p + 14), l3 = rd16(p + 16);
    v->name_len = (u16)l1;
    v->a1_len = (u16)l2;
    v->a2_len = (u16)l3;
    v->name_off = off + 18u;
    v->a1_off = v->name_off + l1;
    v->a2_off = v->a1_off + l2;
    v->tim_off = v->a2_off + l3;
    v->frames_off = v->tim_off + (u32)v->ntims * 9u;
    if (v->frames_off > anim_size) return 0;
    return 1;
}

static void anim_load(void) {
    if (anim_tried) return;
    anim_tried = 1;
    char path[256];
    snprintf(path, sizeof(path), "%sanim.bin", g_data_path);
    u8 *buf = NULL;
    u32 sz = 0;
    if (anim_read_file(path, &buf, &sz) != 0) {
        flog("anim: cannot read %s\n", path);
        return;
    }
    if (sz < 12u || memcmp(buf, "OKAN", 4) != 0 || rd16(buf + 4) != ANIM_VERSION) {
        flog("anim: bad header in %s (%u bytes)\n", path, sz);
        free(buf);
        return;
    }
    int count = rd16(buf + 6);
    if (count <= 0 || rd32(buf + 8) != sz) {
        flog("anim: bad table (count=%d size=%u/%u)\n", count, rd32(buf + 8), sz);
        free(buf);
        return;
    }
    anim_idx = (AnimIndex *)malloc(sizeof(AnimIndex) * (u32)count);
    if (!anim_idx) {
        flog("anim: out of memory for index\n");
        free(buf);
        return;
    }
    int n = 0;
    u32 p = 12;
    u32 frames_total = 0, cells_total = 0;
    while (n < count && p + 18u <= sz) {
        u32 rec = p;
        u16 id = rd16(buf + p);
        u16 nframes = rd16(buf + p + 4);
        u16 ntims = rd16(buf + p + 6);
        u32 l1 = rd16(buf + p + 12), l2 = rd16(buf + p + 14), l3 = rd16(buf + p + 16);
        u32 q = p + 18u + l1 + l2 + l3 + (u32)ntims * 9u;
        if (q > sz) break;
        int ok = 1;
        u32 cells = 0;
        for (u16 f = 0; f < nframes; f++) {
            if (q >= sz) { ok = 0; break; }
            u8 nc = buf[q];
            if ((u32)nc * 11u > sz - q - 1u) { ok = 0; break; }
            cells += nc;
            q += 1u + (u32)nc * 11u;
        }
        if (!ok || q > sz) break;
        p = q;
        anim_idx[n].id = id;
        anim_idx[n].off = rec;
        n++;
        frames_total += nframes;
        cells_total += cells;
    }
    if (n == 0) {
        flog("anim: empty table\n");
        free(anim_idx);
        free(buf);
        return;
    }
    anim_n = n;
    anim_data = buf;
    anim_size = sz;
    anim_frames_total = frames_total;
    anim_cells_total = cells_total;
    flog("anim: loaded %d animations (%u frames, %u cells, %u bytes)\n",
         n, frames_total, cells_total, sz);
}

int anim_init(void) {
    anim_load();
    return anim_data != NULL;
}

void anim_shutdown(void) {
    memset(anim_inst, 0, sizeof(anim_inst));
    if (anim_idx) { free(anim_idx); anim_idx = NULL; }
    if (anim_data) { free(anim_data); anim_data = NULL; }
    anim_size = 0;
    anim_n = 0;
    anim_tried = 0;
    anim_cells_total = anim_frames_total = 0;
    anim_log_plays = 0;
    anim_unknown_logs = 0;
}

int anim_loaded(void) { return anim_data != NULL; }
int anim_count(void) { return anim_n; }
int anim_total_cells(void) { return (int)anim_cells_total; }
int anim_total_frames(void) { return (int)anim_frames_total; }

static const AnimIndex *anim_find(int id) {
    if (!anim_data || id <= 0 || id > 0xffff) return NULL;
    int lo = 0, hi = anim_n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        int mid_id = anim_idx[mid].id;
        if (mid_id == id) return &anim_idx[mid];
        if (mid_id < id) lo = mid + 1;
        else hi = mid - 1;
    }
    return NULL;
}

/* -------------------------------------------------------------- playback */
int anim_play_char(int cid, int anim_id) {
    anim_load();
    if (!anim_data) return 0;
    const AnimIndex *ix = anim_find(anim_id);
    if (!ix) {
        if (anim_unknown_logs < 8) {
            anim_unknown_logs++;
            flog("anim: unknown animation id %d\n", anim_id);
        }
        return 0;
    }
    DefView v;
    if (!anim_def_view(ix->off, &v)) return 0;
    int dur = (int)v.nframes * ANIM_RATE + 1;
    int slot = -1;
    for (int i = 0; i < ANIM_MAX_INST; i++) {
        if (!anim_inst[i].active) { slot = i; break; }
    }
    if (slot < 0) {
        /* Pool exhausted: overwrite the instance with the longest remaining
           time (the oldest request). */
        u32 best = 0;
        slot = 0;
        for (int i = 0; i < ANIM_MAX_INST; i++) {
            u32 left = anim_inst[i].duration > anim_inst[i].tick
                     ? (u32)(anim_inst[i].duration - anim_inst[i].tick) : 0u;
            if (left >= best) { best = left; slot = i; }
        }
    }
    AnimInst *in = &anim_inst[slot];
    memset(in, 0, sizeof(*in));
    in->active = 1;
    in->mirror = 0;                 /* code 212 never passes mirror */
    in->anim_id = (u16)anim_id;
    in->rec_off = ix->off;
    in->nframes = v.nframes;
    in->duration = (u16)dur;
    in->tick = 0;
    in->cur_frame = 0;
    in->cid = cid;
    if (anim_log_plays < 16) {
        anim_log_plays++;
        flog("anim: play id=%d cid=%d frames=%u dur=%d pos=%u\n",
             anim_id, cid, v.nframes, dur, v.position);
    }
    return dur;
}

int anim_wait_frames(int anim_id) {
    anim_load();
    if (!anim_data) return 0;
    const AnimIndex *ix = anim_find(anim_id);
    if (!ix) return 0;
    DefView v;
    if (!anim_def_view(ix->off, &v)) return 0;
    return (int)v.nframes * ANIM_RATE + 1;
}

void anim_clear_all(void) {
    memset(anim_inst, 0, sizeof(anim_inst));
}

int anim_active_count(void) {
    int n = 0;
    for (int i = 0; i < ANIM_MAX_INST; i++) if (anim_inst[i].active) n++;
    return n;
}

void anim_update(void) {
    if (!anim_data) return;
    for (int i = 0; i < ANIM_MAX_INST; i++) {
        AnimInst *in = &anim_inst[i];
        if (!in->active) continue;
        DefView v;
        if (!anim_def_view(in->rec_off, &v)) { in->active = 0; continue; }
        if (in->tick < in->duration) {
            u16 rem = (u16)(in->duration - in->tick);
            in->tick++;
            u16 nr = (u16)(rem - 1u);
            if ((nr % ANIM_RATE) == 0u) {
                /* currentFrameIndex(): frames - ceil((duration + rate - 1) / rate) */
                int fi = (int)in->nframes - (int)((nr + (ANIM_RATE - 1u)) / ANIM_RATE);
                if (fi >= 0 && fi < (int)in->nframes) {
                    in->cur_frame = (u16)fi;
                    /* processTimingData: start any full-screen flash whose
                       frame is this one (last matching timing wins). */
                    for (u16 t = 0; t < v.ntims; t++) {
                        const u8 *tp = anim_data + v.tim_off + (u32)t * 9u;
                        if ((int)rd16(tp) != fi) continue;
                        if (tp[4] == 2) {
                            in->sf_dur = (u16)(rd16(tp + 2) * ANIM_RATE);
                            in->sf_r = tp[5];
                            in->sf_g = tp[6];
                            in->sf_b = tp[7];
                            in->sf_a = tp[8];
                        }
                    }
                }
            }
            /* updateScreenFlash: d = duration--; opacity *= (d-1)/d */
            if (in->sf_dur > 0) {
                u16 d = in->sf_dur--;
                in->sf_a = (u8)((u32)in->sf_a * (u32)(d - 1u) / (u32)d);
                if (in->sf_dur == 0) in->sf_a = 0;
            }
        }
        if (in->tick >= in->duration) in->active = 0;
    }
}

/* ---------------------------------------------------------------- drawing */
typedef struct { f32 u, v; u32 c; f32 x, y, z; } AV;
static AV __attribute__((aligned(16))) anim_vbuf[6];
static int anim_blend_state = -1;   /* -1 unknown; 0 normal; 1 add; 2 mul */

static void anim_bind_tex(Tex *t) {
    if (t->fmt == 2) {
        sceGuTexMode(GU_PSM_8888, 0, 0, 0);
        sceGuTexImage(0, t->w, t->h, t->w, (void *)t->vram);
        sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    } else if (t->fmt == 1) {
        sceGuTexMode(GU_PSM_4444, 0, 0, 0);
        sceGuTexImage(0, t->w, t->h, t->w, (void *)t->vram);
        sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    } else {
        sceGuTexMode(GU_PSM_T8, 0, 0, 0);
        sceGuTexImage(0, t->w, t->h, t->w, (void *)t->vram);
        sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
        sceGuClutMode(GU_PSM_8888, 0, 0xff, 0);
        sceGuClutLoad(32, (void *)t->clut);
    }
}

/* MV/Pixi blend modes: 0 NORMAL, 1 ADD, 2 MULTIPLY.  The PSP GE has no
   explicit ONE factor, so additive uses GU_FIX with the white fix color
   (src*srcAlpha + dst*1), which matches Pixi's premultiplied ADD on these
   straight-alpha textures.  MULTIPLY = dst*src + dst*(1-srcAlpha) like Pixi
   (GU_OTHER_COLOR as source factor is the destination color).  The game's
   animation data only uses 0 and 1. */
static void anim_set_blend(int blend) {
    if (anim_blend_state == blend) return;
    if (blend == 1) sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFFFFu);
    else if (blend == 2) sceGuBlendFunc(GU_ADD, GU_OTHER_COLOR, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    else sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    anim_blend_state = blend;
}

/* Locate the sheet cell for an MV pattern.  The converter resized the whole
   animation sheet into <=512x512 pieces (one piece for every sheet in the
   current data) and wrote cellw=128, but MV addresses cells on the ORIGINAL
   5-column x 192px grid, so the UV rectangle is derived from mv_w/mv_h and
   the piece grid (pc0/pr0, 512px columns/rows).  Sizes are proportional, so
   the resized sheet samples correctly (slightly lower horizontal resolution
   than the original 960px-wide sheets). */
static int anim_sheet_uv(const DefView *v, u8 pattern, Tex **out_tex,
                         f32 *ou0, f32 *ov0, f32 *ou1, f32 *ov1) {
    const u8 *name;
    int nl;
    int pat = pattern;
    if (pat < 100) {
        name = anim_data + v->a1_off;
        nl = v->a1_len;
    } else {
        name = anim_data + v->a2_off;
        nl = v->a2_len;
        pat -= 100;
    }
    if (nl <= 0) return 0;
    if (nl > 64) nl = 64;
    char key[96];
    memcpy(key, "animations/", 11);
    memcpy(key + 11, name, (size_t)nl);
    key[11 + nl] = 0;
    ImgEnt *e = tex_img_ent(key);
    if (!e || e->mv_w == 0 || e->mv_h == 0 || e->npieces <= 0) return 0;
    int col = pat % 5;
    int row = pat / 5;
    int cols = (int)e->mv_w / ANIM_CELL_MV;
    int rows = (int)e->mv_h / ANIM_CELL_MV;
    if (col >= cols || row >= rows) return 0;

    int nw, nh;
    if (e->npieces == 1) {
        Tex *t = tex_get_piece(key, 0);
        if (!t) return 0;
        nw = t->w;
        nh = t->h;
    } else {
        int maxc = 0, maxr = 0;
        for (int j = 0; j < e->npieces; j++) {
            if ((int)e->pc0[j] > maxc) maxc = e->pc0[j];
            if ((int)e->pr0[j] > maxr) maxr = e->pr0[j];
        }
        int rw = 512, rh = 512;
        for (int j = 0; j < e->npieces; j++) {
            if ((int)e->pc0[j] == maxc) {
                Tex *x = tex_get_piece(key, j);
                if (x) rw = x->w;
                break;
            }
        }
        for (int j = 0; j < e->npieces; j++) {
            if ((int)e->pr0[j] == maxr) {
                Tex *y = tex_get_piece(key, j);
                if (y) rh = y->h;
                break;
            }
        }
        nw = maxc * 512 + rw;
        nh = maxr * 512 + rh;
    }
    if (e->mv_w == 0 || e->mv_h == 0) return 0;
    f32 xg = (f32)(col * ANIM_CELL_MV) * (f32)nw / (f32)e->mv_w;
    f32 yg = (f32)(row * ANIM_CELL_MV) * (f32)nh / (f32)e->mv_h;
    f32 wg = (f32)ANIM_CELL_MV * (f32)nw / (f32)e->mv_w;
    f32 hg = (f32)ANIM_CELL_MV * (f32)nh / (f32)e->mv_h;
    int pc = (int)((xg + wg * F_HALF) / (f32)512);
    int pr = (int)((yg + hg * F_HALF) / (f32)512);
    int pj = -1;
    for (int j = 0; j < e->npieces; j++) {
        if ((int)e->pc0[j] == pc && (int)e->pr0[j] == pr) { pj = j; break; }
    }
    if (pj < 0) return 0;
    Tex *t = tex_get_piece(key, pj);
    if (!t || t->w <= 0 || t->h <= 0) return 0;
    f32 px0 = (f32)(pc * 512);
    f32 py0 = (f32)(pr * 512);
    f32 u0 = (xg - px0) / (f32)t->w;
    f32 v0 = (yg - py0) / (f32)t->h;
    f32 u1 = (xg + wg - px0) / (f32)t->w;
    f32 v1 = (yg + hg - py0) / (f32)t->h;
    if (u0 < 0) u0 = 0;
    if (v0 < 0) v0 = 0;
    if (u1 > 1) u1 = fbits(0x3F800000u);
    if (v1 > 1) v1 = fbits(0x3F800000u);
    if (u1 <= u0 || v1 <= v0) return 0;
    *out_tex = t;
    *ou0 = u0; *ov0 = v0; *ou1 = u1; *ov1 = v1;
    return 1;
}

static void anim_sincos(int deg, f32 *sn, f32 *cs) {
    int d = deg % 360;
    if (d < 0) d += 360;
    if (d == 0) { *sn = fbits(0x00000000u); *cs = fbits(0x3F800000u); }
    else if (d == 90) { *sn = fbits(0x3F800000u); *cs = fbits(0x00000000u); }
    else if (d == 180) { *sn = fbits(0x00000000u); *cs = fbits(0xBF800000u); }
    else if (d == 270) { *sn = fbits(0xBF800000u); *cs = fbits(0x00000000u); }
    else {
        f32 r = (f32)d * F_DEG2RAD;
        *sn = sinf(r);
        *cs = cosf(r);
    }
}

/* One cell: 128px sprite (at scale 100%) centred on (cwx,cwy) in world
   space, scaled/rotated/mirrored around its anchor (MV anchor 0.5,0.5),
   then world (683x384) -> framebuffer (480x272). */
static void anim_draw_cell(Tex *t, f32 u0, f32 v0, f32 u1, f32 v1,
                           f32 cwx, f32 cwy, int scale_pct, int rot_deg,
                           int flip, int opacity, int blend,
                           f32 cam_x, f32 cam_y, f32 shx, f32 shy,
                           f32 wsx, f32 wsy) {
    f32 s = (f32)scale_pct * F_ONE_HUNDREDTH;
    f32 h = (f32)64 * s;                      /* half of 128 * scale */
    f32 sn, cs;
    anim_sincos(rot_deg, &sn, &cs);
    f32 lx[4] = { -h,  h,  h, -h };           /* TL, TR, BR, BL */
    f32 ly[4] = { -h, -h,  h,  h };
    f32 sx[4], sy[4];
    for (int i = 0; i < 4; i++) {
        f32 x = flip ? -lx[i] : lx[i];
        f32 y = ly[i];
        f32 rx = x * cs - y * sn;
        f32 ry = x * sn + y * cs;
        sx[i] = (cwx + rx - cam_x + shx) * wsx;
        sy[i] = (cwy + ry - cam_y + shy) * wsy;
    }
    f32 ua[4] = { u0 * (f32)t->w, u1 * (f32)t->w, u1 * (f32)t->w, u0 * (f32)t->w };
    f32 va[4] = { v0 * (f32)t->h, v0 * (f32)t->h, v1 * (f32)t->h, v1 * (f32)t->h };
    u32 col = ((u32)(opacity & 0xff) << 24) | 0x00FFFFFFu;
    /* two triangles TL,BL,TR / BL,BR,TR (same layout as gfx.c's quad_v) */
    static const u8 order[6] = { 0, 3, 1, 3, 2, 1 };
    for (int i = 0; i < 6; i++) {
        int k = order[i];
        anim_vbuf[i].u = ua[k];
        anim_vbuf[i].v = va[k];
        anim_vbuf[i].c = col;
        anim_vbuf[i].x = sx[k];
        anim_vbuf[i].y = sy[k];
        anim_vbuf[i].z = fbits(0x00000000u);
    }
    sceKernelDcacheWritebackRange((const void *)anim_vbuf, (int)sizeof(anim_vbuf));
    anim_bind_tex(t);
    anim_set_blend(blend);
    sceGuDrawArray(GU_TRIANGLES,
                   GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
                   6, 0, anim_vbuf);
}

void anim_draw_world(f32 cam_x, f32 cam_y, f32 shake_ox, f32 shake_oy) {
    if (!anim_data) return;
    int any = 0;
    for (int i = 0; i < ANIM_MAX_INST; i++) if (anim_inst[i].active) { any = 1; break; }
    if (!any) return;
    const f32 wsx = (f32)SCREEN_W / (f32)ANIM_VIEW_W;
    const f32 wsy = (f32)SCREEN_H / (f32)ANIM_VIEW_H;
    const f32 k23 = F_TWO_THIRDS;
    for (int i = 0; i < ANIM_MAX_INST; i++) {
        AnimInst *in = &anim_inst[i];
        if (!in->active) continue;
        DefView v;
        if (!anim_def_view(in->rec_off, &v)) { in->active = 0; continue; }
        f32 ox = (f32)ANIM_VIEW_W * F_HALF;
        f32 oy = (f32)ANIM_VIEW_H * F_HALF;
        if (v.position != 3) {
            f32 bx, by, bh;
            if (!char_anim_anchor(in->cid, &bx, &by, &bh)) continue;
            ox = bx;
            oy = by;
            if (v.position == 0) oy -= bh;                /* head */
            else if (v.position == 1) oy -= bh * F_HALF;   /* center */
            /* position 2 = feet: tile centre-bottom */
        }
        if (in->nframes == 0) continue;
        u16 fi = in->cur_frame;
        if (fi >= in->nframes) fi = (u16)(in->nframes - 1);
        const u8 *fp = anim_data + v.frames_off;
        for (u16 k = 0; k < fi; k++) fp += 1u + (u32)fp[0] * 11u;
        int nc = fp[0];
        const u8 *cp = fp + 1;
        Tex *last_tex = NULL;
        int drew = 0;
        for (int c = 0; c < nc; c++, cp += 11) {
            u8 pat = cp[0];
            i16 cx = (i16)rd16(cp + 1);
            i16 cy = (i16)rd16(cp + 3);
            u16 scale = rd16(cp + 5);
            i16 rot = (i16)rd16(cp + 7);
            u8 opacity = cp[9];
            u8 fl = cp[10];
            int mirror = fl & 1;
            int blend = (fl >> 1) & 3;
            Tex *t;
            f32 u0, v0, u1, v1;
            if (!anim_sheet_uv(&v, pat, &t, &u0, &v0, &u1, &v1)) continue;
            if (!drew) gfx_flush();    /* finish gfx quads before touching GE state */
            int mx = cx, mrot = rot;
            if (in->mirror) { mx = -cx; mrot = -rot; mirror ^= 1; }
            f32 cwx = ox + (f32)mx * k23;
            f32 cwy = oy + (f32)cy * k23;
            anim_draw_cell(t, u0, v0, u1, v1, cwx, cwy, (int)scale, mrot,
                           mirror, opacity, blend,
                           cam_x, cam_y, shake_ox, shake_oy, wsx, wsy);
            last_tex = t;
            drew = 1;
        }
        if (drew) {
            anim_set_blend(0);
            /* gfx.c still thinks its last Tex is bound, but the GE was
               switched to the animation sheet for the immediate draws.
               Force its cached state back to white: fill_rect (white) ->
               draw_quad_tex(last_tex) -> fill_rect (white), all zero-size /
               zero-alpha so alpha test discards them; the final state is
               gfx.cur_tex == white_tex == GE texture. */
            if (last_tex) {
                fill_rect(0, 0, 0, 0, 0, 0, 0, 0);
                draw_quad_tex(last_tex, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
                fill_rect(0, 0, 0, 0, 0, 0, 0, 0);
                gfx_flush();
            }
            anim_blend_state = 0;
        }
        /* screen flash (MV ScreenSprite, normal blend, full 1024x576 frame) */
        if (in->sf_dur > 0 && in->sf_a > 0) {
            fill_rect(0, 0, (f32)ANIM_VIEW_W, (f32)ANIM_VIEW_H,
                      in->sf_r, in->sf_g, in->sf_b, in->sf_a);
        }
    }
    gfx_flush();
}
