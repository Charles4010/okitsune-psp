/* input.h */
#ifndef OK_INPUT_H
#define OK_INPUT_H
#include "common.h"

void input_init(void);
int input_autotest(void);        /* debug driver, only active when autotest.flag exists */
extern u32 g_fake_btn;           /* synthetic PSP_CTRL_* buttons for the debug driver */
void input_poll(void);
int input_held(u32 btn);
int input_trigger(u32 btn);
int input_repeat(u32 btn);
int input_any_trigger(void);
int input_dir(void);          /* 2 down, 4 left, 6 right, 8 up */
int input_dir_trigger(void);

#endif
