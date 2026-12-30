/* anim.h - RPG Maker MV "Show Animation" (event code 212) playback.
 *
 * Data: data/anim.bin (tools/compile_animations.py, "OKAN" v1).
 * Textures: imgidx "animations/<sheet>" (RGBA sheets resized to <=512 by
 * tools/convert_tex.py).  The runtime maps MV's 5-column x 192px cell grid
 * onto the resized sheet with fractional UVs, then draws each 128px cell in
 * the map's world layer (683x384) with MV's scale/rotation/mirror/opacity and
 * blend mode.  Screen-flash timings are reproduced; hue shift, target flash
 * and SE playback are not (see the report).
 *
 * Mapscene hooks:
 *   anim_update()                      once per map frame (scene_visual_update)
 *   anim_draw_world(cam_x, cam_y, shake_x, shake_y)
 *                                      inside the gfx_world_begin/end pass,
 *                                      after characters + upper tile layer
 *   anim_play_char(cid, anim_id)       from char_show_animation()
 *   anim_wait_frames(anim_id)          for code 212 wait=true
 */
#ifndef OK_ANIM_H
#define OK_ANIM_H
#include "common.h"

/* Load data/anim.bin (idempotent; also called lazily by the other entry
 * points).  Returns non-zero when the table is available. */
int  anim_init(void);
void anim_shutdown(void);
int  anim_loaded(void);
int  anim_count(void);

/* Start animation anim_id on map character cid (0 = player).  A new instance
 * is created even if the same animation is already playing on that target
 * (MV creates a new Sprite_Animation per request).  Returns the animation's
 * length in game ticks (MV: frames*4+1) or 0 when the id is unknown. */
int  anim_play_char(int cid, int anim_id);

/* MV wait=true duration for animation anim_id, in ticks (frames*4+1).
 * 0 when the id is unknown or a frame is missing (MV waits ~1 tick then). */
int  anim_wait_frames(int anim_id);

/* Stop every animation (map change). */
void anim_clear_all(void);
int  anim_active_count(void);
int  anim_total_cells(void);        /* drawable cells in the compiled table */
int  anim_total_frames(void);

/* Per-frame map hooks. */
void anim_update(void);
void anim_draw_world(f32 cam_x, f32 cam_y, f32 shake_ox, f32 shake_oy);

#endif
