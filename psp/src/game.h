/* game.h - runtime game state */
#ifndef OK_GAME_H
#define OK_GAME_H
#include "common.h"
#include "data.h"

typedef struct {
    u16 map_id, x, y;
    u8 dir;            /* 2 down, 4 left, 6 right, 8 up */
} PlayerPos;

typedef struct {
    u16 actor_id;
    u16 level;
    u32 exp;
    u16 hp, mp;
    u16 maxhp, maxmp;
    u16 atk, def, mat, mdf, agi, luk;
    u16 equips[5];
    u8 states[16];
    u16 learned[64];
    int nlearned;
    char name[64];
} PartyMember;

typedef struct {
    u8 switches[MAX_SWITCHES];
    int variables[MAX_VARIABLES];
    int gold;
    PartyMember party[MAX_PARTY];
    int party_n;
    u16 items[MAX_ITEMS];       /* count by item index */
    u16 weapons_cnt[64], armors_cnt[64];
    int steps;
    int playtime;               /* frames / 60 */
    /* MV Game_Actor._paramPlus: per-actor permanent parameter bonuses added
       by command 317 (Change Parameter).  Indexed by party slot; saved as a
       v3 extension so v2 saves stay loadable. */
    s16 param_plus[MAX_PARTY][8];
} GameState;

extern GameState game;
extern PlayerPos player;
extern Map *cur_map;

void game_newgame(void);
void game_clear_state(void);

int sw_get(int id);
void sw_set(int id, int val);
int var_get(int id);
void var_set(int id, int v);
int selfsw_get(int map_id, int ev_id, char ch);
void selfsw_set(int map_id, int ev_id, char ch, int v);
void selfsw_clear_map(int map_id);
void selfsw_clear_all(void);

int party_has_actor(int actor_id);
void party_add_actor(int actor_id);
void party_remove_actor(int actor_id);
int party_find_actor(int actor_id);

void item_add(int item_id, int n);
void item_remove(int item_id, int n);
int item_count(int item_id);
void weapon_add(int id, int n);
int weapon_count(int id);
void armor_add(int id, int n);
int armor_count(int id);

/* actor param helpers */
u16 actor_param_at(int actor_id, int param, int level);  /* param 0..7 */
void party_apply_params(PartyMember *m);
u16 party_level_speed(PartyMember *m);

int save_game(int slot);
int load_game(int slot);
int save_exists(int slot);

#endif
