/* title.c - title scene (TitleCall plugin: BGM "Okitune_CN") */
#include "common.h"
#include "game.h"
#include "menu.h"
#include "audio.h"
#include "input.h"
#include "font.h"
#include "gfx.h"
#include "mapscene.h"
#include "interp.h"

static int title_sel = 0;
static int title_loaded = 0;
static int title_dbg = 0;
static int title_fadein = 0;   /* 0 = black .. 255 = fully visible */
static int title_openness = 0; /* 0..255: MV window openness (vertical unfold animation) */
static f32 title_scroll = 0;   /* TidyTilingTitleTie: particle layer scroll offset */
static int title_menuopen = 0; /* 0 = "Press START Button" prompt, 1 = menu shown */
static int title_prompt_t = 0; /* blink timer for the prompt */

/* ---- MV window skin drawing (Window.png: 192 design -> 128 tex, 2/3 scale) ---- */
static void win_piece(Tex *s, int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, u8 a) {
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
    draw_quad_tex(s, (f32)dx, (f32)dy, (f32)dw, (f32)dh,
                  (f32)sx / (f32)s->w, (f32)sy / (f32)s->h,
                  (f32)(sx + sw) / (f32)s->w, (f32)(sy + sh) / (f32)s->h,
                  255, 255, 255, a);
}

/* standard MV window: back tile + 9-slice frame (24px corners in 192 design => 16 here) */
static void mv_window(int x, int y, int w, int h, u8 a) {
    Tex *s = tex_get("system/Window");
    if (!s) { fill_rect((f32)x, (f32)y, (f32)w, (f32)h, 30, 34, 48, a); return; }
    int p = 64, m = 16;
    win_piece(s, x, y, w, h, 0, 0, p, p, a);
    for (int ty = 0; ty < h; ty += p)
        for (int tx = 0; tx < w; tx += p) {
            int tw = (tx + p <= w) ? p : (w - tx);
            int th = (ty + p <= h) ? p : (h - ty);
            win_piece(s, x + tx, y + ty, tw, th, 0, p, tw, th, a);
        }
    if (w >= 2 * m && h >= 2 * m) {
        win_piece(s, x + m, y, w - 2 * m, m, p + m, 0, p - 2 * m, m, a);
        win_piece(s, x + m, y + h - m, w - 2 * m, m, p + m, p - m, p - 2 * m, m, a);
        win_piece(s, x, y + m, m, h - 2 * m, p, m, m, p - 2 * m, a);
        win_piece(s, x + w - m, y + m, m, h - 2 * m, p + p - m, m, m, p - 2 * m, a);
        win_piece(s, x, y, m, m, p, 0, m, m, a);
        win_piece(s, x + w - m, y, m, m, p + p - m, 0, m, m, a);
        win_piece(s, x, y + h - m, m, m, p, p - m, m, m, a);
        win_piece(s, x + w - m, y + h - m, m, m, p + p - m, p - m, m, m, a);
    }
}

/* MV selection cursor: 9-slice of skin block (96,96) 48x48 (=> 64,64 32x32 here) */
static void mv_cursor(int x, int y, int w, int h, u8 a) {
    Tex *s = tex_get("system/Window");
    if (!s || w <= 0 || h <= 0) return;
    int p = 64, q = 32, m = 3;
    win_piece(s, x + m, y + m, w - 2 * m, h - 2 * m, p + m, p + m, q - 2 * m, q - 2 * m, a);
    win_piece(s, x + m, y, w - 2 * m, m, p + m, p, q - 2 * m, m, a);
    win_piece(s, x + m, y + h - m, w - 2 * m, m, p + m, p + q - m, q - 2 * m, m, a);
    win_piece(s, x, y + m, m, h - 2 * m, p, p + m, m, q - 2 * m, a);
    win_piece(s, x + w - m, y + m, m, h - 2 * m, p + q - m, p + m, m, q - 2 * m, a);
    win_piece(s, x, y, m, m, p, p, m, m, a);
    win_piece(s, x + w - m, y, m, m, p + q - m, p, m, m, a);
    win_piece(s, x, y + h - m, m, m, p, p + q - m, m, m, a);
    win_piece(s, x + w - m, y + h - m, m, m, p + q - m, p + q - m, m, m, a);
}

/* background + particle layer only (used by the options screen too) */
void title_bg_draw(void) {
    u8 fa = (title_fadein < 255) ? (u8)title_fadein : (u8)255;   /* fade in via vertex alpha */
    gfx_clear(0, 0, 0);
    /* background: titles1/<title1Name>, stretched to the whole screen */
    char logical[128];
    if (sys.title1 && sys.title1[0]) {
        snprintf(logical, sizeof(logical), "titles1/%s", sys.title1);
        Tex *t = tex_get(logical);
        if (t) draw_quad(t, 0, 0, SCREEN_W, SCREEN_H, 255, 255, 255, fa);
    }
    /* TidyTilingTitleTie particle layer: tiled pictures/img, scrolls X slowly */
    {
        Tex *pt = tex_get("pictures/img");
        if (pt) {
            int tw = pt->w, th = pt->h;
            int offx = ((int)title_scroll) % tw;
            if (offx < 0) offx += tw;
            for (int ty = 0; ty < SCREEN_H; ty += th)
                for (int tx = -offx; tx < SCREEN_W; tx += tw)
                    draw_quad(pt, (f32)tx, (f32)ty, (f32)tw, (f32)th, 255, 255, 255, fa);
        }
    }
}

/* exported window helpers for other UI screens (options) */
void ui_window(int x, int y, int w, int h, u8 a) { mv_window(x, y, w, h, a); }
void ui_cursor(int x, int y, int w, int h, u8 a) { mv_cursor(x, y, w, h, a); }

static void title_draw(void) {
    title_bg_draw();
    /* command window: MV Window openness animation (vertical unfold from center) */
    if (title_menuopen && title_openness > 0) {
        int ma = 255;
        const int bx = 296, by = 170, bw = 112, bh = 78;
        f32 sy = (f32)title_openness / fbits(0x437F0000u);   /* /255 */
        gfx_ytransform((f32)(by + bh / 2), sy);
        mv_window(bx, by, bw, bh, (u8)(210 * ma / 255));
        if (title_sel >= 0 && title_sel < 3)
            mv_cursor(bx + 9, by + 5 + title_sel * 20, bw - 15, 20, (u8)ma);
        /* menu labels pre-rendered with the game's own TTF (font_cn.ttf) */
        static const char *tnames[3] = { "tt_start1", "tt_start2", "tt_start3" };
        for (int i = 0; i < 3; i++) {
            Tex *tt = tex_get(tnames[i]);
            if (!tt) continue;
            static const int twid[3] = { 68, 68, 35 };
            f32 tx = (f32)bx + ((f32)bw - (f32)twid[i]) / fbits(0x40000000u);
            f32 ty = (f32)(by + 6 + i * 20);
            /* 继续游戏 is disabled (dimmed) when there is no local save,
               exactly like the original title command window. */
            u8 ta = (i == 1 && !save_exists(0)) ? (u8)110 : (u8)255;
            draw_quad(tt, tx, ty, (f32)tt->w, (f32)tt->h, 255, 255, 255, (u8)(ma * ta / 255));
        }
        /* paw cursor next to the selected row */
        Tex *paw = tex_get("system/Menu_Cursor");
        if (paw) {
            int py = by + 5 + title_sel * 20;
            draw_quad(paw, (f32)(bx - 12), (f32)py, 20, 20, 255, 255, 255, (u8)ma);
        }
        gfx_ytransform_off();
    }
    if (title_fadein >= 255 && !title_menuopen) {
        /* blinking "Press START Button" prompt (START in gold), game TTF texture */
        Tex *tp = tex_get("tt_press");
        int bl = ((title_prompt_t / 30) % 2) ? 255 : 80;
        if (tp) draw_quad(tp, 154, 239, (f32)tp->w, (f32)tp->h, 255, 255, 255, (u8)bl);
    }
}

/* startup splash: developer logo (pictures/staffRoll), like the original game */
void splash_scene(void) {
    flog("splash enter\n");
    /* MadeWithMv (original): image system/MadeWithMv2 at 1024x576 centered.
       FadeIn 100f, Wait 200f (counted concurrently from start), FadeOut 60f; not skippable. */
    const int fade_in = 100, wait = 200, fade_out = 60;
    const int total = wait + fade_out;
    int t = 0;
    while (t < total) {
        input_poll();
        gfx_clear(0, 0, 0);
        Tex *s = tex_get("system/MadeWithMv2");
        if (s) {
            ImgEnt *ie = tex_img_ent("system/MadeWithMv2");
            f32 dw = (ie && ie->mv_w > 0) ? (f32)ie->mv_w * fbits(0x3EF00000u) : (f32)SCREEN_W;
            f32 dh = (ie && ie->mv_h > 0) ? (f32)ie->mv_h * fbits(0x3EF00000u) : (f32)SCREEN_H;
            u8 a = 255;
            if (t < fade_in) a = (u8)(t * 255 / fade_in);
            else if (t >= wait) a = (u8)((total - t) * 255 / fade_out);
            draw_quad(s, (SCREEN_W - dw) / fbits(0x40000000u), (SCREEN_H - dh) / fbits(0x40000000u),
                      dw, dh, 255, 255, 255, a);
        }
        gfx_end();
        t++;
    }
    flog("splash done t=%d\n", t);
}

/* returns 0 continue loop, 1 new game, 2 continue */
int title_scene(void) {
    title_sel = 0;
    title_loaded = 0;
    title_fadein = 0;
    title_openness = 0;
    title_scroll = 0;
    title_menuopen = 0;
    title_prompt_t = 0;
    flog("title_scene enter\n");
    /* title BGM per System.json (titleBgm); TitleCall plugin voice Okitune_CN plays once */
    if (sys.tb_name[0])
        audio_bgm_play(sys.tb_name, sys.tb_vol / fbits(0x42C80000u), 1);
    else
        audio_bgm_play("Okitune_CN", fbits(0x3F666666u), 1);
    flog("title bgm started\n");
    int tframe = 0;
    int autostep = 0;
    u32 tt0 = sceKernelGetSystemTimeLow();
    while (1) {
        input_poll();
        /* SELECT anywhere on the title: open the PSP button guide. */
        if (input_trigger(PSP_CTRL_SELECT)) {
            menu_keyguide_open();
            continue;
        }
        title_scroll += fbits(0x3E99999Au);   /* +0.3 px/frame (MV 0.5 @816 -> 480) */
        title_draw();
        gfx_end();
        tframe++;
        if (tframe == 2 || tframe % 300 == 0) {
            u32 tn = sceKernelGetSystemTimeLow();
            u32 dt = tn - tt0; tt0 = tn;
            flog("title loop %d fps=%d\n", tframe, tframe > 2 && dt ? (int)(300000000u / dt) : 0);
        }
        if (title_fadein < 255) { title_fadein += 4; if (title_fadein > 255) title_fadein = 255; }
        else if (!title_menuopen) {
            title_prompt_t++;
            if (input_trigger(PSP_CTRL_START) || input_trigger(PSP_CTRL_CIRCLE)) {
                title_menuopen = 1;
                title_openness = 0;
                if (title_sel == 1 && !save_exists(0)) title_sel = 0;
                flog("title: menu open\n");
                audio_se_play("Cursor1", fbits(0x3F000000u), 0);
            }
        }
        else if (title_openness < 255) { title_openness += 32; if (title_openness > 255) title_openness = 255; }
        if (tframe == 2) audio_se_play("Okitune_CN", fbits(0x3F666666u), 0);   /* TitleCall: delay 30ms -> play at scene start */
        /* press START / O to open the menu */
        /* press START / O to open the menu */
        /* press START / O to open the menu */
        /* TEMP: auto newgame removed for screenshot */
        if (title_menuopen && title_openness >= 255) {
            if (input_repeat(PSP_CTRL_UP)) {
                for (int k = 0; k < 3; k++) {
                    title_sel = (title_sel + 2) % 3;
                    if (title_sel != 1 || save_exists(0)) break;
                }
                audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0);
            }
            if (input_repeat(PSP_CTRL_DOWN)) {
                for (int k = 0; k < 3; k++) {
                    title_sel = (title_sel + 1) % 3;
                    if (title_sel != 1 || save_exists(0)) break;
                }
                audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0);
            }
            if (input_trigger(PSP_CTRL_CIRCLE)) {
                audio_se_play("Cursor1", fbits(0x3F000000u), 0);
                if (title_sel == 0) {
                    /* original: Scene_Title.commandNewGame -> fadeOutAll() then Scene_Map */
                    for (int f = 1; f <= 40; f++) {
                        input_poll();
                        title_draw();
                        for (int yy = 0; yy < SCREEN_H; yy++) fill_rect(0, (f32)yy, SCREEN_W, 1, 0, 0, 0, (u8)(f * 255 / 40));
                        gfx_end();
                    }
                    return 1;
                }
                if (title_sel == 1) {
                    /* Original: UseOnlyOneSave + replace-menu => Continue loads
                       the single save directly.  No XMB savedata dialog is shown;
                       without a local save the command is disabled above. */
                    if (save_exists(0) && load_game(0) == 0) {
                        flog("title continue: local save00 loaded\n");
                        return 3;
                    }
                    audio_se_play("Buzzer1", fbits(0x3F000000u), 0);
                }
                if (title_sel == 2) config_menu();
            }
        }
        if (input_autotest()) {
            if (autostep == 0 && title_fadein >= 255 && !title_menuopen) {
                g_fake_btn |= PSP_CTRL_START; autostep = 1;
            } else if (autostep == 1 && title_menuopen && title_openness >= 255) {
                g_fake_btn |= PSP_CTRL_CIRCLE; autostep = 2;
            }
        }
    }
}

/* game over screen */
void gameover_scene(void) {
    set_fade(0);
    audio_bgm_stop();
    audio_me_play("Gameover1", fbits(0x3F4CCCCDu));
    int t = 0;
    while (t < 240) {
        input_poll();
        gfx_clear(0, 0, 0);
        fill_rect(0, 0, SCREEN_W, SCREEN_H, 30, 0, 0, 255);
        font_draw("游戏结束", 180, 110, 255, 255, 255, 255, fbits(0x3FB33333u));
        if (t > 30)
            font_draw("按 ○ 返回标题", 175, 160, 220, 220, 220, 255, fbits(0x3F666666u));
        gfx_end();
        t++;
        if (t > 30 && input_trigger(PSP_CTRL_CIRCLE)) break;
    }
}
