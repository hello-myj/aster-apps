#include "scenes.h"

#include <string.h>

#include "art.h"
#include "audio.h"
#include "gfx.h"
#include "input.h"
#include "meta.h"
#include "ui.h"

enum {
    BACK_X = 385, BACK_Y = 12, BACK_W = 80, BACK_H = 29,
    CHAR_X = 14, CHAR_Y = 48, CHAR_W = 72, CHAR_H = 96, CHAR_STEP = 76,
    WEAPON_X = 12, WEAPON_Y = 242, WEAPON_W = 456,
    WEAPON_H = 34, WEAPON_STEP = 37,
    CHIP_X = 17, CHIP_Y = 374, CHIP_W = 41, CHIP_H = 22,
    CHIP_COLS = 10, CHIP_STEP_X = 45, CHIP_STEP_Y = 24, CHIP_ICON_SIZE = 18,
};

static const uint8_t slot_hue[CN_WEAPON_SLOTS] = {
    CN_HUE_CYAN, CN_HUE_MAGENTA, CN_HUE_YELLOW,
};

typedef struct {
    uint16_t pixels[CHAR_W * CHAR_H];
    int w, h;
} PortraitCrop;

static PortraitCrop portraits[CN_CHAR_COUNT];
static int next_portrait;
static int inspected_char;

static bool chip_owned(int id)
{
    return id >= 0 && id < CN_CHIP_COUNT &&
           ((cn_profile.chip_owned[id / 32] >> (id % 32)) & 1u);
}

static int chip_slot(int id, int count)
{
    for (int i = 0; i < count; ++i) {
        if (cn_profile.loadout_chip[i] == id)
            return i;
    }
    return -1;
}

static int starter_for_hue(int char_id, int hue)
{
    const CnCharDef *character = &cn_chars[char_id];
    for (int i = 0; i < CN_WEAPON_SLOTS; ++i) {
        int id = character->starters[i];
        if (id < CN_WEAPON_COUNT && cn_weapons[id].hue == hue)
            return id;
    }
    for (int id = 0; id < CN_WEAPON_COUNT; ++id) {
        if (cn_weapons[id].hue == hue && cn_meta_weapon_owned(id))
            return id;
    }
    return UINT8_MAX;
}

static void validate_loadout(void)
{
    bool changed = false;
    int char_id = cn_profile.loadout_char;
    if (char_id >= CN_CHAR_COUNT || !cn_meta_char_unlocked(char_id)) {
        char_id = CN_CHAR_REI;
        for (int id = 0; id < CN_CHAR_COUNT; ++id) {
            if (cn_meta_char_unlocked(id)) {
                char_id = id;
                break;
            }
        }
        changed = char_id != cn_profile.loadout_char;
        cn_profile.loadout_char = (uint8_t)char_id;
    }

    for (int slot = 0; slot < CN_WEAPON_SLOTS; ++slot) {
        int id = cn_profile.loadout_weapon[slot];
        int level = cn_profile.loadout_weapon_lv[slot];
        if (id >= CN_WEAPON_COUNT || cn_weapons[id].hue != slot_hue[slot] ||
            !cn_meta_weapon_owned(id)) {
            int starter = starter_for_hue(char_id, slot_hue[slot]);
            if (id != starter) {
                id = starter;
                level = 1;
            }
        }
        level = cn_clamp(level, 1, 3);
        if (id != cn_profile.loadout_weapon[slot] || level != cn_profile.loadout_weapon_lv[slot]) {
            cn_profile.loadout_weapon[slot] = (uint8_t)id;
            cn_profile.loadout_weapon_lv[slot] = (uint8_t)level;
            changed = true;
        }
    }

    int slots = cn_clamp(cn_meta_chip_slots(), 0, CN_MAX_CHIPS);
    int old_count = cn_min(cn_profile.loadout_chip_count, CN_MAX_CHIPS);
    int count = 0;
    for (int i = 0; i < old_count && count < slots; ++i) {
        int id = cn_profile.loadout_chip[i];
        if (chip_owned(id) && chip_slot(id, count) < 0)
            cn_profile.loadout_chip[count++] = (uint8_t)id;
    }
    if (count != cn_profile.loadout_chip_count) {
        memset(cn_profile.loadout_chip + count, 0, (size_t)(old_count - count));
        cn_profile.loadout_chip_count = (uint8_t)count;
        changed = true;
    }
    if (changed)
        cn_meta_save();
}

static void load_portrait_crop(int id)
{
    int w, h;
    const uint16_t *image = cn_art_portrait(cn_char_portrait[id], &w, &h);
    if (!image)
        return;
    PortraitCrop *crop = &portraits[id];
    crop->w = cn_min(CHAR_W, w);
    crop->h = cn_min(CHAR_H, h);
    int sx = (w - crop->w) / 2;
    for (int y = 0; y < crop->h; ++y) {
        memcpy(crop->pixels + y * crop->w, image + y * w + sx,
               (size_t)crop->w * sizeof(*image));
    }
}

static void cycle_weapon(int slot)
{
    int current = cn_profile.loadout_weapon[slot];
    int first = current < CN_WEAPON_COUNT ? current + 1 : 0;
    for (int step = 0; step < CN_WEAPON_COUNT; ++step) {
        int id = (first + step) % CN_WEAPON_COUNT;
        if (cn_weapons[id].hue == slot_hue[slot] && cn_meta_weapon_owned(id)) {
            if (id != current) {
                cn_profile.loadout_weapon[slot] = (uint8_t)id;
                cn_profile.loadout_weapon_lv[slot] = 1;
                cn_meta_save();
                cn_sfx(CN_SFX_SELECT);
            }
            return;
        }
    }
}

static void toggle_chip(int id)
{
    int count = cn_profile.loadout_chip_count;
    int slot = chip_slot(id, count);
    if (slot >= 0) {
        for (int i = slot + 1; i < count; ++i)
            cn_profile.loadout_chip[i - 1] = cn_profile.loadout_chip[i];
        cn_profile.loadout_chip[--count] = 0;
    } else if (count < cn_min(CN_MAX_CHIPS, cn_meta_chip_slots())) {
        cn_profile.loadout_chip[count++] = (uint8_t)id;
    } else {
        cn_sfx(CN_SFX_ERROR);
        return;
    }
    cn_profile.loadout_chip_count = (uint8_t)count;
    cn_meta_save();
    cn_sfx(CN_SFX_SELECT);
}

static void chip_position(int index, int *x, int *y)
{
    *x = CHIP_X + index % CHIP_COLS * CHIP_STEP_X;
    *y = CHIP_Y + index / CHIP_COLS * CHIP_STEP_Y;
}

void cn_loadout_enter(void)
{
    validate_loadout();
    inspected_char = cn_profile.loadout_char;
}

void cn_loadout_update(uint32_t dt_ms)
{
    (void)dt_ms;
    if (cn_input_pressed(BACK_X, BACK_Y, BACK_W, BACK_H)) {
        cn_goto(CN_SC_HUB);
        return;
    }
    for (int id = 0; id < CN_CHAR_COUNT; ++id) {
        if (cn_input_pressed(CHAR_X + id * CHAR_STEP, CHAR_Y, CHAR_W, CHAR_H)) {
            inspected_char = id;
            if (cn_meta_char_unlocked(id) && cn_profile.loadout_char != id) {
                cn_profile.loadout_char = (uint8_t)id;
                cn_meta_save();
            }
            cn_sfx(CN_SFX_SELECT);
            return;
        }
    }
    for (int slot = 0; slot < CN_WEAPON_SLOTS; ++slot) {
        if (cn_input_pressed(WEAPON_X, WEAPON_Y + slot * WEAPON_STEP, WEAPON_W, WEAPON_H)) {
            cycle_weapon(slot);
            return;
        }
    }
    int index = 0;
    for (int id = 0; id < CN_CHIP_COUNT; ++id) {
        if (!chip_owned(id))
            continue;
        int x, y;
        chip_position(index++, &x, &y);
        if (cn_input_pressed(x, y, CHIP_W, CHIP_H)) {
            toggle_chip(id);
            return;
        }
    }
}

/* Scene art has a nonnegative origin. Copy every pixel, including RGB565 black. */
static void draw_opaque_image(const uint16_t *pixels, int w, int h, int x, int y)
{
    int width = cn_min(w, cn_fb_w - x);
    int height = cn_min(h, cn_fb_h - y);
    if (!cn_fb || width <= 0)
        return;
    for (int row = 0; row < height; ++row) {
        memcpy(cn_fb + (y + row) * cn_fb_pitch + x, pixels + row * w,
               (size_t)width * sizeof(*pixels));
    }
}

static void draw_character(int id)
{
    int x = CHAR_X + id * CHAR_STEP;
    bool unlocked = cn_meta_char_unlocked(id);
    int cx = x + CHAR_W / 2;
    const PortraitCrop *crop = &portraits[id];
    cn_gfx_rect(x, CHAR_Y, CHAR_W, CHAR_H, CN_C_DEEP);
    if (crop->w > 0 && crop->h > 0) {
        draw_opaque_image(crop->pixels, crop->w, crop->h, cx - crop->w / 2, CHAR_Y);
    } else {
        cn_art_draw_sprite(cn_char_sprite[id], cx, CHAR_Y + 73, false, 0);
    }
    cn_gfx_rect(x + 1, CHAR_Y + 76, CHAR_W - 2, 19, CN_C_INK);
    cn_ui_text_center(cx, CHAR_Y + 79, cn_chars[id].code, CN_C_PAPER, 1);
    if (!unlocked) {
        cn_gfx_darken(x, CHAR_Y, CHAR_W, CHAR_H, 18);
        if (cn_art_icon(CN_ICO_UI_LOCK, NULL, NULL)) {
            cn_art_draw_icon_centered(CN_ICO_UI_LOCK, cx, CHAR_Y + 43, 1);
        } else {
            cn_gfx_ring(cx, CHAR_Y + 40, 5, CN_C_ASH);
            cn_gfx_rect(cx - 7, CHAR_Y + 41, 15, 10, CN_C_ASH);
            cn_gfx_rect(cx, CHAR_Y + 44, 2, 4, CN_C_INK);
        }
    }
    uint16_t edge = id == cn_profile.loadout_char ? CN_C_CYAN : CN_C_SLATE;
    cn_gfx_frame(x, CHAR_Y, CHAR_W, CHAR_H, edge);
    if (id == cn_profile.loadout_char)
        cn_gfx_frame(x + 1, CHAR_Y + 1, CHAR_W - 2, CHAR_H - 2, edge);
}

static void draw_character_detail(void)
{
    const CnCharDef *character = &cn_chars[inspected_char];
    bool unlocked = cn_meta_char_unlocked(inspected_char);
    uint16_t text = unlocked ? CN_C_PAPER : CN_C_ASH;
    char line[144];
    cn_ui_panel(12, 149, 453, 87, CN_C_INK, CN_C_VIOLET);
    cn_ui_text(22, 155, character->name, cn_hue_color(character->hue));
    cn_format(line, sizeof(line), "生命 %d   速度 %d", character->hp, character->speed);
    cn_ui_text_right(453, 155, line, text);
    cn_ui_text(22, 171, character->bio, text);
    cn_format(line, sizeof(line), "技能 %s  %s", character->skill_name, character->skill_desc);
    cn_ui_text(22, 187, line, text);
    cn_format(line, sizeof(line), "被动 %s", character->passive);
    cn_ui_text(22, 203, line, text);
    if (!unlocked) {
        if (character->unlock_type == 1)
            cn_format(line, sizeof(line), "通关第 %d 城区", character->unlock_arg);
        else
            cn_format(line, sizeof(line), "通关主线");
        cn_ui_text(22, 219, line, CN_C_YELLOW);
    }
}

static void draw_weapon(int slot)
{
    int y = WEAPON_Y + slot * WEAPON_STEP;
    int hue = slot_hue[slot];
    uint16_t accent = cn_hue_color((uint8_t)hue);
    cn_gfx_rect(WEAPON_X, y, WEAPON_W, WEAPON_H, CN_C_INK);
    cn_gfx_frame(WEAPON_X, y, WEAPON_W, WEAPON_H, CN_C_SLATE);
    cn_ui_hue_chip(22, y + 10, 14, hue);
    int id = cn_profile.loadout_weapon[slot];
    if (id >= CN_WEAPON_COUNT) {
        cn_ui_text(79, y + 11, "空槽", CN_C_STEEL);
        return;
    }
    cn_art_draw_icon_centered(cn_weapon_icon[id], 55, y + WEAPON_H / 2, 1);
    cn_ui_text(79, y + 11, cn_weapons[id].name, CN_C_PAPER);
    cn_ui_text(167, y + 11, cn_weapons[id].desc, CN_C_ASH);
    for (int pip = 0; pip < 3; ++pip) {
        cn_gfx_rect(419 + pip * 12, y + 13, 8, 8,
                    pip < cn_profile.loadout_weapon_lv[slot] ? accent : CN_C_SLATE);
    }
}

static void draw_chip_icon(int id, int cx, int cy)
{
    int w, h;
    int icon = cn_chip_icon[id];
    const uint16_t *source = cn_art_icon(icon, &w, &h);
    if (!source || w <= 0 || h <= 0) {
        cn_art_draw_icon_centered(icon, cx, cy, 1);
        return;
    }
    uint16_t pixels[CHIP_ICON_SIZE * CHIP_ICON_SIZE];
    for (int y = 0; y < CHIP_ICON_SIZE; ++y) {
        for (int x = 0; x < CHIP_ICON_SIZE; ++x)
            pixels[y * CHIP_ICON_SIZE + x] = source[(y * h / CHIP_ICON_SIZE) * w + x * w / CHIP_ICON_SIZE];
    }
    cn_gfx_blit(pixels, CHIP_ICON_SIZE, CHIP_ICON_SIZE,
                cx - CHIP_ICON_SIZE / 2, cy - CHIP_ICON_SIZE / 2);
}

static void draw_chips(void)
{
    int count = cn_profile.loadout_chip_count;
    char text[48];
    cn_format(text, sizeof(text), "芯片 %d / %d", count, cn_meta_chip_slots());
    cn_ui_text(14, 356, text, CN_C_PAPER);
    int index = 0;
    for (int id = 0; id < CN_CHIP_COUNT; ++id) {
        if (!chip_owned(id))
            continue;
        int x, y;
        chip_position(index++, &x, &y);
        bool equipped = chip_slot(id, count) >= 0;
        cn_gfx_rect(x, y, CHIP_W, CHIP_H, equipped ? CN_C_VIOLET : CN_C_INK);
        cn_gfx_frame(x, y, CHIP_W, CHIP_H, equipped ? CN_C_CYAN : CN_C_SLATE);
        draw_chip_icon(id, x + CHIP_W / 2, y + CHIP_H / 2);
    }
}

void cn_loadout_draw(void)
{
    int w, h;
    const uint16_t *bg = cn_art_bg_dim(CN_BG_HUB, 12, &w, &h);
    if (bg) {
        cn_gfx_blit_dim(bg, w, h, 0, 0, 0);
    } else {
        cn_gfx_clear(CN_C_NIGHT);
    }
    if (next_portrait < CN_CHAR_COUNT)
        load_portrait_crop(next_portrait++);

    char text[48];
    cn_ui_title(14, 15, "整备", CN_C_PAPER);
    cn_format(text, sizeof(text), "色料 %u", (unsigned)cn_profile.pigment);
    cn_ui_text_right(372, 21, text, CN_C_YELLOW);
    (void)cn_ui_button(BACK_X, BACK_Y, BACK_W, BACK_H, "返回", true);
    for (int id = 0; id < CN_CHAR_COUNT; ++id)
        draw_character(id);
    draw_character_detail();
    for (int slot = 0; slot < CN_WEAPON_SLOTS; ++slot)
        draw_weapon(slot);
    draw_chips();
}
