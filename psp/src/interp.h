/* interp.h - event interpreter (VX Ace-converted command set) */
#ifndef OK_INTERP_H
#define OK_INTERP_H
#include "common.h"
#include "data.h"

typedef struct Interp Interp;

/* execution context the interpreter operates in */
typedef struct {
    int map_id;
    int event_id;        /* -1 = none */
    int page_index;
    u8 trigger;
    Map *map;
    MapEvent *event;
} InterpCtx;

struct Interp {
    Cmd *cmds;
    int ncmd;
    int pc;
    int waiting;         /* frames left (command 230 or text waits) */
    int wait_input;      /* waiting for confirm (show text) */
    int finished;
    int suspended;       /* paused while a child common event runs */
    u8 kind;             /* 0 event, 1 common, 2 battle */
    u8 nonblocking;      /* parallel common/event: must not lock map input */
    int wait_transfer;   /* paused on command 201 until main reloads map */
    Map *data_map;       /* map owning cmds (event lists); keeps map alive */
    int indent_stack[24];
    int indent_sp;
    /* show text state */
    int msg_active;
    int choice_pending;
    int choice_n;
    char *choice_lines[8];
    int choice_cancel;
    int choice_default;
    int choice_pos;
    int choice_bg;
    int number_pending;
    int number_digits;
    int number_var;
    /* move route waiting */
    int route_waiting;
    int route_target;    /* -1 player, 0 this event, >0 event id */
    InterpCtx ctx;
    Interp *parent;      /* suspended parent waiting for us */
};

void interp_init(Interp *ip);
void interp_set(Interp *ip, Cmd *cmds, int ncmd, const InterpCtx *ctx, u8 kind);
int interp_update(Interp *ip);
int interp_running(const Interp *ip);
int cond_eval(Interp *ip);
void combat_reset_enemy_damage(void);
int audio_param_cmd(const Cmd *c, int idx, char *name, u8 *vol, u8 *pan);

/* global interpreter management */
void interp_system_init(void);
int interp_start_event(int map_id, int event_id, int page, u8 trigger);
int interp_start_common(int common_id);
void interp_start_autorun_commons(void);
void interp_update_parallel_commons(void);
void interp_update_all(void);
int interp_any_running(void);
void interp_clear_all(void);
void interp_debug_dump(void);
/* DTextPicture.js: dynamic text picture (used by CE176 objective hints). */
void dtext_set(const char *text, int size);
const char *dtext_get(void);
int dtext_size(void);
void dtext_clear(void);
extern int interp_transfer_continue;
void interp_after_map_change(int old_map_id, int new_map_id);
int interp_uses_map(Map *m);
Interp *interp_find_event(int map_id, int event_id);
int interp_battle_busy(void);

/* game-over / title transitions handled by caller via these */
extern int pending_gameover;
extern int pending_title;
extern int pending_transfer;      /* 201 executed */

#endif
