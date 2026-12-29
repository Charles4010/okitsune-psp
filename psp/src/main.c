/* main.c - boot, scene management, main loop */
#include "common.h"
#include <pspdebug.h>
#include "gfx.h"
#include "input.h"
#include "font.h"
#include "audio.h"
#include "data.h"
#include "game.h"
#include "interp.h"
#include "mapscene.h"
#include "message.h"
#include "standing.h"
#include "battle.h"
#include "menu.h"
#include <malloc.h>


PSP_MODULE_INFO("OKITSUNE", 0, 1, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
/* PSP-1000 only leaves ~21 MB for a homebrew process; 24/32 MB requests abort
   before main.  Keep the 20 MB heap and fit into it with the tighter 8 MB
   texture cache below. */
PSP_HEAP_SIZE_KB(20480);

char g_data_path[160] = "ms0:/PSP/GAME/OKITSUNE/data/";
char g_save_path[160] = "ms0:/PSP/GAME/OKITSUNE/save/";
u32 g_flog_us = 0, g_flog_calls = 0;
extern u32 g_menu_us;   /* accumulated time spent inside blocking menus */

/* Real PSP UMD filesystems reject asset file names containing '$', '%', '!',
   brackets, commas, spaces or hyphens even though Windows and PPSSPP open
   them (a failed open on UMD also costs ~10 ms), and they reject long names
   (a 34-byte name failed while a 26-byte name worked; commercial UMDs stay
   at <= 30 bytes).  Any asset path component outside [A-Za-z0-9_.] or longer
   than 30 bytes is stored on disc as '_' + 8 lowercase hex digits of the
   FNV-1a hash of the original component + its extension (<= 30 bytes).
   Apply the same mapping to data paths here; logical names inside the data
   files stay unchanged, and ms0 save/boot-log paths are untouched. */
static int asset_char_safe(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '_' || c == '.';
}
static int asset_comp_safe(const unsigned char *s, size_t n) {
    if (n == 0 || n > 30) return 0;
    for (size_t i = 0; i < n; i++) if (!asset_char_safe(s[i])) return 0;
    return 1;
}
static size_t asset_short_name(const unsigned char *s, size_t n, char *dst, size_t dstsz) {
    static const char hex[] = "0123456789abcdef";
    size_t ext_off = n;
    for (size_t i = n; i > 1; i--) {
        if (s[i - 1] == '.') { ext_off = i - 1; break; }
    }
    size_t ext_len = 0;
    if (ext_off + 1 < n && n - ext_off - 1 <= 6) {
        int ok = 1;
        for (size_t i = ext_off + 1; i < n; i++) if (!asset_char_safe(s[i])) { ok = 0; break; }
        if (ok) ext_len = n - ext_off;
    }
    if (1 + 8 + ext_len + 1 > dstsz) return 0;
    u32 h = 2166136261u;
    for (size_t i = 0; i < n; i++) { h ^= s[i]; h *= 16777619u; }
    size_t o = 0;
    dst[o++] = '_';
    for (int sh = 28; sh >= 0; sh -= 4) dst[o++] = hex[(h >> sh) & 15];
    if (ext_len) { memcpy(dst + o, s + ext_off, ext_len); o += ext_len; }
    return o;
}
static void data_path_safe(const char *path, char *out, size_t outsz) {
    size_t dl = strlen(g_data_path);
    if (outsz == 0) return;
    if (strncmp(path, g_data_path, dl) != 0) {
        snprintf(out, outsz, "%s", path);
        return;
    }
    size_t o = 0;
    for (size_t i = 0; i < dl && o + 1 < outsz; i++) out[o++] = path[i];
    const char *p = path + dl;
    while (*p && o + 1 < outsz) {
        const char *slash = strchr(p, '/');
        size_t n = slash ? (size_t)(slash - p) : strlen(p);
        if (asset_comp_safe((const unsigned char *)p, n)) {
            if (o + n + 1 >= outsz) break;
            memcpy(out + o, p, n); o += n;
        } else {
            char tmp[32];
            size_t m = asset_short_name((const unsigned char *)p, n, tmp, sizeof(tmp));
            if (m == 0 || o + m + 1 >= outsz) break;
            memcpy(out + o, tmp, m); o += m;
        }
        if (slash) { out[o++] = '/'; p = slash + 1; } else break;
    }
    out[o] = 0;
}

int ok_io_open(const char *path, int flags, int mode) {
    char sp[512];
    data_path_safe(path, sp, sizeof(sp));
    int fd = sceIoOpen(sp, flags, mode);
    if (fd >= 0) return fd;
    if (strncmp(sp, "disc0:", 6) != 0) return fd;
    { char up[512]; int i;
      for (i = 0; sp[i] && i < 511; i++) up[i] = (sp[i] >= 'a' && sp[i] <= 'z') ? sp[i] - 32 : sp[i];
      up[i] = 0;
      return sceIoOpen(up, flags, mode); }
}

void flog(const char *fmt, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    u32 ft0 = sceKernelGetSystemTimeLow();
    int fd = ok_io_open("ms0:/PSP/GAME/OKITSUNE/boot.log", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (fd >= 0) {
        sceIoWrite(fd, buf, (int)strlen(buf));
        sceIoClose(fd);
    }
    g_flog_us += sceKernelGetSystemTimeLow() - ft0;
    g_flog_calls++;
}

static void init_paths(void) {
    char p[256];
    snprintf(p, sizeof(p), "%ssys.bin", g_data_path);
    int fd = ok_io_open(p, PSP_O_RDONLY, 0777);
    if (fd >= 0) { sceIoClose(fd); }
    else {
        snprintf(g_data_path, sizeof(g_data_path), "disc0:/PSP_GAME/USRDIR/data/");
        snprintf(p, sizeof(p), "%ssys.bin", g_data_path);
        fd = ok_io_open(p, PSP_O_RDONLY, 0777);
        if (fd >= 0) sceIoClose(fd);
    }
    sceIoMkdir("ms0:/PSP/GAME/OKITSUNE", 0777);
    sceIoMkdir(g_save_path, 0777);
}

int title_scene(void);
void splash_scene(void);
void gameover_scene(void);

void logx(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

void mem_log(const char *tag) {
    struct mallinfo mi = mallinfo();
    flog("MEM %s arena=%u used=%u free=%u\n", tag,
         (unsigned)mi.arena, (unsigned)mi.uordblks, (unsigned)mi.fordblks);
}

void fatal(const char *fmt, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    flog("FATAL: %s\n", buf);
    sceKernelDelayThread(3 * 1000 * 1000);
    sceKernelExitGame();
}

void *xmalloc(u32 size) {
    if (size > 1000000u)
        flog("BIG malloc %u caller=%08x self=%08x\n", size, (unsigned)__builtin_return_address(0), (unsigned)(u32)&xmalloc);
    void *p = malloc(size ? size : 1);
    if (!p) fatal("out of memory (%u bytes)\n", size);
    memset(p, 0, size);
    return p;
}

void *xcalloc(u32 size) {
    return xmalloc(size);
}

char *xstrdup(const char *s) {
    if (!s) s = "";
    u32 n = strlen(s) + 1;
    char *p = xmalloc(n);
    memcpy(p, s, n);
    return p;
}

static int exit_callback(int arg1, int arg2, void *common) {
    (void)arg1; (void)arg2; (void)common;
    sceKernelExitGame();
    return 0;
}

static int callback_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

static int setup_callbacks(void) {
    int thid = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);
    return thid;
}

/* Maps that a continuing event interpreter still reads commands from after
   a 201 transfer.  Freed as soon as no unfinished interpreter refers to them. */
static Map *retired_maps[16];
static int n_retired = 0;

static void retire_map(Map *m) {
    if (!m) return;
    if (n_retired < 16) retired_maps[n_retired++] = m;
    else flog("retire_map: retired list full, leaking map %04x\n", m->id);
}

static void sweep_retired_maps(void) {
    int i = 0;
    while (i < n_retired) {
        if (!interp_uses_map(retired_maps[i])) {
            map_free(retired_maps[i]);
            retired_maps[i] = retired_maps[--n_retired];
        } else {
            i++;
        }
    }
}

static void run_game(void) {
    standing_reset();
    interp_system_init();
    interp_start_autorun_commons();
    mapscene_init(player.map_id, player.x, player.y, player.dir);
    mem_log("after initial map init");
    flog("run_game map=%d %dx%d events=%d\n", player.map_id,
         cur_map ? cur_map->w : 0, cur_map ? cur_map->h : 0,
         cur_map ? cur_map->nevents : 0);
    int frame = 0;
    int autotick = 0;
    int auto_stage = 0;
    u32 fps_t0 = sceKernelGetSystemTimeLow();
    u32 t_upd = 0, t_draw = 0, t_end = 0;
    u32 a_fl = 0, a_sw = 0, a_vt = 0, a_fu = 0, a_dc = 0, a_da = 0;
    u32 a_fin = 0, a_sy = 0, a_vb = 0, a_sp = 0, a_menu = 0, a_flog = 0, a_flogc = 0;
    int slow_logs = 0;
    while (1) {
        u32 p_fl = gfx_st_flushes, p_sw = gfx_st_texsw, p_vt = gfx_st_verts;
        u32 p_fu = gfx_st_flush_us, p_dc = gfx_st_dcache_us, p_da = gfx_st_drawarray_us;
        u32 p_fin = gfx_st_finish_us, p_sy = gfx_st_sync_us, p_vb = gfx_st_vblank_us, p_sp = gfx_st_swap_us;
        u32 p_menu = g_menu_us, p_flog = g_flog_us, p_flogc = g_flog_calls;
        u32 ta = sceKernelGetSystemTimeLow();
        input_poll();
        mapscene_update();
        u32 tb = sceKernelGetSystemTimeLow();
        mapscene_draw();
        u32 tc = sceKernelGetSystemTimeLow();
        gfx_end();
        u32 td = sceKernelGetSystemTimeLow();
        t_upd += tb - ta; t_draw += tc - tb; t_end += td - tc;
        u32 d_fl = gfx_st_flushes - p_fl, d_sw = gfx_st_texsw - p_sw, d_vt = gfx_st_verts - p_vt;
        u32 d_fu = gfx_st_flush_us - p_fu, d_dc = gfx_st_dcache_us - p_dc, d_da = gfx_st_drawarray_us - p_da;
        u32 d_fin = gfx_st_finish_us - p_fin, d_sy = gfx_st_sync_us - p_sy;
        u32 d_vb = gfx_st_vblank_us - p_vb, d_sp = gfx_st_swap_us - p_sp;
        u32 d_menu = g_menu_us - p_menu, d_flog = g_flog_us - p_flog, d_flogc = g_flog_calls - p_flogc;
        a_fl += d_fl; a_sw += d_sw; a_vt += d_vt; a_fu += d_fu; a_dc += d_dc; a_da += d_da;
        a_fin += d_fin; a_sy += d_sy; a_vb += d_vb; a_sp += d_sp; a_menu += d_menu;
        a_flog += d_flog; a_flogc += d_flogc;
        frame++;
        if ((tb - ta > 20000 || tc - tb > 20000 || td - tc > 30000) && slow_logs < 40) {
            slow_logs++;
            flog("SLOW f=%d map=%d upd=%u draw=%u end=%u menu=%u flog=%u/%u flushes=%u texsw=%u verts=%u flushu=%u dcache=%u drawarr=%u fin=%u sync=%u vbl=%u swap=%u\n",
                 frame, player.map_id, (unsigned)(tb - ta), (unsigned)(tc - tb), (unsigned)(td - tc),
                 (unsigned)d_menu, (unsigned)d_flog, (unsigned)d_flogc, (unsigned)d_fl, (unsigned)d_sw,
                 (unsigned)d_vt, (unsigned)d_fu, (unsigned)d_dc, (unsigned)d_da, (unsigned)d_fin,
                 (unsigned)d_sy, (unsigned)d_vb, (unsigned)d_sp);
        }
        if (frame == 1 || frame % 300 == 0) {
            u32 now = sceKernelGetSystemTimeLow();
            u32 dt = now - fps_t0; fps_t0 = now;
            flog("frame %d map %d pos %d,%d fps=%d upd=%d draw=%d end=%d\n", frame, player.map_id, player.x, player.y,
                 dt ? (int)(300000000u / dt) : 0, (int)(t_upd/300), (int)(t_draw/300), (int)(t_end/300));
            flog("stats flushes=%u texsw=%u verts=%u flushu=%u dcache=%u drawarr=%u fin=%u sync=%u vbl=%u swap=%u menu=%u flogCalls=%u flogu=%u\n",
                 a_fl/300, a_sw/300, a_vt/300, a_fu/300, a_dc/300, a_da/300, a_fin/300, a_sy/300,
                 a_vb/300, a_sp/300, a_menu/300, a_flogc, a_flog/300);
            if (input_autotest()) { interp_debug_dump(); mapscene_debug_dump(); }
            t_upd = t_draw = t_end = 0;
            a_fl = a_sw = a_vt = a_fu = a_dc = a_da = 0;
            a_fin = a_sy = a_vb = a_sp = a_menu = a_flog = a_flogc = 0;
        }
        if (input_autotest() && frame % 30 == 0) mapscene_debug_dump();
        /* transfers */
        if (scene_transfer_pending) {
            if (interp_transfer_continue) {
                /* 201: keep the event interpreter and its command list alive,
                   swap maps, then let it continue at the next command. */
                Map *old_map = cur_map;
                int old_map_id = old_map ? old_map->id : -1;
                cur_map = NULL;   /* detach so mapscene_init leaves old cmds alive */
                mapscene_init(player.map_id, player.x, player.y, player.dir);
                interp_after_map_change(old_map_id, player.map_id);
                retire_map(old_map);
                mem_log("after transfer init");
            } else {
                interp_clear_all();
                mapscene_free();
                mapscene_init(player.map_id, player.x, player.y, player.dir);
            }
            scene_transfer_pending = 0;
        }
        sweep_retired_maps();
        if (pending_gameover) {
            pending_gameover = 0;
            interp_clear_all();
            gameover_scene();
            return; /* back to title */
        }
        if (pending_title) {
            pending_title = 0;
            interp_clear_all();
            return;
        }
        /* debug regression driver: dismiss message/choice prompts a few frames
           after they open.  Only active if autotest.flag exists on the memstick. */
        if (input_autotest() && msg_busy()) {
            if (++autotick >= 24) { g_fake_btn |= PSP_CTRL_CIRCLE; autotick = 0; }
        } else {
            autotick = 0;
        }

        /* Regression autopilot: after the opening is free-roam on map1, walk
           to the main-hall door and press the action button.  It only runs
           with autotest.flag; normal play is entirely untouched. */
        /* Do not start walking before map1's opening event69 has started: a
           stray move would kill the cam_free flag and cancel its script scroll. */
        if (input_autotest() && frame > 300 && !interp_any_running() && !msg_busy() &&
            !mapscene_player_moving() && player.map_id == 1) {
            if (auto_stage == 0) {
                if (player.y > 18) g_fake_btn |= PSP_CTRL_UP;
                else auto_stage = 1;
            } else if (auto_stage == 1) {
                if (player.x > 19) g_fake_btn |= PSP_CTRL_LEFT;
                else auto_stage = 2;
            } else if (auto_stage == 2) {
                if (player.y > 5) g_fake_btn |= PSP_CTRL_UP;
                else auto_stage = 3;
            } else if (auto_stage == 3) {
                /* action front now only matches normal-priority events; event16 at19,4 is prio0 trigger1 -> walk instead */
                g_fake_btn |= PSP_CTRL_UP;
                auto_stage = 4;
                flog("autopilot: walk up at shrine door (19,5)\n");
            }
        } else if (input_autotest() && !interp_any_running() && !msg_busy() &&
                   !mapscene_player_moving() && player.map_id == 5) {
            if (auto_stage == 4) {
                if (player.x < 9) g_fake_btn |= PSP_CTRL_RIGHT;
                else auto_stage = 5;
            } else if (auto_stage == 5 && player.x == 9 && player.y == 12) {
                g_fake_btn |= PSP_CTRL_CIRCLE;
                auto_stage = 6;
                flog("autopilot: action at bamboo tubes (9,12)\n");
            } else if (auto_stage == 6) {
                if (player.x > 8) g_fake_btn |= PSP_CTRL_LEFT;
                else auto_stage = 7;
            } else if (auto_stage == 7) {
                if (player.y < 12) g_fake_btn |= PSP_CTRL_DOWN;
                else auto_stage = 8;
            } else if (auto_stage == 8 && player.x == 8 && player.y == 12) {
                /* exit page1 is prio0 trigger1 -> walk down (not action) */
                g_fake_btn |= PSP_CTRL_DOWN;
                auto_stage = 9;
                flog("autopilot: walk down at map5 exit (8,12)\n");
            }
        }
    }
}

/* dev-only story-jump: ms0:/PSP/GAME/OKITSUNE/devjump.txt line1 = map x y dir.
   Used only for targeted regression checks; absent file => normal play. */
static void try_devjump(void) {
    FILE *f = fopen("ms0:/PSP/GAME/OKITSUNE/devjump.txt", "r");
    if (!f) return;
    int m = 0, x = 0, y = 0, d = 2;
    if (fscanf(f, "%d %d %d %d", &m, &x, &y, &d) == 4 && m > 0) {
        player.map_id = (u16)m; player.x = (u16)x; player.y = (u16)y; player.dir = (u8)d;
        flog("devjump -> map %d %d,%d dir %d\n", m, x, y, d);
        char line[1024];
        if (fgets(line, sizeof line, f)) {
            char *tok = strtok(line, ", \t\r\n");
            while (tok) { int v = atoi(tok); if (v > 0 && v < MAX_SWITCHES) sw_set(v, 1); tok = strtok(NULL, ", \t\r\n"); }
            flog("devjump switches loaded\n");
        }
    }
    fclose(f);
}

/* dev-only story-jump snapshot for side-by-side comparison.  Only read right
   after New Game when ms0:/PSP/GAME/OKITSUNE/devjump.txt exists; normal play
   (no file) is unchanged.  line1: map x y dir; line2: comma switch ids;
   line3: comma var=value pairs. */
int main(void) {
    setup_callbacks();
    scePowerSetClockFrequency(333, 333, 166);
    /* Do NOT use pspDebugScreenInit(): it sets an 8888 framebuffer through
       sceDisplaySetFrameBuf(IMMEDIATE) and conflicts with the GU setup on real
       PSP hardware.  Use the native display mode init and let GU own the
       framebuffers (matches the PSPSDK GU samples). */
    sceDisplaySetMode(PSP_DISPLAY_MODE_LCD, SCREEN_W, SCREEN_H);
    srand(0x12345678 ^ sceKernelLibcTime(NULL));
    flog("=== boot ===\n");
    init_paths();
    flog("data path: %s\n", g_data_path);
    gfx_init();
    flog("gfx init ok\n");
    input_init();
    data_init();
    flog("data init ok title=%s start=%d,%d,%d\n", sys.game_title, sys.start_map, sys.start_x, sys.start_y);
    mem_log("after data");
    font_init();
    flog("font init ok\n");
    mem_log("after font");
    audio_init();
    flog("audio init ok\n");
    mem_log("after audio");
    interp_system_init();
    splash_scene();
    /* main flow */
    while (1) {
        int sel = title_scene();
        flog("title sel=%d\n", sel);
        if (sel == 1) {
            game_newgame();
        } else if (sel == 2) {
            /* continue: last save */
            if (load_game(0) == 0) {
            } else {
                game_newgame();
            }
        } else if (sel == 3) {
            /* loaded from the title load screen: state already in memory */
        }
        try_devjump();
        run_game();
        interp_clear_all();
        mapscene_free();
        sweep_retired_maps();
        tex_release_all();
    }
    return 0;
}
