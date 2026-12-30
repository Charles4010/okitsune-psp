/* game.c - runtime game state + save/load */
#include "game.h"
#include "audio.h"
#include "interp.h"

GameState game;
PlayerPos player;
Map *cur_map = NULL;

/* Map-specific self switches.  The original game keeps these for every map
   in $gameSelfSwitches; the old PSP state only tracked the current map by
   event id, so progress was lost when changing maps or loading a save. */
typedef struct {
    u16 map_id;
    u8 used;
    u8 sw[MAX_SELF_EVENTS][4];
} SelfMapSlot;
static SelfMapSlot self_maps[MAX_SELF_MAPS];

static SelfMapSlot *self_map_find(int map_id, int create) {
    int i, free_i = -1;
    for (i = 0; i < MAX_SELF_MAPS; i++) {
        if (self_maps[i].used && self_maps[i].map_id == (u16)map_id) return &self_maps[i];
        if (!self_maps[i].used && free_i < 0) free_i = i;
    }
    if (create && free_i >= 0 && map_id > 0 && map_id < 65535) {
        memset(&self_maps[free_i], 0, sizeof(self_maps[free_i]));
        self_maps[free_i].used = 1;
        self_maps[free_i].map_id = (u16)map_id;
        return &self_maps[free_i];
    }
    return NULL;
}

void game_clear_state(void) {
    memset(&game, 0, sizeof(game));
    memset(self_maps, 0, sizeof(self_maps));
    player.map_id = 0;
    player.x = player.y = 0;
    player.dir = 2;
}

void game_newgame(void) {
    game_clear_state();
    combat_reset_enemy_damage();
    player.map_id = sys.start_map;
    player.x = sys.start_x;
    player.y = sys.start_y;
    player.dir = 2;
    game.party_n = sys.party_n;
    for (int i = 0; i < game.party_n && i < MAX_PARTY; i++) {
        PartyMember *m = &game.party[i];
        memset(m, 0, sizeof(*m));
        m->actor_id = sys.party[i];
        Actor *a = NULL;
        for (int j = 0; j < n_actors; j++)
            if (actors[j].id == m->actor_id) { a = &actors[j]; break; }
        if (a) {
            m->level = a->init_level;
            snprintf(m->name, sizeof(m->name), "%s", a->name);
            for (int j = 0; j < 5; j++) m->equips[j] = a->equips[j];
        }
        party_apply_params(m);
        m->hp = m->maxhp;
        m->mp = m->maxmp;
        flog("newgame p%d actor=%d class=%d lvl=%d maxhp=%d hp=%d n_class=%d\n", i, m->actor_id, a ? a->class_id : 0, m->level, m->maxhp, m->hp, n_classes);
    }
}

int sw_get(int id) {
    if (id <= 0 || id >= MAX_SWITCHES) return 0;
    return game.switches[id];
}
void sw_set(int id, int val) {
    if (id <= 0 || id >= MAX_SWITCHES) return;
    game.switches[id] = val ? 1 : 0;
}
int var_get(int id) {
    if (id <= 0 || id >= MAX_VARIABLES) return 0;
    return game.variables[id];
}
void var_set(int id, int v) {
    if (id <= 0 || id >= MAX_VARIABLES) return;
    game.variables[id] = v;
}
int selfsw_get(int map_id, int ev_id, char ch) {
    int k = ch - 'A';
    if (k < 0 || k > 3) return 0;
    if (ev_id < 0 || ev_id >= MAX_SELF_EVENTS) return 0;
    SelfMapSlot *s = self_map_find(map_id, 0);
    return s ? s->sw[ev_id][k] : 0;
}
void selfsw_set(int map_id, int ev_id, char ch, int v) {
    int k = ch - 'A';
    if (k < 0 || k > 3) return;
    if (ev_id < 0 || ev_id >= MAX_SELF_EVENTS) return;
    SelfMapSlot *s = self_map_find(map_id, v ? 1 : 0);
    if (s) s->sw[ev_id][k] = v ? 1 : 0;
}
void selfsw_clear_map(int map_id) {
    SelfMapSlot *s = self_map_find(map_id, 0);
    if (s) memset(s, 0, sizeof(*s));
}
void selfsw_clear_all(void) {
    memset(self_maps, 0, sizeof(self_maps));
}

int party_has_actor(int actor_id) {
    for (int i = 0; i < game.party_n; i++)
        if (game.party[i].actor_id == actor_id) return 1;
    return 0;
}
int party_find_actor(int actor_id) {
    for (int i = 0; i < game.party_n; i++)
        if (game.party[i].actor_id == actor_id) return i;
    return -1;
}
void party_add_actor(int actor_id) {
    if (party_has_actor(actor_id) || game.party_n >= MAX_PARTY) return;
    PartyMember *m = &game.party[game.party_n];
    memset(m, 0, sizeof(*m));
    m->actor_id = actor_id;
    Actor *a = NULL;
    for (int j = 0; j < n_actors; j++)
        if (actors[j].id == actor_id) { a = &actors[j]; break; }
    if (a) {
        m->level = a->init_level;
        snprintf(m->name, sizeof(m->name), "%s", a->name);
        for (int j = 0; j < 5; j++) m->equips[j] = a->equips[j];
    }
    party_apply_params(m);
    m->hp = m->maxhp;
    m->mp = m->maxmp;
    game.party_n++;
}
void party_remove_actor(int actor_id) {
    int i = party_find_actor(actor_id);
    if (i < 0) return;
    for (; i < game.party_n - 1; i++)
        game.party[i] = game.party[i + 1];
    game.party_n--;
}

void item_add(int item_id, int n) {
    if (item_id <= 0 || item_id >= MAX_ITEMS) return;
    game.items[item_id] += n;
    if (game.items[item_id] > 99) game.items[item_id] = 99;
}
void item_remove(int item_id, int n) {
    if (item_id <= 0 || item_id >= MAX_ITEMS) return;
    game.items[item_id] -= n;
    if (game.items[item_id] < 0) game.items[item_id] = 0;
}
int item_count(int item_id) {
    if (item_id <= 0 || item_id >= MAX_ITEMS) return 0;
    return game.items[item_id];
}
void weapon_add(int id, int n) {
    if (id > 0 && id < 64) game.weapons_cnt[id] += n;
}
int weapon_count(int id) { return id > 0 && id < 64 ? game.weapons_cnt[id] : 0; }
void armor_add(int id, int n) {
    if (id > 0 && id < 64) game.armors_cnt[id] += n;
}
int armor_count(int id) { return id > 0 && id < 64 ? game.armors_cnt[id] : 0; }

/* ---------------------------------------------------------------- params */
u16 actor_param_at(int actor_id, int param, int level) {
    for (int i = 0; i < n_actors; i++) {
        if (actors[i].id != actor_id) continue;
        u16 cid = actors[i].class_id;
        for (int j = 0; j < n_classes; j++) {
            if (classes[j].id == cid) {
                int lv = level < 1 ? 1 : (level > 99 ? 99 : level);
                return classes[j].params[param][lv > 99 ? 99 : lv];   /* MV: params[paramId][level] */
            }
        }
    }
    return 1;
}

void party_apply_params(PartyMember *m) {
    if (m->level < 1) m->level = 1;
    m->maxhp = actor_param_at(m->actor_id, 0, m->level);
    m->maxmp = actor_param_at(m->actor_id, 1, m->level);
    m->atk = actor_param_at(m->actor_id, 2, m->level);
    m->def = actor_param_at(m->actor_id, 3, m->level);
    m->mat = actor_param_at(m->actor_id, 4, m->level);
    m->mdf = actor_param_at(m->actor_id, 5, m->level);
    m->agi = actor_param_at(m->actor_id, 6, m->level);
    m->luk = actor_param_at(m->actor_id, 7, m->level);
    /* command 317 permanent param bonuses (Game_Actor._paramPlus) */
    {
        int pi = (int)(m - game.party);
        if (pi >= 0 && pi < MAX_PARTY) {
            m->maxhp = (u16)((int)m->maxhp + game.param_plus[pi][0] < 1 ? 1
                             : (int)m->maxhp + game.param_plus[pi][0]);
            m->maxmp = (u16)((int)m->maxmp + game.param_plus[pi][1] < 0 ? 0
                             : (int)m->maxmp + game.param_plus[pi][1]);
            m->atk += game.param_plus[pi][2];
            m->def += game.param_plus[pi][3];
            m->mat += game.param_plus[pi][4];
            m->mdf += game.param_plus[pi][5];
            m->agi += game.param_plus[pi][6];
            m->luk += game.param_plus[pi][7];
        }
    }
    /* equipment bonus */
    for (int i = 0; i < 5; i++) {
        int wid = m->equips[i];
        if (i == 0 && wid > 0 && wid < 64) {
            m->atk += weapons[wid - 1].params[2];
            m->def += weapons[wid - 1].params[3];
            m->mat += weapons[wid - 1].params[4];
            m->mdf += weapons[wid - 1].params[5];
            m->agi += weapons[wid - 1].params[6];
            m->luk += weapons[wid - 1].params[7];
        } else if (i > 0 && wid > 0 && wid < 64) {
            m->def += armors[wid - 1].params[3];
            m->mat += armors[wid - 1].params[4];
            m->mdf += armors[wid - 1].params[5];
            m->agi += armors[wid - 1].params[6];
            m->luk += armors[wid - 1].params[7];
        }
    }
    if (m->hp > m->maxhp) m->hp = m->maxhp;
    if (m->mp > m->maxmp) m->mp = m->maxmp;
}

u16 party_level_speed(PartyMember *m) {
    (void)m;
    return 4;
}

/* ---------------------------------------------------------------- save */
int save_game(int slot) {
    if (slot < 0 || slot > 99) return -1;
    sceIoMkdir("ms0:/PSP/GAME/OKITSUNE", 0777);
    sceIoMkdir(g_save_path, 0777);
    char path[256];
    snprintf(path, sizeof(path), "%ssave%02d.bin", g_save_path, slot);
    int fd = ok_io_open(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return -1;
    /* header */
    u32 magic = 0x4b41534f; /* 'OKSA' */
    sceIoWrite(fd, &magic, 4);
    u16 ver = 3;
    sceIoWrite(fd, &ver, 2);
    sceIoWrite(fd, &player, sizeof(player));
    sceIoWrite(fd, game.switches, sizeof(game.switches));
    sceIoWrite(fd, game.variables, sizeof(game.variables));
    sceIoWrite(fd, &game.gold, 4);
    sceIoWrite(fd, &game.party_n, 4);
    sceIoWrite(fd, game.party, sizeof(PartyMember) * MAX_PARTY);
    sceIoWrite(fd, game.items, sizeof(game.items));
    sceIoWrite(fd, game.weapons_cnt, sizeof(game.weapons_cnt));
    sceIoWrite(fd, game.armors_cnt, sizeof(game.armors_cnt));
    sceIoWrite(fd, &game.steps, 4);
    sceIoWrite(fd, &game.playtime, 4);
    /* v2 extension: map-keyed self switches (only maps with data) */
    {
        u16 count = 0;
        int i, ax, ay;
        for (i = 0; i < MAX_SELF_MAPS; i++) {
            if (!self_maps[i].used) continue;
            int any = 0;
            for (ay = 0; ay < MAX_SELF_EVENTS && !any; ay++)
                for (ax = 0; ax < 4; ax++) if (self_maps[i].sw[ay][ax]) { any = 1; break; }
            if (any) count++;
        }
        sceIoWrite(fd, &count, 2);
        for (i = 0; i < MAX_SELF_MAPS; i++) {
            if (!self_maps[i].used) continue;
            int any = 0;
            for (ay = 0; ay < MAX_SELF_EVENTS && !any; ay++)
                for (ax = 0; ax < 4; ax++) if (self_maps[i].sw[ay][ax]) { any = 1; break; }
            if (!any) continue;
            sceIoWrite(fd, &self_maps[i].map_id, 2);
            sceIoWrite(fd, self_maps[i].sw, sizeof(self_maps[i].sw));
        }
    }
    /* v3 extension: command 317 parameter bonuses (v2 saves default to 0) */
    sceIoWrite(fd, game.param_plus, sizeof(game.param_plus));
    sceIoClose(fd);
    return 0;
}

int save_exists(int slot) {
    if (slot < 0 || slot > 99) return 0;
    char path[256];
    snprintf(path, sizeof(path), "%ssave%02d.bin", g_save_path, slot);
    int fd = ok_io_open(path, PSP_O_RDONLY, 0777);
    if (fd < 0) return 0;
    sceIoClose(fd);
    return 1;
}

int load_game(int slot) {
    if (slot < 0 || slot > 99) return -1;
    char path[256];
    snprintf(path, sizeof(path), "%ssave%02d.bin", g_save_path, slot);
    int fd = ok_io_open(path, PSP_O_RDONLY, 0777);
    if (fd < 0) return -1;
    u32 magic = 0;
    sceIoRead(fd, &magic, 4);
    if (magic != 0x4b41534f) { sceIoClose(fd); return -1; }
    u16 ver;
    sceIoRead(fd, &ver, 2);
    game_clear_state();
    sceIoRead(fd, &player, sizeof(player));
    sceIoRead(fd, game.switches, sizeof(game.switches));
    sceIoRead(fd, game.variables, sizeof(game.variables));
    sceIoRead(fd, &game.gold, 4);
    sceIoRead(fd, &game.party_n, 4);
    if (game.party_n > MAX_PARTY) game.party_n = MAX_PARTY;
    sceIoRead(fd, game.party, sizeof(PartyMember) * MAX_PARTY);
    sceIoRead(fd, game.items, sizeof(game.items));
    sceIoRead(fd, game.weapons_cnt, sizeof(game.weapons_cnt));
    sceIoRead(fd, game.armors_cnt, sizeof(game.armors_cnt));
    sceIoRead(fd, &game.steps, 4);
    sceIoRead(fd, &game.playtime, 4);
    if (ver >= 2) {
        u16 count = 0;
        if (sceIoRead(fd, &count, 2) == 2) {
            int i;
            if (count > MAX_SELF_MAPS) count = MAX_SELF_MAPS;
            for (i = 0; i < count; i++) {
                u16 map_id = 0;
                if (sceIoRead(fd, &map_id, 2) != 2) break;
                SelfMapSlot *s = self_map_find(map_id, 1);
                if (s) {
                    sceIoRead(fd, s->sw, sizeof(s->sw));
                } else {
                    u8 tmp[MAX_SELF_EVENTS * 4];
                    sceIoRead(fd, tmp, sizeof(tmp));
                }
            }
        }
    }
    if (ver >= 3) {
        sceIoRead(fd, game.param_plus, sizeof(game.param_plus));
    }
    combat_reset_enemy_damage();
    sceIoClose(fd);
    return 0;
}
