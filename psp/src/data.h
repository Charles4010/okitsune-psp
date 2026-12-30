/* data.h - binary data readers matching tools/compile_data.py output */
#ifndef OK_DATA_H
#define OK_DATA_H
#include "common.h"

/* ---- event command params (tagged) ---- */
typedef struct Param Param;
struct Param {
    u8 t;            /* 0 int, 1 float, 2 bool, 3 str, 4 array, 5 null, 6 dict */
    int i;
    f32 f;
    char *s;
    Param **arr;
    char **keys;     /* dict keys (parallel to arr) */
    int n;
};

typedef struct {
    u16 code;
    u8 indent;
    u8 nparams;
    Param *params;
} Cmd;

/* ---- database ---- */
typedef struct {
    u16 id;
    char *name, *nickname;
    u16 class_id, init_level, max_level;
    u16 equips[5];
    char *char_name, *face_name;
    u8 char_index, face_index;
    char *profile;
} Actor;

typedef struct {
    u16 id;
    char *name;
    u16 params[8][99];      /* level 1..99 */
    u16 nlearn;
    struct { u16 level, skill; } learn[64];
    u16 exp_params[4];
} Class;

typedef struct {
    u16 id;
    char *name, *desc;
    u16 icon, mp_cost, tp_cost;
    u8 scope, stype, occasion;
    u8 dmg_type, dmg_element, dmg_var, dmg_crit;
    char *formula;
    u16 neff;
    struct { u16 code, data; f32 v1, v2; } eff[16];
} Skill;

typedef struct {
    u16 id;
    char *name, *desc;
    u16 icon;
    u32 price;
    u8 consumable, occasion, scope;
    u8 itype;
    u8 dmg_type, dmg_element, dmg_var, dmg_crit;
    char *formula;
    u16 neff;
    struct { u16 code, data; f32 v1, v2; } eff[16];
} Item;

typedef struct {
    u16 id;
    char *name, *desc;
    u16 icon, etype;
    u32 price;
    s16 params[8];
} Equip;

typedef struct {
    u16 id;
    char *name, *battler;
    u8 hue;
    u32 params[8];
    u32 exp, gold;
    u8 ndrop;
    struct { u8 kind; u16 id; u8 denom; } drops[8];
    u8 nactions;
    struct { u16 skill; u8 rating; u8 ctype; f32 c1, c2; } actions[8];
} Enemy;

typedef struct {
    u16 id;
    char *name;
    u8 nmembers;
    struct { u16 enemy; u16 x, y; u8 hidden; } members[8];
    u8 npages;
    struct {
        u8 turn_end, turn_valid, enemy_valid, actor_valid, switch_valid;
        u16 turn_a, turn_b, enemy_idx, actor_id, switch_id;
        u8 enemy_hp, actor_hp, span;
        Cmd *list;
        int nlist;
    } pages[8];
} Troop;

typedef struct {
    u16 id;
    char *name;
    u16 icon;
    u8 restriction, priority, removal, autoremoval, minturns, maxturns;
    char *msg[4];
} State;

typedef struct {
    u16 id;
    char *name;
    u8 trigger;
    u16 switch_id;
    Cmd *list;
    int nlist;
} CommonEvent;

/* ---- map ---- */
typedef struct {
    u16 id;
    char *name;
    u8 tgt;      /* target.bin: bit0 [対象者], bit1 [非対象者] (field combat) */
    u16 x, y;
    u8 npages;
    struct {
        char *char_name;
        u8 char_index;
        u16 tile_id;
        u8 c_sw1, c_sw2, c_var, c_self, c_item, c_actor;
        u16 c_sw1id, c_sw2id, c_varid, c_varval, c_itemid, c_actorid;
        u8 trigger, dirfix, through, movetype, movespeed, movefreq, prio,
           stepanim, walkanim;
        /* page.image.direction / pattern, loaded from mapimg.bin (OKMI).
           These select the initial character-sheet row/column; some sheets
           use different rows for different "characters" (e.g. $HUTON, $5). */
        u8 img_dir, img_pat;
        Cmd *route;
        int nroute;
        u8 r_repeat, r_skip, r_wait;
        u8 tile_pass;
        Cmd *list;
        int nlist;
    } page[32];
} MapEvent;

typedef struct {
    u16 id;
    u16 w, h;
    u8 scroll;
    char *map_name;
    char *parallax;
    u8 pshow;
    s16 psx, psy;
    u8 ploopx, ploopy;
    char bgm_name[64], bgs_name[64];
    u8 bgm_vol, bgs_vol;
    u16 bgm_pitch, bgs_pitch;
    s8 bgm_pan, bgs_pan;
    u32 enc_step;
    u16 nenc;
    struct { u16 troop, weight; u8 rs[3]; } enc[16];
    u16 natlas;
    char atlas[8][64];
    u16 *lower;     /* w*h*4 */
    u16 *upper;     /* w*h*4 */
    u8 *pass;
    u8 *special;
    u8 *region;
    MapEvent *events;
    int nevents;
} Map;

/* ---- system ---- */
typedef struct {
    char *game_title, *currency;
    u16 start_map, start_x, start_y;
    u16 max_sw, max_var;
    char *title1;
    char tb_name[64];
    s8 tb_pan;
    u16 tb_pitch;
    u8 tb_vol;
    struct { char name[64]; s8 pan; u16 pitch; u8 vol; } sounds[24];
    char *elements[10];
    char *basic[10], *params[10], *commands[30];
    struct { char *k, *v; } msgs[64];
    int nmsgs;
    u8 menu_cmds[6];
    i8 win_tone[4];
    char battleback1[64], battleback2[64];
    u8 party_n;
    u16 party[MAX_PARTY];
} Sys;

/* ---- loaded data ---- */
extern Sys sys;
extern Actor actors[MAX_ACTORS];
extern int n_actors;
extern Class classes[MAX_CLASSES];
extern int n_classes;
extern Skill skills[MAX_SKILLS];
extern int n_skills;
extern Item items[MAX_ITEMS];
extern int n_items;
extern Equip weapons[64];
extern int n_weapons;
extern Equip armors[64];
extern int n_armors;
extern Enemy enemies[MAX_ENEMIES];
extern int n_enemies;
extern Troop troops[MAX_TROOPS];
extern int n_troops;
extern State states[MAX_STATES];
extern int n_states;
extern CommonEvent commons[MAX_COMMON];
extern int n_commons;

void data_init(void);
Map *map_load(int id);
void map_free(Map *m);
const char *term_msg(const char *key);
const char *term_command(int i);
const char *term_basic(int i);
const char *term_param(int i);

int param_int(const Param *p, int def);
f32 param_float(const Param *p, f32 def);
const char *param_str(const Param *p);
Param *param_arr(const Param *p);
Param *param_item(const Param *p, int i);
const char *param_dict_get(const Param *p, const char *key);
Param *param_dict_getp(const Param *p, const char *key);

#endif
