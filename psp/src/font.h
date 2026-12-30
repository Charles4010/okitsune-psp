/* font.h
 *
 * Font units: text_width() and font_advance() return advances in 16px-em
 * units (CJK = 16).  The scale argument of font_draw()/font_draw_rect() is
 * relative to that same 16px em, so:
 *   - scale = 1.0            -> 16px legacy glyph strike (unchanged)
 *   - scale = 13.125/16      -> 13.125px native pixel strike, blitted 1:1 at
 *                               integer screen pixels (font_draw selects it
 *                               automatically; callers keep using 13.125/16)
 * Layout keeps using text_width(s) * scale, so no caller constant changes.
 */
#ifndef OK_FONT_H
#define OK_FONT_H
#include "common.h"

void font_init(void);
int text_width(const char *s);              /* in font units: 16 = one 16px-em glyph */
int font_advance(u32 cp);                  /* per-glyph advance from font.bin (same units) */
void font_draw(const char *s, f32 x, f32 y, u8 r, u8 g, u8 b, u8 a, f32 scale);
void font_draw_rect(const char *s, f32 x, f32 y, f32 w, f32 h,
                    u8 r, u8 g, u8 b, u8 a, f32 scale, int align); /* 0 left 1 center 2 right */

#endif
