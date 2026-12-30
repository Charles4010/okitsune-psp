/* mapscene.h - map scene: chars, camera, drawing, routes, pictures, weather */
#ifndef OK_MAPSCENE_H
#define OK_MAPSCENE_H
#include "common.h"
#include "data.h"
#include "gfx.h"

typedef struct {
    u16 code;
    u8 np;
    int args[4];
    const char *sargs[2];
} RouteCmd;

typedef struct {
    int is_player;
    int event_id;        /* map event id, or -1 */
    int char_index;      /* index into map event pages */
    char *char_name;
    int tile_id;         /* event using tile graphic */
    int tx, ty;
    f32 px, py;          /* world pixels (32px tile) */
    int dir;
    int pattern;
    f32 pattern_t;
    int moving;
    int move_from_x, move_from_y;
    int move_to_x, move_to_y;
    int move_frames, move_frame;
    int through;
    int transparent;
    int opacity;
    int speed;           /* 1..6 */
    int freq;
    int move_type;       /* 0 fixed, 1 random, 2 approach, 3 custom */
    u8 stepanim, walkanim, dirfix;
    int page_index;      /* active page */
    u8 page_img_init;    /* page image dir/pattern has been applied */
    int erased;
    u8 page_hidden;      /* erased only because page conditions are currently false */
    /* route queue */
    RouteCmd route[64];
    int route_n, route_pc;
    u8 route_rep, route_skip;
    int route_wait_frames;
    int moving_done;     /* set when route move completes */
    /* effects */
    int balloon;
    int balloon_t;
    int anim_id;
    int anim_t;
    /* jump */
    f32 jx, jy;
    int jumping;
    int jump_frames, jump_frame;
} Char;

/* pictures */
typedef struct {
    int active;
    char name[64];
    int origin;
    f32 x, y;          /* target % of screen */
    f32 cx, cy;        /* current */
    f32 sx, sy;        /* target scale % */
    f32 csx, csy;
    f32 op, cop;
    int blend;
    f32 rot, rot_speed;
    int moving;
    int move_dur, move_frame;
} Picture;

void mapscene_init(int map_id, int x, int y, int dir);
void mapscene_update(void);
void char_route_debug(int cid);
void mapscene_start_scroll(int dir, f32 dist, f32 speed);
int mapscene_is_scrolling(void);
void mapscene_draw(void);
void mapscene_free(void);
void mapscene_debug_dump(void);
int mapscene_player_moving(void);

/* interpreter hooks */
int char_id_from_event(int ev_id);   /* -1 = player, 0 = this event's interpreter target */
void char_move(int cid, int dir, int steps);
void char_jump(int cid, int dx, int dy);
void char_turn(int cid, int dir);
int char_dir(int cid);
int char_tile_pos(int cid, int *tx, int *ty);
void char_set_speed(int cid, int speed);
void char_set_flag(int cid, int code, int val);
void char_set_graphic(int cid, const char *name, int index);
void char_set_opacity(int cid, int opacity);
int char_moving(int cid);
void char_assign_route(int cid, const RouteCmd *cmds, int n, u8 rep, u8 skip);
int char_route_done(int cid);
void char_show_animation(int cid, int anim_id);
int char_anim_anchor(int cid, f32 *x, f32 *y, f32 *h);   /* world anchor for anim.c */
void char_show_balloon(int cid, int balloon);

void event_set_pos(int map_id, int ev_id, int x, int y);
void event_erase(int map_id, int ev_id);
void transfer_to(int map_id, int x, int y, int dir, int fade);

void pic_show(int id, const char *name, int origin, int x, int y, int sx, int sy, int op, int blend);
void pic_move(int id, int dur, int origin, int x, int y, int sx, int sy, int op);
void pic_rotate(int id, int speed);
void pic_erase(int id);

void weather_set(int type, int power);
void map_name_show(int on);
void mapscene_hide_mapname(void);

void fade_start(int out, int frames);   /* out=1 fade to black, 0 fade in */
void fade_set_white(int white);         /* opening: fadeSprite.setColor(255,255,255) */
extern int flash_countdown;
void shake_start(int power, int speed, int frames);
void mapscene_flash(int r, int g, int b, int a, int dur);
void mapscene_start_tint(int r, int g, int b, int gray, int frames);

/* scene management (implemented elsewhere) */
void menu_open(void);
void save_open(void);
void shop_open(const u16 *type, const u16 *id, const u16 *price, int n);

/* player helpers */
int player_can_move(int nx, int ny, int dir);
void player_force_dir(int dir);

extern int scene_transfer_pending;
extern int scene_encounter_troop;

#endif
