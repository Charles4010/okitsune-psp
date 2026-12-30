/* menu.c - pause menu, save/load, shop (blocking overlay scenes) */
#include "menu.h"
#include "game.h"
#include "battle.h"
#include "message.h"
#include "audio.h"
#include "input.h"
#include "font.h"
#include "gfx.h"
#include "mapscene.h"
#include "interp.h"
#include <psputility.h>
#include <psputility_savedata.h>
#include <psputility_sysparam.h>

u32 g_menu_us = 0;   /* accumulated wall time inside blocking menu loops */

static void draw_panel(void) {
    fill_rect(40, 12, SCREEN_W - 80, SCREEN_H - 24, 10, 10, 40, 230);
    draw_frame(40, 12, SCREEN_W - 80, SCREEN_H - 24, 255, 255, 255, 170);
}

static void menu_loop(void) {
    static const char *items[8] = { "物品", "技能", "装备", "状态", "存档", "设置", "结束游戏", NULL };
    int sel = 0;
    int n = 0;
    while (items[n]) n++;
    if (!sys.menu_cmds[0]) return;
    u32 mt0 = sceKernelGetSystemTimeLow();
    for (;;) {
        input_poll();
        gfx_clear(0, 0, 0);
        mapscene_draw();
        draw_panel();
        font_draw("菜单", 60, 20, 255, 255, 255, 255, fbits(0x3F800000u));
        for (int i = 0; i < n; i++) {
            u8 c = i == sel ? 255 : 180;
            if (i == sel) fill_rect(56, 44 + i * 24, 200, 20, 60, 60, 160, 200);
            font_draw(items[i], 64, 46 + i * 24, c, c, 255, 255, fbits(0x3F666666u));
        }
        /* party mini status */
        for (int i = 0; i < game.party_n; i++) {
            PartyMember *m = &game.party[i];
            char tmp[80];
            snprintf(tmp, sizeof(tmp), "%s  Lv%d  HP %d/%d  MP %d/%d", m->name, m->level,
                     m->hp, m->maxhp, m->mp, m->maxmp);
            font_draw(tmp, 280, 44 + i * 22, 220, 220, 255, 255, fbits(0x3F4CCCCDu));
        }
        gfx_end();
        if (input_repeat(PSP_CTRL_UP)) { sel = (sel + n - 1) % n; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_repeat(PSP_CTRL_DOWN)) { sel = (sel + 1) % n; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_trigger(PSP_CTRL_CIRCLE)) {
            if (sel == 0) item_menu();
            else if (sel == 1) skill_menu();
            else if (sel == 2) equip_menu();
            else if (sel == 3) status_menu();
            else if (sel == 4) save_open();
            else if (sel == 5) config_menu();
            else if (sel == 6) break;
        }
        if (input_trigger(PSP_CTRL_CROSS) || input_trigger(PSP_CTRL_TRIANGLE)) break;
    }
    g_menu_us += sceKernelGetSystemTimeLow() - mt0;
}

void menu_open(void) {
    /* original: MNKR_ReplaceMenu -> common event 1 ("item direct") -> Scene_Item */
    if (interp_start_common(1) != 0) menu_loop();   /* fallback */
}

/* START / Triangle: the port's full system menu (item/skill/equip/status/save/options). */
void menu_system_open(void) { menu_loop(); }

/* ------------------------------------------------------------------ items */
void item_menu(void) {
    int sel = 0;
    for (;;) {
        input_poll();
        gfx_clear(0, 0, 0);
        mapscene_draw();
        draw_panel();
        font_draw("物品", 60, 20, 255, 255, 255, 255, fbits(0x3F800000u));
        int shown = 0;
        int k = 0;
        for (int i = 1; i < MAX_ITEMS; i++) {
            if (game.items[i] <= 0) continue;
            Item *it = NULL;
            for (int j = 0; j < n_items; j++)
                if (items[j].id == i) { it = &items[j]; break; }
            if (!it) continue;
            if (k >= sel && shown < 8) {
                char tmp[64];
                snprintf(tmp, sizeof(tmp), "%s x%d", it->name, game.items[i]);
                u8 c = k == sel ? 255 : 180;
                if (k == sel) fill_rect(56, 40 + shown * 22, 280, 20, 60, 60, 160, 200);
                font_draw(tmp, 64, 42 + shown * 22, c, c, 255, 255, fbits(0x3F666666u));
                shown++;
            }
            k++;
        }
        gfx_end();
        if (input_repeat(PSP_CTRL_UP)) { if (sel > 0) sel--; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_repeat(PSP_CTRL_DOWN)) { if (sel < k - 1) sel++; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_trigger(PSP_CTRL_CIRCLE)) {
            /* use item on first party member */
            int use_id = 0;
            int kk = 0;
            for (int i = 1; i < MAX_ITEMS; i++) {
                if (game.items[i] <= 0) continue;
                if (kk == sel) { use_id = i; break; }
                kk++;
            }
            if (use_id) {
                Item *it = NULL;
                for (int j = 0; j < n_items; j++)
                    if (items[j].id == use_id) { it = &items[j]; break; }
                if (it && game.party_n > 0) {
                    PartyMember *m = &game.party[0];
                    f32 v = 0;
                    formula_eval(it->formula, m, NULL, &v);
                    if (it->dmg_type == 2) {
                        m->hp += (int)v;
                        if (m->hp > m->maxhp) m->hp = m->maxhp;
                    } else if (it->dmg_type == 4) {
                        m->mp += (int)v;
                        if (m->mp > m->maxmp) m->mp = m->maxmp;
                    }
                    if (it->consumable) item_remove(use_id, 1);
                    audio_se_play("Item3", fbits(0x3F000000u), 0);
                }
            }
        }
        if (input_trigger(PSP_CTRL_CROSS)) break;
    }
}


/* original Scene_Item: two category tabs (物品 / 重要物品) with item list */
void item_scene(void) {
    int tab = 0;   /* 0 = 物品, 1 = 重要物品 */
    int sel = 0;
    for (;;) {
        input_poll();
        gfx_clear(0, 0, 0);
        mapscene_draw();
        draw_panel();
        /* tab bar */
        {
            u8 c0 = tab == 0 ? 255 : 140;
            u8 c1 = tab == 1 ? 255 : 140;
            font_draw("物品", 120, 16, c0, c0, 255, 255, fbits(0x3F800000u));
            font_draw("重要物品", 300, 16, c1, c1, 255, 255, fbits(0x3F800000u));
            if (tab == 0) fill_rect(116, 40, 60, 2, 255, 255, 255, 220);
            else fill_rect(296, 40, 100, 2, 255, 255, 255, 220);
        }
        /* list */
        int k = 0, shown = 0, total = 0;
        for (int i = 1; i < MAX_ITEMS; i++) {
            if (game.items[i] <= 0) continue;
            Item *it = NULL;
            for (int j = 0; j < n_items; j++)
                if (items[j].id == i) { it = &items[j]; break; }
            if (!it) continue;
            if ((it->itype == 2) != (tab == 1)) continue;
            total++;
            if (k >= sel && shown < 8) {
                char tmp[64];
                snprintf(tmp, sizeof(tmp), "%s x%d", it->name, game.items[i]);
                u8 c = k == sel ? 255 : 180;
                if (k == sel) fill_rect(56, 52 + shown * 22, 280, 20, 60, 60, 160, 200);
                font_draw(tmp, 64, 54 + shown * 22, c, c, 255, 255, fbits(0x3F666666u));
                shown++;
            }
            k++;
        }
        gfx_end();
        if ((input_trigger(PSP_CTRL_LEFT) || input_trigger(PSP_CTRL_LTRIGGER)) && tab != 0) { tab = 0; sel = 0; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if ((input_trigger(PSP_CTRL_RIGHT) || input_trigger(PSP_CTRL_RTRIGGER)) && tab != 1) { tab = 1; sel = 0; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_repeat(PSP_CTRL_UP)) { if (sel > 0) sel--; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_repeat(PSP_CTRL_DOWN)) { if (sel < total - 1) sel++; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_trigger(PSP_CTRL_CIRCLE)) {
            int use_id = 0;
            int kk = 0;
            for (int i = 1; i < MAX_ITEMS; i++) {
                if (game.items[i] <= 0) continue;
                Item *it2 = NULL;
                for (int j = 0; j < n_items; j++)
                    if (items[j].id == i) { it2 = &items[j]; break; }
                if (!it2) continue;
                if ((it2->itype == 2) != (tab == 1)) continue;
                if (kk == sel) { use_id = i; break; }
                kk++;
            }
            if (use_id) {
                Item *it = NULL;
                for (int j = 0; j < n_items; j++)
                    if (items[j].id == use_id) { it = &items[j]; break; }
                if (it && game.party_n > 0) {
                    PartyMember *m = &game.party[0];
                    f32 v = 0;
                    formula_eval(it->formula, m, NULL, &v);
                    if (it->dmg_type == 2) {
                        m->hp += (int)v;
                        if (m->hp > m->maxhp) m->hp = m->maxhp;
                    } else if (it->dmg_type == 4) {
                        m->mp += (int)v;
                        if (m->mp > m->maxmp) m->mp = m->maxmp;
                    }
                    if (it->consumable) item_remove(use_id, 1);
                    audio_se_play("Item3", fbits(0x3F000000u), 0);
                }
            }
        }
        if (input_trigger(PSP_CTRL_CROSS)) break;
    }
}

void skill_menu(void) {
    int sel = 0;
    PartyMember *m = &game.party[0];
    for (;;) {
        input_poll();
        gfx_clear(0, 0, 0);
        mapscene_draw();
        draw_panel();
        font_draw("技能", 60, 20, 255, 255, 255, 255, fbits(0x3F800000u));
        int k = 0;
        for (int i = 0; i < n_skills; i++) {
            int have = skills[i].id == 1;
            for (int j = 0; j < m->nlearned; j++)
                if (m->learned[j] == skills[i].id) have = 1;
            if (!have) continue;
            char tmp[64];
            snprintf(tmp, sizeof(tmp), "%s  MP%d", skills[i].name, skills[i].mp_cost);
            u8 c = k == sel ? 255 : 180;
            if (k == sel) fill_rect(56, 40 + (k % 8) * 22, 280, 20, 60, 60, 160, 200);
            font_draw(tmp, 64, 42 + (k % 8) * 22, c, c, 255, 255, fbits(0x3F666666u));
            k++;
        }
        gfx_end();
        if (input_repeat(PSP_CTRL_UP)) { if (sel > 0) sel--; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_repeat(PSP_CTRL_DOWN)) { if (sel < k - 1) sel++; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_trigger(PSP_CTRL_CROSS)) break;
        if (input_trigger(PSP_CTRL_CIRCLE)) { audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
    }
}

void equip_menu(void) {
    int sel = 0;
    PartyMember *m = &game.party[0];
    for (;;) {
        input_poll();
        gfx_clear(0, 0, 0);
        mapscene_draw();
        draw_panel();
        font_draw("装备", 60, 20, 255, 255, 255, 255, fbits(0x3F800000u));
        static const char *slots[5] = { "武器", "盾", "头部", "身体", "饰品" };
        for (int i = 0; i < 5; i++) {
            char tmp[80];
            const char *eqname = "";
            int eid = m->equips[i];
            if (eid > 0) {
                if (i == 0 && eid < 64) eqname = weapons[eid - 1].name;
                else if (i > 0 && eid < 64) eqname = armors[eid - 1].name;
            }
            snprintf(tmp, sizeof(tmp), "%s: %s", slots[i], eqname);
            u8 c = i == sel ? 255 : 180;
            if (i == sel) fill_rect(56, 40 + i * 24, 280, 20, 60, 60, 160, 200);
            font_draw(tmp, 64, 42 + i * 24, c, c, 255, 255, fbits(0x3F666666u));
        }
        gfx_end();
        if (input_repeat(PSP_CTRL_UP)) { sel = (sel + 4) % 5; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_repeat(PSP_CTRL_DOWN)) { sel = (sel + 1) % 5; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_trigger(PSP_CTRL_CROSS)) break;
        if (input_trigger(PSP_CTRL_CIRCLE)) { audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
    }
}

void status_menu(void) {
    for (;;) {
        input_poll();
        gfx_clear(0, 0, 0);
        mapscene_draw();
        draw_panel();
        font_draw("状态", 60, 20, 255, 255, 255, 255, fbits(0x3F800000u));
        for (int i = 0; i < game.party_n; i++) {
            PartyMember *m = &game.party[i];
            char tmp[96];
            snprintf(tmp, sizeof(tmp), "%s  Lv%d  HP%d/%d  MP%d/%d", m->name, m->level, m->hp, m->maxhp, m->mp, m->maxmp);
            font_draw(tmp, 60, 46 + i * 24, 230, 230, 255, 255, fbits(0x3F666666u));
            snprintf(tmp, sizeof(tmp), "攻%d 防%d 魔攻%d 魔防%d 敏%d 运%d", m->atk, m->def, m->mat, m->mdf, m->agi, m->luk);
            font_draw(tmp, 60, 60 + i * 24, 200, 200, 255, 255, fbits(0x3F400000u));
        }
        gfx_end();
        if (input_trigger(PSP_CTRL_CROSS) || input_trigger(PSP_CTRL_CIRCLE)) break;
    }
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

/* ------------------------------------------------------------------ save */
static int save_slot = 0;

static void save_screen(void) {
    for (;;) {
        input_poll();
        gfx_clear(0, 0, 0);
        mapscene_draw();
        draw_panel();
        font_draw("存档", 60, 20, 255, 255, 255, 255, fbits(0x3F800000u));
        for (int i = 0; i < 10; i++) {
            char tmp[64];
            if (save_exists(i))
                snprintf(tmp, sizeof(tmp), "存档 %d  - 已有记录", i + 1);
            else
                snprintf(tmp, sizeof(tmp), "存档 %d  - 空", i + 1);
            u8 c = i == save_slot ? 255 : 180;
            if (i == save_slot) fill_rect(56, 40 + i * 20, 240, 18, 60, 60, 160, 200);
            font_draw(tmp, 64, 42 + i * 20, c, c, 255, 255, fbits(0x3F666666u));
        }
        font_draw("○ 保存   × 返回", 280, 240, 220, 220, 255, 255, fbits(0x3F4CCCCDu));
        gfx_end();
        if (input_repeat(PSP_CTRL_UP)) { save_slot = (save_slot + 9) % 10; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_repeat(PSP_CTRL_DOWN)) { save_slot = (save_slot + 1) % 10; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_trigger(PSP_CTRL_CIRCLE)) {
            save_game(save_slot);
            audio_se_play("Item3", fbits(0x3F000000u), 0);
            /* brief notice */
            for (int f = 0; f < 40; f++) {
                input_poll();
                gfx_clear(0, 0, 0);
                mapscene_draw();
                fill_rect(140, 120, 200, 30, 0, 0, 40, 240);
                font_draw("已保存！", 200, 126, 255, 255, 255, 255, fbits(0x3F800000u));
                gfx_end();
            }
            return;
        }
        if (input_trigger(PSP_CTRL_CROSS)) return;
    }
}

static void load_screen(void) {
    for (;;) {
        input_poll();
        gfx_clear(0, 0, 0);
        mapscene_draw();
        draw_panel();
        font_draw("读档", 60, 20, 255, 255, 255, 255, fbits(0x3F800000u));
        for (int i = 0; i < 10; i++) {
            char tmp[64];
            if (save_exists(i))
                snprintf(tmp, sizeof(tmp), "存档 %d  - 已有记录", i + 1);
            else
                snprintf(tmp, sizeof(tmp), "存档 %d  - 空", i + 1);
            u8 c = i == save_slot ? 255 : 180;
            if (i == save_slot) fill_rect(56, 40 + i * 20, 240, 18, 60, 60, 160, 200);
            font_draw(tmp, 64, 42 + i * 20, c, c, 255, 255, fbits(0x3F666666u));
        }
        gfx_end();
        if (input_repeat(PSP_CTRL_UP)) { save_slot = (save_slot + 9) % 10; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_repeat(PSP_CTRL_DOWN)) { save_slot = (save_slot + 1) % 10; audio_se_play("Cursor1", fbits(0x3ECCCCCDu), 0); }
        if (input_trigger(PSP_CTRL_CIRCLE)) {
            if (load_game(save_slot) == 0) {
                audio_se_play("Item3", fbits(0x3F000000u), 0);
                pending_transfer = 1;
                scene_transfer_pending = 1;
                return;
            }
        }
        if (input_trigger(PSP_CTRL_CROSS)) return;
    }
}

/* ---- PSP system save dialog (sceUtilitySavedata) ---- */
#define SD_BUF_SIZE (64 * 1024)

static int sd_dialog(int is_save, u8 *buf, u32 cap, u32 *iosize, int bg) {
    static SceUtilitySavedataParam p;
    memset(&p, 0, sizeof(p));
    p.base.size = sizeof(SceUtilitySavedataParam);
    int lang = 1;
    sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &lang);
    p.base.language = lang;
    p.base.buttonSwap = 0;
    p.base.graphicsThread = 17;
    p.base.accessThread = 19;
    p.base.fontThread = 18;
    p.base.soundThread = 16;
    p.mode = is_save ? PSP_UTILITY_SAVEDATA_SAVE : PSP_UTILITY_SAVEDATA_LOAD;
    p.overwrite = 1;
    strncpy(p.gameName, "OKITSUNE", 12);
    strncpy(p.saveName, "OKITSUNE", 19);
    strncpy(p.fileName, "DATA.BIN", 12);
    strcpy(p.sfoParam.title, "OKITSUNE");
    strcpy(p.sfoParam.savedataTitle, "OKITSUNE");
    p.dataBuf = buf;
    p.dataBufSize = cap;
    p.dataSize = is_save ? *iosize : 0;

    gfx_clear(0, 0, 0);
    if (bg == 1) { extern void title_bg_draw(void); title_bg_draw(); }
    else mapscene_draw();
    gfx_end();
    int r = sceUtilitySavedataInitStart(&p);
    flog("savedata: init %s -> %d\n", is_save ? "SAVE" : "LOAD", r);
    if (r < 0) return -1;
    { int lastst = -1;
    for (;;) {
        int st = sceUtilitySavedataGetStatus();
        if (st != lastst) { lastst = st; flog("savedata: status %d\n", st); }
        if (st == PSP_UTILITY_DIALOG_NONE) break;
        gfx_clear(0, 0, 0);
        if (bg == 1) { extern void title_bg_draw(void); title_bg_draw(); }
        else mapscene_draw();
        if (st == PSP_UTILITY_DIALOG_VISIBLE) sceUtilitySavedataUpdate(1);
        gfx_end();
        if (st == PSP_UTILITY_DIALOG_QUIT) sceUtilitySavedataShutdownStart();
    }
    }
    flog("savedata: done result=%d size=%d\n", p.base.result, (int)p.dataSize);
    if (p.base.result != 0) return -1;
    if (!is_save) *iosize = p.dataSize;
    return 0;
}

void save_open(void) {
    if (save_game(0) != 0) return;
    char path[256];
    snprintf(path, sizeof(path), "%ssave00.bin", g_save_path);
    u8 *buf = (u8 *)xmalloc(SD_BUF_SIZE);
    int fd = ok_io_open(path, PSP_O_RDONLY, 0777);
    if (fd < 0) { free(buf); return; }
    int sz = sceIoRead(fd, buf, SD_BUF_SIZE);
    sceIoClose(fd);
    if (sz > 0) {
        u32 iosz = (u32)sz;
        sd_dialog(1, buf, SD_BUF_SIZE, &iosz, 0);
    }
    free(buf);
}

void load_open(void) {
    u8 *buf = (u8 *)xmalloc(SD_BUF_SIZE);
    u32 sz = 0;
    if (sd_dialog(0, buf, SD_BUF_SIZE, &sz, 1) == 0 && sz > 4) {
        char path[256];
        snprintf(path, sizeof(path), "%ssave00.bin", g_save_path);
        int fd = ok_io_open(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (fd >= 0) {
            sceIoWrite(fd, buf, sz);
            sceIoClose(fd);
        }
        if (load_game(0) == 0) {
            pending_transfer = 1;
            scene_transfer_pending = 1;
        }
    }
    free(buf);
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
