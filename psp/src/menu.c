/* menu.c - options, button guide and shop overlays.
 *
 * The original game has no 7-item system menu: the map menu key opens the
 * item list directly (MNKR_ReplaceMenu -> CE1 -> Scene_Item), and saves happen
 * only through the in-game save points (CE132 -> DataManager.saveGame(1)).
 * The Scene_Item-style item screen lives in itemui.c.  The old PSP XMB
 * sceUtilitySavedata dialogs and the 7-item menu were removed at the user's
 * request: saves are the single local save/save00.bin written in-game. */
#include "menu.h"
#include "itemui.h"
#include "game.h"
#include "audio.h"
#include "input.h"
#include "font.h"
#include "gfx.h"
#include "mapscene.h"
#include "interp.h"

u32 g_menu_us = 0;   /* accumulated wall time inside blocking menu loops */

static void draw_panel(void) {
    fill_rect(40, 12, SCREEN_W - 80, SCREEN_H - 24, 10, 10, 40, 230);
    draw_frame(40, 12, SCREEN_W - 80, SCREEN_H - 24, 255, 255, 255, 170);
}

void menu_open(void) {
    /* original: MNKR_ReplaceMenu -> common event 1 ("item direct") -> Scene_Item */
    if (interp_start_common(1) != 0) item_scene();   /* fallback */
}

/* ---- options screen: original MV Scene_Options layout ---- */
static int opt_sel = 0;
static int opt_bgm = 100, opt_bgs = 100, opt_se = 100, opt_filter = 1;

static void psp_keyguide(void) {
    extern void title_bg_draw(void);
    for (;;) {
        input_poll();
        title_bg_draw();
        Tex *t = tex_get("keyguide");
        if (t) draw_quad_tex(t, 0, 0, (f32)SCREEN_W, (f32)SCREEN_H, 0, 0,
                             fbits(0x3F700000u), fbits(0x3F080000u), 255, 255, 255, 255);
        gfx_end();
        if (input_trigger(PSP_CTRL_CROSS) || input_trigger(PSP_CTRL_CIRCLE)) break;
    }
}

/* SELECT / Options key-config entry. */
void menu_keyguide_open(void) { psp_keyguide(); }

void config_menu(void) {
    extern void title_bg_draw(void);
    extern void ui_window(int, int, int, int, u8);
    extern void ui_cursor(int, int, int, int, u8);
    opt_sel = 0;
    for (;;) {
        input_poll();
        title_bg_draw();
        const int bx = 145, by = 77, bw = 188, bh = 116;
        ui_window(bx, by, bw, bh, 235);
        ui_cursor(bx + 7, by + 9 + opt_sel * 17, bw - 14, 17, 255);
        for (int i = 0; i < 6; i++) {
            char nm[16];
            snprintf(nm, sizeof(nm), "opt_l%d", i);
            Tex *lt = tex_get(nm);
            f32 ty = (f32)(by + 10 + i * 17);
            if (lt) draw_quad(lt, (f32)(bx + 11), ty, (f32)lt->w, (f32)lt->h, 255, 255, 255, 255);
            Tex *vt = NULL;
            if (i < 3) {
                int v = i == 0 ? opt_bgm : (i == 1 ? opt_bgs : opt_se);
                char vn[16];
                snprintf(vn, sizeof(vn), "opt_p%d", v / 10);
                vt = tex_get(vn);
            } else if (i == 5) {
                vt = tex_get(opt_filter ? "opt_on" : "opt_off");
            }
            if (vt) draw_quad(vt, (f32)(bx + bw - 10 - vt->w), ty, (f32)vt->w, (f32)vt->h, 255, 255, 255, 255);
        }
        gfx_end();

        if (input_repeat(PSP_CTRL_UP)) { opt_sel = (opt_sel + 5) % 6; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_repeat(PSP_CTRL_DOWN)) { opt_sel = (opt_sel + 1) % 6; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_repeat(PSP_CTRL_LEFT) || input_repeat(PSP_CTRL_RIGHT)) {
            int d = input_repeat(PSP_CTRL_RIGHT) ? 10 : -10;
            if (opt_sel < 3) {
                int *pv = opt_sel == 0 ? &opt_bgm : (opt_sel == 1 ? &opt_bgs : &opt_se);
                *pv += d;
                if (*pv < 0) *pv = 0;
                if (*pv > 100) *pv = 100;
                audio_set_bgm_volume(opt_bgm);
                audio_set_bgs_volume(opt_bgs);
                audio_set_se_volume(opt_se);
                audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0);
            } else if (opt_sel == 5) {
                opt_filter = !opt_filter;
                audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0);
            }
        }
        if ((input_trigger(PSP_CTRL_CIRCLE) && opt_sel == 4) || input_trigger(PSP_CTRL_SELECT)) { psp_keyguide(); }
        if (input_trigger(PSP_CTRL_CROSS)) { audio_se_play("Cancel1", fbits(0x3ECCCCCDu), 0); break; }
    }
}

/* The original has no free "save" command in a menu: saving is done by the
   save-point event (CE132 -> DataManager.saveGame -> save_game).  If an event
   script ever asks for the old Open Save Screen command, write the single
   local slot directly instead of showing the PSP XMB savedata utility. */
void save_open(void) {
    save_game(0);
    audio_se_play("Item3", fbits(0x3F000000u), 0);
}

/* ------------------------------------------------------------------ shop */
static u16 s_type[64], s_id[64], s_price[64];
static int s_n = 0;

static const char *shop_item_name(int i) {
    static char nm[64];
    nm[0] = 0;
    if (s_type[i] == 0) {
        for (int j = 0; j < n_items; j++)
            if (items[j].id == s_id[i]) { snprintf(nm, 64, "%s", items[j].name); break; }
    } else if (s_type[i] == 1) {
        for (int j = 0; j < n_weapons; j++)
            if (weapons[j].id == s_id[i]) { snprintf(nm, 64, "%s", weapons[j].name); break; }
    } else if (s_type[i] == 2) {
        for (int j = 0; j < n_armors; j++)
            if (armors[j].id == s_id[i]) { snprintf(nm, 64, "%s", armors[j].name); break; }
    }
    return nm;
}

static int shop_item_price(int i) {
    if (s_price[i] > 0) return s_price[i];
    if (s_type[i] == 0) {
        for (int j = 0; j < n_items; j++)
            if (items[j].id == s_id[i]) return items[j].price;
    } else if (s_type[i] == 1) {
        for (int j = 0; j < n_weapons; j++)
            if (weapons[j].id == s_id[i]) return weapons[j].price;
    } else if (s_type[i] == 2) {
        for (int j = 0; j < n_armors; j++)
            if (armors[j].id == s_id[i]) return armors[j].price;
    }
    return 0;
}

static int shop_item_price_of(int i) {
    return shop_item_price(i) / 2;
}

void shop_open(const u16 *type, const u16 *id, const u16 *price, int n) {
    for (int i = 0; i < n && i < 64; i++) {
        s_type[i] = type[i];
        s_id[i] = id[i];
        s_price[i] = price[i];
    }
    s_n = n > 64 ? 64 : n;
    if (s_n == 0) return;
    int sel = 0;
    int mode = 0; /* 0 buy, 1 sell */
    for (;;) {
        input_poll();
        gfx_clear(0, 0, 0);
        mapscene_draw();
        draw_panel();
        font_draw("商店", 60, 20, 255, 255, 255, 255, fbits(0x3F800000u));
        char tmp[64];
        snprintf(tmp, sizeof(tmp), "金钱: %d %s", game.gold, sys.currency);
        font_draw(tmp, 260, 20, 255, 255, 120, 255, fbits(0x3F666666u));
        font_draw(mode == 0 ? "购买" : "出售", 60, 40, 255, 255, 255, 255, fbits(0x3F666666u));
        if (mode == 0) {
            for (int i = 0; i < s_n && i < 9; i++) {
                char t2[80];
                snprintf(t2, sizeof(t2), "%s  %d", shop_item_name(i), shop_item_price(i));
                u8 c = i == sel ? 255 : 180;
                if (i == sel) fill_rect(56, 56 + i * 20, 300, 18, 60, 60, 160, 200);
                font_draw(t2, 64, 58 + i * 20, c, c, 255, 255, fbits(0x3F666666u));
            }
        } else {
            int k = 0;
            for (int i = 0; i < s_n && k < 9; i++) {
                int cnt = 0;
                if (s_type[i] == 0) cnt = item_count(s_id[i]);
                else if (s_type[i] == 1) cnt = weapon_count(s_id[i]);
                else cnt = armor_count(s_id[i]);
                if (cnt <= 0) continue;
                char t2[80];
                snprintf(t2, sizeof(t2), "%s x%d  %d", shop_item_name(i), cnt, shop_item_price_of(i));
                u8 c = k == sel ? 255 : 180;
                if (k == sel) fill_rect(56, 56 + k * 20, 300, 18, 60, 60, 160, 200);
                font_draw(t2, 64, 58 + k * 20, c, c, 255, 255, fbits(0x3F666666u));
                k++;
            }
        }
        font_draw("○ 确定  △ 切换   × 离开", 60, 246, 220, 220, 255, 255, fbits(0x3F4CCCCDu));
        gfx_end();
        if (input_repeat(PSP_CTRL_UP)) { sel = (sel + 8) % 9; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_repeat(PSP_CTRL_DOWN)) { sel = (sel + 1) % 9; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_trigger(PSP_CTRL_TRIANGLE)) { mode = 1 - mode; sel = 0; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_trigger(PSP_CTRL_CIRCLE)) {
            if (mode == 0) {
                if (sel < s_n) {
                    int pr = shop_item_price(sel);
                    if (game.gold >= pr) {
                        game.gold -= pr;
                        if (s_type[sel] == 0) item_add(s_id[sel], 1);
                        else if (s_type[sel] == 1) weapon_add(s_id[sel], 1);
                        else armor_add(s_id[sel], 1);
                        audio_se_play("Item3", fbits(0x3F000000u), 0);
                    } else {
                        audio_se_play("Buzzer1", fbits(0x3F000000u), 0);
                    }
                }
            } else {
                /* find k-th owned */
                int k = 0;
                for (int i = 0; i < s_n; i++) {
                    int cnt = 0;
                    if (s_type[i] == 0) cnt = item_count(s_id[i]);
                    else if (s_type[i] == 1) cnt = weapon_count(s_id[i]);
                    else cnt = armor_count(s_id[i]);
                    if (cnt <= 0) continue;
                    if (k == sel) {
                        game.gold += shop_item_price_of(i);
                        if (s_type[i] == 0) item_remove(s_id[i], 1);
                        else if (s_type[i] == 1) { if (game.weapons_cnt[s_id[i]] > 0) game.weapons_cnt[s_id[i]]--; }
                        else { if (game.armors_cnt[s_id[i]] > 0) game.armors_cnt[s_id[i]]--; }
                        audio_se_play("Item3", fbits(0x3F000000u), 0);
                        break;
                    }
                    k++;
                }
            }
        }
        if (input_trigger(PSP_CTRL_CROSS)) break;
    }
}
