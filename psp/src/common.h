/* 古今东西狐狸物语 - PSP port
 * common.h - shared types, constants, small helpers
 */
#ifndef OK_COMMON_H
#define OK_COMMON_H

#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <psputility.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>

#define SCREEN_W 480
#define SCREEN_H 272
#define TILE 32
#define MV_SCALE (fbits(0x40000000u) / fbits(0x40400000u))   /* MV px -> PSP px */
#define TAU fbits(0x40C90FDBu)

/* runtime data/save roots (ms0 homebrew folder or disc0 ISO) */
extern char g_data_path[160];
extern char g_save_path[160];
int ok_io_open(const char *path, int flags, int mode);
#define DATA_PATH g_data_path
#define SAVE_PATH g_save_path

/* u8/u16/u32/s8/s16/s32 come from psptypes.h (via pspkernel.h) */
typedef signed char i8;
typedef signed short i16;
typedef signed int i32;
typedef float f32;

/* GCC 15 psp (single-float) has a broken decimal float-literal conversion:
   literals nondeterministically compile to +Inf. Build float constants from
   their raw IEEE bit pattern with a union bit-cast instead. */
static inline f32 fbits(u32 b) {
    union { u32 u; f32 f; } v;
    v.u = b;
    return v.f;
}

#define MAX_SWITCHES 512
#define MAX_VARIABLES 256
#define MAX_SELF_EVENTS 400
#define MAX_SELF_MAPS 64
#define MAX_PARTY 8
#define MAX_ITEMS 256
#define MAX_SKILLS 256
#define MAX_ACTORS 64
#define MAX_CLASSES 32
#define MAX_ENEMIES 16
#define MAX_TROOPS 16
#define MAX_STATES 32
#define MAX_EVENTS 400
#define MAX_MAP_EVENTS 300
#define MAX_PICTURES 32
#define MAX_COMMON 256

/* ---------------------------------------------------------------- utils */
static inline u16 rd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static inline u32 rd32(const u8 *p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}
static inline f32 rdf32(const u8 *p) {
    u32 v = rd32(p);
    f32 f;
    memcpy(&f, &v, 4);
    return f;
}

void logx(const char *fmt, ...);
void flog(const char *fmt, ...);
void fatal(const char *fmt, ...);
void *xmalloc(u32 size);
void *xcalloc(u32 size);
char *xstrdup(const char *s);
void mem_log(const char *tag);

/* UTF-8 helpers */
int utf8_next(const char *s, int *i, u32 *cp);   /* returns advance width units (1 or 2) */
int utf8_char_width(u32 cp);                     /* 1 = halfwidth, 2 = fullwidth */

/* psplink debug */
#ifdef ENABLE_PSPLINK
#include <psplink.h>
#define DBG(...) printf(__VA_ARGS__)
#else
#define DBG(...) do { } while (0)
#endif

#endif
