/* ChromaNightwalk - completed run summary. */
#include "scenes.h"

#include "art.h"
#include "audio.h"
#include "gfx.h"
#include "input.h"
#include "meta.h"
#include "ui.h"

enum {
    BACK_X = 130,
    BACK_Y = 420,
    BACK_W = 220,
    BACK_H = 34,
    ACH_X = 34,
    ACH_Y = 276,
    ACH_W = 412,
    ACH_H = 130,
    ACH_STEP = 42,
};

static uint32_t g_result_ms;
static bool g_won;
static int g_unlocked[CN_ACH_COUNT];
static int g_unlocked_count;
static CnScroll g_achievement_scroll;

void cn_result_enter(void)
{
    g_result_ms = cn_result_ms;
    g_won = cn_run.state == CN_RS_WON;
    g_unlocked_count = cn_meta_take_unlocked(g_unlocked, CN_ACH_COUNT);
    g_achievement_scroll = (CnScroll){0};
    cn_music(CN_MUS_NONE);
    cn_sfx(g_won ? CN_SFX_VICTORY : CN_SFX_DEFEAT);
}

void cn_result_update(uint32_t dt_ms)
{
    (void)dt_ms;
    bool pressed = cn_input_pressed(BACK_X, BACK_Y, BACK_W, BACK_H);
    if (!cn_input_clicked(BACK_X, BACK_Y, BACK_W, BACK_H))
        return;

    cn_input_consume();
    if (pressed) {
        cn_sfx(CN_SFX_SELECT);
        cn_goto(CN_SC_HUB);
    }
}

static void draw_star(int cx, int cy)
{
    int w = 0, h = 0;
    const uint16_t *icon = cn_art_icon(CN_ICO_UI_STAR, &w, &h);
    if (icon) {
        cn_gfx_blit_tint(icon, w, h, cx - w / 2, cy - h / 2, CN_C_YELLOW);
    } else {
        cn_gfx_tri(cx, cy - 8, cx - 5, cy + 6, cx + 5, cy + 6, CN_C_YELLOW);
        cn_gfx_tri(cx - 8, cy - 3, cx + 8, cy - 3, cx, cy + 4, CN_C_YELLOW);
        cn_gfx_tri(cx - 5, cy + 7, cx, cy + 3, cx + 5, cy + 7, CN_C_INK);
    }
}

static void draw_achievements(void)
{
    cn_ui_text(ACH_X, 252, "新成就", CN_C_YELLOW);
    int offset = cn_ui_scroll(ACH_X, ACH_Y, ACH_W, ACH_H,
                              g_unlocked_count * ACH_STEP, &g_achievement_scroll);
    for (int i = 0; i < g_unlocked_count; ++i) {
        int id = g_unlocked[i];
        int y = ACH_Y + i * ACH_STEP - offset;
        int top = cn_max(ACH_Y, y);
        int bottom = cn_min(ACH_Y + ACH_H, y + ACH_STEP - 4);
        if (top >= bottom || id < 0 || id >= CN_ACH_COUNT)
            continue;

        cn_gfx_rect(ACH_X, top, ACH_W - 10, bottom - top, CN_C_INK);
        if (y + 2 >= top && y + 30 <= bottom)
            draw_star(ACH_X + 16, y + 16);
        if (y + 2 >= top && y + 16 <= bottom)
            cn_ui_text(ACH_X + 34, y + 3, cn_achievements[id].name, CN_C_YELLOW);
        if (y + 19 >= top && y + 33 <= bottom)
            cn_ui_text(ACH_X + 34, y + 20, cn_achievements[id].desc, CN_C_PAPER);
    }
}

void cn_result_draw(void)
{
    /* Fill the frame and the card's clipped corners instead of clearing the
     * whole screen first. */
    cn_gfx_rect(0, 0, CN_SCREEN_W, 16, CN_C_NIGHT);
    cn_gfx_rect(0, 464, CN_SCREEN_W, 16, CN_C_NIGHT);
    cn_gfx_rect(0, 16, 16, 448, CN_C_NIGHT);
    cn_gfx_rect(464, 16, 16, 448, CN_C_NIGHT);
    cn_gfx_rect(16, 16, 6, 6, CN_C_NIGHT);
    cn_gfx_rect(458, 458, 6, 6, CN_C_NIGHT);
    uint16_t status_color = g_won ? CN_C_GREEN : CN_C_MAGENTA;
    cn_ui_card(16, 16, 448, 448, CN_C_DEEP, CN_C_SLATE, status_color);
    cn_ui_title(32, 30, "夜行结束", CN_C_PAPER);

    int district = cn_run.district;
    if (district >= 1 && district <= CN_DISTRICT_COUNT)
        cn_ui_text(34, 70, cn_districts[district - 1].name, CN_C_ASH);
    cn_ui_text_right(444, 70, g_won ? "归还成功" : "褪色", status_color);
    cn_gfx_hline(34, 445, 95, CN_C_SLATE);

    const struct {
        const char *label;
        int32_t value;
    } stats[] = {
        { "击破", cn_player.kills },
        { "破盾", cn_player.breaks },
        { "伤害", cn_player.damage_dealt },
        { "色料", cn_player.pigment },
    };
    char value[16];
    for (unsigned i = 0; i < sizeof(stats) / sizeof(stats[0]); ++i) {
        int y = 108 + (int)i * 24;
        cn_format(value, sizeof(value), "%d", (int)stats[i].value);
        cn_ui_text(34, y, stats[i].label, CN_C_ASH);
        cn_ui_text_right(444, y, value, CN_C_PAPER);
    }

    unsigned seconds = (unsigned)(g_result_ms / 1000u);
    unsigned minutes = seconds / 60u;
    seconds %= 60u;
    cn_format(value, sizeof(value), "%s%u:%s%u",
              minutes < 10u ? "0" : "", minutes, seconds < 10u ? "0" : "", seconds);
    cn_ui_text(34, 204, "用时", CN_C_ASH);
    cn_ui_text_right(444, 204, value, CN_C_PAPER);
    cn_gfx_hline(34, 445, 233, CN_C_SLATE);

    if (g_unlocked_count > 0)
        draw_achievements();
    cn_ui_button_accent(BACK_X, BACK_Y, BACK_W, BACK_H, "返回基地", CN_C_CYAN, true);
}
