/* interp.c - event interpreter for the VX Ace-converted command set */
#include "interp.h"
#include "game.h"
#include "message.h"
#include "audio.h"
#include "input.h"
#include "font.h"
#include "gfx.h"
#include "mapscene.h"
#include "anim.h"
#include "battle.h"
#include "itemui.h"

int pending_gameover = 0;
int pending_title = 0;
int pending_transfer = 0;
int interp_transfer_continue = 0;
static int common_start_nonblocking = 0;

#define MAX_INTERPS 16
static Interp interps[MAX_INTERPS];
static int n_interps = 0;

/* ---- DTextPicture.js: D_TEXT plugin command -> dynamic text picture ---- */
static char dtext_str[256];
static int dtext_px = 22;
static int dtext_on = 0;

void dtext_clear(void) { dtext_str[0] = 0; dtext_on = 0; }
const char *dtext_get(void) { return dtext_on ? dtext_str : ""; }
int dtext_size(void) { return dtext_px; }

/* Store the text drawn by the next empty-name Show Picture (CE176 uses 21).
   \V[n] is expanded now; \I[n] is kept for the renderer. */
void dtext_set(const char *text, int size) {
    char tmp[240];
    int o = 0, i = 0;
    while (text[i] && o < (int)sizeof(tmp) - 16) {
        if (text[i] == '\\' && text[i + 1] == 'V') {
            int j = i + 2, n = 0, digits = 0;
            if (text[j] == '[') j++;
            while (text[j] >= '0' && text[j] <= '9') { n = n * 10 + (text[j] - '0'); j++; digits++; }
            if (text[j] == ']') j++;
            if (digits > 0) {
                char num[16];
                int k = snprintf(num, sizeof(num), "%d", var_get(n));
                for (int q = 0; q < k && o < (int)sizeof(tmp) - 1; q++) tmp[o++] = num[q];
                i = j;
                continue;
            }
        }
        tmp[o++] = text[i++];
    }
    tmp[o] = 0;
    snprintf(dtext_str, sizeof(dtext_str), "%s", tmp);
    dtext_px = (size >= 8 && size <= 72) ? size : 22;
    dtext_on = 1;
}

static void interp_clear_choices(Interp *ip) {
    int n = ip->choice_n;
    if (n > 8) n = 8;
    for (int i = 0; i < n; i++) {
        free(ip->choice_lines[i]);
        ip->choice_lines[i] = NULL;
    }
    ip->choice_n = 0;
}

static Interp *interp_alloc(void) {
    for (int i = 0; i < MAX_INTERPS; i++) {
        if (interps[i].finished && !interps[i].parent && !interps[i].suspended)
            return &interps[i];
    }
    if (n_interps >= MAX_INTERPS) return NULL;
    interp_init(&interps[n_interps]);
    return &interps[n_interps++];
}

void interp_init(Interp *ip) {
    memset(ip, 0, sizeof(*ip));
    ip->finished = 1;
    ip->ctx.event_id = -1;
    ip->route_target = -99;
}

void interp_set(Interp *ip, Cmd *cmds, int ncmd, const InterpCtx *ctx, u8 kind) {
    interp_clear_choices(ip);
    ip->cmds = cmds;
    ip->ncmd = ncmd;
    ip->pc = 0;
    ip->waiting = 0;
    ip->wait_input = 0;
    ip->finished = 0;
    ip->suspended = 0;
    ip->kind = kind;
    ip->nonblocking = 0;
    ip->wait_transfer = 0;
    ip->data_map = (kind == 0 && ctx) ? ctx->map : NULL;
    ip->indent_sp = 0;
    ip->msg_active = 0;
    ip->choice_pending = 0;
    ip->number_pending = 0;
    ip->route_waiting = 0;
    ip->route_target = -99;
    ip->parent = NULL;
    if (ctx) ip->ctx = *ctx;
}

int interp_running(const Interp *ip) {
    return ip && !ip->finished;
}

/* ----------------------------------------------------------- skip logic */
static int is_block_opener(u16 code) {
    return code == 102 || code == 111 || code == 112 || code == 301 || code == 302;
}

/* find matching 412 (end) at given indent starting from pc */
static int find_end(Interp *ip, int from, int indent) {
    int depth = 1;
    for (int i = from; i < ip->ncmd; i++) {
        u8 ind = ip->cmds[i].indent;
        if (ind < indent) return ip->ncmd;   /* not found */
        if (ind != indent) continue;
        u16 code = ip->cmds[i].code;
        if (is_block_opener(code)) depth++;
        else if (code == 412) {
            depth--;
            if (depth == 0) return i;
        }
    }
    return ip->ncmd;
}

static int find_else(Interp *ip, int from, int indent) {
    int depth = 1;
    for (int i = from; i < ip->ncmd; i++) {
        u8 ind = ip->cmds[i].indent;
        if (ind < indent) return -1;
        if (ind != indent) continue;
        u16 code = ip->cmds[i].code;
        if (is_block_opener(code)) depth++;
        else if (code == 411 && depth == 1) return i;
        else if (code == 412) {
            depth--;
            if (depth == 0) return -1;
        }
    }
    return -1;
}

/* find matching 112 loop start for a 413 at indent */
static int find_loop_start(Interp *ip, int from, int indent) {
    int depth = 1;
    for (int i = from; i >= 0; i--) {
        u8 ind = ip->cmds[i].indent;
        if (ind < indent) return -1;
        if (ind != indent) continue;
        u16 code = ip->cmds[i].code;
        if (code == 412) depth++;
        else if (code == 112) {
            depth--;
            if (depth == 0) return i;
        }
    }
    return -1;
}

/* --------------------------------------------------------- command exec */
/* ---- field combat state (global `enemyDamage` from the original plugins) ----
   Enemy event pages accumulate hits in enemyDamage[eventId-1]; Common Events
   9 and 132 reset it with `enemyDamage = new Array(999)`.  The original JS
   globals are not part of the MV save data, so this is runtime-only. */
static int enemy_dmg[1000];
static int js_key_m = 0, js_key_e = 0;
static char js_key_ch = 'A';
static void combat_clear_damage(void) { memset(enemy_dmg, 0, sizeof(enemy_dmg)); }
int combat_enemy_damage(int idx) {
    return (idx >= 0 && idx < 1000) ? enemy_dmg[idx] : 0;
}
void combat_reset_enemy_damage(void) { combat_clear_damage(); }

static int script_try(const char *js, Interp *ip) {
    /* best-effort handling of common JS calls from converted events */
    char buf[512];
    snprintf(buf, sizeof(buf), "%s", js);
    char *p = buf;
    int did = 0;
    int self_event = ip ? ip->ctx.event_id : 0;
    while (p && *p) {
        /* $gameSwitches.setValue(id, v) */
        int id, v;
        if (sscanf(p, "$gameSwitches.setValue(%d, %d)", &id, &v) == 2) {
            sw_set(id, v);
            did = 1;
            p = strchr(p, ')');
            if (p) p++;
            continue;
        }
        if (sscanf(p, "$gameVariables.setValue(%d, %d)", &id, &v) == 2) {
            var_set(id, v);
            did = 1;
            p = strchr(p, ')');
            if (p) p++;
            continue;
        }
        if (sscanf(p, "$gameSwitches.value(%d)", &id) == 1) {
            p = strchr(p, ')');
            if (p) p++;
            continue;
        }
        /* $gameSelfSwitches.setValue([map, event, 'A'], true) */
        {
            int m, e;
            char ch;
            if (sscanf(p, "$gameSelfSwitches.setValue([%d, %d, '%c']", &m, &e, &ch) == 3 ||
                sscanf(p, "$gameSelfSwitches.setValue([%d, %d, \"%c\"]", &m, &e, &ch) == 3) {
                char *q = strstr(p, "true");
                char *r = strstr(p, "false");
                int val = 1;
                if (r && (!q || r < q)) val = 0;
                selfsw_set(m, e, ch, val);
                did = 1;
                p = strchr(p, ')');
                if (p) p++;
                continue;
            }
        }
        /* `key` global used by event scripts:
             key = [map, event, "A"];  $gameSelfSwitches.setValue(key, true); */
        {
            char *k = strstr(p, "key = [");
            if (k && (k == p || k[-1] == ' ' || k[-1] == ';')) {
                int m, e; char ch;
                if (sscanf(k, "key = [%d, %d, \"%c\"]", &m, &e, &ch) == 3 ||
                    sscanf(k, "key = [%d, %d, '%c']", &m, &e, &ch) == 3) {
                    js_key_m = m; js_key_e = e; js_key_ch = ch;
                    did = 1;
                    p = strchr(k, ']');
                    if (p) p++;
                    continue;
                }
            }
        }
        if (strstr(p, "$gameSelfSwitches.setValue(key") != NULL) {
            char *q = strstr(p, "true");
            char *r = strstr(p, "false");
            int val = 1;
            if (r && (!q || r < q)) val = 0;
            selfsw_set(js_key_m, js_key_e, js_key_ch, val);
            did = 1;
            p = strchr(p, ')');
            if (p) p++;
            continue;
        }
        if (strstr(p, "$gameSelfSwitches.clear()") != NULL) {
            selfsw_clear_all();
            did = 1;
            p = strchr(p, ')');
            if (p) p++;
            continue;
        }
        /* enemyDamage = new Array(999); (CE9/CE132 init) */
        if (strstr(p, "enemyDamage = new Array") != NULL) {
            combat_clear_damage();
            did = 1;
            p = strchr(p, ';');
            if (p) p++;
            continue;
        }
        /* enemyDamage[i] = 0; (inside the init loop) */
        if (strstr(p, "enemyDamage[i] =") != NULL) {
            combat_clear_damage();
            did = 1;
            p = strchr(p, ';');
            if (p) p++;
            continue;
        }
        /* enemyDamage[this.character(0)._eventId - 1] += N;  (enemy hit) */
        {
            int add;
            char *q = strstr(p, "enemyDamage[this.character(0)._eventId - 1]");
            if (q && sscanf(q, "enemyDamage[this.character(0)._eventId - 1] += %d", &add) == 1) {
                int idx = self_event - 1;
                if (idx >= 0 && idx < 1000 && add != 0) {
                    enemy_dmg[idx] += add;
                    flog("combat: enemyDamage[%d] += %d -> %d (ev %d)\n",
                         idx, add, enemy_dmg[idx], self_event);
                }
                did = 1;
                p = strchr(q, ';');
                if (p) p++;
                continue;
            }
        }
        /* enemyDamage[8] = 0; / enemyDamage[8] = 240; */
        {
            int idx, val;
            if (sscanf(p, "enemyDamage[%d] = %d", &idx, &val) == 2) {
                if (idx >= 0 && idx < 1000) enemy_dmg[idx] = val;
                did = 1;
                p = strchr(p, ';');
                if (p) p++;
                continue;
            }
        }
        /* ---- original UI scripts: SceneManager.push(Scene_Item) / DataManager.saveGame(1) ---- */
        if (strstr(p, ".startScroll(") != NULL) {
            const char *q = strstr(p, ".startScroll(");
            int d0 = 0; double ds = 0, sp = 0;
            if (sscanf(q, ".startScroll(%d, %lf, %lf", &d0, &ds, &sp) == 3) {
                mapscene_start_scroll(d0, (f32)ds, (f32)sp);
                did = 1;
            }
            p = strchr(p, ')'); if (p) p++;
            continue;
        }
        if (strstr(p, "SceneManager.push(Scene_Item") != NULL) {
            item_scene();
            did = 1;
            p = strchr(p, ')');
            if (p) { char *q2 = strchr(p + 1, ')'); if (q2) p = q2 + 1; else p++; }
            continue;
        }
        if (strncmp(p, "DataManager.saveGame(", 21) == 0) {
            int slot = 1;
            sscanf(p, "DataManager.saveGame(%d", &slot);
            save_game(slot > 0 ? slot - 1 : 0);
            did = 1;
            p = strchr(p, ')');
            if (p) p++;
            continue;
        }
        break;
    }
    return did;
}

/* find param by index safely */
static Param *P(Interp *ip, int idx) {
    Cmd *c = &ip->cmds[ip->pc];
    if (idx >= 0 && idx < c->nparams) return &c->params[idx];
    return NULL;
}

static int audio_param(Interp *ip, int idx, char *name, u8 *vol, u8 *pan) {
    Param *pp = P(ip, idx);
    if (!pp) return 0;
    if (pp->t == 6) {
        const char *n = param_dict_get(pp, "name");
        Param *vp = param_dict_getp(pp, "volume");
        Param *ppan = param_dict_getp(pp, "pan");
        snprintf(name, 64, "%s", n ? n : "");
        *vol = vp ? param_int(vp, 90) : 90;
        *pan = ppan ? param_int(ppan, 0) : 0;
        return 1;
    }
    return 0;
}

/* parse a route command item (dict {code,parameters} or array [code,...]) */
static int route_parse_item(Param *pp, RouteCmd *rc) {
    if (!pp) return 0;
    if (pp->t == 6) {
        const Param *c = param_dict_getp(pp, "code");
        const Param *ps = param_dict_getp(pp, "parameters");
        rc->code = c ? param_int(c, 0) : 0;
        rc->np = 0;
        rc->args[0] = rc->args[1] = rc->args[2] = rc->args[3] = 0;
        rc->sargs[0] = rc->sargs[1] = NULL;
        if (ps && ps->t == 4) {
            int np = ps->n > 4 ? 4 : ps->n;
            for (int j = 0; j < np; j++) {
                Param *it = ps->arr[j];
                if (it->t == 3) {
                    if (rc->sargs[0] == NULL) rc->sargs[0] = it->s;
                    else if (rc->sargs[1] == NULL) rc->sargs[1] = it->s;
                }
                rc->args[j] = param_int(it, 0);
            }
            rc->np = np;
        }
        return 1;
    } else if (pp->t == 4 && pp->n >= 1) {
        rc->code = param_int(param_item(pp, 0), 0);
        rc->np = 0;
        rc->args[0] = rc->args[1] = rc->args[2] = rc->args[3] = 0;
        rc->sargs[0] = rc->sargs[1] = NULL;
        int np = pp->n - 1;
        if (np > 4) np = 4;
        for (int j = 1; j <= np; j++) {
            Param *it = pp->arr[j];
            if (it->t == 3) {
                if (rc->sargs[0] == NULL) rc->sargs[0] = it->s;
                else if (rc->sargs[1] == NULL) rc->sargs[1] = it->s;
            }
            rc->args[j - 1] = param_int(it, 0);
        }
        rc->np = np;
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------- dispatch */
static int exec_command(Interp *ip);

/* ---- field-combat target acquisition (Common Events 7 / 8) ----
   CE7 "対象者取得": targetID = eventId at (var9, var10); when that event's
   original note has [対象者] and its self switch B is off, set self switch A
   on.  The target event's parallel hit page then runs (enemyDamage += N,
   self switch D, var20/var38 increments, ...).  CE8 "非対象者取得" sets
   switch 5 when the event at (var9, var10) has [非対象者].
   Implemented natively so the JS note lookups (`$dataMap.events[..].note`)
   are reliable on the PSP.  target.bin carries the note flags. */
static MapEvent *map_event_at_tile(int x, int y) {
    if (!cur_map) return NULL;
    for (int i = 0; i < cur_map->nevents; i++)
        if ((int)cur_map->events[i].x == x && (int)cur_map->events[i].y == y)
            return &cur_map->events[i];
    return NULL;
}
static void native_target_acquire(Interp *ip, int cid) {
    int x = var_get(9), y = var_get(10);
    MapEvent *ev = map_event_at_tile(x, y);
    int map_id = cur_map ? (int)cur_map->id : (ip ? ip->ctx.map_id : 0);
    if (cid == 7) {
        if (ev && (ev->tgt & 1) && !selfsw_get(map_id, ev->id, 'B'))
        {
            selfsw_set(map_id, ev->id, 'A', 1);
            flog("combat: target ev=%d armed (selfA) at %d,%d\n", ev->id, x, y);
        }
    } else if (cid == 8) {
        if (ev && (ev->tgt & 2)) sw_set(5, 1);
    }
}

/* exposed helper for audio dict inside route commands */
int audio_param_cmd(const Cmd *c, int idx, char *name, u8 *vol, u8 *pan) {
    if (!c || idx >= c->nparams) return 0;
    const Param *pp = &c->params[idx];
    if (pp->t == 6) {
        const char *n = param_dict_get(pp, "name");
        const Param *vp = param_dict_getp(pp, "volume");
        const Param *ppan = param_dict_getp(pp, "pan");
        snprintf(name, 64, "%s", n ? n : "");
        *vol = vp ? param_int(vp, 90) : 90;
        *pan = ppan ? param_int(ppan, 0) : 0;
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------- dispatch */
static int exec_command(Interp *ip);

int interp_update(Interp *ip) {
    if (!ip || ip->finished || ip->suspended) return 0;
    if (ip->waiting > 0) {
        ip->waiting--;
        return 0;
    }
    if (ip->wait_input) {
        msg_update();
        if (!msg_busy()) {
            ip->wait_input = 0;
        } else {
            return 0;
        }
    }
    if (ip->msg_active) {
        msg_update();
        if (!msg_busy()) ip->msg_active = 0;
        else return 0;
    }
    if (ip->choice_pending) {
        /* Original Window_ChoiceList appears immediately while the message is
           still on screen.  If the message is concurrently active, keep the
           typewriter/reveal running here (msg_active is 0 for this path). */
        int was_typing = msg_typing();
        if (msg_busy()) msg_update();
        if (was_typing) return 0;   /* this frame only fast-forwards/reveals text */
        int r = msg_choice((const char **)ip->choice_lines, ip->choice_n,
                           ip->choice_cancel, ip->choice_default,
                           ip->choice_pos, ip->choice_bg);
        if (r == -1) return 0;   /* -1 = still waiting; -2 = When Cancel branch */
        ip->choice_pending = 0;
        if (msg_busy()) msg_force_close();   /* MV choice handler terminates message */
        /* MV layout: 102 and its 402/403 labels share the same indent; the
           branch bodies are at indent+1 and the block ends with 404.  Jump
           directly into the selected branch body; reaching a later 402/403
           while executing a body skips it below. */
        int base_indent = ip->cmds[ip->pc].indent;
        int branch_indent = -1;
        int target = -1;
        for (int i = ip->pc + 1; i < ip->ncmd; i++) {
            int code = ip->cmds[i].code;
            if (code == 402 || code == 403 || code == 404) {
                branch_indent = ip->cmds[i].indent;
                break;
            }
        }
        if (branch_indent >= 0) {
            for (int i = ip->pc + 1; i < ip->ncmd; i++) {
                Cmd *bc = &ip->cmds[i];
                if (bc->code == 404 && bc->indent == branch_indent) break;
                if (bc->indent != branch_indent) continue;
                if (r >= 0 && bc->code == 402 && param_int(&bc->params[0], -999) == r) { target = i; break; }
                if (r < 0 && bc->code == 403) { target = i; break; }
            }
        }
        if (target >= 0) {
            ip->pc = target + 1;
        } else {
            int i = ip->pc + 1;
            while (i < ip->ncmd) {
                if (ip->cmds[i].code == 404 && ip->cmds[i].indent == base_indent) { i++; break; }
                if (ip->cmds[i].indent < base_indent) break;
                i++;
            }
            ip->pc = i;
        }
        return 0;
    }
    if (ip->number_pending) {
        int v = msg_number(ip->number_digits);
        if (v < 0) return 0;
        ip->number_pending = 0;
        var_set(ip->number_var, v);
    }
    if (ip->route_waiting) {
        int cid = -1;
        if (ip->route_target == -1) cid = 0;
        else if (ip->route_target == 0) cid = char_id_from_event(ip->ctx.event_id);
        else cid = char_id_from_event(ip->route_target);
        if (cid >= 0 && char_route_done(cid)) ip->route_waiting = 0;
        else if (cid < 0) ip->route_waiting = 0;
        else return 0;
    }
    /* main loop */
    int guard = 0;
    while (!ip->finished && guard++ < 200) {
        if (ip->pc >= ip->ncmd) { ip->finished = 1; return 0; }
        Cmd *c = &ip->cmds[ip->pc];
        switch (c->code) {
        case 101: { /* show text */
            /* gather 401 continuation lines */
            static const char *lines[16];
            int nl = 0;
            int j = ip->pc + 1;
            for (; j < ip->ncmd && ip->cmds[j].code == 401; j++) {
                if (nl < 16 && ip->cmds[j].nparams > 0)
                    lines[nl++] = param_str(&ip->cmds[j].params[0]);
            }
            int bg = 0, pos = 2;
            if (c->nparams >= 3) bg = param_int(&c->params[2], 0);
            if (c->nparams >= 4) pos = param_int(&c->params[3], 2);
            msg_show(lines, nl, bg, pos);
            ip->pc = j;
            /* If a 102 choice follows this text, let the interpreter reach it
               while the message stays visible (original choice window timing). */
            if (j < ip->ncmd && ip->cmds[j].code == 102) ip->msg_active = 0;
            else ip->msg_active = 1;
            return 0;
        }
        case 102: { /* show choices */
            int n = 0;
            static const char *cl[8];
            Param **arr = (c->nparams > 0 && c->params[0].t == 4) ? c->params[0].arr : NULL;
            int cnt = (c->nparams > 0 && c->params[0].t == 4) ? c->params[0].n : 0;
            for (int i = 0; i < cnt && i < 8; i++)
                cl[n++] = param_str(arr[i]);
            int cancel = c->nparams > 1 ? param_int(&c->params[1], -1) : -1;
            if (cancel >= n) cancel = -2;   /* MV: branch cancellation goes to 403 */
            int defidx = c->nparams > 2 ? param_int(&c->params[2], 0) : 0;
            if (defidx >= n) defidx = n > 0 ? n - 1 : 0;
            if (defidx < 0) defidx = 0;
            int cpos = c->nparams > 3 ? param_int(&c->params[3], 2) : 2;
            int cbg = c->nparams > 4 ? param_int(&c->params[4], 0) : 0;
            /* set up pending choice */
            interp_clear_choices(ip);
            for (int i = 0; i < n; i++) ip->choice_lines[i] = xstrdup(cl[i]);
            ip->choice_n = n;
            ip->choice_cancel = cancel;
            ip->choice_default = defidx;
            ip->choice_pos = cpos;
            ip->choice_bg = cbg;
            ip->choice_pending = 1;
            /* prime the choice window */
            msg_choice((const char **)ip->choice_lines, ip->choice_n, ip->choice_cancel,
                       defidx, cpos, cbg);
            return 0;
        }
        case 103: { /* input number */
            int var = c->nparams > 0 ? param_int(&c->params[0], 1) : 1;
            int digits = c->nparams > 1 ? param_int(&c->params[1], 4) : 4;
            ip->number_var = var;
            ip->number_digits = digits;
            ip->number_pending = 1;
            msg_number(digits);
            return 0;
        }
        case 108: case 408:
            ip->pc++;
            break;
        case 111: { /* conditional */
            int indent = c->indent;
            int ok = cond_eval(ip);
            if (ok) {
                ip->indent_stack[ip->indent_sp++] = indent;
                ip->pc++;
            } else {
                int el = find_else(ip, ip->pc + 1, indent);
                if (el >= 0) ip->pc = el + 1;
                else ip->pc = find_end(ip, ip->pc + 1, indent) + 1;
            }
            break;
        }
        case 112: { /* loop */
            ip->indent_stack[ip->indent_sp++] = c->indent;
            ip->pc++;
            break;
        }
        case 113: { /* break */
            int indent = (ip->indent_sp > 0) ? ip->indent_stack[ip->indent_sp - 1] : c->indent;
            int e = find_end(ip, ip->pc + 1, indent);
            ip->pc = (e < ip->ncmd) ? e + 1 : ip->ncmd;
            if (ip->indent_sp > 0) ip->indent_sp--;
            break;
        }
        case 115:
            ip->finished = 1;
            return 0;
        case 117: { /* common event */
            int cid = c->nparams > 0 ? param_int(&c->params[0], 1) : 1;
            /* Field combat: Common Events 7/8 acquire the attacked event.
               Handle them natively; they only inspect the target event at
               (var9, var10) and set a self switch / switch 5. */
            if (cid == 7 || cid == 8) {
                native_target_acquire(ip, cid);
                ip->pc++;
                break;
            }
            Interp *sub = interp_alloc();
            if (sub) {
                InterpCtx ctx = { -1, cid, 0, 0, ip->ctx.map, NULL };
                int found = 0;
                for (int i = 0; i < n_commons; i++) {
                    if (commons[i].id == cid) {
                        interp_set(sub, commons[i].list, commons[i].nlist, &ctx, 1);
                        found = 1;
                        break;
                    }
                }
                if (found) {
                    /* must be set AFTER interp_set(): interp_set() clears parent */
                    sub->parent = ip;
                    sub->nonblocking = ip->nonblocking;
                    ip->suspended = 1;
                } else {
                    ip->pc++;
                }
            } else {
                ip->pc++;
            }
            return 0;
        }
        case 118: /* label */
            ip->pc++;
            break;
        case 119: { /* jump to label */
            const char *lb = c->nparams > 0 ? param_str(&c->params[0]) : "";
            for (int i = 0; i < ip->ncmd; i++) {
                if (ip->cmds[i].code == 118 && ip->cmds[i].nparams > 0 &&
                    strcmp(param_str(&ip->cmds[i].params[0]), lb) == 0) {
                    ip->pc = i + 1;
                    goto jumped;
                }
            }
            ip->pc++;
            jumped: ;
            break;
        }
        case 121: { /* control switches */
            int a = param_int(&c->params[0], 1);
            int b = param_int(&c->params[1], 1);
            int v = param_int(&c->params[2], 0);
            for (int i = a; i <= b; i++) sw_set(i, v == 0);
            ip->pc++;
            break;
        }
        case 122: { /* control variables */
            int a = param_int(&c->params[0], 1);
            int b = param_int(&c->params[1], 1);
            int op = param_int(&c->params[2], 0);
            int ot = param_int(&c->params[3], 0);
            int val = 0;
            if (ot == 0) val = param_int(&c->params[4], 0);
            else if (ot == 1) val = var_get(param_int(&c->params[4], 1));
            else if (ot == 2) {
                int lo = param_int(&c->params[4], 0);
                int hi = param_int(&c->params[5], 0);
                val = lo + (rand() % (hi - lo + 1 > 0 ? hi - lo + 1 : 1));
            } else if (ot == 3) {
                /* game data */
                int kind = param_int(&c->params[4], 0);
                int id = param_int(&c->params[5], 0);
                if (kind == 0) val = item_count(id);
                else if (kind == 1) val = weapon_count(id);
                else if (kind == 2) val = armor_count(id);
                else if (kind == 3) {
                    int idx = party_find_actor(id);
                    int sub = c->nparams > 6 ? param_int(&c->params[6], 0) : 0;
                    val = 0;
                    if (idx >= 0) {
                        PartyMember *pm = &game.party[idx];
                        if (sub == 0) val = pm->level;
                        else if (sub == 1) val = (int)pm->exp;
                        else if (sub == 2) val = pm->hp;
                        else if (sub == 3) val = pm->mp;
                        else if (sub == 4) val = pm->maxhp;
                        else if (sub == 5) val = pm->maxmp;
                        else if (sub == 6) val = pm->atk;
                        else if (sub == 7) val = pm->def;
                        else if (sub == 8) val = pm->mat;
                        else if (sub == 9) val = pm->mdf;
                        else if (sub == 10) val = pm->agi;
                        else if (sub == 11) val = pm->luk;
                    }
                } else if (kind == 12) val = game.gold;
                else if (kind == 14) val = game.steps;
                else if (kind == 5) {
                    /* Game Data: Character (MV operand2 = -1 player, 0 this
                       event, >0 event id; operand3: 0=x 1=y 2=direction).
                       The original field attack fills var9/var10 with the
                       player's tile this way before Common Event 7 runs. */
                    int ch = param_int(&c->params[5], 0);
                    int sub = c->nparams > 6 ? param_int(&c->params[6], 0) : 0;
                    int cid2 = (ch == -1) ? 0 :
                               (ch == 0 ? char_id_from_event(ip->ctx.event_id)
                                        : char_id_from_event(ch));
                    int tx = 0, ty = 0;
                    if (char_tile_pos(cid2, &tx, &ty)) {
                        if (sub == 0) val = tx;
                        else if (sub == 1) val = ty;
                        else if (sub == 2) val = char_dir(cid2);
                    }
                }
            }
            for (int i = a; i <= b; i++) {
                int cv = var_get(i);
                if (op == 0) cv = val;
                else if (op == 1) cv += val;
                else if (op == 2) cv -= val;
                else if (op == 3) cv *= val;
                else if (op == 4) cv = val ? cv / val : 0;
                else if (op == 5) cv = val ? cv % val : 0;
                var_set(i, cv);
            }
            ip->pc++;
            break;
        }
        case 123: { /* self switch */
            char ch = 'A';
            if (c->nparams > 0 && c->params[0].t == 3 && c->params[0].s)
                ch = c->params[0].s[0];
            int v = param_int(&c->params[1], 0);
            selfsw_set(ip->ctx.map_id, ip->ctx.event_id, ch, v == 0);
            ip->pc++;
            break;
        }
        case 285: { /* Get Location Info: [dstVar, infoType, ..., xVar, yVar] */
            int dst = param_int(&c->params[0], 1);
            int type = c->nparams > 1 ? param_int(&c->params[1], 0) : 0;
            int val = 0;
            if (type == 1) {
                /* event id at coordinates held in variables params[3],[4]
                   (the VX Ace converter layout used by CE7: [8,1,1,9,10]) */
                int xv = c->nparams > 3 ? param_int(&c->params[3], 0) : 0;
                int yv = c->nparams > 4 ? param_int(&c->params[4], 0) : 0;
                if (xv > 0 && xv < MAX_VARIABLES && yv > 0 && yv < MAX_VARIABLES) {
                    MapEvent *ev = map_event_at_tile(var_get(xv), var_get(yv));
                    val = ev ? ev->id : 0;
                }
            } else if (type == 0) {
                int ch = c->nparams > 2 ? param_int(&c->params[2], -1) : -1;
                int sub = c->nparams > 3 ? param_int(&c->params[3], 0) : 0;
                int cid2 = (ch == -1) ? 0 :
                           (ch == 0 ? char_id_from_event(ip->ctx.event_id)
                                    : char_id_from_event(ch));
                int tx = 0, ty = 0;
                if (char_tile_pos(cid2, &tx, &ty)) {
                    if (sub == 0) val = tx;
                    else if (sub == 1) val = ty;
                    else if (sub == 2) val = char_dir(cid2);
                }
            }
            var_set(dst, val);
            ip->pc++;
            break;
        }
        case 125: { /* gold */
            int mode = param_int(&c->params[0], 0);
            int val = param_int(&c->params[2], 0);
            if (mode == 0) game.gold += val;
            else game.gold -= val;
            if (game.gold < 0) game.gold = 0;
            ip->pc++;
            break;
        }
        case 126: case 127: case 128: { /* items/weapons/armors */
            int mode = param_int(&c->params[0], 0);
            int id = param_int(&c->params[1], 1);
            int val = param_int(&c->params[3], 0);
            if (c->code == 126) { if (mode == 0) item_add(id, val); else item_remove(id, val); }
            else if (c->code == 127) { if (mode == 0) weapon_add(id, val); else game.weapons_cnt[id] = 0; }
            else { if (mode == 0) armor_add(id, val); else game.armors_cnt[id] = 0; }
            ip->pc++;
            break;
        }
        case 129: { /* party member */
            int id = param_int(&c->params[0], 1);
            int mode = param_int(&c->params[1], 0);
            if (mode == 0) party_add_actor(id);
            else party_remove_actor(id);
            ip->pc++;
            break;
        }
        case 201: { /* transfer */
            int mode = param_int(&c->params[0], 0);
            int map_id = param_int(&c->params[1], 0);
            int x = param_int(&c->params[2], 0);
            int y = param_int(&c->params[3], 0);
            int dir = param_int(&c->params[4], 2);
            int fade = param_int(&c->params[5], 0);
            if (mode == 1) {
                map_id = var_get(map_id); x = var_get(x); y = var_get(y);
            }
            transfer_to(map_id, x, y, dir, fade);
            pending_transfer = 1;
            interp_transfer_continue = 1;
            ip->wait_transfer = 1;
            ip->pc++;
            return 0;
        }
        case 203: { /* set event location */
            int ev = param_int(&c->params[0], 0);
            int x = param_int(&c->params[2], 0);
            int y = param_int(&c->params[3], 0);
            if (ev == 0) ev = ip->ctx.event_id;
            event_set_pos(ip->ctx.map_id, ev, x, y);
            ip->pc++;
            break;
        }
        case 205: { /* movement route: params[0]=target, params[1]=route */
            int target = param_int(&c->params[0], 0);
            Param *rp = c->nparams > 1 ? &c->params[1] : NULL;
            if (!rp) { ip->pc++; break; }
            static RouteCmd rbuf[64];
            int n = 0;
            u8 rep = 0, skip = 0, wait = 0;
            if (rp->t == 6) {
                /* dict form {list, repeat, skippable, wait} */
                const Param *lp = param_dict_getp(rp, "list");
                if (lp && lp->t == 4) {
                    for (int i = 0; i < lp->n && n < 64; i++)
                        if (route_parse_item(lp->arr[i], &rbuf[n])) n++;
                }
                const Param *rp1 = param_dict_getp(rp, "repeat");
                const Param *rp2 = param_dict_getp(rp, "skippable");
                const Param *rp3 = param_dict_getp(rp, "wait");
                rep = rp1 ? param_int(rp1, 0) : 0;
                skip = rp2 ? param_int(rp2, 0) : 0;
                wait = rp3 ? param_int(rp3, 0) : 0;
            } else if (rp->t == 4 && rp->n > 0) {
                /* array form: [route cmds..., repeat, skippable, wait] */
                int real = rp->n;
                if (real >= 4 && rp->arr[real - 1]->t == 0 && rp->arr[real - 2]->t == 0 &&
                    rp->arr[real - 3]->t == 0)
                    real -= 3;
                for (int i = 0; i < real && n < 64; i++)
                    if (route_parse_item(rp->arr[i], &rbuf[n])) n++;
                if (rp->n >= real + 3) {
                    rep = param_int(rp->arr[real], 0);
                    skip = param_int(rp->arr[real + 1], 0);
                    wait = param_int(rp->arr[real + 2], 0);
                }
            }
            int cid = -1;
            if (target == -1) cid = 0;
            else if (target == 0) cid = char_id_from_event(ip->ctx.event_id);
            else cid = char_id_from_event(target);
            if (cid >= 0) {
                char_assign_route(cid, rbuf, n, rep, skip);
                if (wait) {
                    ip->route_target = target;
                    ip->route_waiting = 1;
                    ip->pc++;
                    return 0;
                }
            }
            ip->pc++;
            break;
        }
        case 211: { /* Change Transparency: MV 0 = transparent ON, 1 = OFF */
            int v = param_int(&c->params[0], 0);
            char_set_opacity(0, v ? 255 : 0);
            ip->pc++;
            break;
        }
        case 212: { /* show animation */
            int ev = param_int(&c->params[0], 0);
            int anim = param_int(&c->params[1], 1);
            int wait = param_int(&c->params[2], 1);
            int cid = (ev == -1) ? 0 : (ev == 0 ? char_id_from_event(ip->ctx.event_id) : char_id_from_event(ev));
            if (cid >= 0) char_show_animation(cid, anim);
            ip->pc++;
            if (wait) {
                /* MV waits for the animation duration (frames*4+1 ticks). */
                int wf = anim_wait_frames(anim);
                ip->waiting += wf > 0 ? wf : 20;
                return 0;
            }
            break;
        }
        case 213: { /* balloon */
            int ev = param_int(&c->params[0], 0);
            int ball = param_int(&c->params[1], 1);
            int cid = (ev == -1) ? 0 : (ev == 0 ? char_id_from_event(ip->ctx.event_id) : char_id_from_event(ev));
            if (cid >= 0) char_show_balloon(cid, ball);
            ip->pc++;
            break;
        }
        case 214: { /* erase event */
            event_erase(ip->ctx.map_id, ip->ctx.event_id);
            ip->finished = 1;
            return 0;
        }
        case 221: case 222: { /* fadeout/fadein */
            int frames = c->nparams > 0 ? param_int(&c->params[0], 30) : 30;
            if (c->code == 221) fade_start(1, frames);
            else fade_start(0, frames);
            ip->waiting += frames + 2;
            ip->pc++;
            return 0;
        }
        case 223: { /* tint */
            /* Change Screen Color Tone: [[r,g,b,gray], duration, wait] */
            int r = 0, g = 0, b = 0, gray = 0;
            if (c->params[0].t == 4 && c->params[0].n >= 3) {
                r = param_int(c->params[0].arr[0], 0);
                g = param_int(c->params[0].arr[1], 0);
                b = param_int(c->params[0].arr[2], 0);
                if (c->params[0].n >= 4) gray = param_int(c->params[0].arr[3], 0);
            }
            int dur = c->nparams > 1 ? param_int(&c->params[1], 60) : 60;
            int wait = c->nparams > 2 ? param_int(&c->params[2], 0) : 0;
            mapscene_start_tint(r, g, b, gray, dur);
            ip->waiting += wait ? dur : 0;
            ip->pc++;
            break;
        }
        case 224: { /* flash: [[r,g,b,a], duration, wait] */
            int r = 255, g = 255, b = 255, a = 255;
            if (c->params[0].t == 4 && c->params[0].n >= 3) {
                r = param_int(c->params[0].arr[0], 255);
                g = param_int(c->params[0].arr[1], 255);
                b = param_int(c->params[0].arr[2], 255);
                if (c->params[0].n >= 4) a = param_int(c->params[0].arr[3], 255);
            }
            int dur = c->nparams > 1 ? param_int(&c->params[1], 15) : 15;
            int wait = c->nparams > 2 ? param_int(&c->params[2], 0) : 0;
            mapscene_flash(r, g, b, a, dur);
            ip->waiting += wait ? dur : 0;
            ip->pc++;
            break;
        }
        case 225: { /* shake: [power, speed, duration, wait] */
            int power = param_int(&c->params[0], 5);
            int speed = param_int(&c->params[1], 5);
            int dur = c->nparams > 2 ? param_int(&c->params[2], 15) : 15;
            int wait = c->nparams > 3 ? param_int(&c->params[3], 0) : 0;
            shake_start(power, speed, dur);
            ip->waiting += wait ? dur : 0;
            ip->pc++;
            break;
        }
        case 230: { /* wait */
            int n = c->nparams > 0 ? param_int(&c->params[0], 0) : 0;
            if (n < 0) n = 0;
            ip->waiting += n;
            ip->pc++;
            if (n > 0) return 0;
            break;
        }
        case 231: { /* show picture: [id, name, origin, x, y, 0, scaleX, scaleY, opacity, blend] */
            int id = param_int(&c->params[0], 1);
            const char *name = param_str(&c->params[1]);
            int origin = param_int(&c->params[2], 0);
            int x = param_int(&c->params[4], 0);
            int y = param_int(&c->params[5], 0);
            int sx = c->nparams > 6 ? param_int(&c->params[6], 100) : 100;
            int sy = c->nparams > 7 ? param_int(&c->params[7], 100) : 100;
            int op = c->nparams > 8 ? param_int(&c->params[8], 255) : 255;
            int blend = c->nparams > 9 ? param_int(&c->params[9], 0) : 0;
            pic_show(id, name, origin, x, y, sx, sy, op, blend);
            ip->pc++;
            break;
        }
        case 232: { /* move picture: [id, dur, origin, x, y, 0, scaleX, scaleY, opacity, blend, ease, wait] */
            int id = param_int(&c->params[0], 1);
            int dur = param_int(&c->params[1], 0);
            int origin = param_int(&c->params[2], 0);
            int x = param_int(&c->params[4], 0);
            int y = param_int(&c->params[5], 0);
            int sx = c->nparams > 6 ? param_int(&c->params[6], 100) : 100;
            int sy = c->nparams > 7 ? param_int(&c->params[7], 100) : 100;
            int op = c->nparams > 8 ? param_int(&c->params[8], 255) : 255;
            pic_move(id, dur, origin, x, y, sx, sy, op);
            int wait = c->nparams > 11 ? param_int(&c->params[11], 0) : 0;
            ip->pc++;
            if (wait && dur > 0) { ip->waiting += dur; return 0; }
            break;
        }
        case 233: { /* rotate picture */
            int id = param_int(&c->params[0], 1);
            int speed = param_int(&c->params[1], 0);
            pic_rotate(id, speed);
            ip->pc++;
            break;
        }
        case 235: { /* erase picture */
            pic_erase(param_int(&c->params[0], 1));
            ip->pc++;
            break;
        }
        case 236: { /* weather */
            int type = param_int(&c->params[0], 0);
            int power = param_int(&c->params[1], 5);
            int dur = param_int(&c->params[2], 60);
            weather_set(type, power);
            ip->waiting += dur;
            ip->pc++;
            return 0;
        }
        case 241: { /* play BGM */
            char nm[64]; u8 vol, pan;
            if (audio_param(ip, 0, nm, &vol, &pan))
                audio_bgm_play(nm, vol / fbits(0x42C80000u), 1);
            ip->pc++;
            break;
        }
        case 242: { /* fadeout BGM */
            int sec = param_int(&c->params[0], 2);
            audio_bgm_fadeout(sec > 0 ? sec : 1);
            ip->pc++;
            break;
        }
        case 243: /* save BGM */
            ip->pc++;
            break;
        case 244: /* resume BGM */
            ip->pc++;
            break;
        case 245: { /* play BGS */
            char nm[64]; u8 vol, pan;
            if (audio_param(ip, 0, nm, &vol, &pan))
                audio_bgs_play(nm, vol / fbits(0x42C80000u));
            ip->pc++;
            break;
        }
        case 246: /* fadeout BGS */
            audio_bgs_stop();
            ip->pc++;
            break;
        case 249: case 250: { /* play ME / SE */
            char nm[64]; u8 vol, pan;
            if (audio_param(ip, 0, nm, &vol, &pan)) {
                if (c->code == 249) audio_me_play(nm, vol / fbits(0x42C80000u));
                else audio_se_play(nm, vol / fbits(0x42C80000u), pan);
            }
            ip->pc++;
            break;
        }
        case 251: /* stop SE */
            audio_se_stop();
            ip->pc++;
            break;
        case 281: /* map name display */
            /* MV command281: 0 = enable name display, 1 = disable. */
            map_name_show(param_int(&c->params[0], 0) == 0 ? 1 : 0);
            ip->pc++;
            break;
        case 301: { /* battle processing */
            int des = param_int(&c->params[0], 0);
            int troop = param_int(&c->params[1], 1);
            int esc = param_int(&c->params[2], 1);
            int lose = param_int(&c->params[3], 0);
            if (des == 1) troop = var_get(troop);
            int res = battle_start(troop, esc, lose);
            /* jump to 601/602/603 branch */
            int indent = c->indent;
            int target_code = (res == 1) ? 601 : (res == 2) ? 602 : 603;
            int e = find_end(ip, ip->pc + 1, indent);
            for (int i = ip->pc + 1; i < e && i < ip->ncmd; i++) {
                if (ip->cmds[i].code == target_code && ip->cmds[i].indent == indent + 1) {
                    ip->pc = i;
                    goto battled;
                }
            }
            ip->pc = (e < ip->ncmd) ? e + 1 : ip->ncmd;
            battled: ;
            break;
        }
        case 302: { /* shop */
            int indent = c->indent;
            /* build goods list */
            static u16 gtype[64], gid[64], gprice[64];
            int n = 0;
            Param *p0 = P(ip, 0);
            if (p0 && p0->t == 4) {
                /* per-item [type, id, priceFlag] or parallel arrays */
                for (int i = 0; i < p0->n && n < 64; i++) {
                    Param *item = p0->arr[i];
                    if (item && item->t == 4 && item->n >= 2) {
                        gtype[n] = param_int(param_item(item, 0), 0);
                        gid[n] = param_int(param_item(item, 1), 0);
                        gprice[n] = item->n >= 3 ? param_int(param_item(item, 2), 0) : 0;
                        n++;
                    }
                }
            }
            shop_open(gtype, gid, gprice, n);
            ip->pc = find_end(ip, ip->pc + 1, indent) + 1;
            break;
        }
        case 303: /* name input - skip (keep current name) */
            ip->pc++;
            break;
        case 311: case 312: case 315: case 316: case 317: case 326: { /* HP/MP/EXP/level/param/TP */
            /* MV parameter layouts:
                 311 [target, actorId, operation, operandType, operand, allowDeath]
                 312 [target, actorId, operation, operandType, operand]
                 315/316 [target, actorId, operation, operandType, operand, show]
                 317 [target, actorId, paramId, operation, operandType, operand]
                 326 [target, actorId, operation, operandType, operand]
               target 0 = actorId is a fixed actor id (0 means all party);
               target 1 = actorId is a variable id.  operation 0 = add,
               1 = subtract; operandType 0 = constant, 1 = variable.
               The old code read params[1] as the operation and params[3] as
               the operand, so every 311 healed/damaged by 0 and the heart HUD
               never changed. */
            int scope = param_int(&c->params[0], 0);
            int actor_arg = param_int(&c->params[1], 0);
            int actor_id = (scope == 0) ? actor_arg : var_get(actor_arg);
            int op, ot, oi;
            if (c->code == 317) {
                op = param_int(&c->params[3], 0);
                ot = param_int(&c->params[4], 0);
                oi = 5;
            } else {
                op = param_int(&c->params[2], 0);
                ot = param_int(&c->params[3], 0);
                oi = 4;
            }
            int val = ot == 0 ? param_int(&c->params[oi], 0)
                              : var_get(param_int(&c->params[oi], 0));
            int delta = (op == 0) ? val : -val;
            for (int i = 0; i < game.party_n && i < MAX_PARTY; i++) {
                PartyMember *m = &game.party[i];
                if (actor_id != 0 && (int)m->actor_id != actor_id) continue;
                if (c->code == 311) {
                    int allow_death = c->nparams > 5 ? param_int(&c->params[5], 1) : 1;
                    int d = delta;
                    if (m->hp == 0) continue;    /* changeHp only affects the living */
                    if (!allow_death && (int)m->hp <= -d) d = 1 - (int)m->hp;
                    int nh = (int)m->hp + d;
                    if (nh < 0) nh = 0;
                    if (nh > (int)m->maxhp) nh = (int)m->maxhp;
                    if (nh != (int)m->hp)
                        flog("combat: actor %d HP %d -> %d (max %d, allowDeath=%d)\n",
                             (int)m->actor_id, (int)m->hp, nh, (int)m->maxhp, allow_death);
                    m->hp = (u16)nh;
                } else if (c->code == 312) {
                    int nm = (int)m->mp + delta;
                    if (nm < 0) nm = 0;
                    if (nm > (int)m->maxmp) nm = (int)m->maxmp;
                    m->mp = (u16)nm;
                } else if (c->code == 315) {
                    long ne = (long)m->exp + delta;
                    m->exp = ne < 0 ? 0 : (u32)ne;
                } else if (c->code == 316) {
                    int nl = (int)m->level + delta;
                    if (nl < 1) nl = 1;
                    if (nl > 99) nl = 99;
                    m->level = (u16)nl;
                    party_apply_params(m);
                } else if (c->code == 317) {
                    int pi = param_int(&c->params[2], 0);
                    if (pi >= 0 && pi < 8) {
                        game.param_plus[i][pi] = (s16)(game.param_plus[i][pi] + delta);
                        party_apply_params(m);
                        flog("combat: actor %d param %d %+d -> maxhp=%d maxmp=%d\n",
                             (int)m->actor_id, pi, delta, (int)m->maxhp, (int)m->maxmp);
                    }
                }
                /* 326 Change TP: no TP mechanic is used by this game */
            }
            ip->pc++;
            break;
        }
        case 313: { /* change state */
            int mode = param_int(&c->params[0], 0);
            int st = param_int(&c->params[1], 1);
            int scope = param_int(&c->params[2], 0);
            for (int i = 0; i < game.party_n; i++) {
                if (scope == 0) {
                    if (mode == 0) party_add_state(i, st);
                    else party_remove_state(i, st);
                }
            }
            ip->pc++;
            break;
        }
        case 314: { /* recover all */
            for (int i = 0; i < game.party_n; i++) {
                game.party[i].hp = game.party[i].maxhp;
                game.party[i].mp = game.party[i].maxmp;
                for (int s = 0; s < 16; s++) game.party[i].states[s] = 0;
            }
            ip->pc++;
            break;
        }
        case 340: /* abort battle */
            battle_abort();
            ip->pc++;
            break;
        case 320: case 322: { /* change name / actor images */
            int id = param_int(&c->params[0], 1);
            if (c->code == 322) {
                const char *cn = c->nparams > 1 ? param_str(&c->params[1]) : "";
                int ci = c->nparams > 2 ? param_int(&c->params[2], 0) : 0;
                /* update actor db (runtime) */
                for (int j = 0; j < n_actors; j++) {
                    if (actors[j].id == id) {
                        free(actors[j].char_name);
                        actors[j].char_name = xstrdup(cn);
                        actors[j].char_index = ci;
                    }
                }
                /* live player update */
                if (game.party_n > 0 && game.party[0].actor_id == id) {
                    char_set_graphic(0, cn, ci);
                }
            } else {
                const char *nm = c->nparams > 1 ? param_str(&c->params[1]) : "";
                int idx = party_find_actor(id);
                if (idx >= 0) snprintf(game.party[idx].name, sizeof(game.party[idx].name), "%s", nm);
            }
            ip->pc++;
            break;
        }
        case 351: /* open menu */
            menu_open();
            ip->pc++;
            break;
        case 352: /* open save */
            save_open();
            ip->pc++;
            break;
        case 353: /* game over */
            pending_gameover = 1;
            ip->finished = 1;
            return 0;
        case 354: /* return title */
            pending_title = 1;
            ip->finished = 1;
            return 0;
        case 355: case 655: { /* script */
            if (c->nparams > 0 && c->params[0].t == 3) {
                const char *js = c->params[0].s;
                /* SceneManager..._fadeSprite.setColor(...): the opening sets
                   it to white before 221, then back to black after 222. */
                if (strstr(js, "setColor(255, 255, 255)")) fade_set_white(1);
                else if (strstr(js, "setColor(0, 0, 0)")) fade_set_white(0);
                script_try(js, ip);
            }
            ip->pc++;
            break;
        }
        case 356: { /* plugin command */
            const char *plg = c->nparams > 0 ? param_str(&c->params[0]) : "";
            const char *cmd = c->nparams > 1 ? param_str(&c->params[1]) : "";
            /* DTextPicture.js: D_TEXT <text> [fontSize] prepares a dynamic
               text picture; the following Show Picture (empty name) displays
               it.  TMCommonEventKey etc. are UI conveniences: ignore. */
            if (strncmp(plg, "D_TEXT ", 7) == 0) {
                const char *s = plg + 7;
                while (*s == ' ') s++;
                char buf[232];
                snprintf(buf, sizeof(buf), "%s", s);
                int sz = 22;
                char *e = buf + strlen(buf);
                while (e > buf && (e[-1] == ' ' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
                char *sp = strrchr(buf, ' ');
                if (sp && sp[1]) {
                    int ok = 1, n = 0;
                    for (const char *q = sp + 1; *q; q++) {
                        if (*q < '0' || *q > '9') { ok = 0; break; }
                        n = n * 10 + (*q - '0');
                    }
                    if (ok && n >= 8 && n <= 72) { sz = n; *sp = 0; }
                }
                dtext_set(buf, sz);
            }
            (void)cmd;
            ip->pc++;
            break;
        }
        case 401: /* stray continuation */
        case 404: /* stray choice when text */
        case 505: /* stray move-route entry (duplicate of 205 dict form) */
            ip->pc++;
            break;
        case 402: case 403: { /* stray when branch: skip block */
            int i = ip->pc + 1;
            while (i < ip->ncmd) {
                if (ip->cmds[i].code == 404 && ip->cmds[i].indent == c->indent) { i++; break; }
                if (ip->cmds[i].indent < c->indent) break;
                i++;
            }
            ip->pc = i;
            break;
        }
        case 411: { /* else: skip to end */
            int e = find_end(ip, ip->pc + 1, c->indent);
            ip->pc = (e < ip->ncmd) ? e + 1 : ip->ncmd;
            break;
        }
        case 412: /* end */
            if (ip->indent_sp > 0) ip->indent_sp--;
            ip->pc++;
            break;
        case 413: { /* repeat above */
            int indent = (ip->indent_sp > 0) ? ip->indent_stack[ip->indent_sp - 1] : c->indent;
            int ls = find_loop_start(ip, ip->pc - 1, indent);
            ip->pc = (ls >= 0) ? ls + 1 : ip->pc + 1;
            break;
        }
        case 601: case 602: case 603: { /* battle branches reached outside battle */
            int e = find_end(ip, ip->pc + 1, c->indent);
            ip->pc = (e < ip->ncmd) ? e + 1 : ip->ncmd;
            break;
        }
        case 0: /* empty */
            ip->pc++;
            break;
        default:
            DBG("interp: unknown code %d (pc %d)\n", c->code, ip->pc);
            ip->pc++;
            break;
        }
    }
    return 0;
}

/* ------------------------------------------------------------- cond eval */
/* Field-combat script conditions (event command 111, type 12).  The events
   use a small set of JS expressions; evaluate those forms directly instead
   of running JS.  Previously script_try() returned "did anything execute",
   which is always false for an expression, so every type-12 branch was
   dead (monsters never took damage or died). */
static int cmp_op(int a, const char *op, int b) {
    if (!strncmp(op, ">=", 2)) return a >= b;
    if (!strncmp(op, "<=", 2)) return a <= b;
    if (!strncmp(op, "==", 2)) return a == b;
    if (!strncmp(op, "!=", 2)) return a != b;
    if (op[0] == '>') return a > b;
    if (op[0] == '<') return a < b;
    return 0;
}
static int script_cond_atom(const char *s, Interp *ip) {
    while (*s == ' ' || *s == '\t') s++;
    if (!*s) return 0;
    /* enemyDamage[this.character(0)._eventId - 1] >= N */
    {
        const char *q = strstr(s, "enemyDamage[this.character(0)._eventId - 1]");
        if (q) {
            const char *r = strchr(q, ']');
            if (r) {
                r++;
                while (*r == ' ') r++;
                int cur = 0;
                int idx = ip ? ip->ctx.event_id - 1 : -1;
                if (idx >= 0 && idx < 1000) cur = enemy_dmg[idx];
                int neg = 0;
                if (*r == '!') { neg = 1; r++; }
                if (*r == '=') r++;
                int val = atoi(r + 1);
                int res = 0;
                if (*r == '=') res = neg ? cur != val : cur == val;
                else if (*r == '>') res = neg ? cur <= val : cur >= val;
                else if (*r == '<') res = neg ? cur >= val : cur <= val;
                return res;
            }
        }
    }
    /* $gameSelfSwitches.value([map, event, "A"]) */
    {
        int m, e; char ch;
        const char *q = strstr(s, "$gameSelfSwitches.value([");
        if (q && (sscanf(q, "$gameSelfSwitches.value([%d, %d, \"%c\"]", &m, &e, &ch) == 3 ||
                   sscanf(q, "$gameSelfSwitches.value([%d, %d, '%c']", &m, &e, &ch) == 3))
            return selfsw_get(m, e, ch);
    }
    /* [a, b, c].contains($gameVariables.value(N)) */
    {
        const char *q = strchr(s, '[');
        const char *c = strstr(s, "].contains($gameVariables.value(");
        if (q && c && q < c) {
            int varid = atoi(c + strlen("].contains($gameVariables.value("));
            int v = var_get(varid);
            const char *p = q + 1;
            while (p < c) {
                char *end = NULL;
                long n = strtol(p, &end, 10);
                if (end == p) break;
                if ((int)n == v) return 1;
                p = end;
                while (*p == ',' || *p == ' ') p++;
            }
        }
    }
    /* ~$dataMap.events[$gameVariables.value(N)].note.indexOf("[非対象者]") */
    {
        const char *q = strstr(s, "$dataMap.events[$gameVariables.value(");
        if (q) {
            int varid = atoi(q + strlen("$dataMap.events[$gameVariables.value("));
            int eid = var_get(varid);
            int want = strstr(s, "[非対象者]") ? 2 : (strstr(s, "[対象者]") ? 1 : 0);
            if (want && cur_map) {
                for (int k = 0; k < cur_map->nevents; k++)
                    if (cur_map->events[k].id == eid)
                        return (cur_map->events[k].tgt & want) != 0;
            }
            return 0;
        }
    }
    return 0;
}
int script_cond_eval(const char *js, Interp *ip) {
    if (!js) return 0;
    char buf[512];
    snprintf(buf, sizeof(buf), "%s", js);
    /* MV condition scripts here are OR-chains of the atoms above. */
    char *p = buf;
    while (p && *p) {
        char *or = strstr(p, "||");
        if (or) *or = 0;
        if (script_cond_atom(p, ip)) return 1;
        if (!or) break;
        p = or + 2;
    }
    return 0;
}

int cond_eval(Interp *ip) {
    Cmd *c = &ip->cmds[ip->pc];
    int t = param_int(&c->params[0], 0);
    switch (t) {
    case 0: { /* switch */
        int id = param_int(&c->params[1], 1);
        int v = param_int(&c->params[2], 0);
        return sw_get(id) == (v == 0);
    }
    case 1: { /* variable: MV layout [1,varId,const/var,value2,op,...] */
        int id = param_int(&c->params[1], 1);
        int value2;
        if (param_int(&c->params[2], 0) == 0) value2 = param_int(&c->params[3], 0);
        else value2 = var_get(param_int(&c->params[3], 0));
        int op = param_int(&c->params[4], 0);
        int value1 = var_get(id);
        if (op == 0) return value1 == value2;
        if (op == 1) return value1 >= value2;
        if (op == 2) return value1 <= value2;
        if (op == 3) return value1 > value2;
        if (op == 4) return value1 < value2;
        if (op == 5) return value1 != value2;
        return 0;
    }
    case 2: { /* self switch */
        char ch = 'A';
        if (c->nparams > 1 && c->params[1].t == 3 && c->params[1].s) ch = c->params[1].s[0];
        int v = param_int(&c->params[2], 0);
        return selfsw_get(ip->ctx.map_id, ip->ctx.event_id, ch) == (v == 0);
    }
    case 4: { /* actor */
        int id = param_int(&c->params[1], 1);
        int kind = param_int(&c->params[2], 0);
        int op = param_int(&c->params[3], 0);
        int r = param_int(&c->params[4], 0);
        int idx = party_find_actor(id);
        if (idx < 0) return 0;
        PartyMember *m = &game.party[idx];
        int v = 0;
        if (kind == 0) v = party_has_actor(id) ? 1 : 0;
        else if (kind == 1) v = m->name[0] ? 1 : 0;
        else if (kind == 2) { v = -1; }
        else if (kind == 3) v = m->level;
        else if (kind == 4) v = m->hp;
        else if (kind == 5) v = m->mp;
        if (kind == 0 || kind == 1) return v == r;
        if (op == 0) return v == r;
        if (op == 1) return v >= r;
        if (op == 2) return v <= r;
        return 0;
    }
    case 6: { /* character facing: [6, charId, direction] */
        int cid = param_int(&c->params[1], -1);
        int want = param_int(&c->params[2], 2);
        int got = char_dir(cid == -1 ? 0 : char_id_from_event(cid == 0 ? ip->ctx.event_id : cid));
        return got == want;
    }
    case 7: { /* gold */
        int op = param_int(&c->params[1], 0);
        int r = param_int(&c->params[3], 0);
        if (op == 0) return game.gold >= r;
        if (op == 1) return game.gold <= r;
        return 0;
    }
    case 8: { /* item */
        int id = param_int(&c->params[1], 1);
        return item_count(id) > 0;
    }
    case 9: { /* weapon */
        int id = param_int(&c->params[1], 1);
        return weapon_count(id) > 0;
    }
    case 10: { /* armor */
        int id = param_int(&c->params[1], 1);
        return armor_count(id) > 0;
    }
    case 11: { /* button */
        if (c->params[1].t == 3 && c->params[1].s) {   /* MV: button name string */
            const char *bn = c->params[1].s;
            u32 m = 0;
            if (!strcmp(bn, "ok")) m = PSP_CTRL_CIRCLE;
            else if (!strcmp(bn, "cancel")) m = PSP_CTRL_CROSS;
            else if (!strcmp(bn, "shift")) m = PSP_CTRL_SQUARE;
            else if (!strcmp(bn, "up")) m = PSP_CTRL_UP;
            else if (!strcmp(bn, "down")) m = PSP_CTRL_DOWN;
            else if (!strcmp(bn, "left")) m = PSP_CTRL_LEFT;
            else if (!strcmp(bn, "right")) m = PSP_CTRL_RIGHT;
            else if (!strcmp(bn, "pageup")) m = PSP_CTRL_LTRIGGER;
            else if (!strcmp(bn, "pagedown")) m = PSP_CTRL_RTRIGGER;
            return m && input_trigger(m);
        }
        int btn = param_int(&c->params[1], 0);
        /* VXAce: 2=down,4=left,6=right,8=up,11=A,12=B,13=C,14=X,15=Y,16=L,17=R */
        u32 mask = 0;
        if (btn == 2) mask = PSP_CTRL_DOWN;
        if (btn == 4) mask = PSP_CTRL_LEFT;
        if (btn == 6) mask = PSP_CTRL_RIGHT;
        if (btn == 8) mask = PSP_CTRL_UP;
        if (btn == 11 || btn == 13) mask = PSP_CTRL_CIRCLE;
        if (btn == 12 || btn == 15) mask = PSP_CTRL_CROSS;
        if (btn == 14) mask = PSP_CTRL_SQUARE;
        if (btn == 16) mask = PSP_CTRL_LTRIGGER;
        if (btn == 17) mask = PSP_CTRL_RTRIGGER;
        return input_trigger(mask) ? 1 : 0;
    }
    case 12: { /* script */
        if (c->nparams > 1 && c->params[1].t == 3)
            return script_cond_eval(c->params[1].s, ip);
        return 0;
    }
    case 13: /* vehicle */
        return 0;
    default:
        return 0;
    }
}

/* ------------------------------------------------------------- system */
void interp_system_init(void) {
    for (int i = 0; i < MAX_INTERPS; i++) interp_clear_choices(&interps[i]);
    n_interps = 0;
    for (int i = 0; i < MAX_INTERPS; i++) interp_init(&interps[i]);
    pending_gameover = pending_title = pending_transfer = 0;
    interp_transfer_continue = 0;
}

int interp_start_event(int map_id, int event_id, int page, u8 trigger) {
    if (!cur_map) return -1;
    MapEvent *ev = NULL;
    for (int i = 0; i < cur_map->nevents; i++)
        if (cur_map->events[i].id == event_id) { ev = &cur_map->events[i]; break; }
    if (!ev) return -1;
    if (page < 0 || page >= ev->npages) return -1;
    Interp *ip = interp_alloc();
    if (!ip) return -1;
    flog("start_event id=%d page=%d trig=%d n=%d\n", event_id, page, trigger, ev->page[page].nlist);
    InterpCtx ctx = { map_id, event_id, page, trigger, cur_map, ev };
    interp_set(ip, ev->page[page].list, ev->page[page].nlist, &ctx, 0);
    ip->nonblocking = (trigger == 4) ? 1 : 0;   /* parallel map event */
    return 0;
}

int interp_start_common(int common_id) {
    Interp *ip = interp_alloc();
    if (!ip) return -1;
    for (int i = 0; i < n_commons; i++) {
        if (commons[i].id == common_id) {
            /* mark commons with map_id = -1 and event_id = common id */
            InterpCtx ctx = { -1, common_id, 0, commons[i].trigger, cur_map, NULL };
            interp_set(ip, commons[i].list, commons[i].nlist, &ctx, 1);
            ip->nonblocking = common_start_nonblocking ? 1 : 0;
            return 0;
        }
    }
    ip->finished = 1;
    return -1;
}

static int common_running(int common_id) {
    for (int i = 0; i < MAX_INTERPS; i++)
        if (!interps[i].finished && !interps[i].suspended && interps[i].kind == 1 &&
            interps[i].ctx.map_id == -1 && interps[i].ctx.event_id == common_id)
            return 1;
    return 0;
}

/* autorun commons at game start (only when their controlling switch is ON) */
void interp_start_autorun_commons(void) {
    for (int i = 0; i < n_commons; i++)
        if (commons[i].trigger == 1 && commons[i].nlist > 0 &&
            commons[i].switch_id > 0 && sw_get(commons[i].switch_id))
            interp_start_common(commons[i].id);
}

/* parallel commons (switch-gated, restart when finished) */
void interp_update_parallel_commons(void) {
    for (int i = 0; i < n_commons; i++) {
        CommonEvent *c = &commons[i];
        if (c->trigger != 2) continue;
        if (!sw_get(c->switch_id)) continue;
        if (!common_running(c->id)) {
            common_start_nonblocking = 1;
            interp_start_common(c->id);
            common_start_nonblocking = 0;
        }
    }
    /* autorun commons that are gated by a switch: start when the switch turns on */
    for (int i = 0; i < n_commons; i++) {
        CommonEvent *c = &commons[i];
        if (c->trigger != 1) continue;
        if (c->switch_id <= 0 || !sw_get(c->switch_id)) continue;
        if (!common_running(c->id))
            interp_start_common(c->id);
    }
}

void interp_update_all(void) {
    for (int i = 0; i < MAX_INTERPS; i++) {
        Interp *ip = &interps[i];
        if (ip->finished || ip->suspended) continue;
        interp_update(ip);
    }
    /* resume suspended parents whose child finished */
    for (int i = 0; i < MAX_INTERPS; i++) {
        Interp *ip = &interps[i];
        if (ip->finished && ip->parent) {
            Interp *p = ip->parent;
            ip->parent = NULL;
            if (p && p->suspended) {
                p->suspended = 0;
                p->pc++;
            }
        }
    }
    /* parallel common events */
    interp_update_parallel_commons();
    /* NoGameover2.js: Scene_Base.checkGameover() runs every frame.  When all
       party members are dead it turns the game-over switch ON and revives the
       party at 1 HP (the CE14 autorun then plays the game-over sequence). */
    if (game.party_n > 0) {
        int all_dead = 1;
        for (int i = 0; i < game.party_n && i < MAX_PARTY; i++)
            if (game.party[i].hp > 0) { all_dead = 0; break; }
        if (all_dead) {
            flog("combat: all party dead -> SW9 ON, revive at 1 HP\n");
            sw_set(9, 1);
            for (int i = 0; i < game.party_n && i < MAX_PARTY; i++)
                if (game.party[i].hp == 0) game.party[i].hp = 1;
        }
    }
}

int interp_any_running(void) {
    for (int i = 0; i < MAX_INTERPS; i++)
        if (!interps[i].finished && !interps[i].nonblocking) return 1;
    return msg_busy();
}

void interp_clear_all(void) {
    for (int i = 0; i < MAX_INTERPS; i++) {
        interp_clear_choices(&interps[i]);
        interps[i].finished = 1;
        interps[i].parent = NULL;
        interps[i].suspended = 0;
        interps[i].wait_transfer = 0;
    }
    interp_transfer_continue = 0;
    msg_force_close();
}

/* Called after main swapped cur_map for an event-driven transfer (201).
   The continuing event interpreter keeps running over the new map; its
   old map is only released once no interpreter still owns commands there. */
void interp_after_map_change(int old_map_id, int new_map_id) {
    for (int i = 0; i < MAX_INTERPS; i++) {
        Interp *ip = &interps[i];
        if (ip->finished) continue;
        if (ip->ctx.map_id == old_map_id) ip->ctx.map_id = new_map_id;
        ip->ctx.map = cur_map;
        ip->wait_transfer = 0;
    }
    interp_transfer_continue = 0;
}

int interp_uses_map(Map *m) {
    if (!m) return 0;
    for (int i = 0; i < MAX_INTERPS; i++)
        if (!interps[i].finished && interps[i].data_map == m) return 1;
    return 0;
}

Interp *interp_find_event(int map_id, int event_id) {
    for (int i = 0; i < MAX_INTERPS; i++) {
        if (!interps[i].finished && interps[i].ctx.event_id == event_id &&
            interps[i].ctx.map_id == map_id)
            return &interps[i];
    }
    return NULL;
}

int interp_battle_busy(void) {
    return battle_active();
}

void interp_debug_dump(void) {
    flog("IDBG n_interps=%d\n", n_interps);
    for (int i = 0; i < MAX_INTERPS; i++) {
        Interp *ip = &interps[i];
        if (ip->finished) continue;
        flog("IDBG i=%d kind=%d ev=%d map=%d pc=%d/%d wait=%d inp=%d msga=%d chp=%d sus=%d par=%p route_wait=%d/%d\n",
             i, ip->kind, ip->ctx.event_id, ip->ctx.map_id, ip->pc, ip->ncmd,
             ip->waiting, ip->wait_input, ip->msg_active, ip->choice_pending,
             ip->suspended, (void *)ip->parent, ip->route_waiting, ip->route_target);
    }
}
