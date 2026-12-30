/* gfx.c - GU rendering: 16-bit double buffer, T8 texture cache, primitives */
#include "gfx.h"
#include <pspge.h>
#include <malloc.h>
#include <psputils.h>

#define BUF_WIDTH 512
#define SCR_STRIDE 512
/* VRAM layout for the real PSP GE (2 MB EDRAM at 0x04000000):
   fb0 0x00000000, fb1 0x00044000 (512x272x2 5650).  The engine is 2-D only:
   depth test is never enabled and the depth buffer at 0x00088000 is never
   written, so its 0x44000 bytes (~272 KB) are reused for textures.  Textures span
   0x04088000..0x04200000 (~1.5 MB, up from ~1.2 MB in r7).
   Real-PSP boot.log (2026-12-30): with only 1.2 MB, map5's !honden_0
   (512x512 4444), map2's !torii_* and map3's !teragoya_* fell back to main
   RAM; GE sampling them took 42-47 ms/frame (16-19 fps) and map3 then ran
   out of heap.  Bigger VRAM + T8 parallax keeps those layers resident. */
#define VRAM_TEX_BASE 0x04088000
#define VRAM_TEX_LIMIT 0x04200000  /* 2MB VRAM end */

static u32 __attribute__((aligned(16))) vram_list[0x20000 / 4];
static u32 list_used;

static void *fb0, *fb1;
static int cur_buf = 0;

typedef struct { u16 u, v; s16 x, y, z; } VertUV;
typedef struct { u32 color; s16 x, y, z; } VertC;

static f32 g_fade = 0;
static f32 g_fade_white = 0;
/* Screen colour tone (Change Screen Color Tone, MV command 223).
   MV uses [-255,255] per channel plus a grey blend amount. */
static int g_tint[4] = {0, 0, 0, 0};
static u8 g_flash[4] = {0, 0, 0, 0};
int gfx_frame = 0;

/* texture cache */
#define TEXCACHE_MAX 96
/* PSP heap is 20 MB (PSP_HEAP_SIZE_KB 20480).  Keep the live texture set
   comfortably below that: the old 24 MB cap could never be reached before
   malloc() failed.  Transient file buffers are reserved separately. */
#define TEX_MEM_CAP (8u * 1024u * 1024u)
static u32 tex_mem_used = 0;
static Tex *cache[TEXCACHE_MAX];
static u32 cache_clock = 0;
static Tex *cur_tex;

u32 gfx_st_flushes = 0, gfx_st_texsw = 0, gfx_st_verts = 0;
u32 gfx_st_flush_us = 0, gfx_st_dcache_us = 0, gfx_st_drawarray_us = 0;
u32 gfx_st_finish_us = 0, gfx_st_sync_us = 0, gfx_st_vblank_us = 0, gfx_st_swap_us = 0;

typedef struct { u32 addr, size; } VFreeBlk;
static u32 vram_bump = VRAM_TEX_BASE;
static VFreeBlk vfree_blk[128];
static int nvfree = 0;

static u32 vram_alloc(u32 size) {
    size = (size + 63u) & ~63u;
    if (size == 0) size = 64;
    for (int i = 0; i < nvfree; i++) {
        if (vfree_blk[i].size >= size) {
            u32 a = vfree_blk[i].addr;
            vfree_blk[i].addr += size;
            vfree_blk[i].size -= size;
            if (vfree_blk[i].size == 0) vfree_blk[i] = vfree_blk[--nvfree];
            return a;
        }
    }
    if (vram_bump + size <= VRAM_TEX_LIMIT) {
        u32 a = vram_bump;
        vram_bump += size;
        return a;
    }
    return 0;
}

static void vram_free_blk(u32 addr, u32 size) {
    if (!addr || !size) return;
    if (nvfree < (int)(sizeof(vfree_blk) / sizeof(vfree_blk[0]))) {
        vfree_blk[nvfree].addr = addr;
        vfree_blk[nvfree].size = size;
        nvfree++;
    }
}

/* Negative texture cache: a missing asset must not trigger a fresh UMD open
   (and a fresh log write) on every frame.  Cleared when a scene releases its
   textures; a missing file cannot appear while the same scene is running. */
#define MISS_MAX 64
static char miss_name[MISS_MAX][128];
static int miss_count = 0;
static int tex_is_missing(const char *fname) {
    for (int i = 0; i < miss_count; i++)
        if (strcmp(miss_name[i], fname) == 0) return 1;
    return 0;
}
static void tex_mark_missing(const char *fname) {
    if (tex_is_missing(fname) || miss_count >= MISS_MAX) return;
    if (strlen(fname) >= sizeof(miss_name[0])) return;
    snprintf(miss_name[miss_count++], sizeof(miss_name[0]), "%s", fname);
}

/* --------------------------------------------------------------- imgidx */
#define IMGIDX_MAX 2048
static ImgEnt imgidx[IMGIDX_MAX];
static int imgidx_count = 0;

static int rd_file(const char *path, u8 **out, u32 *outsz) {
    int fd = ok_io_open(path, PSP_O_RDONLY, 0777);
    if (fd < 0) return -1;
    int sz = (int)sceIoLseek32(fd, 0, PSP_SEEK_END);
    if (sz < 0) {
        /* disc0: lseek(END) unsupported -> read incrementally */
        u32 cap = 65536, len = 0;
        u8 *buf = (u8 *)xmalloc(cap + 64);
        for (;;) {
            if (len == cap) { cap *= 2; buf = (u8 *)realloc(buf, cap + 64); if (!buf) { sceIoClose(fd); return -1; } }
            int r = sceIoRead(fd, buf + len, (int)(cap - len));
            if (r <= 0) break;
            len += (u32)r;
        }
        sceIoClose(fd);
        *out = buf; *outsz = len;
        return 0;
    }
    sceIoLseek32(fd, 0, PSP_SEEK_SET);
    u8 *buf = xmalloc((u32)sz + 64);
    int rr = sceIoRead(fd, buf, sz);
    if (rr != sz) { flog("rd_file read fail %d/%d %s\n", rr, sz, path); sceIoClose(fd); free(buf); return -1; }
    sceIoClose(fd);
    *out = buf;
    *outsz = (u32)sz;
    return 0;
}

static void imgidx_load(void) {
    u8 *b;
    u32 sz;
    {
        char p2[256];
        snprintf(p2, sizeof(p2), "%simgidx.bin", g_data_path);
        if (rd_file(p2, &b, &sz) != 0) return;
    }
    u32 p = 5;
    u32 count = rd32(b + p); p += 4;
    flog("imgidx size=%d count=%d\n", sz, count);
    for (u32 i = 0; i < count && imgidx_count < IMGIDX_MAX; i++) {
        if ((i % 100) == 0) flog("imgidx entry %d p=%d\n", i, p);
        ImgEnt *e = &imgidx[imgidx_count];
        u16 nl = rd16(b + p); p += 2;
        e->name = xmalloc(nl + 1);
        memcpy(e->name, b + p, nl); e->name[nl] = 0; p += nl;
        e->cellw = rd16(b + p); e->cellh = rd16(b + p + 2);
        e->mv_w = rd16(b + p + 4); e->mv_h = rd16(b + p + 6);
        e->npieces = rd16(b + p + 8);
        p += 10;
        /* Parallax backgrounds are re-chunked into 512x128 strips so the
           original 21x12 framing still fits in VRAM (up to 120 pieces for
           map18's 30-piece source).  Allocate per entry instead of fixed
           32-element arrays to avoid bloating static BSS. */
        e->pieces = xcalloc(sizeof(char *) * (e->npieces ? e->npieces : 1));
        e->pc0 = xcalloc(sizeof(u16) * (e->npieces ? e->npieces : 1));
        e->pr0 = xcalloc(sizeof(u16) * (e->npieces ? e->npieces : 1));
        for (int j = 0; j < e->npieces; j++) {
            u16 fl = rd16(b + p); p += 2;
            char *fn = xmalloc(fl + 1);
            memcpy(fn, b + p, fl); fn[fl] = 0; p += fl;
            e->pieces[j] = fn;
            e->pc0[j] = rd16(b + p);
            e->pr0[j] = rd16(b + p + 2);
            p += 4; /* c0 r0 */
        }
        imgidx_count++;
    }
    flog("imgidx done %d (p=%d sz=%d)\n", imgidx_count, p, sz);
    free(b);
}

static unsigned gfx_strhash(const char *s) {
    unsigned h = 5381u;
    while (*s) h = (h * 33u) ^ (unsigned char)*s++;
    return h;
}
static struct { char name[80]; ImgEnt *e; } g_icache[128];
static struct { char name[80]; Tex *t; } g_tcache[128];
static struct { char name[80]; Tex *t; } g_fcache[128];

/* A Tex must never be evicted while the current frame still references it:
   QUAD vertices only record the texture address, the GE reads it at
   sceGuSync() in gfx_end().  used_frame == gfx_frame means "in use now". */
static void tex_unhash(Tex *t) {
    for (int i = 0; i < 128; i++) {
        if (g_tcache[i].t == t) { g_tcache[i].t = NULL; g_tcache[i].name[0] = 0; }
        if (g_fcache[i].t == t) { g_fcache[i].t = NULL; g_fcache[i].name[0] = 0; }
    }
}

static void tex_evict(Tex *t) {
    if (!t || !t->in_use) return;
    tex_unhash(t);
    if (t->is_vram && t->vram && t->vram_size) {
        vram_free_blk(t->vram, t->vram_size);
        t->vram = 0;
    }

    if (t->pxraw) free((void *)t->pxraw);
    if (t->clraw) free((void *)t->clraw);
    t->pxraw = t->clraw = 0;
    t->in_use = 0;
    t->is_vram = 0;
    t->vram_size = 0;
    if (t->mem) {
        tex_mem_used = (tex_mem_used >= t->mem) ? tex_mem_used - t->mem : 0;
        t->mem = 0;
    }
    for (int i = 0; i < TEXCACHE_MAX; i++) {
        if (cache[i] == t) { cache[i] = NULL; break; }
    }
    free(t->name);
    free(t);
}

static int tex_evict_one(void) {
    Tex *old = NULL;
    for (int i = 0; i < TEXCACHE_MAX; i++) {
        Tex *c = cache[i];
        if (!c || !c->in_use || c->used_frame == (u32)gfx_frame) continue;
        if (!old || c->last_use < old->last_use) old = c;
    }
    if (!old) return 0;
    tex_evict(old);
    return 1;
}

static int tex_evict_one_vram(void) {
    Tex *old = NULL;
    for (int i = 0; i < TEXCACHE_MAX; i++) {
        Tex *c = cache[i];
        if (!c || !c->in_use || !c->is_vram || c->used_frame == (u32)gfx_frame) continue;
        if (!old || c->last_use < old->last_use) old = c;
    }
    if (!old) return 0;
    tex_evict(old);
    return 1;
}

static void tex_trim(u32 reserve) {
    int guard = 0;
    while (tex_mem_used + reserve > TEX_MEM_CAP && guard++ < TEXCACHE_MAX) {
        if (!tex_evict_one()) break;
    }
    if (tex_mem_used + reserve > TEX_MEM_CAP)
        flog("tex_trim: over budget used=%u reserve=%u cap=%u\n",
             (unsigned)tex_mem_used, (unsigned)reserve, (unsigned)TEX_MEM_CAP);
}

static ImgEnt *imgidx_find(const char *name) {
    unsigned h = gfx_strhash(name) & 127u;
    if (g_icache[h].e && strcmp(g_icache[h].name, name) == 0)
        return g_icache[h].e;
    for (int i = 0; i < imgidx_count; i++)
        if (strcmp(imgidx[i].name, name) == 0) {
            if (strlen(name) < sizeof(g_icache[h].name)) {
                snprintf(g_icache[h].name, sizeof(g_icache[h].name), "%s", name);
                g_icache[h].e = &imgidx[i];
            }
            return &imgidx[i];
        }
    return NULL;
}

/* ------------------------------------------------------------------ tex */

/* Takes ownership of data on success (it becomes Tex.pxraw / pixels). */
static Tex *tex_upload(const char *fname, u32 size, u8 *data) {
    Tex *t = xcalloc(sizeof(Tex));
    t->name = xstrdup(fname);
    /* .tex layout: magic4 version4 fmt1 flags1 cellw2 cellh2 cols2 rows2
       scalex2 scaley2 w2 h2 reserved2 | palette 1024 | pixels */
    t->fmt = data[8];
    t->cellw = rd16(data + 10);
    t->cellh = rd16(data + 12);
    t->cols = rd16(data + 14);
    t->rows = rd16(data + 16);
    t->w = rd16(data + 22);
    t->h = rd16(data + 24);
    flog("tu1 fmt=%d w=%d h=%d\n", t->fmt, t->w, t->h);
    u8 *pal = (u8 *)(data + 28);
    for (int i = 0; i < 256; i++) {
        t->pal[i].r = pal[i * 4];
        t->pal[i].g = pal[i * 4 + 1];
        t->pal[i].b = pal[i * 4 + 2];
        t->pal[i].a = pal[i * 4 + 3];
    }
    u32 pxs = t->w * t->h;
    u32 pbytes = (t->fmt == 2) ? pxs * 4 : ((t->fmt == 1) ? pxs * 2 : pxs);
    int want_vram = (t->fmt == 0 || t->fmt == 1);

    int slot = -1;
    for (int i = 0; i < TEXCACHE_MAX; i++) if (!cache[i]) { slot = i; break; }
    if (slot < 0 && tex_evict_one()) {
        for (int i = 0; i < TEXCACHE_MAX; i++) if (!cache[i]) { slot = i; break; }
    }
    if (slot < 0) {
        flog("tex: cache slots full, dropping %s\n", fname);
        free(t->name); free(t);
        return NULL; /* caller still owns data on failure */
    }

    /* 4444 pictures and T8 HUD overlays/parallax go into VRAM: the real GE
       samples main-RAM textures so slowly that one full-screen quad already
       cost ~50 ms in sceGuSync.  Evict LRU VRAM textures if the arena is full;
       if it still cannot fit, fall back to a heap-backed texture. */
    if (want_vram) {
        u32 pxneed = (pbytes + 63u) & ~63u;
        u32 vneed = pxneed + ((t->fmt == 0) ? 1024u : 0u);
        u32 vaddr = 0;
        for (int tries = 0; tries < 64 && !vaddr; tries++) {
            vaddr = vram_alloc(vneed);
            if (!vaddr && !tex_evict_one_vram()) break;
        }
        if (vaddr) {
            if (t->fmt == 0) {
                /* T8 palette also lives in VRAM, like white_tex's CLUT. */
                memcpy((void *)(vaddr + pxneed), data + 28, 1024);
                t->clut = vaddr + pxneed;
            } else {
                t->clut = 0;
            }
            memcpy((void *)vaddr, data + 28 + 1024, pbytes);
            sceGuTexSync();
            t->vram = vaddr;
            t->vram_size = vneed;
            t->is_vram = 1;
            t->clraw = 0;
            t->size = pbytes;
            t->mem = 0;
            t->pxraw = 0;
            t->used_frame = (u32)gfx_frame;
            t->in_use = 1;
            t->last_use = cache_clock++;
            cache[slot] = t;
            free(data);
            flog("tex vram %s fmt=%d w=%d h=%d addr=0x%x bytes=%u\n",
                 fname, t->fmt, t->w, t->h, (unsigned)vaddr, (unsigned)pbytes);
            return t;
        }
    }

    /* Copy texture data and palette into independent 16-byte aligned buffers.
       (Texturing directly from the malloc'd .tex buffer gave corrupt sampling;
       the GU requires 16-byte-aligned texture / CLUT pointers.) */
    u32 need = (pbytes + 16u) + ((t->fmt == 0) ? (1024u + 16u) : 0u);
    /* Free older (but not current-frame) textures before allocating, and
       reserve room for the file buffer which is still alive during copy. */
    tex_trim(need + size);
    /* Reuse the .tex read buffer for pixel storage (rd_file leaves 64 bytes
       of headroom): the old temporary 1 MB px buffer plus the 1 MB file
       buffer caused severe heap fragmentation on the map7 atlas load. */
    u8 *clbuf = NULL;
    u32 clal = 0;
    if (t->fmt == 0) {
        clbuf = (u8 *)xmalloc(1024 + 16);
        clal = ((u32)clbuf + 15u) & ~15u;
        memcpy((void *)clal, data + 28, 1024);
    }
    u8 *pxbuf = data;
    u32 pxal = ((u32)(data + 28 + 1024) + 15u) & ~15u;
    memmove((void *)pxal, data + 28 + 1024, pbytes);
    t->vram = pxal;
    t->clut = clal;
    t->size = pbytes;
    t->mem = need;
    t->used_frame = (u32)gfx_frame;
    t->pxraw = (u32)pxbuf;
    t->clraw = (u32)clbuf;
    t->is_vram = 0;
    t->vram_size = 0;
    t->in_use = 1;
    t->last_use = cache_clock++;
    sceKernelDcacheWritebackInvalidateAll();
    cache[slot] = t;
    tex_mem_used += need;
    if (want_vram) flog("tex vram full, %s stays in RAM\n", fname);
    return t;
}

static Tex *tex_load_file(const char *fname) {
    { unsigned h = gfx_strhash(fname) & 127u;
      if (g_fcache[h].t && g_fcache[h].t->in_use && strcmp(g_fcache[h].name, fname) == 0) {
          Tex *ct = g_fcache[h].t;
          ct->last_use = cache_clock++;
          ct->used_frame = (u32)gfx_frame;
          return ct;
      } }
    for (int i = 0; i < TEXCACHE_MAX; i++) {
        if (cache[i] && cache[i]->in_use && strcmp(cache[i]->name, fname) == 0) {
            cache[i]->last_use = cache_clock++;
            cache[i]->used_frame = (u32)gfx_frame;
            return cache[i];
        }
    }
    if (tex_is_missing(fname)) return NULL;
    char path[512];
    snprintf(path, sizeof(path), "%stex/%s", g_data_path, fname);
    flog("tex_load start %s\n", fname);
    u8 *data;
    u32 sz;
    if (rd_file(path, &data, &sz) != 0) {
        tex_mark_missing(fname);
        flog("tex_load missing (cached) %s\n", fname);
        return NULL;
    }
    flog("tex_load read %d bytes\n", sz);
    if (sz < 28 + 1024 || memcmp(data, "OKTX", 4) != 0) { free(data); return NULL; }
    Tex *t = tex_upload(fname, sz, data);
    /* On success tex_upload() owns the file buffer (pixels stay alive in it,
       aligned), so do not free it.  Only release it on failure. */
    if (!t) { free(data); flog("tex_load upload failed %s\n", fname); return NULL; }
    flog("tex_load upload done %p w=%d h=%d\n", t, t->w, t->h);
    { struct mallinfo mi = mallinfo();
      flog("MEM %s arena=%u used=%u free=%u\n", fname,
           (unsigned)mi.arena, (unsigned)mi.uordblks, (unsigned)mi.fordblks); }
    { unsigned h = gfx_strhash(fname) & 127u;
      if (strlen(fname) < sizeof(g_fcache[h].name)) {
          snprintf(g_fcache[h].name, sizeof(g_fcache[h].name), "%s", fname);
          g_fcache[h].t = t;
      } }
    return t;
}

static Tex *tex_get_uncached(const char *logical) {
    /* pieces: for characters/animations logical name resolves to piece list;
       atlas_* names and others resolve directly to a tex file */
    ImgEnt *e = imgidx_find(logical);
    if (e && e->npieces > 0) {
        return tex_load_file(e->pieces[0]);
    }
    /* direct tex file (atlas pages); names may already carry a .tex suffix */
    char fname[256];
    size_t L = strlen(logical);
    if (L > sizeof(fname) - 5) {
        flog("tex: logical name too long (%u): %s\n", (unsigned)L, logical);
        return NULL;
    }
    memcpy(fname, logical, L + 1);
    if (!(L > 4 && strcmp(logical + L - 4, ".tex") == 0))
        memcpy(fname + L, ".tex", 5);
    return tex_load_file(fname);
}

Tex *tex_get(const char *logical) {
    unsigned h = gfx_strhash(logical) & 127u;
    if (g_tcache[h].t && g_tcache[h].t->in_use && strcmp(g_tcache[h].name, logical) == 0) {
        Tex *ct = g_tcache[h].t;
        ct->last_use = cache_clock++;
        ct->used_frame = (u32)gfx_frame;
        return ct;
    }
    Tex *t = tex_get_uncached(logical);
    if (t) {
        if (strlen(logical) < sizeof(g_tcache[h].name)) {
            snprintf(g_tcache[h].name, sizeof(g_tcache[h].name), "%s", logical);
            g_tcache[h].t = t;
        }
    }
    return t;
}

Tex *tex_get_piece(const char *logical, int piece) {
    ImgEnt *e = imgidx_find(logical);
    if (e && piece >= 0 && piece < e->npieces)
        return tex_load_file(e->pieces[piece]);
    return tex_get(logical);
}

ImgEnt *tex_img_ent(const char *logical) {
    return imgidx_find(logical);
}

void tex_release_all(void) {
    for (int i = 0; i < TEXCACHE_MAX; i++) {
        if (cache[i]) tex_evict(cache[i]);
    }
    memset(g_tcache, 0, sizeof(g_tcache));
    memset(g_fcache, 0, sizeof(g_fcache));
    memset(cache, 0, sizeof(cache));
    miss_count = 0;
    tex_mem_used = 0;
    cache_clock = 0;
    cur_tex = NULL;
}

/* Drop one logical texture (and its fcache aliases) from the LRU cache.
   Called after a dialogue portrait fade-out releases its 512x512 RGBA image,
   so the PSP's 20MB heap is not fragmented by several retained portraits. */
void tex_invalidate(const char *logical) {
    for (int i = 0; i < 128; i++) {
        if (g_tcache[i].t && strcmp(g_tcache[i].name, logical) == 0) {
            Tex *t = g_tcache[i].t;
            g_tcache[i].t = NULL;
            g_tcache[i].name[0] = 0;
            tex_evict(t);
        }
    }
}

/* ------------------------------------------------------------------ core */
static Tex *get_white(void);
void gfx_init(void) {
    /* pspsdk treats the GU framebuffer pointers as OFFSETS from VRAM base
       (sceGuSwapBuffers does ge_edram_address + disp_buffer). */
    fb0 = (void *)0x00000000;
    fb1 = (void *)0x00044000;   /* 512 * 272 * 2 for 5650 */
    sceGuInit();
    /* Follow the PSPSDK GU samples: flip on the next HSYNC (the default).
       NEXTVSYNC latches the flip a full frame later while we are already
       drawing into the buffer still being scanned out, causing visible
       flicker/tearing on real hardware.  The earlier black screen was
       caused by unreadable disc0 textures, not by the swap mode. */
    guSwapBuffersBehaviour(PSP_DISPLAY_SETBUF_NEXTHSYNC);
    sceGuStart(GU_DIRECT, vram_list);
    sceGuDrawBuffer(GU_PSM_5650, fb0, BUF_WIDTH);
    sceGuDispBuffer(SCREEN_W, SCREEN_H, fb1, BUF_WIDTH);
    /* Depth test is disabled for the whole engine; this only satisfies the
       GU init sequence.  The 0x44000-byte region at 0x88000 is shared with the
       texture arena above and never written by the GE. */
    sceGuDepthBuffer((void *)0x00088000, BUF_WIDTH);
    sceGuOffset(2048 - (SCREEN_W / 2), 2048 - (SCREEN_H / 2));
    sceGuViewport(2048, 2048, SCREEN_W, SCREEN_H);
    sceGuDepthRange(0xc350, 0x2710);
    sceGuScissor(0, 0, SCREEN_W, SCREEN_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuFrontFace(GU_CW);
    sceGuShadeModel(GU_SMOOTH);
    sceGuTexMode(GU_PSM_T8, 0, 0, 0);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuTexScale(fbits(0x3F800000u), fbits(0x3F800000u));
    sceGuTexOffset(fbits(0x00000000u), fbits(0x00000000u));
    sceGuAlphaFunc(GU_GREATER, 0, 0xff);
    sceGuEnable(GU_ALPHA_TEST);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuEnable(GU_BLEND);
    sceGuTexEnvColor(0xffffffff);
    sceGuAmbientColor(0xffffffff);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
    imgidx_load();
    /* open a display list for the first frame */
    sceGuStart(GU_DIRECT, vram_list);
    /* Reserve the small white texture in VRAM before any picture textures. */
    get_white();
}

void gfx_begin(void) {
    sceGuStart(GU_DIRECT, vram_list);
    gfx_frame++;
}

static void flush_quads(void);
static int vtotal, vbatch;

void gfx_end(void) {
    static int end_first = 1;
    u32 e0, e1, e2, e3, e4, e5;
    e0 = sceKernelGetSystemTimeLow();
    flush_quads();
    e1 = sceKernelGetSystemTimeLow();
    if (end_first) flog("ge1 flushed\n");
    cur_tex = NULL;
    sceGuFinish();
    e2 = sceKernelGetSystemTimeLow();
    if (end_first) flog("ge2 finished\n");
    sceGuSync(0, 0);
    e3 = sceKernelGetSystemTimeLow();
    vtotal = 0;   /* GE is done with this frame's vertex arena */
    vbatch = 0;
    if (end_first) flog("ge3 synced\n");
    sceDisplayWaitVblankStart();
    e4 = sceKernelGetSystemTimeLow();
    if (end_first) flog("ge4 vblank\n");
    sceGuSwapBuffers();
    e5 = sceKernelGetSystemTimeLow();
    if (end_first) flog("ge5 swapped\n");
    gfx_st_finish_us += e2 - e1;
    gfx_st_sync_us += e3 - e2;
    gfx_st_vblank_us += e4 - e3;
    gfx_st_swap_us += e5 - e4;
    /* All GE commands from this frame have been synchronised above; only now
       is it safe for the texture cache to treat them as stale. */
    gfx_frame++;
    /* start the list for the next frame */
    sceGuStart(GU_DIRECT, vram_list);
    if (end_first) { flog("ge6 next list\n"); end_first = 0; }
}

void gfx_clear(u8 r, u8 g, u8 b) {
    /* GU clear color is 8888 (AABBGGRR) */
    sceGuClearColor(0xFF000000u | ((u32)b << 16) | ((u32)g << 8) | r);
    sceGuClear(GU_COLOR_BUFFER_BIT);
}

static inline void set_common_state(Tex *t) {
    if (t->fmt == 2) {
        sceGuTexMode(GU_PSM_8888, 0, 0, 0);
        sceGuTexImage(0, t->w, t->h, t->w, (void *)t->vram);
        sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
        return;
    }
    if (t->fmt == 1) {
        sceGuTexMode(GU_PSM_4444, 0, 0, 0);
        sceGuTexImage(0, t->w, t->h, t->w, (void *)t->vram);
        sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
        return;
    }
    sceGuTexMode(GU_PSM_T8, 0, 0, 0);
    sceGuTexImage(0, t->w, t->h, t->w, (void *)t->vram);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    u32 clut = t->clut;
    sceGuClutMode(GU_PSM_8888, 0, 0xff, 0);
    sceGuClutLoad(32, (void *)clut);
}

typedef struct { f32 u, v; u32 c; f32 x, y, z; } V;
_Static_assert(sizeof(V) == 24, "V must be 24 bytes (all-float vertex variant)");
#define VARENA_SIZE 32768
static V __attribute__((aligned(16))) varena[VARENA_SIZE];
static int vtotal;        /* vertices written this frame (arena top) */
static int vbatch;        /* start of the pending (unflushed) batch */

static void flush_quads(void) {
    if (vtotal <= vbatch) return;
    int n = vtotal - vbatch;
    {
        static int fdbg = 0;
        if (fdbg < 40) {
            V *a = &varena[vbatch], *b = &varena[vtotal - 1];
            flog("flush #%d n=%d (%d,%d u%d,%d) -> (%d,%d u%d,%d) c=%08x\n", fdbg,
                 vtotal - vbatch, (int)a->x, (int)a->y, (int)a->u, (int)a->v,
                 (int)b->x, (int)b->y, (int)b->u, (int)b->v, a->c);
            fdbg++;
        }
    }
    u32 t0 = sceKernelGetSystemTimeLow();
    {
        /* Only the newly written vertices need to reach main RAM before the GE
           reads them (the GU list itself is written through the uncached alias).
           A whole-dcache writeback+invalidate on every texture batch was far
           more expensive than the range that actually changed.  Align the range
           to 16-byte cache lines so the writeback includes both ends. */
        u32 a = (u32)&varena[vbatch] & ~15u;
        u32 b = ((u32)&varena[vtotal] + 15u) & ~15u;
        sceKernelDcacheWritebackRange((const void *)a, b - a);
    }
    u32 t1 = sceKernelGetSystemTimeLow();
    sceGuDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
                   n, 0, &varena[vbatch]);
    u32 t2 = sceKernelGetSystemTimeLow();
    gfx_st_flushes++;
    gfx_st_verts += (u32)n;
    gfx_st_flush_us += t2 - t0;
    gfx_st_dcache_us += t1 - t0;
    gfx_st_drawarray_us += t2 - t1;
    vbatch = vtotal;
}

void gfx_flush(void) { flush_quads(); }

void gfx_set_texfilter(int linear) {
    flush_quads();
    if (linear) sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    else sceGuTexFilter(GU_NEAREST, GU_NEAREST);
}

static int g_ytr_on = 0;
static f32 g_ytr_cy = 0;
static f32 g_ytr_s = 0;
void gfx_ytransform(f32 cy, f32 s) { flush_quads(); g_ytr_cy = cy; g_ytr_s = s; g_ytr_on = 1; }
void gfx_ytransform_off(void) { flush_quads(); g_ytr_on = 0; }

/* World (map/parallax/characters) can be rendered at the original 1024x576
   framing while HUD/messages keep native 480x272 pixels.  Coordinates are
   scaled in quad_v; UVs stay untouched. */
static int g_world_on = 0;
static f32 g_world_sx = 0, g_world_sy = 0;
void gfx_world_begin(f32 sx, f32 sy) {
    flush_quads();
    g_world_sx = sx;
    g_world_sy = sy;
    g_world_on = 1;
}
void gfx_world_end(void) {
    flush_quads();
    g_world_on = 0;
}

static inline void quad_v(Tex *t, f32 x0, f32 y0, f32 x1, f32 y1,
                          f32 u0, f32 v0, f32 u1, f32 v1, u32 color) {
    if (t != cur_tex) {
        flush_quads();
        if (!t) return;
        set_common_state(t);
        cur_tex = t;
        gfx_st_texsw++;
    }
    if (vtotal + 6 > VARENA_SIZE) {
        flush_quads();
        if (vtotal + 6 > VARENA_SIZE) return;   /* arena exhausted this frame */
    }
    V *v = &varena[vtotal];
    f32 ua = u0 * (f32)t->w, ub = u1 * (f32)t->w;
    f32 va = v0 * (f32)t->h, vb = v1 * (f32)t->h;
    f32 xa = x0, xb = x1, ya = y0, yb = y1;
    if (g_ytr_on) {
        ya = g_ytr_cy + (ya - g_ytr_cy) * g_ytr_s;
        yb = g_ytr_cy + (yb - g_ytr_cy) * g_ytr_s;
    }
    if (g_world_on) {
        xa *= g_world_sx; xb *= g_world_sx;
        ya *= g_world_sy; yb *= g_world_sy;
    }
    /* two triangles: TL,BL,TR and BL,BR,TR */
    v[0].u = ua; v[0].v = va; v[0].c = color; v[0].x = xa; v[0].y = ya; v[0].z = 0;
    v[1].u = ua; v[1].v = vb; v[1].c = color; v[1].x = xa; v[1].y = yb; v[1].z = 0;
    v[2].u = ub; v[2].v = va; v[2].c = color; v[2].x = xb; v[2].y = ya; v[2].z = 0;
    v[3].u = ua; v[3].v = vb; v[3].c = color; v[3].x = xa; v[3].y = yb; v[3].z = 0;
    v[4].u = ub; v[4].v = vb; v[4].c = color; v[4].x = xb; v[4].y = yb; v[4].z = 0;
    v[5].u = ub; v[5].v = va; v[5].c = color; v[5].x = xb; v[5].y = ya; v[5].z = 0;
    {
        static int qdbg = 0;
        if (qdbg < 2) {
            qdbg++;
            flog("qv: x %d %d %d %d %d %d | u %d %d | xb arg %d\n",
                 (int)v[0].x, (int)v[1].x, (int)v[2].x, (int)v[3].x, (int)v[4].x, (int)v[5].x,
                 (int)v[0].u, (int)v[5].u, (int)xb);
        }
    }
    vtotal += 6;
}

void draw_quad_tex(Tex *t, f32 x, f32 y, f32 w, f32 h,
                   f32 u0, f32 v0, f32 u1, f32 v1,
                   u8 r, u8 g, u8 b, u8 a) {
    u32 c = (a << 24) | (b << 16) | (g << 8) | r;
    quad_v(t, x, y, x + w, y + h, u0, v0, u1, v1, c);
}

void draw_quad(Tex *t, f32 x, f32 y, f32 w, f32 h, u8 r, u8 g, u8 b, u8 a) {
    draw_quad_tex(t, x, y, w, h, 0, 0, 1, 1, r, g, b, a);
}

static Tex *white_tex = NULL;
static Tex *get_white(void) {
    if (white_tex && white_tex->in_use) return white_tex;
    if (!white_tex) {
        white_tex = xcalloc(sizeof(Tex));
        white_tex->name = xstrdup("@white");
        white_tex->w = white_tex->h = 8;
        white_tex->fmt = 0;
        white_tex->size = 64 + 2048;
        white_tex->vram_size = (white_tex->size + 63u) & ~63u;
        white_tex->vram = vram_alloc(white_tex->vram_size);
        white_tex->is_vram = 1;
        white_tex->clut = white_tex->vram + 64;
        static u8 px[64];
        memset(px, 0xff, 64);
        sceKernelDcacheWritebackInvalidateAll();
        sceGuCopyImage(GU_PSM_T8, 0, 0, 8, 8, 8, px, 0, 0, 8, (void *)white_tex->vram);
        static u32 clutbuf[512];
        for (int i = 0; i < 512; i++)
            clutbuf[i] = 0xffffffff;
        sceKernelDcacheWritebackInvalidateAll();
        sceGuCopyImage(GU_PSM_8888, 0, 0, 512, 1, 512,
                       clutbuf, 0, 0, 512, (void *)(white_tex->vram + 64));
        sceGuTexSync();
    }
    white_tex->in_use = 1;
    white_tex->last_use = cache_clock++;
    return white_tex;
}

void fill_rect(f32 x, f32 y, f32 w, f32 h, u8 r, u8 g, u8 b, u8 a) {
    draw_quad(get_white(), x, y, w, h, r, g, b, a);
}

void draw_frame(f32 x, f32 y, f32 w, f32 h, u8 r, u8 g, u8 b, u8 a) {
    fill_rect(x, y, w, 1, r, g, b, a);
    fill_rect(x, y + h - 1, w, 1, r, g, b, a);
    fill_rect(x, y, 1, h, r, g, b, a);
    fill_rect(x + w - 1, y, 1, h, r, g, b, a);
}

void draw_line(f32 x0, f32 y0, f32 x1, f32 y1, u8 r, u8 g, u8 b, u8 a) {
    f32 dx = x1 - x0, dy = y1 - y0;
    f32 len = sqrtf(dx * dx + dy * dy);
    if (len < fbits(0x3F000000u)) return;
    fill_rect(x0, y0, len, 1, r, g, b, a);
}

/* ---------------------------------------------------------- screen fx */
f32 get_fade(void) { return g_fade; }
void set_fade(f32 v) { g_fade = v < 0 ? 0 : (v > 1 ? 1 : v); }
void set_fade_white(f32 v) { g_fade_white = v < 0 ? 0 : (v > 1 ? 1 : v); }
void set_tint(int r, int g, int b, int gray) {
    g_tint[0] = r < -255 ? -255 : (r > 255 ? 255 : r);
    g_tint[1] = g < -255 ? -255 : (g > 255 ? 255 : g);
    g_tint[2] = b < -255 ? -255 : (b > 255 ? 255 : b);
    g_tint[3] = gray < -255 ? -255 : (gray > 255 ? 255 : gray);
}

/* Apply the current screen tone as a world/picture overlay.  MV applies the
   tone via a colour matrix on the spriteset (parallax/tiles/characters and
   screen pictures such as the heart HUD), while windows/map-name text stay
   untinted.  mapscene_draw() calls this after the picture pass and before
   standing/UI windows.
   Negative channels approximate the multiplicative darkening with a normal
   alpha overlay; positive channels are added exactly with GU_ADD.  This is a
   close match for the common tint values (e.g. map7's fire tone [85,0,0,0])
   rather than a full PIXI colour-matrix shader. */
void gfx_apply_tint_overlay(void) {
    if (g_tint[0] == 0 && g_tint[1] == 0 && g_tint[2] == 0) return;
    flush_quads();
    cur_tex = NULL;
    int maxneg = 0;
    for (int i = 0; i < 3; i++)
        if (g_tint[i] < 0 && -g_tint[i] > maxneg) maxneg = -g_tint[i];
    if (maxneg > 0) {
        /* out = base*(1-a) + C*a; choose a = maxneg/255 and C so each
           negative channel ends up near base*(1+t/255). */
        int a = maxneg;
        int c[3];
        for (int i = 0; i < 3; i++) {
            if (g_tint[i] < 0) {
                int v = 255 + g_tint[i] * 255 / a;
                c[i] = v < 0 ? 0 : (v > 255 ? 255 : v);
            } else c[i] = 255;
        }
        fill_rect(0, 0, SCREEN_W, SCREEN_H, (u8)c[0], (u8)c[1], (u8)c[2], (u8)a);
        flush_quads();
    }
    int pr = g_tint[0] > 0 ? g_tint[0] : 0;
    int pg = g_tint[1] > 0 ? g_tint[1] : 0;
    int pb = g_tint[2] > 0 ? g_tint[2] : 0;
    if (pr || pg || pb) {
        sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFFFFu);
        fill_rect(0, 0, SCREEN_W, SCREEN_H, (u8)pr, (u8)pg, (u8)pb, 255);
        flush_quads();
        sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    }
    cur_tex = NULL;
}
void set_flash(u8 r, u8 g, u8 b, u8 a) {
    g_flash[0] = r; g_flash[1] = g; g_flash[2] = b; g_flash[3] = a;
}

void gfx_apply_screen_effects(f32 shake_x, f32 shake_y) {
    (void)shake_x; (void)shake_y;
    flush_quads();
    cur_tex = NULL;
    if (g_flash[3] > 0) {
        fill_rect(0, 0, SCREEN_W, SCREEN_H, g_flash[0], g_flash[1], g_flash[2], g_flash[3]);
    }
    if (g_fade > fbits(0x3A83126Fu)) {
        fill_rect(0, 0, SCREEN_W, SCREEN_H, 0, 0, 0, (u8)(g_fade * 255));
    }
    if (g_fade_white > fbits(0x3A83126Fu)) {
        fill_rect(0, 0, SCREEN_W, SCREEN_H, 255, 255, 255, (u8)(g_fade_white * 255));
    }
    flush_quads();
    cur_tex = NULL;
}
