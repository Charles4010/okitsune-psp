/* font.h */
#ifndef OK_FONT_H
#define OK_FONT_H
#include "common.h"

void font_init(void);
int text_width(const char *s);              /* in font units: 16 = one 16px glyph cell */
int font_advance(u32 cp);                  /* per-glyph advance from font.bin (same units) */
void font_draw(const char *s, f32 x, f32 y, u8 r, u8 g, u8 b, u8 a, f32 scale);
void font_draw_rect(const char *s, f32 x, f32 y, f32 w, f32 h,
                    u8 r, u8 g, u8 b, u8 a, f32 scale, int align); /* 0 left 1 center 2 right */

#endif
