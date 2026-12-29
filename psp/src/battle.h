/* battle.h - simplified front-view battle */
#ifndef OK_BATTLE_H
#define OK_BATTLE_H
#include "common.h"
#include "game.h"

int battle_start(int troop_id, int can_escape, int can_lose); /* 1 win, 2 escape, 0 lose */
void battle_abort(void);
int battle_active(void);

void party_add_state(int idx, int state_id);
void party_remove_state(int idx, int state_id);

/* exported damage formula evaluator */
int formula_eval(const char *f, PartyMember *a, void *b_enemy, f32 *out);

#endif
