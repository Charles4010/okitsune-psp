/* mapscene.c - map rendering and character management */
#include "mapscene.h"
#include "game.h"
#include "interp.h"
#include "input.h"
#include "message.h"
#include "audio.h"
#include "font.h"
#include "battle.h"
#include "menu.h"
#include "standing.h"
#include "anim.h"

#define MAX_CHARS (MAX_MAP_EVENTS + 1)
#define FONT_SCALE fbits(0x3F520000u)   /* same as message.c: 13.125px = original 28px@1024 */
#define TILEF fbits(0x42000000u)   /* 32 px world tile (native 2/3 tile texture size). */
/* Render the map with the original PC framing (1024x576 at 48px tiles ->
   about 21.33 x 12 tiles, i.e. 683x384 world pixels at 32px tiles) and scale the
   world pass down to the PSP screen.  HUD/messages/pictures stay native. */
#define VIEW_W 683
#define VIEW_H 384
#define WORLD_SX ((f32)SCREEN_W / (f32)VIEW_W)
#define WORLD_SY ((f32)SCREEN_H / (f32)VIEW_H)

static Char chars[MAX_CHARS];
static int n_chars = 0;
static Picture pics[32];
static f32 cam_x = 0, cam_y = 0;
static int weather_type = 0, weather_power = 0;
static f32 weather_t = 0;
static int map_name_on = 0;
static int map_name_timer = 0;
static int map_name_age = 0;
static int map_name_alpha = 0;
static int map_name_slide = 0;
static f32 fade_cur = 0, fade_target = 0, fade_speed = 0;
static int fade_white = 0;   /* true while fadeSprite is set to white (opening) */
int flash_countdown = 0;
static int flash_total = 0;
static u8 flash_r = 255, flash_g = 255, flash_b = 255, flash_a = 0;
/* MV command 223 Change Screen Color Tone.  The tone is interpolated over
   `dur` frames and drawn as an overlay over world + pictures (so the heart
   HUD and weather are tinted) while windows/map-name/gold stay clean. */
static int tone_cur[4] = {0, 0, 0, 0};
static int tone_from[4] = {0, 0, 0, 0};
static int tone_to[4] = {0, 0, 0, 0};
static int tone_dur = 0, tone_elapsed = 0;
static void tone_reset(void) {
    for (int i = 0; i < 4; i++) tone_cur[i] = tone_from[i] = tone_to[i] = 0;
    tone_dur = 0; tone_elapsed = 0;
    set_tint(0, 0, 0, 0);
}
void mapscene_start_tint(int r, int g, int b, int gray, int frames) {
    for (int i = 0; i < 4; i++) tone_from[i] = tone_cur[i];
    tone_to[0] = r; tone_to[1] = g; tone_to[2] = b; tone_to[3] = gray;
    if (frames <= 0) {
        for (int i = 0; i < 4; i++) tone_cur[i] = tone_to[i];
        tone_dur = 0; tone_elapsed = 0;
    } else {
        tone_dur = frames; tone_elapsed = 0;
    }
    set_tint(tone_cur[0], tone_cur[1], tone_cur[2], tone_cur[3]);
}
static f32 shake_power = 0;
static int shake_left = 0;
static int enc_steps = 0;
int scene_transfer_pending = 0;
int scene_encounter_troop = 0;
static int sc_dir = 0;
static f32 sc_rest = 0, sc_speed = 0;
static int cam_free = 0;

/* weather particles */
typedef struct { f32 x, y, vy, vx; } Wp;
static Wp wparts[120];
static int n_wparts = 0;

/* ---------------------------------------------------------------- utils */
/* The map layers are 1:1 pixel art: 32px atlas cells drawn at 32px with
   NEAREST sampling.  Snap their screen origin to a whole pixel so every cell
   lands exactly on framebuffer texels.  With a fractional origin + nearest
   sampling the edge pixel of a cell can pick the neighbouring atlas cell's
   texel, and with linear sampling the half-texel inset did exactly that.
   cam_x/cam_y themselves stay fractional for the 0.05 smooth-follow lerp. */
static inline f32 snap_px(f32 v) {
    return floorf(v + fbits(0x3F000000u));
}

static int char_at_tile(int tx, int ty, int *cid) {
    for (int i = 0; i < n_chars; i++) {
        Char *c = &chars[i];
        if (c->erased) continue;
        if (c->tx == tx && c->ty == ty && !c->transparent) {
            if (cid) *cid = i;
            return 1;
        }
    }
    return 0;
}

static void sync_player_pos(void) {
    /* 201 has already written the destination coordinates for the new map. */
    if (scene_transfer_pending) return;
    if (n_chars > 0) {
        player.x = chars[0].tx;
        player.y = chars[0].ty;
        player.dir = chars[0].dir;
    }
}

int mapscene_player_moving(void) {
    return n_chars > 0 && chars[0].moving;
}

static int tile_passable(int tx, int ty, int dir) {
    if (tx < 0 || ty < 0 || tx >= cur_map->w || ty >= cur_map->h) return 0;
    int di = (dir == 2) ? 0 : (dir == 4) ? 1 : (dir == 6) ? 2 : 3;
    return (cur_map->pass[ty * cur_map->w + tx] >> di) & 1;
}

int player_can_move(int nx, int ny, int dir) {
    if (nx < 0 || ny < 0 || nx >= cur_map->w || ny >= cur_map->h) return 0;
    if (!tile_passable(nx, ny, dir)) return 0;
    /* other characters block */
    int cid;
    if (char_at_tile(nx, ny, &cid)) {
        Char *c = &chars[cid];
        if (!c->through) return 0;
    }
    return 1;
}

/* RPG Maker MV passage: only events whose current page has priority 1
   ("same as characters") block the player; below/above-character events
   (savepoints, signs, flowers, AreaEvent markers...) can be walked over.
   Return the first such blocking event character on the tile. */
static void event_area_size(Char *c, int *aw, int *ah);
static int normal_event_at_tile(int tx, int ty, int *cid) {
    for (int i = 1; i < n_chars; i++) {
        Char *c = &chars[i];
        if (c->erased || c->through) continue;
        int hit = (c->tx == tx && c->ty == ty);
        if (!hit) {
            /* KMS_AreaEvent: the event occupies <AreaEvent:WxH> tiles */
            int aw = 0, ah = 0;
            event_area_size(c, &aw, &ah);
            if (aw > 0 && ah > 0 && tx >= c->tx && tx < c->tx + aw &&
                ty >= c->ty && ty < c->ty + ah) hit = 1;
        }
        if (!hit) continue;
        MapEvent *ev = NULL;
        for (int j = 0; j < cur_map->nevents; j++)
            if (cur_map->events[j].id == c->event_id) { ev = &cur_map->events[j]; break; }
        if (!ev || c->page_index < 0 || c->page_index >= ev->npages) continue;
        if (ev->page[c->page_index].prio == 1) { if (cid) *cid = i; return 1; }
    }
    return 0;
}
static int player_walkable(int nx, int ny, int dir) {
    if (nx < 0 || ny < 0 || nx >= cur_map->w || ny >= cur_map->h) return 0;
    if (!tile_passable(nx, ny, dir)) return 0;
    int oid;
    if (normal_event_at_tile(nx, ny, &oid)) return 0;
    return 1;
}

/* ------------------------------------------------------------- char api */
static int find_char(int cid) {
    if (cid >= 0 && cid < n_chars) return cid;
    return -1;
}

static void char_route_clear(Char *c) {
    for (int i = 0; i < 64; i++) {
        if (c->route[i].sargs[0]) free((void *)c->route[i].sargs[0]);
        if (c->route[i].sargs[1]) free((void *)c->route[i].sargs[1]);
    }
    memset(c->route, 0, sizeof(c->route));
    c->route_n = c->route_pc = 0;
    c->route_rep = c->route_skip = 0;
    c->route_wait_frames = 0;
}

static void char_free_content(Char *c) {
    free(c->char_name);
    c->char_name = NULL;
    char_route_clear(c);
}

static void chars_clear_all(void) {
    for (int i = 0; i < n_chars; i++) char_free_content(&chars[i]);
    n_chars = 0;
}

int char_id_from_event(int ev_id) {
    if (ev_id == -1) return 0;   /* player */
    for (int i = 0; i < n_chars; i++)
        if (!chars[i].is_player && chars[i].event_id == ev_id)
            return i;
    return -1;
}

void char_turn(int cid, int dir) {
    Char *c = &chars[find_char(cid)];
    if (!c) return;
    c->dir = dir;
    c->pattern = 1;
}

int char_dir(int cid) {
    Char *c = (cid >= 0 && cid < n_chars) ? &chars[cid] : NULL;
    return c ? c->dir : 2;
}

int char_tile_pos(int cid, int *tx, int *ty) {
    Char *c = (cid >= 0 && cid < n_chars) ? &chars[cid] : NULL;
    if (!c) return 0;
    if (tx) *tx = c->tx;
    if (ty) *ty = c->ty;
    return 1;
}

int char_moving(int cid) {
    Char *c = (cid >= 0 && cid < n_chars) ? &chars[cid] : NULL;
    return c && c->moving;
}

void char_set_speed(int cid, int speed) {
    Char *c = (cid >= 0 && cid < n_chars) ? &chars[cid] : NULL;
    if (c) c->speed = speed >= 1 && speed <= 6 ? speed : 4;
}

void char_set_opacity(int cid, int opacity) {
    Char *c = (cid >= 0 && cid < n_chars) ? &chars[cid] : NULL;
    if (c) {
        c->opacity = opacity;
        c->transparent = opacity <= 0;
    }
}

void char_set_graphic(int cid, const char *name, int index) {
    Char *c = (cid >= 0 && cid < n_chars) ? &chars[cid] : NULL;
    if (!c) return;
    free(c->char_name);
    c->char_name = xstrdup(name);
    c->char_index = index;
    c->tile_id = 0;
}

void char_set_flag(int cid, int code, int val) {
    Char *c = (cid >= 0 && cid < n_chars) ? &chars[cid] : NULL;
    if (!c) return;
    switch (code) {
    case 31: c->walkanim = val; break;
    case 32: c->walkanim = !val; break;
    case 33: c->stepanim = val; break;
    case 34: c->stepanim = !val; break;
    case 35: c->dirfix = val; break;
    case 36: c->dirfix = !val; break;
    case 37: c->through = val; break;
    case 38: c->through = !val; break;
    case 39: c->transparent = val; break;
    case 40: c->transparent = !val; break;
    default: break;
    }
}

void char_assign_route(int cid, const RouteCmd *cmds, int n, u8 rep, u8 skip) {
    Char *c = (cid >= 0 && cid < n_chars) ? &chars[cid] : NULL;
    if (!c) return;
    char_route_clear(c);
    c->route_n = n > 64 ? 64 : n;
    for (int i = 0; i < c->route_n; i++) {
        c->route[i] = cmds[i];
        if (cmds[i].sargs[0]) c->route[i].sargs[0] = xstrdup(cmds[i].sargs[0]);
        if (cmds[i].sargs[1]) c->route[i].sargs[1] = xstrdup(cmds[i].sargs[1]);
    }
    c->route_pc = 0;
    c->route_rep = rep;
    c->route_skip = skip;
    c->route_wait_frames = 0;
    c->moving_done = 0;
}

int char_route_done(int cid) {
    Char *c = (cid >= 0 && cid < n_chars) ? &chars[cid] : NULL;
    if (!c) return 1;
    return c->route_pc >= c->route_n && !c->route_rep;
}

void char_show_animation(int cid, int anim_id) {
    Char *c = (cid >= 0 && cid < n_chars) ? &chars[cid] : NULL;
    if (!c) return;
    /* Real MV animation playback (data/anim.bin + animations/<sheet>).  The
       old 32px white flash is gone; anim_id/anim_t stay for compatibility and
       anim_t is kept at 0 so draw_char_sprite no longer draws the square. */
    c->anim_id = anim_id;
    c->anim_t = 0;
    anim_play_char(cid, anim_id);
}

void char_show_balloon(int cid, int balloon) {
    Char *c = (cid >= 0 && cid < n_chars) ? &chars[cid] : NULL;
    if (!c) return;
    c->balloon = balloon;
    c->balloon_t = 90;
}

void event_set_pos(int map_id, int ev_id, int x, int y) {
    if (map_id != player.map_id) return;
    int cid = char_id_from_event(ev_id);
    if (cid < 0) return;
    chars[cid].tx = x;
    chars[cid].ty = y;
    chars[cid].px = x * TILEF;
    chars[cid].py = y * TILEF;
    chars[cid].moving = 0;
}

void event_erase(int map_id, int ev_id) {
    if (map_id != player.map_id) return;
    int cid = char_id_from_event(ev_id);
    if (cid >= 0) { chars[cid].erased = 1; chars[cid].page_hidden = 0; }
}

/* ---------------------------------------------------------------- route */
static int route_execute_move(Char *c, int dir, int steps) {
    int dx = 0, dy = 0;
    if (dir == 2) dy = 1;
    if (dir == 4) dx = -1;
    if (dir == 6) dx = 1;
    if (dir == 8) dy = -1;
    for (int i = 0; i < steps; i++) {
        int nx = c->tx + dx, ny = c->ty + dy;
        if (!c->through) {
            if (!tile_passable(nx, ny, dir)) {
                if (c->route_skip) return 0;
                break;
            }
            int oid;
            if (char_at_tile(nx, ny, &oid) && !chars[oid].through && oid != (int)(c - chars)) {
                if (c->route_skip) return 0;
                break;
            }
        }
        c->move_from_x = c->tx;
        c->move_from_y = c->ty;
        c->tx = nx;
        c->ty = ny;
        c->px = c->move_from_x * TILEF;
        c->py = c->move_from_y * TILEF;
    }
    c->moving = 1;
    c->move_frame = 0;
    c->moving_done = 0;
    c->dir = dir;
    c->pattern = 0;
    return 1;
}

static void route_step(Char *c) {
    if (c->route_pc >= c->route_n) {
        if (c->route_rep) c->route_pc = 0;
        else return;
    }
    RouteCmd *r = &c->route[c->route_pc];
    switch (r->code) {
    case 1: case 2: case 3: case 4: {
        int d = (r->code == 1) ? 2 : (r->code == 2) ? 4 : (r->code == 3) ? 6 : 8;
        if (!c->moving) {
            route_execute_move(c, d, 1);
            c->route_pc++;
        }
        return; /* move animation runs; route_pc already advanced */
    }
    case 14: { /* jump */
        c->tx += r->args[0];
        c->ty += r->args[1];
        c->moving = 1;
        c->jumping = 1;
        c->jump_frame = 0;
        c->jump_frames = 20;
        c->move_frame = 0;
        c->move_from_x = 0;
        c->move_from_y = 0;
        c->route_pc++;
        return;
    }
    case 15:
        c->route_wait_frames = r->args[0];
        c->route_pc++;   /* without this, wait is retriggered forever */
        return;
    case 16: case 17: case 18: case 19: {
        int d = (r->code == 16) ? 2 : (r->code == 17) ? 4 : (r->code == 18) ? 6 : 8;
        c->dir = d;
        c->pattern = 1;
        break;
    }
    case 20: case 21: case 22: {
        int cur = c->dir;
        int nd;
        if (r->code == 20) nd = (cur == 2) ? 4 : (cur == 4) ? 8 : (cur == 8) ? 6 : 2;
        else if (r->code == 21) nd = (cur == 2) ? 6 : (cur == 6) ? 8 : (cur == 8) ? 4 : 2;
        else nd = (cur == 2) ? 8 : (cur == 8) ? 2 : (cur == 4) ? 6 : 4;
        c->dir = nd;
        c->pattern = 1;
        break;
    }
    case 27: case 28:
        sw_set(r->args[0], r->code == 27);
        break;
    case 29:
        c->speed = r->args[0] >= 1 && r->args[0] <= 6 ? r->args[0] : 4;
        break;
    case 31: c->walkanim = 1; break;
    case 32: c->walkanim = 0; break;
    case 33: c->stepanim = 1; break;
    case 34: c->stepanim = 0; break;
    case 35: c->dirfix = 1; break;
    case 36: c->dirfix = 0; break;
    case 37: c->through = 1; break;
    case 38: c->through = 0; break;
    case 39: c->transparent = 1; break;
    case 40: c->transparent = 0; break;
    case 41:
        free(c->char_name);
        c->char_name = xstrdup(r->sargs[0] ? r->sargs[0] : "");
        c->char_index = r->args[0];
        break;
    case 42:
        c->opacity = r->args[0];
        break;
    case 44:
        if (r->sargs[0]) audio_se_play(r->sargs[0], fbits(0x3F800000u), 0);
        break;
    case 45:
        if (r->sargs[0]) {
            /* script in route: ignore */
        }
        break;
    default:
        break;
    }
    c->route_pc++;
}

/* ---------------------------------------------------------------- pics */
void pic_show(int id, const char *name, int origin, int x, int y, int sx, int sy, int op, int blend) {
    if (id < 1 || id > 31) return;
    Picture *p = &pics[id];
    p->active = 1;
    snprintf(p->name, sizeof(p->name), "%s", name);
    p->origin = origin;
    p->x = (f32)x * (f32)SCREEN_W / fbits(0x44800000u);
    p->y = (f32)y * (f32)SCREEN_H / fbits(0x44100000u);
    p->cx = p->x;
    p->cy = p->y;
    p->sx = sx / fbits(0x42C80000u);
    p->sy = sy / fbits(0x42C80000u);
    p->csx = p->sx;
    p->csy = p->sy;
    p->op = op / fbits(0x437F0000u);
    p->cop = p->op;
    p->blend = blend;
    p->moving = 0;
}

void pic_move(int id, int dur, int origin, int x, int y, int sx, int sy, int op) {
    if (id < 1 || id > 31) return;
    Picture *p = &pics[id];
    p->origin = origin;
    p->x = (f32)x * (f32)SCREEN_W / fbits(0x44800000u);
    p->y = (f32)y * (f32)SCREEN_H / fbits(0x44100000u);
    p->sx = sx / fbits(0x42C80000u);
    p->sy = sy / fbits(0x42C80000u);
    p->op = op / fbits(0x437F0000u);
    if (dur <= 0) {
        p->cx = p->x;
        p->cy = p->y;
        p->csx = p->sx;
        p->csy = p->sy;
        p->cop = p->op;
    } else {
        p->moving = 1;
        p->move_dur = dur;
        p->move_frame = 0;
    }
}

void pic_rotate(int id, int speed) {
    if (id < 1 || id > 31) return;
    pics[id].rot_speed = speed;
}

void pic_erase(int id) {
    if (id < 1 || id > 31) return;
    pics[id].active = 0;
}

void weather_set(int type, int power) {
    weather_type = type;
    weather_power = power;
    n_wparts = 0;
}

void map_name_show(int on) {
    map_name_on = on;
    map_name_timer = on ? 163 : 0;
    map_name_age = 0;
    map_name_alpha = 0;
    map_name_slide = 0;
}

/* Scene_Item (itemui.c) runs a blocking loop that redraws the map underneath
   without calling mapscene_update().  The MapNameExtend banner would stay
   frozen on screen (and show through the item window), so the item screen
   clears it on entry. */
void mapscene_hide_mapname(void) {
    map_name_on = 0;
    map_name_timer = 0;
    map_name_age = 0;
    map_name_alpha = 0;
    map_name_slide = 0;
}

void fade_start(int out, int frames) {
    fade_target = out ? fbits(0x3F800000u) : fbits(0x00000000u);
    if (frames <= 0) {
        fade_cur = fade_target;
        fade_speed = 0;
    } else {
        fade_speed = (fade_target - fade_cur) / (f32)frames;
        if (fade_speed == 0) fade_cur = fade_target;
    }
}

void fade_set_white(int white) { fade_white = white; }

void shake_start(int power, int speed, int frames) {
    (void)speed;
    shake_power = power;
    shake_left = frames;
}

void mapscene_flash(int r, int g, int b, int a, int dur) {
    if (dur < 1) dur = 1;
    flash_countdown = dur;
    flash_total = dur;
    flash_r = (u8)r; flash_g = (u8)g; flash_b = (u8)b; flash_a = (u8)a;
    set_flash(flash_r, flash_g, flash_b, flash_a);
}

void player_force_dir(int dir) {
    if (n_chars > 0) chars[0].dir = dir;
}

/* ------------------------------------------------------------- transfer */
void transfer_to(int map_id, int x, int y, int dir, int fade) {
    player.map_id = map_id;
    player.x = x;
    player.y = y;
    if (dir == 2 || dir == 4 || dir == 6 || dir == 8) player.dir = dir;
    scene_transfer_pending = 1;
    if (fade == 1) fade_start(1, 15);
    else if (fade == 2) fade_start(1, 15);
}

/* ------------------------------------------------------------- event页 */
static int event_active_page(MapEvent *ev, int *page_out) {
    for (int j = ev->npages - 1; j >= 0; j--) {
        int ok = 1;
        if (ev->page[j].c_sw1 && sw_get(ev->page[j].c_sw1id) != 1) ok = 0;
        if (ev->page[j].c_sw2 && sw_get(ev->page[j].c_sw2id) != 1) ok = 0;
        if (ev->page[j].c_var && var_get(ev->page[j].c_varid) < ev->page[j].c_varval) ok = 0;
        if (ev->page[j].c_self && !selfsw_get(player.map_id, ev->id, "ABCD"[ev->page[j].c_self - 1])) ok = 0;
        if (ev->page[j].c_item && item_count(ev->page[j].c_itemid) <= 0) ok = 0;
        if (ev->page[j].c_actor && !party_has_actor(ev->page[j].c_actorid)) ok = 0;
        if (ok) {
            if (page_out) *page_out = j;
            return 1;
        }
    }
    if (page_out) *page_out = 0;
    return 0;
}

/* ------------------------------------------------------------- setup */
void mapscene_init(int map_id, int x, int y, int dir) {
    if (cur_map) map_free(cur_map);
    cur_map = map_load(map_id);
    if (!cur_map) {
        /* fall back to map 1 */
        cur_map = map_load(1);
    }
    chars_clear_all();
    memset(chars, 0, sizeof(chars));
    memset(pics, 0, sizeof(pics));
    n_chars = 0;
    anim_clear_all();
    /* player */
    Char *pc = &chars[n_chars++];
    pc->is_player = 1;
    pc->event_id = -1;
    pc->tx = x;
    pc->ty = y;
    pc->px = x * TILEF;
    pc->py = y * TILEF;
    pc->dir = dir;
    pc->pattern = 1;
    pc->opacity = 255;
    pc->speed = 5;   /* original ConfigManager.alwaysDash=true -> realMoveSpeed 5 */
    pc->freq = 5;
    pc->walkanim = 1;
    pc->stepanim = 0;   /* player: no idle step animation on the original map */
    /* player graphic from party leader's actor */
    if (game.party_n > 0) {
        for (int j = 0; j < n_actors; j++) {
            if (actors[j].id == game.party[0].actor_id) {
                pc->char_name = xstrdup(actors[j].char_name ? actors[j].char_name : "");
                pc->char_index = actors[j].char_index;
                break;
            }
        }
    }
    if (!pc->char_name) pc->char_name = xstrdup("");
    /* events */
    for (int i = 0; i < cur_map->nevents && n_chars < MAX_CHARS; i++) {
        MapEvent *ev = &cur_map->events[i];
        int page = 0;
        if (!event_active_page(ev, &page)) continue;
        Char *c = &chars[n_chars++];
        c->is_player = 0;
        c->event_id = ev->id;
        c->tx = ev->x;
        c->ty = ev->y;
        c->px = ev->x * TILEF;
        c->py = ev->y * TILEF;
        c->page_index = page;
        c->opacity = 255;
        c->speed = 4;
        c->freq = 5;
    }
    /* map BGM */
    if (cur_map->bgm_name[0]) {
        audio_bgm_play(cur_map->bgm_name, cur_map->bgm_vol / fbits(0x42C80000u), 1);
    }
    if (cur_map->bgs_name[0]) {
        audio_bgs_play(cur_map->bgs_name, cur_map->bgs_vol / fbits(0x42C80000u));
    } else {
        audio_bgs_stop();
    }
    cam_x = chars[0].px - VIEW_W * 0.5f;
    cam_y = chars[0].py - VIEW_H * 0.5f;
    /* A script scroll from the previous map must not leak into the new one. */
    sc_dir = 0; sc_rest = 0; sc_speed = 0; cam_free = 0;
    enc_steps = 0;
    if (fade_white && fade_cur > fbits(0x3D4CCCCDu))
        fade_start(0, 45);   /* white light slowly reveals map1 after new game */
    else
        fade_start(0, 15);
    scene_transfer_pending = 0;
    map_name_on = 0;
    tone_reset();
    if (cur_map->map_name && cur_map->map_name[0]) {
        map_name_on = 1;
        map_name_timer = 163;
        map_name_age = 0;
        map_name_alpha = 0;
        map_name_slide = 0;
    }
}

void mapscene_free(void) {
    fade_white = 0;
    fade_cur = 0; fade_target = 0; fade_speed = 0;
    set_fade_white(0);
    tone_reset();
    if (cur_map) {
        map_free(cur_map);
        cur_map = NULL;
    }
    chars_clear_all();
    anim_clear_all();
}

void mapscene_debug_dump(void) {
    flog("MDBG chars=%d tm_pending=%d enc=%d fade=%d cam=%d,%d sw2=%d map=%d\n", n_chars, scene_transfer_pending, scene_encounter_troop,
         (int)(fade_cur * fbits(0x437F0000u)), (int)cam_x, (int)cam_y, sw_get(2), player.map_id);
    if (n_chars > 0) {
        Char *p = &chars[0];
        flog("MDBG p0 tx=%d ty=%d moving=%d route=%d/%d wait=%d pat=%d char=%s\n",
             p->tx, p->ty, p->moving, p->route_pc, p->route_n, p->route_wait_frames, p->pattern, p->char_name ? p->char_name : "");
    }
}

/* ------------------------------------------------------------- update */
/* GALV_CharacterFrames: %(n) sheets have n frames per direction. */
static int char_cframes(const char *name) {
    if (!name) return 3;
    const char *p = strstr(name, "%(");
    int n = p ? atoi(p + 2) : 3;
    return n > 0 ? n : 3;
}

/* MV's isBigCharacter: leading [!$]+ contains '$' -> one large character
   whose pattern is width/cframes x height/4 with no 4x2 character grid. */
static int char_is_big(const char *name) {
    if (!name) return 0;
    int i = 0, big = 0;
    while (name[i] == '!' || name[i] == '$') {
        if (name[i] == '$') big = 1;
        i++;
    }
    return big;
}

/* Anchor used by Sprite_Animation.updatePosition(): the target's screen
   position is the tile centre-bottom, and positions head/center subtract the
   target sprite's cell height.  World pixels (32px tile).  Returns 0 when cid
   is not a live map character. */
int char_anim_anchor(int cid, f32 *x, f32 *y, f32 *h) {
    Char *c = (cid >= 0 && cid < n_chars) ? &chars[cid] : NULL;
    if (!c) return 0;
    if (x) *x = c->px + TILEF / 2;
    if (y) *y = c->py + TILEF;
    if (h) {
        if (c->tile_id > 0) *h = TILEF;                       /* tile graphic: 32 */
        else if (c->char_name && c->char_name[0])
            *h = char_is_big(c->char_name) ? TILEF * 2 : TILEF; /* 96->64 / 48->32 */
        else *h = 0;                                           /* empty bitmap */
    }
    return 1;
}

static void char_anim_update(Char *c) {
    int cf = char_cframes(c->char_name);
    int pmax = (cf == 3) ? 4 : cf;
    if (c->moving) {
        c->move_frame++;
        /* MV distancePerFrame = 2^speed / 256 => 2^(8-speed) frames per tile.
           Use it for the player (speed5 = original alwaysDash walk -> 8f,
           speed6 dash -> 4f); leave event timing formula untouched. */
        int frames = c->is_player ? (256 >> c->speed) : (16 - (c->speed - 1) * 2);
        if (frames < 4) frames = 4;
        f32 t = (f32)c->move_frame / frames;
        if (c->move_frame >= frames) {
            c->moving = 0;
            c->px = c->tx * TILEF;
            c->py = c->ty * TILEF;
            c->moving_done = 1;
            /* GALV_CharacterFrames: do NOT snap pattern back to 1 here.
               The original keeps the 8-frame cycle running across step bounds. */
        } else {
            /* interpolate from start tile to target tile */
            c->px = (c->move_from_x + (c->tx - c->move_from_x) * t) * TILEF;
            c->py = (c->move_from_y + (c->ty - c->move_from_y) * t) * TILEF;
        }
        /* original updateAnimationCount: +1.5/frame while walking; animationWait
           is 6.4 for $kohaku%(8), so the pattern advances about every 5 frames. */
        c->pattern_t += fbits(0x3E4CCCCDu);
        if (c->pattern_t >= fbits(0x3F800000u)) {
            c->pattern_t = 0;
            c->pattern = (c->pattern + 1) % pmax;
            if (c == &chars[0]) flog("PAT %d f=%d x=%d y=%d\n", c->pattern, gfx_frame, c->tx, c->ty);
        }
        if (c->jumping) {
            c->jump_frame++;
            if (c->jump_frame >= c->jump_frames) c->jumping = 0;
        }
    } else if (c->stepanim) {
        c->pattern_t += fbits(0x3DCCCCCDu);
        if (c->pattern_t >= fbits(0x3F800000u)) {
            c->pattern_t = 0;
            c->pattern = (c->pattern + 1) % pmax;
        }
    } else if (c->pattern != 1) {
        /* original: stopped on a walk frame -> updateAnimationCount +1/frame
           until animationWait, then resetPattern() (stopCount > 0) -> 1. */
        c->pattern_t += fbits(0x3E19999Au);
        if (c->pattern_t >= fbits(0x3F800000u)) {
            c->pattern_t = 0;
            c->pattern = 1;
            if (c == &chars[0]) flog("PATRESET f=%d\n", gfx_frame);
        }
    }
    if (c->balloon_t > 0) c->balloon_t--;
    if (c->anim_t > 0) c->anim_t--;
}

static void char_move_start(Char *c, int dir) {
    int dx = 0, dy = 0;
    if (dir == 2) dy = 1;
    if (dir == 4) dx = -1;
    if (dir == 6) dx = 1;
    if (dir == 8) dy = -1;
    c->dir = dir;
    c->move_from_x = c->tx;
    c->move_from_y = c->ty;
    c->tx += dx;
    c->ty += dy;
    c->moving = 1;
    c->move_frame = 0;
    c->moving_done = 0;
    /* keep both pattern and pattern_t: the 8-frame cycle is continuous across
       steps (GALV_CharacterFrames). Resetting per step caused 1<->2 only. */
}

static int event_facing_player(Char *c) {
    Char *p = &chars[0];
    int dx = p->tx - c->tx;
    int dy = p->ty - c->ty;
    if (dx == 0 && dy == 1) return c->dir == 2;
    if (dx == 0 && dy == -1) return c->dir == 8;
    if (dx == 1 && dy == 0) return c->dir == 6;
    if (dx == -1 && dy == 0) return c->dir == 4;
    return 0;
}

static void update_event_movement(Char *c, MapEvent *ev) {
    if (c->moving || c->route_pc < c->route_n) return;
    if (ev->page[c->page_index].movetype == 0) return;
    /* random or approach */
    if ((rand() % 100) >= ev->page[c->page_index].movefreq * 8) return;
    int dir;
    if (ev->page[c->page_index].movetype == 2) {
        /* approach player */
        Char *p = &chars[0];
        int dx = p->tx - c->tx;
        int dy = p->ty - c->ty;
        if (abs(dx) > abs(dy)) dir = dx > 0 ? 6 : 4;
        else dir = dy > 0 ? 2 : 8;
        int nx = c->tx + (dir == 6 ? 1 : dir == 4 ? -1 : 0);
        int ny = c->ty + (dir == 2 ? 1 : dir == 8 ? -1 : 0);
        if (!player_can_move(nx, ny, dir)) return;
        /* avoid overlapping player */
        if (nx == p->tx && ny == p->ty) return;
    } else {
        dir = 2 << (rand() % 4);
        int nx = c->tx + (dir == 6 ? 1 : dir == 4 ? -1 : 0);
        int ny = c->ty + (dir == 2 ? 1 : dir == 8 ? -1 : 0);
        if (!player_can_move(nx, ny, dir)) return;
        int oid;
        if (char_at_tile(nx, ny, &oid) && oid != (int)(c - chars)) return;
        if (!c->dirfix) c->dir = dir;
        char_move_start(c, dir);
        return;
    }
    if (!c->dirfix) c->dir = dir;
    char_move_start(c, dir);
}

/* update a single event char from its page data */
static void refresh_char_page(Char *c) {
    if (c->is_player) return;
    MapEvent *ev = NULL;
    for (int i = 0; i < cur_map->nevents; i++)
        if (cur_map->events[i].id == c->event_id) { ev = &cur_map->events[i]; break; }
    if (!ev) return;
    int page = 0;
    if (!event_active_page(ev, &page)) {
        c->erased = 1;
        c->page_hidden = 1;
        c->page_img_init = 0;
        return;
    }
    if (c->page_hidden) { c->erased = 0; c->page_hidden = 0; }
    int page_changed = (page != c->page_index);
    if (page_changed) {
        c->page_index = page;
        c->tx = ev->x;
        c->ty = ev->y;
        c->px = ev->x * TILEF;
        c->py = ev->y * TILEF;
        c->moving = 0;
        char_route_clear(c);
    }
    /* RPG Maker MV applies page.image.direction / .pattern when a page
       becomes active.  Several sheets encode different characters in
       different rows ($HUTON row0=cat/cushion, row2=teacher; $5 row3=blank,
       rows0-2=evil spirits), so ignoring this shows the wrong NPC or spawns
       events that should be hidden.  Apply only on page activation; later
       turns/routes are allowed to change the facing direction. */
    if (!c->page_img_init || page_changed) {
        u8 d = ev->page[page].img_dir;
        if (d == 2 || d == 4 || d == 6 || d == 8) c->dir = d;
        c->pattern = ev->page[page].img_pat;
        c->pattern_t = 0;
        c->page_img_init = 1;
    }
    {
        const char *want = ev->page[page].char_name ? ev->page[page].char_name : "";
        if (!c->char_name || strcmp(c->char_name, want) != 0) {
            free(c->char_name);
            c->char_name = xstrdup(want);
        }
    }
    c->char_index = ev->page[page].char_index;
    c->tile_id = ev->page[page].tile_id;
    c->through = ev->page[page].through;
    c->dirfix = ev->page[page].dirfix;
    c->move_type = ev->page[page].movetype;
    c->speed = ev->page[page].movespeed;
    c->freq = ev->page[page].movefreq;
    c->stepanim = ev->page[page].stepanim;
    c->walkanim = ev->page[page].walkanim;
}

/* MV refreshes events whenever map conditions change, so an event whose page
   becomes active later must get a Game_Event (our Char) too.  Previously only
   events active at map load got one, so switch-gated story/UI events vanished. */
static void ensure_event_chars(void) {
    for (int i = 0; i < cur_map->nevents && n_chars < MAX_CHARS; i++) {
        MapEvent *ev = &cur_map->events[i];
        int exists = 0;
        for (int k = 1; k < n_chars; k++)
            if (chars[k].event_id == ev->id) { exists = 1; break; }
        if (exists) continue;
        int page = 0;
        if (!event_active_page(ev, &page)) continue;
        Char *c = &chars[n_chars++];
        memset(c, 0, sizeof(*c));
        c->is_player = 0;
        c->event_id = ev->id;
        c->tx = ev->x; c->ty = ev->y;
        c->px = ev->x * TILEF; c->py = ev->y * TILEF;
        c->page_index = page;
        c->opacity = 255; c->speed = 4; c->freq = 5;
        c->walkanim = 1; c->stepanim = 1;
        refresh_char_page(c);
        flog("char+ ev=%d page=%d (page became active)\n", c->event_id, c->page_index);
    }
}

static void trigger_event(int cid, u8 how) {
    Char *c = &chars[cid];
    if (c->erased || c->is_player) return;
    MapEvent *ev = NULL;
    for (int i = 0; i < cur_map->nevents; i++)
        if (cur_map->events[i].id == c->event_id) { ev = &cur_map->events[i]; break; }
    if (!ev) return;
    int page = c->page_index;
    if (ev->page[page].trigger == how) {
        /* turn event toward player for action trigger */
        if (how == 0 && !ev->page[page].dirfix) {
            Char *p = &chars[0];
            int dx = p->tx - c->tx, dy = p->ty - c->ty;
            if (abs(dx) > abs(dy)) c->dir = dx > 0 ? 6 : 4;
            else c->dir = dy > 0 ? 2 : 8;
        }
        if (how == 1 || how == 2) {
            /* event touch / player touch: face player */
            if (!ev->page[page].dirfix) {
                if (!event_facing_player(c)) {
                    Char *p = &chars[0];
                    int dx = p->tx - c->tx, dy = p->ty - c->ty;
                    if (abs(dx) > abs(dy)) c->dir = dx > 0 ? 6 : 4;
                    else c->dir = dy > 0 ? 2 : 8;
                }
            }
        }
        interp_start_event(player.map_id, c->event_id, page, how);
    }
}


/* KMS_AreaEvent: <AreaEvent:WxH> -- event tile is top-left of a WxH trigger area */
static void event_area_size(Char *c, int *aw, int *ah) {
    *aw = 0; *ah = 0;
    MapEvent *ev = NULL;
    for (int j = 0; j < cur_map->nevents; j++)
        if (cur_map->events[j].id == c->event_id) { ev = &cur_map->events[j]; break; }
    if (!ev || c->page_index < 0 || c->page_index >= ev->npages) return;
    Cmd *list = ev->page[c->page_index].list;
    int n = ev->page[c->page_index].nlist;
    for (int i = 0; i < n && i < 4; i++) {
        if (list[i].code != 108 || list[i].nparams < 1) continue;
        const char *s = param_str(&list[i].params[0]);
        if (!s) continue;
        const char *q = strstr(s, "AreaEvent");
        if (!q) continue;
        q = strchr(q, ':');
        if (!q) continue;
        q++;
        while (*q == ' ') q++;
        int w = 0, h = 0;
        while (*q >= '0' && *q <= '9') w = w * 10 + (*q++ - '0');
        if (*q == 'x' || *q == 'X' || *q == '*') q++;
        while (*q == ' ') q++;
        while (*q >= '0' && *q <= '9') h = h * 10 + (*q++ - '0');
        if (w > 0 && h > 0) { *aw = w; *ah = h; }
        break;
    }
}

/* YEP_EventProxActivate: <Activation Square|Radius|Row|Column: N> in a page
   comment gates trigger3/4 too.  Original event43 (はじめキナリ) only starts
   when the player is near 17,12, not anywhere on map1. */
static int event_activation_range(Char *c, int *type, int *dist) {
    *type = 0; *dist = 0;
    MapEvent *ev = NULL;
    for (int j = 0; j < cur_map->nevents; j++)
        if (cur_map->events[j].id == c->event_id) { ev = &cur_map->events[j]; break; }
    if (!ev || c->page_index < 0 || c->page_index >= ev->npages) return 0;
    Cmd *list = ev->page[c->page_index].list;
    int n = ev->page[c->page_index].nlist;
    for (int i = 0; i < n; i++) {
        if (list[i].code != 108 && list[i].code != 408) continue;
        if (list[i].nparams < 1) continue;
        const char *s = param_str(&list[i].params[0]);
        if (!s) continue;
        const char *q = strstr(s, "ctivation");
        if (!q) continue;
        if (strstr(q, "Square")) *type = 1;
        else if (strstr(q, "Radius") || strstr(q, "Proximity")) *type = 2;
        else if (strstr(q, "Row") || strstr(q, "Horizontal")) *type = 3;
        else if (strstr(q, "Column") || strstr(q, "Vertical")) *type = 4;
        else continue;
        const char *colon = strchr(q, ':');
        if (!colon) { *type = 0; continue; }
        *dist = atoi(colon + 1);
        return 1;
    }
    return 0;
}
static int event_proximity_allows(Char *c, MapEvent *ev) {
    (void)ev;
    int type, dist;
    if (!event_activation_range(c, &type, &dist)) return 1;
    int dx = abs(chars[0].tx - c->tx), dy = abs(chars[0].ty - c->ty);
    if (type == 1) return dx <= dist && dy <= dist;
    if (type == 2) return dx + dy <= dist;
    if (type == 3) return dy <= dist;
    if (type == 4) return dx <= dist;
    return 1;
}

/* ---- action-button trigger selection (MV + KMS_AreaEvent + YEP) ----
   The hidden "セーブ吹き出し" events are NearEventSensor hint markers: they
   have no image and only comments, but priorityType 1 so they would otherwise
   swallow Circle.  Keep them out of every action-button phase. */
static MapEvent *action_event_for_char(Char *c) {
    if (!cur_map || !c) return NULL;
    for (int j = 0; j < cur_map->nevents; j++)
        if (cur_map->events[j].id == c->event_id) return &cur_map->events[j];
    return NULL;
}
static int action_event_has_commands(Char *c) {
    MapEvent *ev = action_event_for_char(c);
    if (!ev || c->page_index < 0 || c->page_index >= ev->npages) return 0;
    /* Game_Event.prototype.start() only starts a list longer than its end
       marker.  Empty marker events (e.g. Map19 flower ev8) must not consume
       the action button. */
    return ev->page[c->page_index].nlist > 1;
}
static int action_event_covers(Char *c, int tx, int ty) {
    if (!action_event_has_commands(c)) return 0;
    if (c->tx == tx && c->ty == ty) return 1;
    int aw = 0, ah = 0;
    event_area_size(c, &aw, &ah);
    if (aw <= 0 || ah <= 0) return 0;
    return tx >= c->tx && tx < c->tx + aw && ty >= c->ty && ty < c->ty + ah;
}
static int action_event_is_save_hint(Char *c) {
    MapEvent *ev = action_event_for_char(c);
    return ev && ev->name && strstr(ev->name, "セーブ吹き出し") != NULL;
}

static void update_triggers(void) {
    Char *p = &chars[0];
    { static int tdbg = 0; if (tdbg < 3) { tdbg++; flog("update_triggers called nchars=%d\n", n_chars); } }
    for (int i = 1; i < n_chars; i++) {
        Char *c = &chars[i];
        if (c->erased) continue;
        MapEvent *ev = NULL;
        for (int j = 0; j < cur_map->nevents; j++)
            if (cur_map->events[j].id == c->event_id) { ev = &cur_map->events[j]; break; }
        if (!ev) continue;
        u8 trig = ev->page[c->page_index].trigger;
        if (trig == 3 || trig == 4) {
            /* YEP_EventProxActivate: proximity-gated autorun/parallel events */
            if (!event_proximity_allows(c, ev)) continue;
            /* autorun / parallel: start once */
            { static int tdbg2 = 0; if (tdbg2 < 12) { tdbg2++; flog("trig event id=%d page=%d trig=%d\n", c->event_id, c->page_index, trig); } }
            if (!interp_find_event(player.map_id, c->event_id)) {
                interp_start_event(player.map_id, c->event_id, c->page_index, trig);
            }
        } else if (trig == 1 || trig == 2) {
            /* Player touch / event touch.  MV fires these when the player
               actually walks onto a tile occupied by the event
               (Game_Player.update -> checkEventTriggerHere([1,2])) or bumps
               into it (executeMove -> checkEventTriggerTouch).  The bump path
               is handled in mapscene_update() when the move is blocked; here
               we handle walk-over events and KMS_AreaEvent <AreaEvent:WxH>
               rectangles (the 2x2 wild 金モニニ).  Standing *next to* an event
               must NOT trigger it every frame: the previous adjacency check
               re-ran CE57 (player hurt) continuously after invincibility
               expired. */
            int aw = 0, ah = 0;
            event_area_size(c, &aw, &ah);
            int rx1 = c->tx + (aw > 0 ? aw - 1 : 0);
            int ry1 = c->ty + (ah > 0 ? ah - 1 : 0);
            if (p->tx >= c->tx && p->tx <= rx1 && p->ty >= c->ty && p->ty <= ry1) {
                if (!interp_find_event(player.map_id, c->event_id))
                    trigger_event(i, trig);
            }
        }
    }
    /* YEP_EventProxActivate also wraps Game_Player.checkEventTriggerHere
       after a successful step (updateNonmoving -> startProximityEvent([1,2])).
       This is how map16 縦 (trigger1, <Activation Column: 1>) starts when
       the player steps inside its column; simply standing there or being
       teleported does not.  Fire once per completed step. */
    if (p->moving_done) {
        p->moving_done = 0;
        for (int i = 1; i < n_chars; i++) {
            Char *c = &chars[i];
            if (c->erased) continue;
            MapEvent *ev = NULL;
            for (int j = 0; j < cur_map->nevents; j++)
                if (cur_map->events[j].id == c->event_id) { ev = &cur_map->events[j]; break; }
            if (!ev) continue;
            int tr = ev->page[c->page_index].trigger;
            if (tr != 1 && tr != 2) continue;
            int atype = 0, adist = 0;
            if (!event_activation_range(c, &atype, &adist)) continue;
            if (event_proximity_allows(c, ev)) { trigger_event(i, tr); break; }
        }
    }
}

void mapscene_start_scroll(int dir, f32 dist, f32 speed) {
    flog("SCROLL dir=%d dist=%d speed=%d\n", dir, (int)(dist * fbits(0x42C80000u)), (int)(speed * fbits(0x42C80000u)));
    sc_dir = dir; sc_rest = dist; sc_speed = speed; cam_free = 1;
}
int mapscene_is_scrolling(void) { return sc_rest > 0; }

static void scene_visual_update(void) {
    Char *p = &chars[0];
    /* camera */
    f32 tx = p->px - VIEW_W * 0.5f + TILEF / 2;
    f32 ty = p->py - VIEW_H * 0.5f + TILEF / 2;
    f32 mw = cur_map->w * TILEF, mh = cur_map->h * TILEF;
    if (mw >= VIEW_W) {
        if (tx < 0) tx = 0;
        if (tx > mw - VIEW_W) tx = mw - VIEW_W;
    } else tx = (mw - VIEW_W) / 2;
    if (mh >= VIEW_H) {
        if (ty < 0) ty = 0;
        if (ty > mh - VIEW_H) ty = mh - VIEW_H;
    } else ty = (mh - VIEW_H) / 2;
    if (sc_rest > 0) {
        /* PSP GCC's single-float target miscompiles double literals to huge
          /Inf values (warning: 'floating constant exceeds range of double'),
           which turned cam_x/cam_y into INT_MAX and made the whole map black.
           Do the 2^speed calculation in f32 with fbits constants instead. */
        int isp = (int)sc_speed;
        f32 step;
        if (isp >= 40) {
            step = fbits(0x447A0000u);   /* 1000 px: finish the scroll in one frame */
        } else {
            f32 p2 = fbits(0x3F800000u); /* 1.0 */
            for (int k = 0; k < isp; k++) p2 *= fbits(0x40000000u); /* *2 */
            f32 f = sc_speed - (f32)isp;
            /* 2^f approximation, f in [0,1): exp(f*ln2) Taylor degree 4 */
            f32 p = fbits(0x3C1D94D1u);
            p = p * f + fbits(0x3D63582Au);
            p = p * f + fbits(0x3E75FDF0u);
            p = p * f + fbits(0x3F317218u);
            p = p * f + fbits(0x3F800000u);
            step = (p2 * p) / fbits(0x43800000u) * TILEF; /* /256 tiles */
        }
        if (sc_dir == 2) cam_y += step;
        else if (sc_dir == 4) cam_x -= step;
        else if (sc_dir == 6) cam_x += step;
        else if (sc_dir == 8) cam_y -= step;
        if (mw >= VIEW_W) {
            if (cam_x < 0) cam_x = 0;
            if (cam_x > mw - VIEW_W) cam_x = mw - VIEW_W;
        } else cam_x = (mw - VIEW_W) / 2;
        if (mh >= VIEW_H) {
            if (cam_y < 0) cam_y = 0;
            if (cam_y > mh - VIEW_H) cam_y = mh - VIEW_H;
        } else cam_y = (mh - VIEW_H) / 2;
        sc_rest -= step / TILEF;
        if (sc_rest <= 0) sc_rest = 0;
    } else if (!cam_free) {
        cam_x += (tx - cam_x) * fbits(0x3E4CCCCDu);
        cam_y += (ty - cam_y) * fbits(0x3E4CCCCDu);
    } else if (p->moving) {
        cam_free = 0;
    }
    /* fade */
    if (fade_speed != 0) {
        fade_cur += fade_speed;
        if ((fade_speed > 0 && fade_cur >= fade_target) ||
            (fade_speed < 0 && fade_cur <= fade_target)) {
            fade_cur = fade_target;
            fade_speed = 0;
        }
    }
    set_fade_white(fade_white ? fade_cur : 0);
    if (flash_countdown > 0) {
        flash_countdown--;
        /* MV Game_Screen.updateFlash: alpha_0 *= (d-1)/d each frame. */
        f32 fac = flash_total > 0 ? (f32)flash_countdown / (f32)flash_total : fbits(0x00000000u);
        set_flash(flash_r, flash_g, flash_b, (u8)(flash_a * fac));
        if (flash_countdown == 0) set_flash(0, 0, 0, 0);
    }
    /* screen colour tone (MV command 223) */
    if (tone_dur > 0) {
        tone_elapsed++;
        int t = tone_elapsed >= tone_dur ? tone_dur : tone_elapsed;
        for (int i = 0; i < 4; i++)
            tone_cur[i] = tone_from[i] + (tone_to[i] - tone_from[i]) * t / tone_dur;
        set_tint(tone_cur[0], tone_cur[1], tone_cur[2], tone_cur[3]);
        if (tone_elapsed >= tone_dur) tone_dur = 0;
    }
    if (shake_left > 0) shake_left--;
    if (map_name_on && map_name_timer > 0) {
        map_name_age++;
        map_name_timer--;
        if (map_name_age <= 13) {
            map_name_alpha += 20;
            if (map_name_alpha > 255) map_name_alpha = 255;
            map_name_slide += 2;             /* MapNameExtend moveX=2 */
        } else if (map_name_timer <= 13) {
            map_name_alpha -= 20;            /* fade-out */
            if (map_name_alpha < 0) map_name_alpha = 0;
        }
    } else if (map_name_alpha > 0) {
        map_name_alpha -= 20;
        if (map_name_alpha < 0) map_name_alpha = 0;
    }
    game.playtime++;
    /* weather particles */
    if (weather_type != 0) {
        int want = 40 + weather_power * 12;
        if (want > 120) want = 120;
        while (n_wparts < want) {
            Wp *w = &wparts[n_wparts++];
            w->x = (f32)(rand() % SCREEN_W);
            w->y = (f32)(rand() % SCREEN_H);
            w->vy = fbits(0x40000000u) + (f32)(rand() % 30) / fbits(0x41200000u);
            w->vx = weather_type == 3 ? fbits(0x40000000u) : 0;
        }
        for (int i = 0; i < n_wparts; i++) {
            Wp *w = &wparts[i];
            w->y += w->vy;
            w->x += w->vx;
            if (w->y > SCREEN_H) { w->y = 0; w->x = (f32)(rand() % SCREEN_W); }
            if (w->x > SCREEN_W) w->x = 0;
        }
    } else {
        n_wparts = 0;
    }
    anim_update();
}

void mapscene_update(void) {
    if (!cur_map) return;
    standing_update();
    Char *p = &chars[0];
    int d = input_dir();
    /* PSP controls, aligned to the original keyboard roles:
         Circle   = Z/Space/Enter -> confirm / examine / talk
         Cross    = X/Esc         -> cancel; on the map the item/change screen
         Square   = Shift         -> field attack (CE4 reads Input.isPressed
                                     "shift"); in messages hide/show window.
                                     The original runs with alwaysDash=ON, so
                                     holding Square must NOT speed up walking.
         Triangle / START         -> the menu (same as Cross; no XMB system menu)
         SELECT                   -> key guide (also reachable from Options)
         R (map)  = V             -> warp jewel shortcut (CE33)
       The old build routed Triangle/START/Cross all to the item screen only. */
    if (!interp_any_running() && !msg_busy()) {
        if (input_trigger(PSP_CTRL_CROSS)) {
            menu_open();
            return;
        }
        if (input_trigger(PSP_CTRL_TRIANGLE) || input_trigger(PSP_CTRL_START)) {
            menu_open();
            return;
        }
        if (input_trigger(PSP_CTRL_SELECT)) {
            menu_keyguide_open();
            return;
        }
        if (input_trigger(PSP_CTRL_RTRIGGER) && !p->moving) {
            interp_start_common(33);   /* original V key: warp jewel (CE33) */
            return;
        }
    }
    if (interp_any_running()) {
        interp_update_all();
        /* characters still animate */
        for (int i = 0; i < n_chars; i++) char_anim_update(&chars[i]);
        for (int i = 0; i < n_chars; i++) {
            if (chars[i].erased || chars[i].route_pc >= chars[i].route_n) continue;
            if (chars[i].route_wait_frames > 0) chars[i].route_wait_frames--;
            else if (!chars[i].moving) route_step(&chars[i]);
        }
        scene_visual_update();
        sync_player_pos();
        return;
    }
    /* player movement */
    if (d && !p->moving) {
        p->dir = d;   /* pressing a direction always turns, even if blocked */
        int dx = 0, dy = 0;
        if (d == 2) dy = 1;
        if (d == 4) dx = -1;
        if (d == 6) dx = 1;
        if (d == 8) dy = -1;
        int nx = p->tx + dx, ny = p->ty + dy;
        int oid;
        if (normal_event_at_tile(nx, ny, &oid)) {
            /* blocked by a same-as-character event: only touch triggers (1/2)
               may fire from walking into it; action events need Circle. */
            MapEvent *ev = NULL;
            for (int j = 0; j < cur_map->nevents; j++)
                if (cur_map->events[j].id == chars[oid].event_id) { ev = &cur_map->events[j]; break; }
            if (ev) {
                int trig = ev->page[chars[oid].page_index].trigger;
                if (trig == 1 || trig == 2) {
                    trigger_event(oid, trig);
                }
            }
        } else if (player_walkable(nx, ny, d)) {
            p->speed = 5;   /* original alwaysDash: 8 frames/tile */
            char_move_start(p, d);
            game.steps++;
            enc_steps++;
            /* random encounters */
            if (cur_map->nenc > 0 && enc_steps >= (int)cur_map->enc_step) {
                enc_steps = 0;
                /* weighted pick */
                int total = 0;
                for (int i = 0; i < cur_map->nenc; i++) total += cur_map->enc[i].weight;
                if (total > 0) {
                    int r = rand() % total;
                    int acc = 0;
                    for (int i = 0; i < cur_map->nenc; i++) {
                        acc += cur_map->enc[i].weight;
                        if (r < acc) {
                            /* region check */
                            u8 reg = cur_map->region[ny * cur_map->w + nx];
                            if (reg != 0 && cur_map->enc[i].rs[0] != 0 &&
                                reg != cur_map->enc[i].rs[0] && reg != cur_map->enc[i].rs[1] &&
                                reg != cur_map->enc[i].rs[2]) {
                                continue;
                            }
                            scene_encounter_troop = cur_map->enc[i].troop;
                            break;
                        }
                    }
                }
            }
        }
    }
    /* action button: face + trigger */
    if (input_trigger(PSP_CTRL_CIRCLE) && !p->moving) {
        flog("ACTIONPRESS map=%d pos=%d,%d dir=%d\n", player.map_id, p->tx, p->ty, p->dir);
        int started = 0;
        /* MV first calls checkEventTriggerHere([0]): trigger0 events covering
           the player's own tile with NON-normal priority.  With KMS_AreaEvent
           an event whose <AreaEvent:WxH> covers that tile also counts as
           "here", so priority-0 savepoints (map1 ev62, map2 ev53, ...) start
           before any front event.  Empty events are not started, matching
           Game_Event.start()'s list.length > 1 guard. */
        for (int i = 1; i < n_chars && !started; i++) {
            Char *c = &chars[i];
            if (c->erased || action_event_is_save_hint(c)) continue;
            MapEvent *hev = action_event_for_char(c);
            if (!hev || !action_event_has_commands(c)) continue;
            int htr = hev->page[c->page_index].trigger;
            int hprio = hev->page[c->page_index].prio;
            if (htr != 0 || hprio == 1) continue;
            if (!action_event_covers(c, p->tx, p->ty)) continue;
            trigger_event(i, 0); started = 1;
            flog("ACTIONSTART ev=%d via=here\n", c->event_id);
        }
        if (!started) {
            int dx = 0, dy = 0;
            if (p->dir == 2) dy = 1;
            if (p->dir == 4) dx = -1;
            if (p->dir == 6) dx = 1;
            if (p->dir == 8) dy = -1;
            int nx = p->tx + dx, ny = p->ty + dy;
            /* MV checkEventTriggerThere([0,1,2]) matches only NORMAL-priority
               events.  KMS_AreaEvent's pos() override makes an AreaEvent cover
               the front tile even when the event itself is elsewhere (map7 ev9
               at (15,1) covers the sign front (15,2)).  Hidden save-hint
               markers and empty events never consume Circle. */
            for (int i = 1; i < n_chars && !started; i++) {
                Char *c = &chars[i];
                if (c->erased || action_event_is_save_hint(c)) continue;
                MapEvent *ev = action_event_for_char(c);
                if (!ev || !action_event_has_commands(c)) continue;
                int tr = ev->page[c->page_index].trigger;
                int tprio = ev->page[c->page_index].prio;
                if ((tr != 0 && tr != 1 && tr != 2) || tprio != 1) continue;
                if (!action_event_covers(c, nx, ny)) continue;
                trigger_event(i, tr); started = 1;
                flog("ACTIONSTART ev=%d via=front\n", c->event_id);
            }
            if (!started) {
                /* KMS_AreaEvent: <AreaEvent:WxH> trigger area (event tile = top-left).
                   Also checked when the front tile holds a non-normal-priority event:
                   the shrine savepoint (ev62) sits on the same tile as its own
                   invisible event, which used to skip this branch entirely. */
                for (int i = 1; i < n_chars && !started; i++) {
                    Char *c = &chars[i];
                    if (c->erased || action_event_is_save_hint(c) ||
                        !action_event_has_commands(c)) continue;
                    int aw = 0, ah = 0;
                    event_area_size(c, &aw, &ah);
                    if (aw <= 0 || ah <= 0) continue;
                    if (p->tx < c->tx || p->tx >= c->tx + aw) continue;
                    if (p->ty < c->ty || p->ty >= c->ty + ah) continue;
                    MapEvent *aev = action_event_for_char(c);
                    if (aev) {
                        int tr = aev->page[c->page_index].trigger;
                        if (tr == 0 || tr == 1 || tr == 2) {
                            trigger_event(i, tr); started = 1;
                            flog("ACTIONSTART ev=%d via=area\n", c->event_id);
                        }
                    }
                }
            }
        }
        /* YEP_EventProxActivate: action button also starts any trigger 0..2
           event whose <Activation Square/Radius/Row/Column> contains us. */
        if (!started) {
            for (int i = 1; i < n_chars && !started; i++) {
                Char *c = &chars[i];
                if (c->erased || action_event_is_save_hint(c) ||
                    !action_event_has_commands(c)) continue;
                MapEvent *pev = action_event_for_char(c);
                if (!pev) continue;
                int tr = pev->page[c->page_index].trigger;
                if (tr < 0 || tr > 2) continue;
                int atype = 0, adist = 0;
                if (!event_activation_range(c, &atype, &adist)) continue;
                if (event_proximity_allows(c, pev)) {
                    flog("PROXTRIG ev=%d tr=%d\n", c->event_id, tr);
                    trigger_event(i, tr); started = 1;
                    flog("ACTIONSTART ev=%d via=prox\n", c->event_id);
                }
            }
        }
    }
    /* update chars */
    for (int i = 0; i < n_chars; i++) {
        char_anim_update(&chars[i]);
        if (i == 0) continue;
        if (chars[i].erased) continue;
        /* route */
        if (chars[i].route_pc < chars[i].route_n) {
            if (chars[i].route_wait_frames > 0) {
                chars[i].route_wait_frames--;
            } else if (!chars[i].moving) {
                route_step(&chars[i]);
            }
        } else if (chars[i].route_rep) {
            chars[i].route_pc = 0;
        }
        /* autonomous movement */
        MapEvent *ev = NULL;
        for (int j = 0; j < cur_map->nevents; j++)
            if (cur_map->events[j].id == chars[i].event_id) { ev = &cur_map->events[j]; break; }
        if (ev) update_event_movement(&chars[i], ev);
    }
    /* refresh pages (conditions may have changed) */
    for (int i = 1; i < n_chars; i++) {
        if (!chars[i].erased || chars[i].page_hidden) refresh_char_page(&chars[i]);
    }
    ensure_event_chars();
    /* triggers */
    update_triggers();
    interp_update_all();
    /* transfer? */
    if (scene_transfer_pending) {
        /* handled by scene manager in main */
    }
    if (scene_encounter_troop) {
        int t = scene_encounter_troop;
        scene_encounter_troop = 0;
        battle_start(t, 1, 0);
    }
    scene_visual_update();
    sync_player_pos();
}

/* ------------------------------------------------------------- draw */
static void draw_char_sprite(Char *c) {
    if (c->transparent) return;
    /* whole-pixel sprite origin: 32px character cells are 1:1 pixel art and
       must not sample a neighbouring frame at the cell edge */
    f32 sx = snap_px(c->px - cam_x);
    f32 sy = snap_px(c->py - cam_y);
    f32 jump_off = 0;
    if (c->jumping) {
        f32 t = (f32)c->jump_frame / c->jump_frames;
        jump_off = -sinf(t * fbits(0x40490FD0u)) * TILEF * fbits(0x3F4CCCCDu);
    }
    u8 alpha = (u8)(c->opacity * 255 / 255);
    if (c->tile_id > 0) {
        /* event using tile graphic */
        Tex *t = tex_get(cur_map->atlas[0]);
        if (!t) return;
        /* draw whole cell as tile: tile_id -> atlas cell */
        /* find atlas cell for this tile id: we stored only per-map cells;
           tile events use the map's own tile; approximate with white quad */
        fill_rect(sx, sy, TILEF, TILEF, 255, 255, 255, alpha);
        (void)t;
        return;
    }
    if (!c->char_name || !c->char_name[0]) return;
    char logical[128];
    snprintf(logical, sizeof(logical), "characters/%s", c->char_name);
    Tex *t = tex_get(logical);
    if (!t) return;
    /* MV layout: big character is width/cframes x height/4; standard sheets
       are 4x2 blocks of 3 (or %(n)) frames, with direction rows 0-3 per block. */
    int cf = char_cframes(c->char_name);
    int big = char_is_big(c->char_name);
    int pat = c->pattern;
    if (cf == 3 && pat > 2) pat = 1;   /* sequence 0,1,2,1 -> show column 1 */
    if (pat < 0) pat = 0;
    pat %= cf;
    int rowdir = (c->dir - 2) / 2;
    int col, row;
    if (big) {
        col = pat;
        row = rowdir;
    } else {
        col = (c->char_index % 4) * cf + pat;
        row = (c->char_index / 4) * 4 + rowdir;
    }
    if (col < 0) col = 0;
    if (row < 0) row = 0;
    /* Multi-tile character sheets are split into one texture per cell by
       tools/convert_big_characters.py.  imgidx then has npieces == all cells
       and a cell size above 128px; select the piece by (row, col) instead of
       sampling a sheet grid.  This restores the original 288x224 `$ta` field
       sprites (map7) and YUGE (map14), which used to be shrunk to fit 512. */
    int cell_piece_mode = 0;
    {
        ImgEnt *ie = tex_img_ent(logical);
        int ncols = big ? cf : cf * 4;
        int nrows = big ? 4 : 8;
        if (ie && ie->npieces == ncols * nrows &&
            (ie->cellw > 128 || ie->cellh > 128)) {
            int piece = row * ncols + col;
            if (piece < 0) piece = 0;
            if (piece >= ie->npieces) piece = ie->npieces - 1;
            Tex *pt = tex_get_piece(logical, piece);
            if (!pt) return;
            t = pt;
            col = 0;
            row = 0;
            cell_piece_mode = 1;
        }
    }
    if (!cell_piece_mode) {
        if (t->cols > 0 && col >= t->cols) col = t->cols - 1;
        if (t->rows > 0 && row >= t->rows) row = t->rows - 1;
    }
    f32 cw = t->cellw > 0 ? (f32)t->cellw : fbits(0x42000000u);
    f32 ch = t->cellh > 0 ? (f32)t->cellh : fbits(0x42000000u);
    f32 u0 = col * cw / t->w;
    f32 v0 = row * ch / t->h;
    f32 u1 = u0 + cw / t->w;
    f32 v1 = v0 + ch / t->h;
    /* Sprite_Character anchors at tile centre-bottom (0.5,1), so a 64px
       big character extends 16px to each side and 32px upward. */
    f32 dx = sx + TILEF / 2 - cw / 2;
    f32 dy = sy + TILEF - ch;
    fill_rect(dx + cw / 2 - 8, sy + TILEF - 3, 16, 3, 0, 0, 0, 80);
    draw_quad_tex(t, dx, dy + jump_off, cw, ch, u0, v0, u1, v1, 255, 255, 255, alpha);
    /* balloon */
    if (c->balloon_t > 0 && c->balloon) {
        Tex *bt = tex_get("system/Balloon");
        if (bt) {
            int n = c->balloon - 1;
            int bcol = n % 8, brow = n / 8;
            f32 bcw = fbits(0x42000000u), bch = fbits(0x42000000u);
            if (bt->cols > 0) bcw = (f32)bt->w / bt->cols;
            if (bt->rows > 0) bch = (f32)bt->h / bt->rows;
            draw_quad_tex(bt, dx + cw / 2 - 16, dy - 24 + jump_off, bcw, bch,
                          bcol * bcw / bt->w, brow * bch / bt->h,
                          (bcol + 1) * bcw / bt->w, (brow + 1) * bch / bt->h,
                          255, 255, 255, 255);
        }
    }
}

/* DTextPicture.js: draw the dynamic text picture generated by D_TEXT.
   CE176 shows picture 21 with an empty name at (15,53) in 1024x576 design
   coordinates, waits 200 frames, then slides it out to x=-60.  A 22px
   design font becomes 10.3px at 480x272; its 32px icon becomes 15px. */
static void dtext_draw_picture(const Picture *p, f32 ox, f32 oy) {
    const char *s = dtext_get();
    if (!s || !s[0]) return;
    u8 a = (u8)(p->cop * fbits(0x437F0000u));
    if (a == 0) return;
    const f32 d2s = fbits(0x3EF00000u);          /* 480/1024 = 0.46875 */
    const f32 icon = fbits(0x41700000u);          /* 15.0 px */
    const f32 icon_x = fbits(0x3F700000u);        /* 2 design px */
    /* Draw the objective hint with the native 13.125px strike as well.  The
       legacy 16px atlas (used by old menu/battle scales) bleeds neighbouring
       glyphs into each cell, which made this overlay look doubled at 11px. */
    f32 tscale = fbits(0x3F520000u); /* px per 16px em (13.125/16) */
    f32 x = p->cx + ox, y = p->cy + oy;
    f32 cur = x;
    int i = 0;
    u32 cp;
    while (s[i]) {
        if (s[i] == '\\' && s[i + 1] == 'I') {
            int n = 0, j = i + 2;
            if (s[j] == '[') j++;
            while (s[j] >= '0' && s[j] <= '9') { n = n * 10 + (s[j] - '0'); j++; }
            if (s[j] == ']') j++;
            i = j;
            if (n >= 1) {
                Tex *it = tex_get("system/IconSet");
                if (it) {
                    int ic = n - 1, col = ic % 16, row = ic / 16;
                    draw_quad_tex(it, cur + icon_x, y - d2s, icon, icon,
                                  (f32)col * fbits(0x3D800000u), (f32)row * fbits(0x3D800000u),
                                  (f32)(col + 1) * fbits(0x3D800000u), (f32)(row + 1) * fbits(0x3D800000u),
                                  255, 255, 255, a);
                }
                cur += fbits(0x41870000u);       /* 32+4 design px = 16.875 */
            }
            continue;
        }
        if (s[i] == '\\') {
            char code = s[i + 1];
            i += 2;
            if (code == 'C' || code == 'F' || code == 'M' || code == 'S') {
                while (s[i] && s[i] != ']') i++;
                if (s[i] == ']') i++;
            }
            continue;
        }
        if (s[i] == '\n') { i++; cur = x; y += fbits(0x41780000u); continue; }
        utf8_next(s, &i, &cp);
        if (cp == 0x3000 || cp == 0x00A0) { cur += font_advance(cp) * tscale; continue; }
        char cb[8];
        int k = 0;
        if (cp < 0x80) cb[k++] = (char)cp;
        else if (cp < 0x800) { cb[k++] = (char)(0xC0 | (cp >> 6)); cb[k++] = (char)(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { cb[k++] = (char)(0xE0 | (cp >> 12)); cb[k++] = (char)(0x80 | ((cp >> 6) & 0x3F)); cb[k++] = (char)(0x80 | (cp & 0x3F)); }
        else { cb[k++] = (char)(0xF0 | (cp >> 18)); cb[k++] = (char)(0x80 | ((cp >> 12) & 0x3F)); cb[k++] = (char)(0x80 | ((cp >> 6) & 0x3F)); cb[k++] = (char)(0x80 | (cp & 0x3F)); }
        cb[k] = 0;
        font_draw(cb, cur, y, 255, 255, 255, a, tscale);
        cur += font_advance(cp) * tscale;
    }
}

static int char_sort_cmp(const void *a, const void *b) {
    const Char *ca = *(const Char **)a;
    const Char *cb = *(const Char **)b;
    return ca->ty - cb->ty;
}

void mapscene_draw(void) {
    if (!cur_map) return;
    if (cur_map->id == 4) {
        /* 初期設定 map: keep pure black (no map name/HUD/player sprite).  The
           white fade is applied once map1 is loaded, so no map4 remnant can
           leak through it. */
        gfx_clear(0, 0, 0);
        return;
    }
    f32 shake_ox = 0, shake_oy = 0;
    if (shake_left > 0 && shake_power > 0) {
        shake_ox = ((rand() % 100) / fbits(0x42C80000u) - fbits(0x3F000000u)) * shake_power * 2;
        shake_oy = ((rand() % 100) / fbits(0x42C80000u) - fbits(0x3F000000u)) * shake_power * 2;
    }
    /* The world is rendered in 32px-tile logical space (683x384 = original
       1024x576 framing at 48px tiles -> 21.33x12 tiles) and scaled to the PSP
       screen.  Linear filtering avoids dropping pixels while downscaling;
       exact cell UVs and non-overlapping 32px quads still avoid seams. */
    gfx_set_texfilter(1);
    gfx_clear(0, 0, 0);
    gfx_world_begin(WORLD_SX, WORLD_SY);
    /* parallax (Foreground plugin behaviour: scrolls 1:1 with the map) */
    if (cur_map->parallax && cur_map->parallax[0] && cur_map->pshow) {
        char logical[128];
        snprintf(logical, sizeof(logical), "parallaxes/%s", cur_map->parallax);
        ImgEnt *ie = tex_img_ent(logical);
        if (ie && ie->npieces > 0) {
            /* The last piece of a non-multiple-of-512 parallax was padded to a
               power-of-two canvas.  Draw only its real content rectangle;
               using t->w/t->h here stretched the edge strip (e.g. the right
               side of map5's 1008x672 !honden background). */
            int psw = (int)((f32)ie->mv_w * fbits(0x3F2AAAABu) + fbits(0x3F000000u));
            int psh = (int)((f32)ie->mv_h * fbits(0x3F2AAAABu) + fbits(0x3F000000u));
            for (int k = 0; k < ie->npieces; k++) {
                /* Parallax is chunked into 512x128 strips (see
                   tools/rechunk_parallax_t8.py); the original sources were a
                   512x512 piece grid. */
                int px0 = (int)ie->pc0[k] * 512, py0 = (int)ie->pr0[k] * 128;
                int pw = psw - px0; if (pw > 512) pw = 512;
                int ph = psh - py0; if (ph > 512) ph = 512;
                if (pw <= 0 || ph <= 0) continue;
                /* Load only the pieces that intersect the view.  map16's 30
                   !TOUGE1 pieces are 6.7 MB as T8; loading all of them left
                   <1 MB for font pages, which were then evicted every frame
                   and the HUD gold digits/map name went missing.  Off-screen
                   pieces are now never read (they are LRU'd when scrolled). */
                if (px0 + pw <= (int)cam_x || px0 >= (int)cam_x + VIEW_W) continue;
                if (py0 + ph <= (int)cam_y || py0 >= (int)cam_y + VIEW_H) continue;
                Tex *t = tex_get_piece(logical, k);
                if (!t) continue;
                draw_quad_tex(t, snap_px((f32)px0 - cam_x + shake_ox),
                              snap_px((f32)py0 - cam_y + shake_oy),
                              (f32)pw, (f32)ph, 0, 0,
                              (f32)pw / (f32)t->w, (f32)ph / (f32)t->h,
                              255, 255, 255, 255);
            }
        } else {
            Tex *t = tex_get(logical);
            if (t) {
                draw_quad(t, snap_px(-cam_x + shake_ox), snap_px(-cam_y + shake_oy),
                          (f32)t->w, (f32)t->h, 255, 255, 255, 255);
            }
        }
    }
    /* lower layer */
    int tx0 = (int)(cam_x / TILEF) - 1;
    int ty0 = (int)(cam_y / TILEF) - 1;
    int tx1 = tx0 + VIEW_W / (int)TILEF + 3;
    int ty1 = ty0 + VIEW_H / (int)TILEF + 3;
    if (tx0 < 0) tx0 = 0;
    if (ty0 < 0) ty0 = 0;
    if (tx1 > cur_map->w) tx1 = cur_map->w;
    if (ty1 > cur_map->h) ty1 = cur_map->h;
    int anim = (gfx_frame / 12) % 4;
    Tex *atlas_t[8];
    for (int i = 0; i < 8; i++) atlas_t[i] = NULL;
    for (int i = 0; i < cur_map->natlas && i < 8; i++) atlas_t[i] = tex_get(cur_map->atlas[i]);
    for (int y = ty0; y < ty1; y++) {
        for (int x = tx0; x < tx1; x++) {
            int i = y * cur_map->w + x;
            u16 cell = cur_map->lower[i * 4 + anim];
            if (cell == 0) continue;
            int page = cell / 256;
            int slot = cell % 256;
            Tex *t = page < cur_map->natlas ? atlas_t[page] : NULL;
            if (!t) continue;
            /* exact 32x32 atlas cell: [col/16, (col+1)/16] x [row/16, (row+1)/16].
               No half-texel inset and no 33px overlap: those sampled the
               neighbouring atlas cell and overwrote the next map tile. */
            const f32 inv16 = fbits(0x3D800000u);
            int col = slot & 15;
            int row = slot >> 4;
            f32 u0 = (f32)col * inv16;
            f32 v0 = (f32)row * inv16;
            f32 u1 = u0 + inv16;
            f32 v1 = v0 + inv16;
            draw_quad_tex(t, snap_px((f32)x * TILEF - cam_x + shake_ox),
                          snap_px((f32)y * TILEF - cam_y + shake_oy),
                          TILEF, TILEF, u0, v0, u1, v1, 255, 255, 255, 255);
        }
    }
    /* characters sorted by y */
    {
        Char *order[MAX_CHARS];
        int n = 0;
        for (int i = 0; i < n_chars; i++) {
            if (!chars[i].erased) order[n++] = &chars[i];
        }
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++)
                if (order[j]->ty < order[i]->ty) {
                    Char *tmp = order[i];
                    order[i] = order[j];
                    order[j] = tmp;
                }
        (void)char_sort_cmp;
        for (int i = 0; i < n; i++) {
            Char *c = order[i];
            if (c->px - cam_x < -64 || c->px - cam_x > VIEW_W + 64) continue;
            if (c->py - cam_y < -64 || c->py - cam_y > VIEW_H + 64) continue;
            draw_char_sprite(c);
        }
    }
    /* upper layer (higher tiles) */
    for (int y = ty0; y < ty1; y++) {
        for (int x = tx0; x < tx1; x++) {
            int i = y * cur_map->w + x;
            u16 cell = cur_map->upper[i * 4 + anim];
            if (cell == 0) continue;
            int page = cell / 256;
            int slot = cell % 256;
            Tex *t = page < cur_map->natlas ? atlas_t[page] : NULL;
            if (!t) continue;
            const f32 inv16 = fbits(0x3D800000u);
            int col = slot & 15;
            int row = slot >> 4;
            f32 u0 = (f32)col * inv16;
            f32 v0 = (f32)row * inv16;
            f32 u1 = u0 + inv16;
            f32 v1 = v0 + inv16;
            draw_quad_tex(t, snap_px((f32)x * TILEF - cam_x + shake_ox),
                          snap_px((f32)y * TILEF - cam_y + shake_oy),
                          TILEF, TILEF, u0, v0, u1, v1, 255, 255, 255, 255);
        }
    }
    /* MV effects container: Show Animation cells (map7's burning house
       flames/smoke etc.) draw over characters and the upper tile layer. */
    anim_draw_world(cam_x, cam_y, shake_ox, shake_oy);
    gfx_world_end();
    /* Scaled screen-space art (pictures, standing portraits, window skin,
       message text, HUD) keeps the original linear sampling. */
    gfx_set_texfilter(1);
    /* pictures */
    for (int id = 1; id < 32; id++) {
        Picture *p = &pics[id];
        if (!p->active) continue;
        /* During dialogue the original HUD (hearts, gold) is hidden.
           Do NOT gate on switch 2 here: CE12 turns it back on after the
           opening, when the original HUD is visible again. */
        if (msg_busy() && (strstr(p->name, "Hurt") != NULL || strncmp(p->name, "ul", 2) == 0))
            continue;
        if (p->moving) {
            p->move_frame++;
            f32 t = p->move_frame >= p->move_dur ? fbits(0x3F800000u) : (f32)p->move_frame / p->move_dur;
            p->cx = p->cx + (p->x - p->cx) * t;
            p->cy = p->cy + (p->y - p->cy) * t;
            p->csx = p->csx + (p->sx - p->csx) * t;
            p->csy = p->csy + (p->sy - p->csy) * t;
            p->cop = p->cop + (p->op - p->cop) * t;
            if (p->move_frame >= p->move_dur) p->moving = 0;
        }
        if (p->rot_speed != 0) p->rot += p->rot_speed;
        if (strcmp(p->name, "name") == 0) continue;   /* drawn after standing portraits */
        /* CE176 D_TEXT objective-hint shows picture 21 with an EMPTY name;
           the text comes from the D_TEXT plugin command (DTextPicture.js). */
        if (!p->name[0]) {
            if (id == 21) dtext_draw_picture(p, shake_ox, shake_oy);
            continue;
        }
        char logical[128];
        snprintf(logical, sizeof(logical), "pictures/%s", p->name);
        Tex *t = tex_get(logical);
        if (!t) continue;
        ImgEnt *pie = tex_img_ent(logical);
        f32 pmw = (pie && pie->mv_w > 0) ? (f32)pie->mv_w * fbits(0x3EF00000u) : (f32)t->w;
        f32 pmh = (pie && pie->mv_h > 0) ? (f32)pie->mv_h * fbits(0x3EF00000u) : (f32)t->h;
        f32 dw = pmw * p->csx;
        f32 dh = pmh * p->csy;
        f32 dx = p->origin == 1 ? p->cx - dw / 2 : p->cx;
        f32 dy = p->origin == 1 ? p->cy - dh / 2 : p->cy;
        u8 a = (u8)(p->cop * 255);
        draw_quad_tex(t, dx + shake_ox, dy + shake_oy, dw, dh, 0, 0, 1, 1, 255, 255, 255, a);
    }
    /* weather */
    for (int i = 0; i < n_wparts; i++) {
        Wp *w = &wparts[i];
        if (weather_type == 3) {
            fill_rect(w->x + shake_ox, w->y + shake_oy, 3, 3, 255, 255, 255, 200);
        } else {
            fill_rect(w->x + shake_ox, w->y + shake_oy, 1, 5, 180, 200, 255, 180);
        }
    }
    /* MV draws the screen colour tone over the world and screen pictures
       (including the heart HUD and weather) but below windows/map name. */
    gfx_apply_tint_overlay();
    /* map name */
    standing_draw();
    /* YEP_MessageCore name box is a screen picture which must sit above the
       standing portrait (original screenshots show 狐白 over the big art). */
    for (int id = 1; id < 32; id++) {
        Picture *p = &pics[id];
        if (!p->active || strcmp(p->name, "name") != 0) continue;
        char logical[128];
        snprintf(logical, sizeof(logical), "pictures/%s", p->name);
        Tex *t = tex_get(logical);
        if (!t) continue;
        ImgEnt *pie = tex_img_ent(logical);
        f32 pmw = (pie && pie->mv_w > 0) ? (f32)pie->mv_w * fbits(0x3EF00000u) : (f32)t->w;
        f32 pmh = (pie && pie->mv_h > 0) ? (f32)pie->mv_h * fbits(0x3EF00000u) : (f32)t->h;
        f32 dw = pmw * p->csx;
        f32 dh = pmh * p->csy;
        f32 dx = p->origin == 1 ? p->cx - dw / 2 : p->cx;
        f32 dy = p->origin == 1 ? p->cy - dh / 2 : p->cy;
        u8 a = (u8)(p->cop * 255);
        draw_quad_tex(t, dx + shake_ox, dy + shake_oy, dw, dh, 0, 0, 1, 1, 255, 255, 255, a);
    }
    if (map_name_on && map_name_timer > 0 && map_name_alpha > 0 &&
        cur_map->map_name && cur_map->map_name[0]) {
        /* MapNameExtend: X=700, Y=40, width=360 centred; fade 20/frame,
           sliding +2px/frame (all in 1024x576 space). */
        f32 ms = fbits(0x3F520000u);
        f32 tw = text_width(cur_map->map_name) * ms;
        f32 cx = (f32)(700 + 180) * fbits(0x3EF00000u) + map_name_slide * fbits(0x3EF00000u);
        f32 mx = cx - tw * fbits(0x3F000000u);
        /* MapNameExtend positions the 360px window at Y=40; base
           Window_MapName adds 18px contents padding and a 4px line offset,
           so the glyph top sits at ~62px in 1024-space (matches original
           screenshots: map name below the gold window, not overlapping it). */
        f32 my = (f32)(40 + 18 + 4) * fbits(0x3EF00000u);
        u8 ma = (u8)map_name_alpha;
        font_draw(cur_map->map_name, mx + 1, my + 1, 20, 16, 12, (u8)(ma * 2 / 3), ms);
        font_draw(cur_map->map_name, mx, my, 255, 248, 236, ma, ms);
    }
    /* YEP_MapGoldWindow: Window_Gold at 784,0 240x72, opacity 0 (text only),
       drawn over the "ul" picture bar.  Replicate drawCurrencyValue:
       x=784+6, width=192, value right-aligned to x+158; unit (28px) at x+170. */
    if (!msg_busy()) {
        const f32 gs = fbits(0x3EF00000u);      /* 480/1024 */
        char val[16]; snprintf(val, sizeof(val), "%d", game.gold);
        const char *unit = sys.currency;
        f32 vw = text_width(val) * FONT_SCALE;
        f32 uv = (f32)(784 + 170) * gs;
        f32 vx = (f32)(784 + 164) * gs - vw;
        f32 gy = (f32)18 * gs;
        font_draw(val, vx, gy, 246, 242, 239, 255, FONT_SCALE);
        font_draw(unit, uv, gy, 246, 242, 239, 255, FONT_SCALE);
    }
    /* message */
    msg_draw();
    /* effects */
    gfx_apply_screen_effects(shake_ox, shake_oy);
    gfx_set_texfilter(0);
}
