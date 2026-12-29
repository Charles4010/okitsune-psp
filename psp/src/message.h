/* message.h - message window, choices, number input */
#ifndef OK_MESSAGE_H
#define OK_MESSAGE_H
#include "common.h"

#define MSG_ROWS 4

void msg_init(void);
void msg_show(const char **lines, int nlines, int bg, int pos);
int msg_busy(void);
void msg_update(void);
void msg_draw(void);
int msg_choice(const char **choices, int n, int cancel_type, int default_idx, int pos, int bg);
int msg_typing(void);
int msg_number(int digits);
void msg_gold_window(void);
void msg_force_close(void);

#endif
