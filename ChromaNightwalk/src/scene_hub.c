/* ChromaNightwalk - base menu, district picker, and archive. */
#include "scenes.h"

#include <string.h>

#include "art.h"
#include "audio.h"
#include "font.h"
#include "gfx.h"
#include "input.h"
#include "meta.h"
#include "ui.h"

enum {
    MENU_X = 130,
    MENU_Y = 112,
    MENU_W = 220,
    MENU_H = 44,
    MENU_STEP = 56,
    BACK_X = 364,
    BACK_Y = 87,
    BACK_W = 84,
    BACK_H = 36,
    LIST_X = 32,
    LIST_Y = 136,
    LIST_W = 416,
    LIST_H = 258,
    ROW_W = LIST_W - 10,
    ROW_H = 62,
    ROW_STEP = 70,
    ENDLESS_Y = 406,
    ENDLESS_H = 38,
    SETTING_Y = 164,
    SETTING_STEP = 48,
    MINUS_X = 246,
    PLUS_X = 406,
    ADJUST_W = 38,
    ADJUST_H = 28,
    RESET_X = 128,
    RESET_Y = 416,
    RESET_W = 224,
    RESET_H = 32,
};

typedef enum {
    HUB_MENU,
    HUB_DISTRICTS,
    HUB_ARCHIVE,
} HubPanel;

static const struct {
    const char *label;
    CnScene scene;
    HubPanel panel;
} k_menu[] = {
    { "夜行", CN_SC_HUB, HUB_DISTRICTS },
    { "整备", CN_SC_LOADOUT, HUB_MENU },
    { "强化", CN_SC_UPGRADE, HUB_MENU },
    { "图鉴", CN_SC_CODEX, HUB_MENU },
    { "档案", CN_SC_HUB, HUB_ARCHIVE },
};

static const struct {
    const char *label;
    uint8_t *value;
    bool volume;
} k_settings[] = {
    { "音乐音量", &cn_profile.music_vol, true },
    { "音效音量", &cn_profile.sfx_vol, true },
    { "屏幕振动", &cn_profile.shake, false },
    { "自动开火", &cn_profile.auto_fire, false },
    { "显示帧率", &cn_profile.show_fps, false },
};

static HubPanel g_panel;
static CnScroll g_district_scroll;
static bool g_district_dragged;
static bool g_confirm_reset;
static bool g_opening_story;

static bool play_story_once(const char *key, CnScene after)
{
    for (int id = 0; id < CN_STORY_COUNT; ++id) {
        const char *story_key = cn_story[id].key;
        if (story_key && strcmp(story_key, key) == 0 && !cn_meta_story_seen(id)) {
            cn_story_play(id, after);
            return true;
        }
    }
    return false;
}

void cn_hub_enter(void)
{
    g_panel = HUB_MENU;
    g_district_scroll = (CnScroll){0};
    g_district_dragged = false;
    g_confirm_reset = false;
    cn_music(CN_MUS_HUB);
    g_opening_story = play_story_once("hub_first", CN_SC_HUB);
}

static bool fresh_tap(int x, int y, int w, int h)
{
    return cn_input_pressed(x, y, w, h) && cn_input_clicked(x, y, w, h);
}

static void start_run(int id, bool endless)
{
    cn_next_district = id;
    cn_next_endless = endless;
    cn_sfx(CN_SFX_SELECT);
    char key[16];
    cn_format(key, sizeof(key), "ch%d_open", id);
    if (!play_story_once(endless ? "endless_open" : key, CN_SC_RUN))
        cn_goto(CN_SC_RUN);
}

static bool district_tap(int top, int bottom)
{
    if (bottom <= top || !cn_input_clicked(LIST_X, top, ROW_W, bottom - top))
        return false;

    for (int slot = 0; slot < CN_MAX_POINTERS; ++slot) {
        const CnPointer *p = &cn_pointers[slot];
        if (!p->down && p->start_x >= LIST_X && p->start_x < LIST_X + ROW_W &&
            p->x >= LIST_X && p->x < LIST_X + ROW_W &&
            p->start_y >= top && p->start_y < bottom && p->y >= top && p->y < bottom &&
            cn_abs(p->x - p->start_x) <= 8 && cn_abs(p->y - p->start_y) <= 8)
            return true;
    }
    return false;
}

static void update_districts(void)
{
    int endless_id = cn_districts[CN_DIST_CORRIDOR].id;
    if (cn_meta_district_unlocked(endless_id) &&
        fresh_tap(LIST_X, ENDLESS_Y, LIST_W, ENDLESS_H)) {
        start_run(endless_id, true);
        return;
    }

    /* Wait for release in the list so a scroll can start on an unlocked row. */
    int slot = cn_input_holder(LIST_X, LIST_Y, LIST_W, LIST_H);
    if (slot >= 0) {
        const CnPointer *p = &cn_pointers[slot];
        if (cn_abs(p->x - p->start_x) > 8 || cn_abs(p->y - p->start_y) > 8)
            g_district_dragged = true;
        return;
    }
    if (g_district_dragged) {
        g_district_dragged = false;
        return;
    }

    for (int row = 0; row < CN_DISTRICT_COUNT; ++row) {
        int y = LIST_Y + row * ROW_STEP - g_district_scroll.offset;
        int top = cn_max(LIST_Y, y);
        int bottom = cn_min(LIST_Y + LIST_H, y + ROW_H);
        int id = cn_districts[row].id;
        if (cn_meta_district_unlocked(id) && district_tap(top, bottom)) {
            start_run(id, false);
            return;
        }
    }
}

static void update_archive(void)
{
    if (fresh_tap(RESET_X, RESET_Y, RESET_W, RESET_H)) {
        cn_sfx(CN_SFX_SELECT);
        if (!g_confirm_reset) {
            g_confirm_reset = true;
            return;
        }

        cn_meta_reset();
        cn_meta_save();
        g_confirm_reset = false;
        return;
    }

    for (unsigned i = 0; i < sizeof(k_settings) / sizeof(k_settings[0]); ++i) {
        int y = SETTING_Y + (int)i * SETTING_STEP + 17;
        bool volume = k_settings[i].volume;
        uint8_t *value = k_settings[i].value;
        int step = volume ? 10 : 1;
        int max = volume ? 100 : 1;
        int next = *value;
        if (fresh_tap(MINUS_X, y, ADJUST_W, ADJUST_H))
            next = cn_max(0, next - step);
        else if (fresh_tap(PLUS_X, y, ADJUST_W, ADJUST_H))
            next = cn_min(max, next + step);

        if (next == *value)
            continue;
        cn_sfx(CN_SFX_SELECT);
        *value = (uint8_t)next;
        if (volume)
            cn_audio_set_volume(cn_profile.music_vol, cn_profile.sfx_vol);
        cn_meta_save();
        g_confirm_reset = false;
        return;
    }
}

void cn_hub_update(uint32_t dt_ms)
{
    (void)dt_ms;
    if (g_opening_story) {
        cn_input_consume();
        return;
    }
    if (g_panel == HUB_MENU) {
        for (unsigned i = 0; i < sizeof(k_menu) / sizeof(k_menu[0]); ++i) {
            int y = MENU_Y + (int)i * MENU_STEP;
            if (!fresh_tap(MENU_X, y, MENU_W, MENU_H))
                continue;

            cn_sfx(CN_SFX_SELECT);
            if (k_menu[i].scene != CN_SC_HUB) {
                cn_goto(k_menu[i].scene);
            } else {
                g_panel = k_menu[i].panel;
                g_district_scroll = (CnScroll){0};
                g_district_dragged = false;
                g_confirm_reset = false;
            }
            break;
        }
    } else if (fresh_tap(BACK_X, BACK_Y, BACK_W, BACK_H)) {
        cn_sfx(CN_SFX_SELECT);
        g_panel = HUB_MENU;
    } else if (g_panel == HUB_DISTRICTS) {
        update_districts();
    } else {
        update_archive();
    }

    /* Buttons are rendered after update. Do not replay the same click there. */
    cn_input_consume();
}

static void draw_icon(int id, int cx, int cy)
{
    int w = 0, h = 0;
    const uint16_t *icon = cn_art_icon(id, &w, &h);
    if (icon) {
        cn_gfx_blit(icon, w, h, cx - w / 2, cy - h / 2);
    } else if (id == CN_ICO_UI_COIN) {
        cn_gfx_ring(cx, cy, 7, CN_C_YELLOW);
        cn_gfx_rect(cx - 1, cy - 4, 2, 8, CN_C_YELLOW);
    } else {
        cn_gfx_ring(cx, cy - 3, 4, CN_C_ASH);
        cn_gfx_rect(cx - 6, cy - 1, 13, 8, CN_C_ASH);
        cn_gfx_rect(cx, cy + 1, 1, 4, CN_C_DEEP);
    }
}

static void draw_districts(void)
{
    const int end = LIST_Y + LIST_H;
    int offset = cn_ui_scroll(LIST_X, LIST_Y, LIST_W, LIST_H,
                              CN_DISTRICT_COUNT * ROW_STEP - (ROW_STEP - ROW_H),
                              &g_district_scroll);

    for (int row = 0; row < CN_DISTRICT_COUNT; ++row) {
        int y = LIST_Y + row * ROW_STEP - offset;
        int top = cn_max(LIST_Y, y);
        int bottom = cn_min(end, y + ROW_H);
        if (top >= bottom)
            continue;

        const CnDistrictDef *district = &cn_districts[row];
        bool unlocked = cn_meta_district_unlocked(district->id);
        bool cleared = (cn_profile.district_cleared & (1u << district->id)) != 0;
        cn_gfx_rect(LIST_X, top, ROW_W, bottom - top, CN_C_INK);
        cn_gfx_rect(LIST_X, top, 3, bottom - top, unlocked ? district->accent : CN_C_SLATE);
        if (y + 10 >= top && y + 34 <= bottom) {
            cn_ui_text(LIST_X + 14, y + 16, district->name,
                       unlocked ? CN_C_PAPER : CN_C_ASH);
            if (cleared)
                cn_ui_text_right(LIST_X + ROW_W - 14, y + 16, "已归还", CN_C_GREEN);
            if (!unlocked) {
                int right = LIST_X + ROW_W - (cleared ? 66 : 14);
                draw_icon(CN_ICO_UI_LOCK, right - 50, y + 22);
                cn_ui_text_right(right, y + 16, "未解锁", CN_C_ASH);
            }
        }
        if (y + 37 >= top && y + 51 <= bottom)
            cn_ui_text(LIST_X + 14, y + 38, district->desc, CN_C_ASH);
    }

    int endless_id = cn_districts[CN_DIST_CORRIDOR].id;
    cn_ui_button_accent(LIST_X, ENDLESS_Y, LIST_W, ENDLESS_H, "色域回廊（无尽）",
                        CN_C_MAGENTA, cn_meta_district_unlocked(endless_id));
}

static void draw_archive(void)
{
    const struct {
        const char *label;
        uint32_t value;
    } stats[] = {
        { "夜行次数", cn_profile.runs },
        { "归还次数", cn_profile.wins },
        { "击破", cn_profile.kills },
        { "破盾", cn_profile.breaks },
        { "最高连击", cn_profile.best_combo },
        { "总用时", cn_profile.play_ms },
        { "无尽纪录", cn_profile.endless_best },
    };
    cn_ui_text(32, 136, "统计", CN_C_CYAN);
    cn_ui_text(246, 136, "设置", CN_C_CYAN);
    cn_gfx_vline(224, 136, 402, CN_C_SLATE);
    for (unsigned i = 0; i < sizeof(stats) / sizeof(stats[0]); ++i) {
        int y = 170 + (int)i * 28;
        char value[16];
        if (i == 5) {
            unsigned seconds = (unsigned)(stats[i].value / 1000u);
            unsigned minutes = seconds / 60u;
            seconds %= 60u;
            cn_format(value, sizeof(value), "%s%u:%s%u",
                      minutes < 10u ? "0" : "", minutes, seconds < 10u ? "0" : "", seconds);
        } else {
            cn_format(value, sizeof(value), "%u", (unsigned)stats[i].value);
        }
        cn_ui_text(32, y, stats[i].label, CN_C_ASH);
        cn_ui_text_right(208, y, value, CN_C_PAPER);
    }

    for (unsigned i = 0; i < sizeof(k_settings) / sizeof(k_settings[0]); ++i) {
        int y = SETTING_Y + (int)i * SETTING_STEP;
        unsigned value = *k_settings[i].value;
        bool volume = k_settings[i].volume;
        char percent[8];
        if (volume)
            cn_format(percent, sizeof(percent), "%u%%", value);
        cn_ui_text(MINUS_X, y, k_settings[i].label, CN_C_ASH);
        cn_ui_button_accent(MINUS_X, y + 17, ADJUST_W, ADJUST_H, "-", CN_C_SLATE, value > 0);
        cn_ui_text_center(345, y + 25, volume ? percent : (value ? "开" : "关"), CN_C_PAPER, 1);
        cn_ui_button_accent(PLUS_X, y + 17, ADJUST_W, ADJUST_H, "+", CN_C_SLATE,
                            value < (volume ? 100u : 1u));
    }

    cn_ui_button_accent(RESET_X, RESET_Y, RESET_W, RESET_H,
                        g_confirm_reset ? "再点一次确认" : "清除存档", CN_C_MAGENTA, true);
}

void cn_hub_draw(void)
{
    int w = 0, h = 0;
    const uint16_t *bg = cn_art_bg_dim(CN_BG_HUB, 12, &w, &h);
    if (bg) {
        cn_gfx_blit_dim(bg, w, h, 0, 0, 0);
    } else {
        cn_gfx_clear(CN_C_NIGHT);
        for (int band = 0; band < 3; ++band) {
            for (int row = 0; row < 16; row += 2) {
                for (int x = 12 + row % 4; x < 464; x += 4)
                    cn_gfx_rect(x, 93 + 146 * band + row, 2, 1, CN_C_DEEP);
            }
        }
    }

    cn_ui_panel(16, 16, 448, 52, CN_C_DEEP, CN_C_SLATE);
    cn_ui_title(28, 28, "调色间", CN_C_PAPER);
    char pigment[12];
    cn_format(pigment, sizeof(pigment), "%u", (unsigned)cn_profile.pigment);
    draw_icon(CN_ICO_UI_COIN, 448 - cn_font_text_width(pigment, 1) - 20, 42);
    cn_ui_text_right(448, 36, pigment, CN_C_YELLOW);

    if (g_panel == HUB_MENU) {
        for (unsigned i = 0; i < sizeof(k_menu) / sizeof(k_menu[0]); ++i) {
            int y = MENU_Y + (int)i * MENU_STEP;
            cn_ui_button_accent(MENU_X, y, MENU_W, MENU_H, k_menu[i].label,
                                i == 0 ? CN_C_CYAN : CN_C_SLATE, true);
        }
        return;
    }

    cn_ui_panel(16, 80, 448, 380, CN_C_DEEP, CN_C_SLATE);
    cn_ui_title(31, 93, g_panel == HUB_DISTRICTS ? "夜行" : "档案", CN_C_PAPER);
    cn_ui_button(BACK_X, BACK_Y, BACK_W, BACK_H, "返回", true);
    if (g_panel == HUB_DISTRICTS)
        draw_districts();
    else
        draw_archive();
}
