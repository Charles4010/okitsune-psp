/* battle.c - simplified front-view turn battle with MV formulas */
#include "battle.h"
#include "game.h"
#include "interp.h"
#include "message.h"
#include "audio.h"
#include "input.h"
#include "font.h"
#include "gfx.h"

static int b_active = 0;

typedef struct {
    int enemy_id;
    int hp, maxhp, mp, maxmp;
    int atk, def, mat, mdf, agi, luk;
    int alive;
    u8 states[16];
} BEnemy;

static BEnemy benemies[8];
static int n_benemies = 0;
static Troop *troop = NULL;
static int can_escape = 1, can_lose = 0;
static int turn_count = 0;
static int result = 0;
static char logbuf[8][256];
static int log_n = 0;

/* forward decls */
const char *enemy_def_name(BEnemy *e);
Skill *skill_by_index(PartyMember *m, int idx);
Item *item_by_index(int idx);

static void b_log(const char *fmt, ...) {
    char tmp[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    for (int i = 7; i > 0; i--)
        snprintf(logbuf[i], sizeof(logbuf[i]), "%s", logbuf[i - 1]);
    snprintf(logbuf[0], sizeof(logbuf[0]), "%s", tmp);
    log_n = log_n < 8 ? log_n + 1 : 8;
}

static Enemy *enemy_def(int enemy_id) {
    for (int i = 0; i < n_enemies; i++)
        if (enemies[i].id == enemy_id) return &enemies[i];
    return NULL;
}

static Skill *skill_def(int skill_id) {
    for (int i = 0; i < n_skills; i++)
        if (skills[i].id == skill_id) return &skills[i];
    return NULL;
}

/* ------------------------------------------------------ formula engine */
typedef struct {
    int is_num;
    f32 num;
    char op;         /* '+','-','*','/','%' or 0 for number/var */
} Tok;

static f32 eval_js_expr(const char *expr, PartyMember *a, BEnemy *b, int *ok);

static int tok_is(const char *s, const char *k) {
    return strncmp(s, k, strlen(k)) == 0;
}

static f32 eval_value(const char **pp, PartyMember *a, BEnemy *b, int *ok);

static f32 eval_primary(const char **pp, PartyMember *a, BEnemy *b, int *ok) {
    const char *p = *pp;
    while (*p == ' ') p++;
    if (*p == '(') {
        p++;
        f32 v = eval_js_expr(p, a, b, ok);
        *pp = p;
        return v;
    }
    if (tok_is(p, "Math.floor(")) {
        p += 11;
        f32 v = floorf(eval_js_expr(p, a, b, ok));
        *pp = p;
        return v;
    }
    if (tok_is(p, "Math.round(")) {
        p += 11;
        f32 v = roundf(eval_js_expr(p, a, b, ok));
        *pp = p;
        return v;
    }
    if (tok_is(p, "Math.ceil(")) {
        p += 10;
        f32 v = ceilf(eval_js_expr(p, a, b, ok));
        *pp = p;
        return v;
    }
    if (tok_is(p, "Math.min(")) {
        p += 9;
        f32 v1 = eval_js_expr(p, a, b, ok);
        while (*p == ' ') p++;
        if (*p == ',') p++;
        f32 v2 = eval_js_expr(p, a, b, ok);
        *pp = p;
        return v1 < v2 ? v1 : v2;
    }
    if (tok_is(p, "Math.max(")) {
        p += 9;
        f32 v1 = eval_js_expr(p, a, b, ok);
        while (*p == ' ') p++;
        if (*p == ',') p++;
        f32 v2 = eval_js_expr(p, a, b, ok);
        *pp = p;
        return v1 > v2 ? v1 : v2;
    }
    if (tok_is(p, "Math.random()")) {
        *pp = p + 13;
        return (f32)rand() / (f32)RAND_MAX;
    }
    /* a.param / b.param / v[n] / number */
    if (tok_is(p, "a.atk")) { *pp = p + 5; return (f32)(a ? a->atk : 0); }
    if (tok_is(p, "a.def")) { *pp = p + 5; return (f32)(a ? a->def : 0); }
    if (tok_is(p, "a.mat")) { *pp = p + 5; return (f32)(a ? a->mat : 0); }
    if (tok_is(p, "a.mdf")) { *pp = p + 5; return (f32)(a ? a->mdf : 0); }
    if (tok_is(p, "a.agi")) { *pp = p + 5; return (f32)(a ? a->agi : 0); }
    if (tok_is(p, "a.luk")) { *pp = p + 5; return (f32)(a ? a->luk : 0); }
    if (tok_is(p, "a.hp")) { *pp = p + 4; return (f32)(a ? a->hp : 0); }
    if (tok_is(p, "a.mp")) { *pp = p + 4; return (f32)(a ? a->mp : 0); }
    if (tok_is(p, "a.mhp")) { *pp = p + 5; return (f32)(a ? a->maxhp : 0); }
    if (tok_is(p, "a.mmp")) { *pp = p + 5; return (f32)(a ? a->maxmp : 0); }
    if (tok_is(p, "a.level")) { *pp = p + 7; return (f32)(a ? a->level : 0); }
    if (tok_is(p, "b.atk")) { *pp = p + 5; return (f32)(b ? b->atk : 0); }
    if (tok_is(p, "b.def")) { *pp = p + 5; return (f32)(b ? b->def : 0); }
    if (tok_is(p, "b.mat")) { *pp = p + 5; return (f32)(b ? b->mat : 0); }
    if (tok_is(p, "b.mdf")) { *pp = p + 5; return (f32)(b ? b->mdf : 0); }
    if (tok_is(p, "b.agi")) { *pp = p + 5; return (f32)(b ? b->agi : 0); }
    if (tok_is(p, "b.luk")) { *pp = p + 5; return (f32)(b ? b->luk : 0); }
    if (tok_is(p, "b.hp")) { *pp = p + 4; return (f32)(b ? b->hp : 0); }
    if (tok_is(p, "b.mp")) { *pp = p + 4; return (f32)(b ? b->mp : 0); }
    if (tok_is(p, "b.mhp")) { *pp = p + 5; return (f32)(b ? b->maxhp : 0); }
    if (tok_is(p, "b.mmp")) { *pp = p + 5; return (f32)(b ? b->maxmp : 0); }
    if (tok_is(p, "v[")) {
        p += 2;
        int n = 0;
        while (*p >= '0' && *p <= '9') { n = n * 10 + (*p - '0'); p++; }
        if (*p == ']') p++;
        *pp = p;
        return (f32)var_get(n);
    }
    if (tok_is(p, "s[")) {
        p += 2;
        int n = 0;
        while (*p >= '0' && *p <= '9') { n = n * 10 + (*p - '0'); p++; }
        if (*p == ']') p++;
        *pp = p;
        return (f32)sw_get(n);
    }
    /* number */
    if ((*p >= '0' && *p <= '9') || *p == '-' || *p == '.') {
        char num[32];
        int k = 0;
        while ((*p >= '0' && *p <= '9') || *p == '.' || *p == '-' || *p == '+') {
            if (k < 30) num[k++] = *p;
            p++;
        }
        num[k] = 0;
        *pp = p;
        return (f32)atof(num);
    }
    *ok = 0;
    *pp = p + 1;
    return 0;
}

static f32 eval_term(const char **pp, PartyMember *a, BEnemy *b, int *ok) {
    f32 v = eval_primary(pp, a, b, ok);
    for (;;) {
        const char *p = *pp;
        while (*p == ' ') p++;
        if (*p == '*' || *p == '/' || *p == '%') {
            char op = *p;
            p++;
            f32 v2 = eval_primary(&p, a, b, ok);
            if (op == '*') v *= v2;
            else if (op == '/') v = v2 != 0 ? v / v2 : 0;
            else v = v2 != 0 ? fmodf(v, v2) : 0;
            *pp = p;
        } else break;
    }
    return v;
}

static f32 eval_js_expr(const char *expr, PartyMember *a, BEnemy *b, int *ok) {
    const char *p = expr;
    f32 v = eval_term(&p, a, b, ok);
    for (;;) {
        while (*p == ' ') p++;
        if (*p == '+' || *p == '-') {
            char op = *p;
            p++;
            f32 v2 = eval_term(&p, a, b, ok);
            if (op == '+') v += v2;
            else v -= v2;
        } else if (*p == ')') {
            p++;
            break;
        } else break;
    }
    return v;
}

int formula_eval(const char *f, PartyMember *a, void *b_enemy, f32 *out) {
    BEnemy *b = (BEnemy *)b_enemy;
    if (!f || !f[0]) { *out = 0; return 1; }
    int ok = 1;
    f32 v = eval_js_expr(f, a, b, &ok);
    *out = v;
    return ok;
}

/* ------------------------------------------------------------ helpers */
static int battle_over(void) {
    int alive = 0;
    for (int i = 0; i < n_benemies; i++)
        if (benemies[i].alive) alive++;
    if (alive == 0) return 1;
    for (int i = 0; i < game.party_n; i++)
        if (game.party[i].hp > 0) return 0;
    return -1;
}

static int enemies_dead(void) {
    for (int i = 0; i < n_benemies; i++)
        if (benemies[i].alive) return 0;
    return 1;
}

static void apply_damage(PartyMember *a, BEnemy *e, Skill *sk, Item *it) {
    const char *formula = sk ? sk->formula : it ? it->formula : "0";
    u8 dmg_type = sk ? sk->dmg_type : it ? it->dmg_type : 0;
    u8 variance = sk ? sk->dmg_var : it ? it->dmg_var : 20;
    int crit = 0;
    if ((sk && sk->dmg_crit) || (it && it->dmg_crit)) {
        if ((rand() % 100) < 10) crit = 1;
    }
    if (dmg_type == 0) return;
    f32 base = 0;
    formula_eval(formula, a, e, &base);
    /* variance */
    if (variance > 0) {
        f32 v = (f32)(rand() % (variance * 2 + 1) - variance) / fbits(0x42C80000u);
        base = base * (fbits(0x3F800000u) + v);
    }
    if (crit) base *= fbits(0x40400000u);
    int dmg = (int)base;
    if (dmg < 0) dmg = 0;
    if (dmg_type == 1 || dmg_type == 5) { /* HP damage / drain */
        e->hp -= dmg;
        if (e->hp < 0) e->hp = 0;
        b_log("%s 受到 %d 点伤害%s", e->hp <= 0 ? "(倒下的敌人)" : enemy_def_name(e), dmg, crit ? "（会心一击！）" : "");
        if (dmg_type == 5 && a) {
            a->hp += dmg / 2;
            if (a->hp > a->maxhp) a->hp = a->maxhp;
        }
        if (e->hp <= 0) {
            e->alive = 0;
            b_log("%s 倒下了！", enemy_def_name(e));
        }
    } else if (dmg_type == 2 || dmg_type == 6) { /* HP heal / drain heal */
        PartyMember *target = a;
        if (target) {
            target->hp += dmg;
            if (target->hp > target->maxhp) target->hp = target->maxhp;
        }
    } else if (dmg_type == 3) { /* MP damage */
        e->mp -= dmg;
        if (e->mp < 0) e->mp = 0;
    } else if (dmg_type == 4) { /* MP heal */
        if (a) {
            a->mp += dmg;
            if (a->mp > a->maxmp) a->mp = a->maxmp;
        }
    }
}

const char *enemy_def_name(BEnemy *e) {
    Enemy *d = enemy_def(e->enemy_id);
    return d ? d->name : "?";
}

static int skill_usable(PartyMember *a, Skill *sk) {
    return a->mp >= sk->mp_cost;
}

/* ------------------------------------------------------- battle pages */
static Interp bpage_ip;
static int bpage_active = 0;
static int bpage_end_turn = 0;

static void bpage_start(Cmd *list, int n, int end_turn) {
    InterpCtx ctx = { player.map_id, -1, 0, 0, cur_map, NULL };
    interp_set(&bpage_ip, list, n, &ctx, 2);
    bpage_ip.pc = 0;
    bpage_active = 1;
    bpage_end_turn = end_turn;
}

static void bpage_update(void) {
    if (!bpage_active) return;
    if (bpage_ip.finished) {
        bpage_active = 0;
        return;
    }
    if (msg_busy()) {
        interp_update(&bpage_ip);
        return;
    }
    int guard = 0;
    while (bpage_active && !bpage_ip.finished && guard++ < 100) {
        int before = bpage_ip.pc;
        interp_update(&bpage_ip);
        if (bpage_ip.waiting > 0 || msg_busy()) break;
        if (bpage_ip.pc == before && !bpage_ip.finished) break;
    }
    if (bpage_ip.finished) bpage_active = 0;
}

/* ------------------------------------------------------- battle flow */
static int cmd_sel = 0;
static int member_sel = 0;
static int target_sel = 0;
static int menu_state = 0; /* 0 root, 1 skill list, 2 item list, 3 target */

static int pick_menu(const char **items, int n, int *sel, int cancel_allowed) {
    if (input_repeat(PSP_CTRL_UP)) { *sel = (*sel + n - 1) % n; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
    if (input_repeat(PSP_CTRL_DOWN)) { *sel = (*sel + 1) % n; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
    if (input_trigger(PSP_CTRL_CIRCLE)) return *sel;
    if (input_trigger(PSP_CTRL_CROSS) && cancel_allowed) return -1;
    return -2;
}

static void battle_draw(void) {
    gfx_clear(0, 0, 30);
    /* background gradient */
    fill_rect(0, 0, SCREEN_W, SCREEN_H * 0.5f, 40, 40, 80, 255);
    /* enemies */
    f32 ey = 40;
    for (int i = 0; i < n_benemies; i++) {
        BEnemy *e = &benemies[i];
        if (!e->alive) continue;
        Enemy *d = enemy_def(e->enemy_id);
        f32 ex = SCREEN_W * 0.5f + (i - (n_benemies - 1) / fbits(0x40000000u)) * 130 - 64;
        char logical[128];
        snprintf(logical, sizeof(logical), "enemies/%s", d ? d->battler : "");
        Tex *t = tex_get(logical);
        if (t) {
            draw_quad(t, ex, ey, (f32)t->w * fbits(0x3F666666u), (f32)t->h * fbits(0x3F666666u), 255, 255, 255, 255);
        }
        /* hp bar */
        f32 bx = ex + 10;
        f32 bw = 100;
        fill_rect(bx, ey - 10, bw, 6, 0, 0, 0, 220);
        fill_rect(bx, ey - 10, bw * e->hp / (e->maxhp > 0 ? e->maxhp : 1), 6, 200, 40, 40, 255);
        font_draw(d ? d->name : "?", ex, ey - 28, 255, 255, 255, 255, fbits(0x3F4CCCCDu));
        ey += 10;
    }
    /* log window */
    fill_rect(8, 100, SCREEN_W - 16, 90, 0, 0, 20, 200);
    draw_frame(8, 100, SCREEN_W - 16, 90, 255, 255, 255, 140);
    for (int i = 0; i < 4; i++) {
        if (i < log_n)
            font_draw(logbuf[i], 14, 104 + i * 20, 255, 255, 255, 255, fbits(0x3F59999Au));
    }
    /* party status */
    f32 py = 196;
    for (int i = 0; i < game.party_n; i++) {
        PartyMember *m = &game.party[i];
        char tmp[128];
        snprintf(tmp, sizeof(tmp), "%s  HP %d/%d  MP %d/%d", m->name, m->hp, m->maxhp, m->mp, m->maxmp);
        font_draw(tmp, 10, py, i == member_sel && menu_state == 0 ? 255 : 200,
                  255, i == member_sel && menu_state == 0 ? 120 : 255, 255, fbits(0x3F400000u));
        py += 16;
    }
    /* command window */
    fill_rect(8, SCREEN_H - 74, SCREEN_W - 16, 66, 0, 0, 30, 220);
    draw_frame(8, SCREEN_H - 74, SCREEN_W - 16, 66, 255, 255, 255, 150);
    static const char *cmds[4] = { "攻击", "技能", "物品", "防御" };
    static const char *cmds2[2] = { "逃跑", "等待" };
    (void)cmds2;
    for (int i = 0; i < 4; i++) {
        u8 c = 200;
        if (menu_state == 0 && i == cmd_sel) c = 255;
        font_draw(cmds[i], 20 + i * 100, SCREEN_H - 64, c, c, 255, 255, fbits(0x3F59999Au));
    }
    font_draw("逃跑", 20 + 4 * 100, SCREEN_H - 44, menu_state == 0 && cmd_sel == 4 ? 255 : 200,
              menu_state == 0 && cmd_sel == 4 ? 255 : 200, 255, 255, fbits(0x3F59999Au));
    if (menu_state == 1) {
        /* skill list */
        for (int i = 0; i < 6; i++) {
            Skill *sk = skill_by_index(&game.party[member_sel], i);
            if (!sk) break;
            u8 c = i == cmd_sel ? 255 : 200;
            font_draw(sk->name, 20, 40 + i * 18, c, c, 255, 255, fbits(0x3F59999Au));
        }
    } else if (menu_state == 2) {
        for (int i = 0; i < 6; i++) {
            Item *it = item_by_index(i);
            if (!it) break;
            u8 c = i == cmd_sel ? 255 : 200;
            font_draw(it->name, 20, 40 + i * 18, c, c, 255, 255, fbits(0x3F59999Au));
        }
    } else if (menu_state == 3) {
        for (int i = 0; i < n_benemies; i++) {
            if (!benemies[i].alive) continue;
            u8 c = i == target_sel ? 255 : 200;
            font_draw(enemy_def_name(&benemies[i]), 20, 40 + i * 18, c, c, 255, 255, fbits(0x3F59999Au));
        }
    }
}

static int live_enemy_count(void) {
    int n = 0;
    for (int i = 0; i < n_benemies; i++)
        if (benemies[i].alive) n++;
    return n;
}

static BEnemy *nth_enemy(int n) {
    for (int i = 0; i < n_benemies; i++) {
        if (benemies[i].alive) {
            if (n == 0) return &benemies[i];
            n--;
        }
    }
    return NULL;
}

Skill *skill_by_index(PartyMember *m, int idx) {
    int k = 0;
    for (int i = 0; i < n_skills; i++) {
        int found = 0;
        for (int j = 0; j < m->nlearned; j++)
            if (m->learned[j] == skills[i].id) found = 1;
        if (!found && skills[i].id == 1) found = 1; /* attack always available */
        if (found) {
            if (k == idx) return &skills[i];
            k++;
        }
    }
    return NULL;
}

Item *item_by_index(int idx) {
    int k = 0;
    for (int i = 1; i < MAX_ITEMS; i++) {
        if (game.items[i] > 0) {
            if (k == idx) {
                for (int j = 0; j < n_items; j++)
                    if (items[j].id == i) return &items[j];
                return NULL;
            }
            k++;
        }
    }
    return NULL;
}

static void enemy_act(BEnemy *e) {
    Enemy *d = enemy_def(e->enemy_id);
    if (!d) return;
    /* pick action by rating */
    int best = -1, best_rating = -1;
    for (int i = 0; i < d->nactions; i++) {
        int r = d->actions[i].rating;
        if (r > best_rating) {
            best_rating = r;
            best = i;
        }
    }
    if (best < 0) {
        /* plain attack: formula a.atk*4 - b.def*2 */
        PartyMember *t = &game.party[rand() % game.party_n];
        if (t->hp <= 0) return;
        int dmg = e->atk * 4 - t->def * 2;
        f32 v = (f32)(rand() % 41 - 20) / fbits(0x42C80000u);
        dmg = (int)(dmg * (fbits(0x3F800000u) + v));
        if (dmg < 1) dmg = 1;
        t->hp -= dmg;
        if (t->hp < 0) t->hp = 0;
        b_log("%s 对 %s 造成 %d 伤害", enemy_def_name(e), t->name, dmg);
        audio_se_play("Attack1", fbits(0x3F19999Au), 0);
        return;
    }
    int skid = d->actions[best].skill;
    Skill *sk = skill_def(skid);
    if (!sk || skid == 1) {
        PartyMember *t = &game.party[rand() % game.party_n];
        int dmg = e->atk * 4 - t->def * 2;
        if (dmg < 1) dmg = 1;
        t->hp -= dmg;
        if (t->hp < 0) t->hp = 0;
        b_log("%s 对 %s 造成 %d 伤害", enemy_def_name(e), t->name, dmg);
        audio_se_play("Attack1", fbits(0x3F19999Au), 0);
        return;
    }
    PartyMember *t = &game.party[rand() % game.party_n];
    BEnemy dummy;
    /* evaluate from actor perspective: a = target, b = enemy */
    f32 base;
    formula_eval(sk->formula, t, e, &base);
    int dmg = (int)base;
    if (dmg < 1) dmg = 1;
    if (sk->dmg_type == 1) {
        t->hp -= dmg;
        if (t->hp < 0) t->hp = 0;
        b_log("%s 使用 %s，%s 受到 %d 伤害", enemy_def_name(e), sk->name, t->name, dmg);
        audio_se_play("Attack1", fbits(0x3F19999Au), 0);
    } else if (sk->dmg_type == 3) {
        t->mp -= dmg;
        if (t->mp < 0) t->mp = 0;
    }
}

int battle_start(int troop_id, int can_esc, int can_los) {
    /* find troop */
    troop = NULL;
    for (int i = 0; i < n_troops; i++)
        if (troops[i].id == troop_id) { troop = &troops[i]; break; }
    if (!troop || troop->nmembers == 0) return 1;
    can_escape = can_esc;
    can_lose = can_los;
    turn_count = 0;
    result = 0;
    log_n = 0;
    n_benemies = 0;
    for (int i = 0; i < troop->nmembers && i < 8; i++) {
        Enemy *d = enemy_def(troop->members[i].enemy);
        if (!d) continue;
        BEnemy *e = &benemies[n_benemies++];
        memset(e, 0, sizeof(*e));
        e->enemy_id = d->id;
        e->maxhp = e->hp = d->params[0];
        e->maxmp = e->mp = d->params[1];
        e->atk = d->params[2];
        e->def = d->params[3];
        e->mat = d->params[4];
        e->mdf = d->params[5];
        e->agi = d->params[6];
        e->luk = d->params[7];
        e->alive = 1;
    }
    b_active = 1;
    bpage_active = 0;
    b_log("遭遇了 %s！", troop->name);
    /* battle loop */
    while (b_active) {
        input_poll();
        /* battle event pages (turn conditions checked here) */
        for (int i = 0; i < troop->npages; i++) {
            if (bpage_active) break;
            int cond_ok = 0;
            if (troop->pages[i].turn_end && troop->pages[i].turn_valid) {
                if (turn_count >= troop->pages[i].turn_a && turn_count <= troop->pages[i].turn_b)
                    cond_ok = 1;
            } else if (troop->pages[i].turn_valid) {
                if (turn_count >= troop->pages[i].turn_a && turn_count <= troop->pages[i].turn_b)
                    cond_ok = 1;
            } else {
                cond_ok = 1;
            }
            if (troop->pages[i].switch_valid && sw_get(troop->pages[i].switch_id) == 0)
                cond_ok = 0;
            if (cond_ok && troop->pages[i].nlist > 0)
                bpage_start(troop->pages[i].list, troop->pages[i].nlist, troop->pages[i].turn_end);
        }
        bpage_update();
        /* player phase: each alive member */
        for (int mi = 0; mi < game.party_n; mi++) {
            PartyMember *m = &game.party[mi];
            if (m->hp <= 0) continue;
            member_sel = mi;
            cmd_sel = 0;
            menu_state = 0;
            int done = 0;
            while (!done && b_active) {
                battle_draw();
                gfx_end();
                if (menu_state == 0) {
                    int r = pick_menu(NULL, 5, &cmd_sel, 0);
                    if (r == 0) { /* attack */
                        menu_state = 3;
                        target_sel = 0;
                        if (live_enemy_count() == 1) {
                            BEnemy *e = nth_enemy(0);
                            apply_damage(m, e, skill_def(1), NULL);
                            audio_se_play("Attack1", fbits(0x3F19999Au), 0);
                            done = 1;
                        }
                    } else if (r == 1) { /* skill */
                        menu_state = 1;
                        cmd_sel = 0;
                    } else if (r == 2) { /* item */
                        menu_state = 2;
                        cmd_sel = 0;
                    } else if (r == 3) { /* guard */
                        m->def = m->def + 1; /* temporary, simplified */
                        b_log("%s 进行防御", m->name);
                        done = 1;
                    } else if (r == 4) { /* escape */
                        if (!can_escape) {
                            b_log("无法逃跑！");
                        } else {
                            b_log("成功逃跑了！");
                            result = 2;
                            done = 1;
                            b_active = 0;
                            break;
                        }
                    }
                } else if (menu_state == 1) {
                    Skill *sk = skill_by_index(m, cmd_sel);
                    int r = pick_menu(NULL, 6, &cmd_sel, 1);
                    if (r == -1) { menu_state = 0; continue; }
                    if (r >= 0 && sk) {
                        if (!skill_usable(m, sk)) {
                            b_log("MP不足！");
                        } else {
                            m->mp -= sk->mp_cost;
                            BEnemy *e = nth_enemy(0);
                            apply_damage(m, e, sk, NULL);
                            audio_se_play("Attack1", fbits(0x3F19999Au), 0);
                            done = 1;
                        }
                    }
                } else if (menu_state == 2) {
                    Item *it = item_by_index(cmd_sel);
                    int r = pick_menu(NULL, 6, &cmd_sel, 1);
                    if (r == -1) { menu_state = 0; continue; }
                    if (r >= 0 && it) {
                        PartyMember *who = &game.party[mi];
                        /* use item on self: recover HP */
                        f32 v;
                        formula_eval(it->formula, who, nth_enemy(0), &v);
                        who->hp += (int)v;
                        if (who->hp > who->maxhp) who->hp = who->maxhp;
                        item_remove(it->id, 1);
                        b_log("%s 使用 %s", m->name, it->name);
                        done = 1;
                    }
                } else if (menu_state == 3) {
                    int nlive = live_enemy_count();
                    int r = pick_menu(NULL, nlive, &target_sel, 1);
                    if (r == -1) { menu_state = 0; continue; }
                    if (r >= 0) {
                        BEnemy *e = nth_enemy(r);
                        apply_damage(m, e, skill_def(1), NULL);
                        audio_se_play("Attack1", fbits(0x3F19999Au), 0);
                        done = 1;
                    }
                }
                if (battle_over() == 1) {
                    done = 1;
                }
            }
            if (!b_active) break;
            if (battle_over() == 1) break;
        }
        if (!b_active) break;
        /* enemy phase */
        for (int i = 0; i < n_benemies; i++) {
            if (benemies[i].alive) enemy_act(&benemies[i]);
            if (battle_over() != 0) break;
        }
        turn_count++;
        /* end-of-turn pages handled next loop iteration */
        int over = battle_over();
        if (over == 1) {
            /* victory */
            int exp = 0, gold = 0;
            for (int i = 0; i < n_benemies; i++) {
                Enemy *d = enemy_def(benemies[i].enemy_id);
                if (d) {
                    exp += d->exp;
                    gold += d->gold;
                    for (int j = 0; j < d->ndrop; j++) {
                        if ((rand() % (d->drops[j].denom ? d->drops[j].denom : 1)) == 0) {
                            if (d->drops[j].kind == 0) item_add(d->drops[j].id, 1);
                            else if (d->drops[j].kind == 1) weapon_add(d->drops[j].id, 1);
                            else armor_add(d->drops[j].id, 1);
                        }
                    }
                }
            }
            game.gold += gold;
            for (int i = 0; i < game.party_n; i++)
                game.party[i].exp += exp / game.party_n;
            b_log("战斗胜利！获得 %d 金钱", gold);
            /* victory message */
            while (b_active) {
                battle_draw();
                gfx_end();
                if (input_trigger(PSP_CTRL_CIRCLE) || input_trigger(PSP_CTRL_CROSS)) break;
            }
            result = 1;
            break;
        } else if (over == -1) {
            /* defeat */
            if (can_lose) {
                result = 0;
                break;
            }
            pending_gameover = 1;
            result = 0;
            break;
        }
    }
    b_active = 0;
    return result;
}

void battle_abort(void) {
    b_active = 0;
}

int battle_active(void) {
    return b_active;
}

void party_add_state(int idx, int state_id) {
    if (idx < 0 || idx >= game.party_n) return;
    for (int i = 0; i < 16; i++)
        if (game.party[idx].states[i] == 0) {
            game.party[idx].states[i] = state_id;
            break;
        }
}

void party_remove_state(int idx, int state_id) {
    if (idx < 0 || idx >= game.party_n) return;
    for (int i = 0; i < 16; i++)
        if (game.party[idx].states[i] == state_id)
            game.party[idx].states[i] = 0;
}
