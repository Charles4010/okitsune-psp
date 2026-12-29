/* input.c - controller input with press/repeat detection */
#include "common.h"
#include "input.h"

static SceCtrlData pad, last_pad;
static u8 prev_held[16];
static int repeat_delay = 12;
static int repeat_rate = 4;

u32 g_fake_btn = 0;

/* Development-only auto-driver switch.  It does nothing in normal play; if a
   file named autotest.flag is put beside EBOOT.PBP the debug driver may feed
   synthetic CIRCLE/START presses so the opening can be regression-tested
   without hand input. */
int input_autotest(void) {
    static int mode = -1;
    if (mode < 0) {
        int fd = ok_io_open("ms0:/PSP/GAME/OKITSUNE/autotest.flag", PSP_O_RDONLY, 0777);
        mode = 0;
        if (fd >= 0) { mode = 1; sceIoClose(fd); }
        flog("autotest mode=%d\n", mode);
    }
    return mode;
}

void input_init(void) {
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    memset(&pad, 0, sizeof(pad));
    memset(&last_pad, 0, sizeof(last_pad));
    memset(prev_held, 0, sizeof(prev_held));
}

void input_poll(void) {
    last_pad = pad;
    sceCtrlPeekBufferPositive(&pad, 1);
    if (g_fake_btn) { pad.Buttons |= g_fake_btn; g_fake_btn = 0; }
    { static u32 lastlog = 0;
      if (pad.Buttons != lastlog) { flog("pad buttons %08x\n", (unsigned)pad.Buttons); lastlog = pad.Buttons; } }
    for (int i = 0; i < 16; i++) {
        int h = (pad.Buttons >> i) & 1;
        int ph = (last_pad.Buttons >> i) & 1;
        if (h && !ph) prev_held[i] = repeat_delay;   /* start repeat countdown */
        if (!h) prev_held[i] = 0;
    }
}

int input_held(u32 btn) { return (pad.Buttons & btn) ? 1 : 0; }

int input_trigger(u32 btn) {
    return (pad.Buttons & btn) && !(last_pad.Buttons & btn);
}

int input_repeat(u32 btn) {
    for (int i = 0; i < 16; i++) {
        if (!((btn >> i) & 1)) continue;
        if (!((pad.Buttons >> i) & 1)) continue;
        if (!((last_pad.Buttons >> i) & 1)) return 1;   /* fresh press: respond immediately */
        if (prev_held[i] > 0) {
            prev_held[i]--;
            if (prev_held[i] == 0) { prev_held[i] = repeat_rate; return 1; }
        }
    }
    return 0;
}

int input_any_trigger(void) {
    return (pad.Buttons & ~last_pad.Buttons) != 0;
}

/* direction: 0 none, 2 down, 4 left, 6 right, 8 up (MV semantics) */
int input_dir(void) {
    if (pad.Buttons & PSP_CTRL_UP) return 8;
    if (pad.Buttons & PSP_CTRL_DOWN) return 2;
    if (pad.Buttons & PSP_CTRL_LEFT) return 4;
    if (pad.Buttons & PSP_CTRL_RIGHT) return 6;
    /* analog */
    int ax = pad.Lx - 128, ay = pad.Ly - 128;
    if (ax > 60) return 6;
    if (ax < -60) return 4;
    if (ay > 60) return 2;
    if (ay < -60) return 8;
    return 0;
}

int input_dir_trigger(void) {
    int d = input_dir();
    int ld = 0;
    if (last_pad.Buttons & PSP_CTRL_UP) ld = 8;
    else if (last_pad.Buttons & PSP_CTRL_DOWN) ld = 2;
    else if (last_pad.Buttons & PSP_CTRL_LEFT) ld = 4;
    else if (last_pad.Buttons & PSP_CTRL_RIGHT) ld = 6;
    return d && d != ld;
}
