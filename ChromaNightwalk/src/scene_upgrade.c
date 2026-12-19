#include "scenes.h"

#include "art.h"
#include "audio.h"
#include "gfx.h"
#include "input.h"
#include "meta.h"
#include "ui.h"

enum {
    BACK_X = 385, BACK_Y = 12, BACK_W = 80, BACK_H = 29,
    LIST_X = 18, LIST_Y = 53, LIST_W = 447, LIST_H = 383,
    ROW_W = 440, ROW_H = 52,
    BUY_X = 354, BUY_W = 94, BUY_TOP = 10, BUY_H = 32,
    TAP_SLOP = 6,
};

static CnScroll scroll;
static int press_slot;
static int press_row;
static bool dragged;

static int row_y(int id)
{
    return LIST_Y + id * ROW_H - scroll.offset;
}

static int buy_row_at(int x, int y)
{
    if (x < BUY_X || x >= BUY_X + BUY_W || y < LIST_Y || y >= LIST_Y + LIST_H)
        return -1;
    int id = (y - LIST_Y + scroll.offset) / ROW_H;
    int local_y = y - row_y(id);
    return id < CN_UPGRADE_COUNT && local_y >= BUY_TOP && local_y < BUY_TOP + BUY_H ? id : -1;
}

static int tapped_buy_row(void)
{
    /* Wait for release so a scroll can start over a buy button. */
    if (press_slot >= 0) {
        const CnPointer *pointer = &cn_pointers[press_slot];
        if (cn_abs(pointer->y - pointer->start_y) > TAP_SLOP ||
            cn_abs(pointer->x - pointer->start_x) > TAP_SLOP)
            dragged = true;
        if (pointer->down)
            return -1;
        press_slot = -1;
        return !dragged && buy_row_at(pointer->x, pointer->y) == press_row ? press_row : -1;
    }

    press_slot = cn_input_holder(LIST_X, LIST_Y, LIST_W, LIST_H);
    if (press_slot >= 0) {
        const CnPointer *pointer = &cn_pointers[press_slot];
        press_row = buy_row_at(pointer->start_x, pointer->start_y);
        dragged = false;
        return -1;
    }

    /* A press and release can arrive between two updates. */
    for (int slot = 0; slot < CN_MAX_POINTERS; ++slot) {
        const CnPointer *pointer = &cn_pointers[slot];
        if (pointer->down || !cn_input_pressed(pointer->start_x, pointer->start_y, 1, 1) ||
            cn_abs(pointer->x - pointer->start_x) > TAP_SLOP ||
            cn_abs(pointer->y - pointer->start_y) > TAP_SLOP)
            continue;
        int id = buy_row_at(pointer->start_x, pointer->start_y);
        if (id >= 0 && buy_row_at(pointer->x, pointer->y) == id)
            return id;
    }
    return -1;
}

void cn_upgrade_enter(void)
{
    scroll = (CnScroll){0};
    press_slot = -1;
}

void cn_upgrade_update(uint32_t dt_ms)
{
    (void)dt_ms;
    if (cn_input_pressed(BACK_X, BACK_Y, BACK_W, BACK_H)) {
        cn_goto(CN_SC_HUB);
        return;
    }
    int id = tapped_buy_row();
    if (id >= 0 && cn_meta_upgrade_cost(id) >= 0)
        cn_sfx(cn_meta_buy_upgrade(id) ? CN_SFX_PICKUP : CN_SFX_ERROR);
}

static void list_rect(int x, int y, int w, int h, uint16_t color)
{
    int top = cn_max(y, LIST_Y);
    int bottom = cn_min(y + h, LIST_Y + LIST_H);
    if (top < bottom)
        cn_gfx_rect(x, top, w, bottom - top, color);
}

static bool text_fits(int y)
{
    return y > LIST_Y && y + CN_UI_TEXT_H < LIST_Y + LIST_H;
}

static void draw_upgrade(int id, int y)
{
    const CnUpgradeDef *upgrade = &cn_upgrades[id];
    int level = cn_meta_upgrade_level(id);
    int cost = cn_meta_upgrade_cost(id);
    bool affordable = cost >= 0 && (uint32_t)cost <= cn_profile.pigment;
    bool maxed = cost < 0;
    uint16_t accent = maxed ? CN_C_GREEN : CN_C_CYAN;
    list_rect(LIST_X, y, ROW_W, ROW_H - 2, CN_C_INK);
    list_rect(LIST_X, y, 3, ROW_H - 2, accent);
    if (text_fits(y + 8))
        cn_ui_text(LIST_X + 13, y + 8, upgrade->name, CN_C_PAPER);
    if (text_fits(y + 28))
        cn_ui_text(LIST_X + 13, y + 28, upgrade->desc, CN_C_ASH);

    for (int pip = 0; pip < upgrade->max; ++pip) {
        list_rect(338 - (upgrade->max - pip) * 10, y + 22, 7, 8,
                  pip < level ? accent : CN_C_SLATE);
    }

    int buy_y = y + BUY_TOP;
    list_rect(BUY_X, buy_y, BUY_W, BUY_H, maxed ? CN_C_SLATE : accent);
    list_rect(BUY_X + 1, buy_y + 1, BUY_W - 2, BUY_H - 2, CN_C_DEEP);
    int label_y = buy_y + (BUY_H - CN_UI_TEXT_H) / 2;
    if (text_fits(label_y)) {
        char price[20];
        cn_format(price, sizeof(price), "%d", cost);
        cn_ui_text_center(BUY_X + BUY_W / 2, label_y, maxed ? "已满" : price,
                          maxed ? CN_C_GREEN : CN_C_PAPER, 1);
    }

    if (!maxed && !affordable) {
        int top = cn_max(y, LIST_Y);
        int bottom = cn_min(y + ROW_H - 2, LIST_Y + LIST_H);
        if (top < bottom)
            cn_gfx_darken(LIST_X, top, ROW_W, bottom - top, 12);
    }
}

void cn_upgrade_draw(void)
{
    int w, h;
    const uint16_t *image = cn_art_bg_dim(CN_BG_HUB, 12, &w, &h);
    if (image) {
        cn_gfx_blit_dim(image, w, h, 0, 0, 0);
    } else {
        cn_gfx_clear(CN_C_NIGHT);
    }

    char text[56];
    cn_ui_title(14, 15, "强化", CN_C_PAPER);
    cn_format(text, sizeof(text), "色料 %u", (unsigned)cn_profile.pigment);
    cn_ui_text_right(372, 21, text, CN_C_YELLOW);
    (void)cn_ui_button(BACK_X, BACK_Y, BACK_W, BACK_H, "返回", true);

    cn_ui_scroll(LIST_X, LIST_Y, LIST_W, LIST_H, CN_UPGRADE_COUNT * ROW_H, &scroll);
    for (int id = scroll.offset / ROW_H; id < CN_UPGRADE_COUNT && row_y(id) < LIST_Y + LIST_H; ++id)
        draw_upgrade(id, row_y(id));

    cn_format(text, sizeof(text), "当前持有色料 %u", (unsigned)cn_profile.pigment);
    cn_ui_text_center(CN_SCREEN_W / 2, 450, text, CN_C_ASH, 1);
}
