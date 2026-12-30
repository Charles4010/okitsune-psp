/* data.c - binary readers for sys.bin / db.bin / common.bin / map.bin */
#include "data.h"

Sys sys;
Actor actors[MAX_ACTORS]; int n_actors = 0;
Class classes[MAX_CLASSES]; int n_classes = 0;
Skill skills[MAX_SKILLS]; int n_skills = 0;
Item items[MAX_ITEMS]; int n_items = 0;
Equip weapons[64]; int n_weapons = 0;
Equip armors[64]; int n_armors = 0;
Enemy enemies[MAX_ENEMIES]; int n_enemies = 0;
Troop troops[MAX_TROOPS]; int n_troops = 0;
State states[MAX_STATES]; int n_states = 0;
CommonEvent commons[MAX_COMMON]; int n_commons = 0;

static u8 *file_slurp(const char *path, u32 *sz) {
    int fd = ok_io_open(path, PSP_O_RDONLY, 0777);
    if (fd < 0) return NULL;
    u32 s = sceIoLseek32(fd, 0, PSP_SEEK_END);
    sceIoLseek32(fd, 0, PSP_SEEK_SET);
    u8 *b = xmalloc(s + 4);
    if (sceIoRead(fd, b, s) != (int)s) { sceIoClose(fd); free(b); return NULL; }
    sceIoClose(fd);
    *sz = s;
    return b;
}

/* ------------------------------------------------------------------ reader */
typedef struct {
    const u8 *p;
    u32 sz, pos;
} R;

static u8 r_u8(R *r) { return r->p[r->pos++]; }
static u16 r_u16(R *r) { u16 v = rd16(r->p + r->pos); r->pos += 2; return v; }
static u32 r_u32(R *r) { u32 v = rd32(r->p + r->pos); r->pos += 4; return v; }
static s8 r_s8(R *r) { return (s8)r_u8(r); }
static s16 r_s16(R *r) { u16 v = r_u16(r); return (s16)v; }
static f32 r_f32(R *r) { f32 v = rdf32(r->p + r->pos); r->pos += 4; return v; }
static u32 r_varint(R *r) {
    u32 v = 0, sh = 0;
    u8 b;
    do {
        b = r_u8(r);
        v |= (u32)(b & 0x7f) << sh;
        sh += 7;
    } while (b & 0x80);
    return v;
}
static char *r_str(R *r) {
    u32 n = r_u32(r);
    if (n > 100000u) flog("r_str BIG n=%u pos=%u\n", n, (unsigned)r->pos);
    char *s = xmalloc(n + 1);
    memcpy(s, r->p + r->pos, n);
    s[n] = 0;
    r->pos += n;
    return s;
}

static Param *r_param(R *r) {
    Param *p = xcalloc(sizeof(Param));
    p->t = r_u8(r);
    switch (p->t) {
    case 0: p->i = (int)r_varint(r); break;
    case 1: p->f = r_f32(r); break;
    case 2: p->i = r_u8(r); break;
    case 3: p->s = r_str(r); break;
    case 4:
        p->n = r_u32(r);
        p->arr = xcalloc(sizeof(Param *) * (p->n ? p->n : 1));
        for (int i = 0; i < p->n; i++) p->arr[i] = r_param(r);
        break;
    case 5: break;
    case 6:
        p->n = r_u32(r);
        p->arr = xcalloc(sizeof(Param *) * (p->n ? p->n : 1));
        p->keys = xcalloc(sizeof(char *) * (p->n ? p->n : 1));
        for (int i = 0; i < p->n; i++) {
            p->keys[i] = r_str(r);
            p->arr[i] = r_param(r);
        }
        break;
    }
    return p;
}

static void r_list(R *r, Cmd **out, int *nout) {
    u32 n = r_u32(r);
    *out = xcalloc(sizeof(Cmd) * (n ? n : 1));
    *nout = n;
    for (u32 i = 0; i < n; i++) {
        Cmd *c = &(*out)[i];
        c->code = r_u16(r);
        c->indent = r_u8(r);
        c->nparams = r_u8(r);
        c->params = xcalloc(sizeof(Param) * (c->nparams ? c->nparams : 1));
        for (int j = 0; j < c->nparams; j++) {
            Param *tmp = r_param(r);
            c->params[j] = *tmp;
            free(tmp);   /* shallow wrapper only; nested data now owned by the copy */
        }
    }
}

static void r_route(R *r, Cmd **out, int *nout, u8 *rep, u8 *skip, u8 *wait) {
    u32 n = r_u32(r);
    *out = xcalloc(sizeof(Cmd) * (n ? n : 1));
    *nout = n;
    for (u32 i = 0; i < n; i++) {
        Cmd *c = &(*out)[i];
        c->code = r_u16(r);
        c->indent = 0;
        c->nparams = r_u8(r);
        c->params = xcalloc(sizeof(Param) * (c->nparams ? c->nparams : 1));
        for (int j = 0; j < c->nparams; j++) {
            Param *tmp = r_param(r);
            c->params[j] = *tmp;
            free(tmp);
        }
    }
    *rep = r_u8(r); *skip = r_u8(r); *wait = r_u8(r);
}

/* ------------------------------------------------------------------ sys */
static void read_sys(void) {
    u32 sz;
    char path[256];
    snprintf(path, sizeof(path), "%ssys.bin", g_data_path);
    u8 *b = file_slurp(path, &sz);
    if (!b) return;
    R r = { b, sz, 5 };
    sys.game_title = r_str(&r);
    sys.currency = r_str(&r);
    sys.start_map = r_u16(&r); sys.start_x = r_u16(&r); sys.start_y = r_u16(&r);
    sys.max_sw = r_u16(&r); sys.max_var = r_u16(&r);
    sys.title1 = r_str(&r);
    char *tn = r_str(&r);
    snprintf(sys.tb_name, sizeof(sys.tb_name), "%s", tn);
    free(tn);
    sys.tb_pan = r_s8(&r); sys.tb_pitch = r_u16(&r); sys.tb_vol = r_u8(&r);
    for (int i = 0; i < 24; i++) {
        char *s = r_str(&r);
        snprintf(sys.sounds[i].name, sizeof(sys.sounds[i].name), "%s", s);
        free(s);
        sys.sounds[i].pan = r_s8(&r);
        sys.sounds[i].pitch = r_u16(&r);
        sys.sounds[i].vol = r_u8(&r);
    }
    for (int i = 0; i < 10; i++) sys.elements[i] = r_str(&r);
    for (int i = 0; i < 10; i++) sys.basic[i] = r_str(&r);
    for (int i = 0; i < 10; i++) sys.params[i] = r_str(&r);
    for (int i = 0; i < 30; i++) sys.commands[i] = r_str(&r);
    sys.nmsgs = r_u16(&r);
    for (int i = 0; i < sys.nmsgs && i < 64; i++) {
        sys.msgs[i].k = r_str(&r);
        sys.msgs[i].v = r_str(&r);
    }
    for (int i = 0; i < 6; i++) sys.menu_cmds[i] = r_u8(&r);
    for (int i = 0; i < 4; i++) sys.win_tone[i] = r_s8(&r);
    char *bb = r_str(&r);
    snprintf(sys.battleback1, sizeof(sys.battleback1), "%s", bb);
    free(bb);
    bb = r_str(&r);
    snprintf(sys.battleback2, sizeof(sys.battleback2), "%s", bb);
    free(bb);
    sys.party_n = r_u8(&r);
    for (int i = 0; i < sys.party_n && i < MAX_PARTY; i++)
        sys.party[i] = r_u16(&r);
    free(b);
}

/* ------------------------------------------------------------------ db */
static void read_db(void) {
    u32 sz;
    char path[256];
    snprintf(path, sizeof(path), "%sdb.bin", g_data_path);
    u8 *b = file_slurp(path, &sz);
    if (!b) return;
    R r = { b, sz, 5 };
    n_actors = r_u16(&r);
    for (int i = 0; i < n_actors && i < MAX_ACTORS; i++) {
        Actor *a = &actors[i];
        a->id = r_u16(&r); a->name = r_str(&r); a->nickname = r_str(&r);
        a->class_id = r_u16(&r); a->init_level = r_u16(&r); a->max_level = r_u16(&r);
        for (int j = 0; j < 5; j++) a->equips[j] = r_u16(&r);
        a->char_name = r_str(&r); a->char_index = r_u8(&r);
        a->face_name = r_str(&r); a->face_index = r_u8(&r);
        a->profile = r_str(&r);
    }
    n_classes = r_u16(&r);
    for (int i = 0; i < n_classes && i < MAX_CLASSES; i++) {
        Class *c = &classes[i];
        c->id = r_u16(&r); c->name = r_str(&r);
        for (int pi = 0; pi < 8; pi++)
            for (int lv = 0; lv < 99; lv++)
                c->params[pi][lv] = r_u16(&r);
        c->nlearn = r_u16(&r);
        for (int j = 0; j < c->nlearn && j < 64; j++) {
            c->learn[j].level = r_u16(&r);
            c->learn[j].skill = r_u16(&r);
        }
        for (int j = 0; j < 4; j++) c->exp_params[j] = r_u16(&r);
    }
    n_skills = r_u16(&r);
    for (int i = 0; i < n_skills && i < MAX_SKILLS; i++) {
        Skill *s = &skills[i];
        s->id = r_u16(&r); s->name = r_str(&r); s->icon = r_u16(&r); s->desc = r_str(&r);
        s->mp_cost = r_u16(&r); s->tp_cost = r_u16(&r); s->scope = r_u8(&r); s->stype = r_u8(&r);
        s->dmg_type = r_u8(&r); s->dmg_element = r_u8(&r); s->formula = r_str(&r);
        s->dmg_var = r_u8(&r); s->dmg_crit = r_u8(&r);
        s->neff = r_u16(&r);
        for (int j = 0; j < s->neff && j < 16; j++) {
            s->eff[j].code = r_u16(&r); s->eff[j].data = r_u16(&r);
            s->eff[j].v1 = r_f32(&r); s->eff[j].v2 = r_f32(&r);
        }
    }
    n_items = r_u16(&r);
    for (int i = 0; i < n_items && i < MAX_ITEMS; i++) {
        Item *it = &items[i];
        it->id = r_u16(&r); it->name = r_str(&r); it->icon = r_u16(&r); it->desc = r_str(&r);
        it->price = r_u32(&r); it->consumable = r_u8(&r); it->occasion = r_u8(&r); it->scope = r_u8(&r);
        it->itype = r_u8(&r);
        it->dmg_type = r_u8(&r); it->dmg_element = r_u8(&r); it->formula = r_str(&r);
        it->dmg_var = r_u8(&r); it->dmg_crit = r_u8(&r);
        it->neff = r_u16(&r);
        for (int j = 0; j < it->neff && j < 16; j++) {
            it->eff[j].code = r_u16(&r); it->eff[j].data = r_u16(&r);
            it->eff[j].v1 = r_f32(&r); it->eff[j].v2 = r_f32(&r);
        }
    }
    n_weapons = r_u16(&r);
    for (int i = 0; i < n_weapons && i < 64; i++) {
        Equip *e = &weapons[i];
        e->id = r_u16(&r); e->name = r_str(&r); e->icon = r_u16(&r); e->desc = r_str(&r);
        e->price = r_u32(&r); e->etype = r_u16(&r);
        for (int j = 0; j < 8; j++) e->params[j] = r_s16(&r);
        u16 nt = r_u16(&r);
        for (int j = 0; j < nt && j < 16; j++) { r_u16(&r); r_u16(&r); r_f32(&r); }
    }
    n_armors = r_u16(&r);
    for (int i = 0; i < n_armors && i < 64; i++) {
        Equip *e = &armors[i];
        e->id = r_u16(&r); e->name = r_str(&r); e->icon = r_u16(&r); e->desc = r_str(&r);
        e->price = r_u32(&r); e->etype = r_u16(&r);
        for (int j = 0; j < 8; j++) e->params[j] = r_s16(&r);
        u16 nt = r_u16(&r);
        for (int j = 0; j < nt && j < 16; j++) { r_u16(&r); r_u16(&r); r_f32(&r); }
    }
    n_enemies = r_u16(&r);
    for (int i = 0; i < n_enemies && i < MAX_ENEMIES; i++) {
        Enemy *e = &enemies[i];
        e->id = r_u16(&r); e->name = r_str(&r); e->battler = r_str(&r); e->hue = r_u8(&r);
        for (int j = 0; j < 8; j++) e->params[j] = r_u32(&r);
        e->exp = r_u32(&r); e->gold = r_u32(&r);
        e->ndrop = r_u8(&r);
        for (int j = 0; j < e->ndrop && j < 8; j++) {
            e->drops[j].kind = r_u8(&r); e->drops[j].id = r_u16(&r); e->drops[j].denom = r_u8(&r);
        }
        e->nactions = r_u8(&r);
        for (int j = 0; j < e->nactions && j < 8; j++) {
            e->actions[j].skill = r_u16(&r); e->actions[j].rating = r_u8(&r);
            e->actions[j].ctype = r_u8(&r); e->actions[j].c1 = r_f32(&r); e->actions[j].c2 = r_f32(&r);
        }
    }
    n_troops = r_u16(&r);
    for (int i = 0; i < n_troops && i < MAX_TROOPS; i++) {
        Troop *t = &troops[i];
        t->id = r_u16(&r); t->name = r_str(&r);
        t->nmembers = r_u8(&r);
        for (int j = 0; j < t->nmembers && j < 8; j++) {
            t->members[j].enemy = r_u16(&r);
            t->members[j].x = r_u16(&r);
            t->members[j].y = r_u16(&r);
            t->members[j].hidden = r_u8(&r);
        }
        t->npages = r_u8(&r);
        for (int j = 0; j < t->npages && j < 8; j++) {
            t->pages[j].turn_end = r_u8(&r);
            t->pages[j].turn_valid = r_u8(&r);
            t->pages[j].turn_a = r_u16(&r);
            t->pages[j].turn_b = r_u16(&r);
            t->pages[j].enemy_valid = r_u8(&r);
            t->pages[j].enemy_idx = r_u16(&r);
            t->pages[j].enemy_hp = r_u8(&r);
            t->pages[j].actor_valid = r_u8(&r);
            t->pages[j].actor_id = r_u16(&r);
            t->pages[j].actor_hp = r_u8(&r);
            t->pages[j].switch_valid = r_u8(&r);
            t->pages[j].switch_id = r_u16(&r);
            t->pages[j].span = r_u8(&r);
            r_list(&r, &t->pages[j].list, &t->pages[j].nlist);
        }
    }
    n_states = r_u16(&r);
    for (int i = 0; i < n_states && i < MAX_STATES; i++) {
        State *s = &states[i];
        s->id = r_u16(&r); s->name = r_str(&r); s->icon = r_u16(&r);
        s->restriction = r_u8(&r); s->priority = r_u8(&r);
        s->removal = r_u8(&r); s->autoremoval = r_u8(&r);
        s->minturns = r_u8(&r); s->maxturns = r_u8(&r);
        for (int j = 0; j < 4; j++) s->msg[j] = r_str(&r);
    }
    free(b);
}

/* ------------------------------------------------------------------ common */
static void read_common(void) {
    u32 sz;
    char path[256];
    snprintf(path, sizeof(path), "%scommon.bin", g_data_path);
    u8 *b = file_slurp(path, &sz);
    if (!b) return;
    R r = { b, sz, 5 };
    n_commons = r_u16(&r);
    for (int i = 0; i < n_commons && i < MAX_COMMON; i++) {
        CommonEvent *c = &commons[i];
        c->id = r_u16(&r);
        c->name = r_str(&r);
        c->trigger = r_u8(&r);
        c->switch_id = r_u16(&r);
        r_list(&r, &c->list, &c->nlist);
    }
    free(b);
}

/* ------------------------------------------------------------------ map */
/* Optional sidecar compiled by tools/compile_map_images.py.  It carries the
   event-page image direction/pattern that the base OKMAP format lacks. */
static void mapimg_apply(Map *m) {
    char path[256];
    snprintf(path, sizeof(path), "%smapimg.bin", g_data_path);
    u32 sz = 0;
    u8 *b = file_slurp(path, &sz);
    if (!b) { flog("mapimg: missing mapimg.bin\n"); return; }
    if (sz < 7 || memcmp(b, "OKMI", 4) != 0 || b[4] != 1) {
        free(b);
        flog("mapimg: bad header\n");
        return;
    }
    R r = { b, sz, 5 };
    u16 nmaps = r_u16(&r);
    for (int mi = 0; mi < nmaps && r.pos + 4 <= r.sz; mi++) {
        u16 mid = r_u16(&r);
        u16 ne = r_u16(&r);
        int match = (mid == m->id);
        for (int ei = 0; ei < ne; ei++) {
            if (r.pos + 3 > r.sz) break;
            u16 eid = r_u16(&r);
            u8 np = r_u8(&r);
            MapEvent *ev = NULL;
            if (match) {
                for (int k = 0; k < m->nevents; k++)
                    if (m->events[k].id == eid) { ev = &m->events[k]; break; }
            }
            for (int pi = 0; pi < np; pi++) {
                if (r.pos + 2 > r.sz) break;
                u8 dir = r_u8(&r), pat = r_u8(&r);
                if (ev && pi < ev->npages) {
                    ev->page[pi].img_dir = dir;
                    ev->page[pi].img_pat = pat;
                }
                else {
                    /* still consume the page pair above */
                }
            }
        }
        if (match) { free(b); return; }
    }
    free(b);
    flog("mapimg: no entry for map %d\n", (int)m->id);
}

/* Field-combat target flags compiled by tools/compile_target_flags.py.
   Common Events 7/8 test the original event notes for [対象者]/[非対象者];
   the OKMAP format has no notes, so load the sidecar once per map. */
static void tgt_apply(Map *m) {
    char path[256];
    snprintf(path, sizeof(path), "%starget.bin", g_data_path);
    u32 sz = 0;
    u8 *b = file_slurp(path, &sz);
    if (!b) { flog("target: missing target.bin\n"); return; }
    if (sz < 8 || memcmp(b, "OKTG", 4) != 0 || b[4] != 1) {
        free(b);
        flog("target: bad header\n");
        return;
    }
    R r = { b, sz, 4 };
    u16 ver = r_u16(&r);
    if (ver != 1) { free(b); flog("target: bad version\n"); return; }
    u16 n = r_u16(&r);
    int hit = 0;
    for (u16 i = 0; i < n && r.pos + 5 <= r.sz; i++) {
        u16 mid = r_u16(&r);
        u16 eid = r_u16(&r);
        u8 flags = r_u8(&r);
        if (mid != m->id) continue;
        for (int k = 0; k < m->nevents; k++)
            if (m->events[k].id == eid) { m->events[k].tgt = flags; hit++; break; }
    }
    free(b);
    flog("target: map %d flags=%d\n", (int)m->id, hit);
}

Map *map_load(int id) {
    flog("map_load %d\n", id);
    char path[256];
    snprintf(path, sizeof(path), "%smap/map%03d.bin", g_data_path, id);
    u32 sz;
    u8 *b = file_slurp(path, &sz);
    if (!b) return NULL;
    Map *m = xcalloc(sizeof(Map));
    R r = { b, sz, 0 };
    if (sz < 5 || memcmp(b, "OKMAP", 5) != 0) { free(b); free(m); return NULL; }
    r.pos = 5;
    m->id = (u16)id;
    m->w = r_u16(&r); m->h = r_u16(&r);
    m->scroll = r_u8(&r);
    m->map_name = r_str(&r);
    m->parallax = r_str(&r);
    m->pshow = r_u8(&r);
    m->psx = r_s16(&r); m->psy = r_s16(&r);
    m->ploopx = r_u8(&r); m->ploopy = r_u8(&r);
    char *s = r_str(&r); snprintf(m->bgm_name, 64, "%s", s); free(s);
    m->bgm_vol = r_u8(&r); m->bgm_pitch = r_u16(&r); m->bgm_pan = r_s8(&r);
    s = r_str(&r); snprintf(m->bgs_name, 64, "%s", s); free(s);
    m->bgs_vol = r_u8(&r); m->bgs_pitch = r_u16(&r); m->bgs_pan = r_s8(&r);
    m->enc_step = r_u32(&r);
    m->nenc = r_u32(&r);
    for (int i = 0; i < m->nenc && i < 16; i++) {
        m->enc[i].troop = r_u16(&r);
        m->enc[i].weight = r_u16(&r);
        for (int j = 0; j < 3; j++) m->enc[i].rs[j] = r_u8(&r);
    }
    m->natlas = r_u16(&r);
    for (int i = 0; i < m->natlas && i < 8; i++) {
        s = r_str(&r);
        snprintf(m->atlas[i], 64, "%s", s);
        free(s);
    }
    u32 cells = (u32)m->w * m->h;
    m->lower = xmalloc(cells * 4 * 2);
    m->upper = xmalloc(cells * 4 * 2);
    m->pass = xmalloc(cells);
    m->special = xmalloc(cells);
    m->region = xmalloc(cells);
    /* writer interleaves per cell: 4 lower u16, 4 upper u16, 3 u8 */
    for (u32 i = 0; i < cells; i++) {
        for (int f = 0; f < 4; f++) m->lower[i * 4 + f] = r_u16(&r);
        for (int f = 0; f < 4; f++) m->upper[i * 4 + f] = r_u16(&r);
        m->pass[i] = r_u8(&r);
        m->special[i] = r_u8(&r);
        m->region[i] = r_u8(&r);
    }
    m->nevents = r_u16(&r);
    m->events = xcalloc(sizeof(MapEvent) * (m->nevents ? m->nevents : 1));
    for (int i = 0; i < m->nevents && i < MAX_MAP_EVENTS; i++) {
        MapEvent *e = &m->events[i];
        e->id = r_u16(&r);
        e->name = r_str(&r);
        e->x = r_u16(&r); e->y = r_u16(&r);
        e->npages = r_u8(&r);
        for (int j = 0; j < e->npages && j < 32; j++) {
            e->page[j].char_name = r_str(&r);
            e->page[j].char_index = r_u8(&r);
            e->page[j].tile_id = r_u16(&r);
            e->page[j].c_sw1 = r_u8(&r); e->page[j].c_sw1id = r_u16(&r);
            e->page[j].c_sw2 = r_u8(&r); e->page[j].c_sw2id = r_u16(&r);
            e->page[j].c_var = r_u8(&r); e->page[j].c_varid = r_u16(&r); e->page[j].c_varval = r_u16(&r);
            e->page[j].c_self = r_u8(&r);
            e->page[j].c_item = r_u8(&r); e->page[j].c_itemid = r_u16(&r);
            e->page[j].c_actor = r_u8(&r); e->page[j].c_actorid = r_u16(&r);
            e->page[j].trigger = r_u8(&r);
            e->page[j].dirfix = r_u8(&r);
            e->page[j].through = r_u8(&r);
            e->page[j].movetype = r_u8(&r);
            e->page[j].movespeed = r_u8(&r);
            e->page[j].movefreq = r_u8(&r);
            e->page[j].prio = r_u8(&r);
            e->page[j].stepanim = r_u8(&r);
            e->page[j].walkanim = r_u8(&r);
            r_route(&r, &e->page[j].route, &e->page[j].nroute,
                    &e->page[j].r_repeat, &e->page[j].r_skip, &e->page[j].r_wait);
            e->page[j].tile_pass = r_u8(&r);
            r_list(&r, &e->page[j].list, &e->page[j].nlist);
        }
    }
    free(b);
    mapimg_apply(m);
    tgt_apply(m);
    return m;
}

/* Param trees are individually xmalloc'd (r_param); release all of their
   dynamic leaves, but not the embedded top-level Param structs themselves. */
static void param_free(Param *p);
static void param_release(Param *p) {
    if (!p) return;
    if (p->t == 3) {
        free(p->s); p->s = NULL;
    } else if (p->t == 4 || p->t == 6) {
        if (p->arr) {
            for (int i = 0; i < p->n; i++) param_free(p->arr[i]);
            free(p->arr); p->arr = NULL;
        }
        if (p->t == 6 && p->keys) {
            for (int i = 0; i < p->n; i++) free(p->keys[i]);
            free(p->keys); p->keys = NULL;
        }
    }
}

static void param_free(Param *p) {
    if (!p) return;
    param_release(p);
    free(p);
}

static void cmd_list_free(Cmd *list, int n) {
    if (!list) return;
    for (int i = 0; i < n; i++) {
        Cmd *c = &list[i];
        if (c->params) {
            for (int j = 0; j < c->nparams; j++) param_release(&c->params[j]);
            free(c->params);
        }
    }
    free(list);
}

void map_free(Map *m) {
    if (!m) return;
    free(m->lower);
    free(m->upper);
    free(m->pass);
    free(m->special);
    free(m->region);
    free(m->map_name);
    free(m->parallax);
    for (int i = 0; i < m->nevents; i++) {
        MapEvent *e = &m->events[i];
        free(e->name);
        for (int j = 0; j < e->npages; j++) {
            free(e->page[j].char_name);
            cmd_list_free(e->page[j].route, e->page[j].nroute);
            cmd_list_free(e->page[j].list, e->page[j].nlist);
        }
    }
    free(m->events);
    free(m);
}

void data_init(void) {
    memset(&sys, 0, sizeof(sys));
    read_sys();
    read_db();
    read_common();
}

const char *term_msg(const char *key) {
    for (int i = 0; i < sys.nmsgs; i++)
        if (strcmp(sys.msgs[i].k, key) == 0)
            return sys.msgs[i].v;
    return key;
}
const char *term_command(int i) { return i >= 0 && i < 30 ? sys.commands[i] : ""; }
const char *term_basic(int i) { return i >= 0 && i < 10 ? sys.basic[i] : ""; }
const char *term_param(int i) { return i >= 0 && i < 10 ? sys.params[i] : ""; }

int param_int(const Param *p, int def) {
    if (!p) return def;
    if (p->t == 0 || p->t == 2) return p->i;
    if (p->t == 1) return (int)p->f;
    if (p->t == 3 && p->s) return atoi(p->s);
    return def;
}
f32 param_float(const Param *p, f32 def) {
    if (!p) return def;
    if (p->t == 0 || p->t == 2) return (f32)p->i;
    if (p->t == 1) return p->f;
    if (p->t == 3 && p->s) return (f32)atof(p->s);
    return def;
}
const char *param_str(const Param *p) {
    return (p && p->t == 3) ? p->s : "";
}
Param *param_arr(const Param *p) {
    return (p && p->t == 4) ? p->arr[0] : NULL;
}
Param *param_item(const Param *p, int i) {
    if (!p || p->t != 4 || i < 0 || i >= p->n) return NULL;
    return p->arr[i];
}
const char *param_dict_get(const Param *p, const char *key) {
    if (!p || p->t != 6) return NULL;
    for (int i = 0; i < p->n; i++)
        if (p->keys[i] && strcmp(p->keys[i], key) == 0)
            return (p->arr[i] && p->arr[i]->t == 3) ? p->arr[i]->s : NULL;
    return NULL;
}
Param *param_dict_getp(const Param *p, const char *key) {
    if (!p || p->t != 6) return NULL;
    for (int i = 0; i < p->n; i++)
        if (p->keys[i] && strcmp(p->keys[i], key) == 0)
            return p->arr[i];
    return NULL;
}
