#include "scenes.h"

#include <string.h>

#include "art.h"
#include "audio.h"
#include "gfx.h"
#include "input.h"
#include "meta.h"
#include "ui.h"

typedef enum {
    TAB_ENEMY, TAB_BOSS, TAB_WEAPON, TAB_CHIP, TAB_CHAR, TAB_CG, TAB_ENDING,
    TAB_ACHIEVEMENT, TAB_COUNT,
} CodexTab;

enum {
    BACK_X = 385, BACK_Y = 12, BACK_W = 80, BACK_H = 29,
    TAB_X = 13, TAB_Y = 48, TAB_W = 106, TAB_H = 28,
    TAB_COLS = 4, TAB_STEP_X = 115, TAB_STEP_Y = 34,
    LIST_X = 12, LIST_Y = 119, LIST_W = 200, LIST_H = 346, ROW_H = 68,
    DETAIL_X = 220, DETAIL_W = 245, DETAIL_TEXT_X = 234, DETAIL_TEXT_W = 216,
    DETAIL_CX = 342, DETAIL_FOOT_Y = 439,
    THUMB_W = 66, THUMB_H = 44, PORTRAIT_W = 96, PORTRAIT_H = 128,
    LIST_ART_SIZE = 40, TAP_SLOP = 6,
};

static const struct {
    const char *label;
    int count;
} tabs[TAB_COUNT] = {
    [TAB_ENEMY] = {"敌人", CN_ENEMY_COUNT},
    [TAB_BOSS] = {"首领", CN_BOSS_COUNT},
    [TAB_WEAPON] = {"武器", CN_WEAPON_COUNT},
    [TAB_CHIP] = {"芯片", CN_CHIP_COUNT},
    [TAB_CHAR] = {"角色", CN_CHAR_COUNT},
    [TAB_CG] = {"CG", CnCgId_COUNT},
    [TAB_ENDING] = {"结局", 3},
    [TAB_ACHIEVEMENT] = {"成就", CN_ACH_COUNT},
};

static const char *const hue_names[CnHue_COUNT] = {
    [CN_HUE_CYAN] = "青色", [CN_HUE_MAGENTA] = "品红", [CN_HUE_YELLOW] = "黄色",
};

static const char *const kind_names[CnWeaponKind_COUNT] = {
    [CN_WK_BLADE] = "斩击", [CN_WK_BOOMERANG] = "回旋", [CN_WK_BURST] = "连发",
    [CN_WK_CHAIN] = "连锁", [CN_WK_HEAVY] = "重型", [CN_WK_HOMING] = "追踪",
    [CN_WK_LASER] = "光束", [CN_WK_LOB] = "投掷", [CN_WK_NOVA] = "爆发",
    [CN_WK_ORBIT] = "环绕", [CN_WK_PISTOL] = "单发", [CN_WK_RAIL] = "轨道",
    [CN_WK_RAPID] = "速射", [CN_WK_SHOTGUN] = "散射", [CN_WK_WAVE] = "波动",
};

static const char *const category_names[CnChipCat_COUNT] = {
    [CN_CAT_ATK] = "攻击", [CN_CAT_DEF] = "防御", [CN_CAT_MOV] = "移动",
    [CN_CAT_ECO] = "经济", [CN_CAT_CHR] = "色彩", [CN_CAT_SPC] = "特殊",
};

static const char unknown_name[] = "？？？";
static CodexTab tab;
static CnScroll scroll;
static int selected;
static bool cg_open;
static int press_slot;
static int press_row;
static bool dragged;

static uint16_t thumbs[CnCgId_COUNT][THUMB_W * THUMB_H];
static bool thumb_tried[CnCgId_COUNT];
static bool thumb_available[CnCgId_COUNT];
static uint16_t portrait[PORTRAIT_W * PORTRAIT_H];
static int portrait_id = -1;
static bool portrait_available;

static bool seen_enemy(int id)
{
    return (cn_profile.seen_enemy[id / 32] >> (id % 32)) & 1u;
}

static bool entry_seen(int id)
{
    switch (tab) {
    case TAB_ENEMY: return seen_enemy(id);
    case TAB_BOSS: return (cn_profile.seen_boss >> id) & 1u;
    case TAB_WEAPON: return cn_meta_weapon_owned(id);
    case TAB_CHIP: return cn_meta_chip_owned(id);
    case TAB_CHAR: return cn_meta_char_unlocked(id);
    case TAB_CG: return (cn_profile.seen_cg >> id) & 1u;
    case TAB_ENDING: return cn_meta_has_ending(id);
    case TAB_ACHIEVEMENT: return (cn_profile.achievements >> id) & 1u;
    default: return false;
    }
}

static const char *ending_title(int id)
{
    static const char *const keys[] = {"end_a", "end_b", "end_c"};
    static const char *const fallback[] = {"结局A 归还", "结局B 垄断", "结局C 无色之月"};
    for (int i = 0; i < CnStoryId_COUNT; ++i) {
        if (cn_story[i].key && cn_story[i].title && strcmp(cn_story[i].key, keys[id]) == 0)
            return cn_story[i].title;
    }
    return fallback[id];
}

typedef struct {
    const char *name;
    const char *desc;
    int sprite;
    int icon;
} Entry;

static Entry entry_info(int id, bool seen, char *cg_label, int label_size)
{
    Entry entry = {unknown_name, NULL, -1, CN_ICO_UI_LOCK};
    switch (tab) {
    case TAB_ENEMY:
        entry.sprite = cn_enemy_sprite[id];
        if (seen) {
            entry.name = cn_enemy_defs[id].name;
            entry.desc = cn_enemy_defs[id].desc;
        }
        break;
    case TAB_BOSS:
        entry.sprite = cn_boss_sprite[id];
        if (seen) {
            entry.name = cn_bosses[id].title;
            entry.desc = cn_bosses[id].desc;
        }
        break;
    case TAB_WEAPON:
        if (seen)
            entry = (Entry){cn_weapons[id].name, cn_weapons[id].desc, -1, cn_weapon_icon[id]};
        break;
    case TAB_CHIP:
        if (seen)
            entry = (Entry){cn_chips[id].name, cn_chips[id].desc, -1, cn_chip_icon[id]};
        break;
    case TAB_CHAR:
        if (seen)
            entry = (Entry){cn_chars[id].name, cn_chars[id].bio, cn_char_sprite[id], -1};
        break;
    case TAB_CG:
        if (seen) {
            cn_format(cg_label, label_size, "CG %d", id + 1);
            entry.name = cg_label;
            entry.icon = CN_ICO_UI_UNKNOWN;
        }
        break;
    case TAB_ENDING:
        if (seen) {
            entry.name = ending_title(id);
            entry.icon = CN_ICO_UI_CHECK;
        }
        break;
    case TAB_ACHIEVEMENT:
        entry = (Entry){cn_achievements[id].name, cn_achievements[id].desc, -1, CN_ICO_UI_STAR};
        break;
    default:
        break;
    }
    return entry;
}

static void select_tab(CodexTab next)
{
    tab = next;
    scroll = (CnScroll){0};
    selected = 0;
    press_slot = -1;
}

void cn_codex_enter(void)
{
    select_tab(TAB_ENEMY);
    cg_open = false;
}

static int row_y(int id)
{
    return LIST_Y + id * ROW_H - scroll.offset;
}

static int list_row_at(int x, int y)
{
    if (x < LIST_X || x >= LIST_X + LIST_W - 3 || y < LIST_Y || y >= LIST_Y + LIST_H)
        return -1;
    int id = (y - LIST_Y + scroll.offset) / ROW_H;
    return id < tabs[tab].count ? id : -1;
}

static int tapped_list_row(void)
{
    /* A drag only scrolls, including when it starts over a CG thumbnail. */
    if (press_slot >= 0) {
        const CnPointer *pointer = &cn_pointers[press_slot];
        if (cn_abs(pointer->x - pointer->start_x) > TAP_SLOP ||
            cn_abs(pointer->y - pointer->start_y) > TAP_SLOP)
            dragged = true;
        if (pointer->down)
            return -1;
        press_slot = -1;
        return !dragged && list_row_at(pointer->x, pointer->y) == press_row ? press_row : -1;
    }

    press_slot = cn_input_holder(LIST_X, LIST_Y, LIST_W, LIST_H);
    if (press_slot >= 0) {
        const CnPointer *pointer = &cn_pointers[press_slot];
        press_row = list_row_at(pointer->start_x, pointer->start_y);
        dragged = false;
        return -1;
    }
    for (int slot = 0; slot < CN_MAX_POINTERS; ++slot) {
        const CnPointer *pointer = &cn_pointers[slot];
        if (pointer->down || !cn_input_pressed(pointer->start_x, pointer->start_y, 1, 1) ||
            cn_abs(pointer->x - pointer->start_x) > TAP_SLOP ||
            cn_abs(pointer->y - pointer->start_y) > TAP_SLOP)
            continue;
        int id = list_row_at(pointer->start_x, pointer->start_y);
        if (id >= 0 && list_row_at(pointer->x, pointer->y) == id)
            return id;
    }
    return -1;
}

void cn_codex_update(uint32_t dt_ms)
{
    (void)dt_ms;
    if (cg_open) {
        if (cn_input_any_pressed()) {
            cg_open = false;
            press_slot = cn_input_holder(LIST_X, LIST_Y, LIST_W, LIST_H);
            dragged = true;
            cn_input_consume();
            cn_sfx(CN_SFX_SELECT);
        }
        return;
    }
    if (cn_input_pressed(BACK_X, BACK_Y, BACK_W, BACK_H)) {
        cn_goto(CN_SC_HUB);
        return;
    }
    for (int i = 0; i < TAB_COUNT; ++i) {
        int x = TAB_X + i % TAB_COLS * TAB_STEP_X;
        int y = TAB_Y + i / TAB_COLS * TAB_STEP_Y;
        if (cn_input_pressed(x, y, TAB_W, TAB_H)) {
            if ((CodexTab)i != tab)
                select_tab((CodexTab)i);
            return;
        }
    }

    int id = tapped_list_row();
    if (id >= 0) {
        selected = id;
        cg_open = tab == TAB_CG && entry_seen(id);
        cn_sfx(CN_SFX_SELECT);
    } else if (tab == TAB_CG && entry_seen(selected) &&
               cn_input_pressed(DETAIL_X, LIST_Y, DETAIL_W, DETAIL_FOOT_Y - LIST_Y)) {
        cg_open = true;
        cn_sfx(CN_SFX_SELECT);
    }
}

static void sample_image(const uint16_t *image, int w, int h, uint16_t *out, int ow, int oh)
{
    for (int y = 0; y < oh; ++y) {
        const uint16_t *row = image + (y * h / oh) * w;
        for (int x = 0; x < ow; ++x)
            out[y * ow + x] = row[x * w / ow];
    }
}

static void load_thumb(int id)
{
    int w, h;
    const uint16_t *image = cn_art_cg(id, &w, &h);
    thumb_tried[id] = true;
    if (image && w > 0 && h > 0) {
        sample_image(image, w, h, thumbs[id], THUMB_W, THUMB_H);
        thumb_available[id] = true;
    }
}

static void load_portrait(int id)
{
    int w, h;
    const uint16_t *image = cn_art_portrait(cn_char_portrait[id], &w, &h);
    portrait_id = id;
    portrait_available = image && w > 0 && h > 0;
    if (portrait_available)
        sample_image(image, w, h, portrait, PORTRAIT_W, PORTRAIT_H);
}

static void load_list_image(void)
{
    if (tab == TAB_CHAR && portrait_id != selected && entry_seen(selected)) {
        load_portrait(selected);
    } else if (tab == TAB_CG) {
        if (entry_seen(selected) && !thumb_tried[selected]) {
            load_thumb(selected);
            return;
        }
        for (int id = scroll.offset / ROW_H; id < tabs[tab].count && row_y(id) < LIST_Y + LIST_H; ++id) {
            if (entry_seen(id) && !thumb_tried[id]) {
                load_thumb(id);
                return;
            }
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

static void list_blit(const uint16_t *pixels, int w, int h, int x, int y)
{
    int top = cn_max(y, LIST_Y);
    int bottom = cn_min(y + h, LIST_Y + LIST_H);
    if (top < bottom)
        cn_gfx_blit_part(pixels, w, 0, top - y, w, bottom - top, x, top);
}

static void list_art(int id, const Entry *entry, bool seen, int y)
{
    if (tab == TAB_CG && seen && thumb_available[id]) {
        int thumb_y = y + (ROW_H - THUMB_H) / 2;
        int top = cn_max(thumb_y, LIST_Y);
        int bottom = cn_min(thumb_y + THUMB_H, LIST_Y + LIST_H);
        if (top < bottom) {
            draw_opaque_image(thumbs[id] + (top - thumb_y) * THUMB_W,
                              THUMB_W, bottom - top, LIST_X + 8, top);
        }
        return;
    }
    int cx = LIST_X + 25;
    int cy = y + ROW_H / 2;
    int w, h;
    const uint16_t *image = entry->sprite >= 0 ? cn_art_sprite(entry->sprite, &w, &h) :
                            cn_art_icon(entry->icon, &w, &h);
    if (!image || w <= 0 || h <= 0) {
        if (cy - 12 >= LIST_Y && cy + 14 < LIST_Y + LIST_H) {
            uint16_t color = seen ? CN_C_SLATE : CN_C_STEEL;
            cn_gfx_disc(cx, cy - 6, 6, color);
            cn_gfx_tri(cx, cy - 4, cx - 12, cy + 13, cx + 12, cy + 13, color);
        }
        return;
    }
    uint16_t pixels[LIST_ART_SIZE * LIST_ART_SIZE];
    int side = cn_max(LIST_ART_SIZE, cn_max(w, h));
    int sw = cn_max(1, w * LIST_ART_SIZE / side);
    int sh = cn_max(1, h * LIST_ART_SIZE / side);
    sample_image(image, w, h, pixels, sw, sh);
    if (!seen) {
        for (int i = 0; i < sw * sh; ++i) {
            if (pixels[i] != CN_TRANSPARENT)
                pixels[i] = CN_C_STEEL;
        }
    }
    list_blit(pixels, sw, sh, cx - sw / 2, cy - sh / 2);
}

static void draw_list_entry(int id, int y)
{
    bool seen = entry_seen(id);
    bool active = id == selected;
    char label[20];
    Entry entry = entry_info(id, seen, label, sizeof(label));
    int top = cn_max(LIST_Y, y);
    int bottom = cn_min(LIST_Y + LIST_H, y + ROW_H - 2);
    if (top >= bottom)
        return;
    cn_gfx_rect(LIST_X, top, LIST_W - 5, bottom - top, active ? CN_C_DEEP : CN_C_INK);
    if (active)
        cn_gfx_rect(LIST_X, top, 2, bottom - top, CN_C_CYAN);
    list_art(id, &entry, seen, y);

    int x = LIST_X + (tab == TAB_CG && seen ? 81 : 49);
    int width = LIST_X + LIST_W - 10 - x;
    int name_y = y + (entry.desc ? 7 : (ROW_H - CN_UI_TEXT_H) / 2);
    if (name_y > LIST_Y && name_y + CN_UI_TEXT_H < LIST_Y + LIST_H)
        cn_ui_text(x, name_y, entry.name, seen ? CN_C_PAPER : CN_C_STEEL);
    int desc_y = y + 23;
    if (entry.desc && desc_y > LIST_Y &&
        desc_y + cn_ui_wrapped_height(width, entry.desc, 1) < LIST_Y + LIST_H) {
        cn_ui_wrapped(x, desc_y, width, entry.desc, seen ? CN_C_ASH : CN_C_STEEL, 1);
    }
}

static void draw_stat(int y, const char *label, int value, const char *unit)
{
    char text[52];
    cn_format(text, sizeof(text), "%s %d%s", label, value, unit);
    cn_ui_text(DETAIL_TEXT_X, y, text, CN_C_PAPER);
}

static void draw_weapon_stats(int id, int y)
{
    const CnWeaponDef *weapon = &cn_weapons[id];
    char text[52];
    cn_ui_hue_chip(DETAIL_TEXT_X, y, 12, weapon->hue);
    cn_format(text, sizeof(text), "%s  %s", hue_names[weapon->hue], kind_names[weapon->kind]);
    cn_ui_text(DETAIL_TEXT_X + 20, y, text, CN_C_PAPER);
    draw_stat(y + 19, "伤害", weapon->dmg, "");
    draw_stat(y + 38, "冷却", weapon->cd, " ms");
}

static void draw_character_detail(const Entry *entry)
{
    const CnCharDef *character = &cn_chars[selected];
    if (portrait_id == selected && portrait_available)
        draw_opaque_image(portrait, PORTRAIT_W, PORTRAIT_H, DETAIL_CX - PORTRAIT_W / 2, 130);
    else
        cn_art_draw_sprite(entry->sprite, DETAIL_CX, 247, false, 0);
    cn_ui_title(DETAIL_TEXT_X, 267, entry->name, cn_hue_color(character->hue));
    int y = 300;
    cn_ui_wrapped(DETAIL_TEXT_X, y, DETAIL_TEXT_W, entry->desc, CN_C_ASH, 3);
    y += cn_ui_wrapped_height(DETAIL_TEXT_W, entry->desc, 3) + 10;
    cn_ui_text(DETAIL_TEXT_X, y, character->skill_name, CN_C_CYAN);
    y += 17;
    cn_ui_wrapped(DETAIL_TEXT_X, y, DETAIL_TEXT_W, character->skill_desc, CN_C_PAPER, 3);
    y += cn_ui_wrapped_height(DETAIL_TEXT_W, character->skill_desc, 3) + 10;
    char text[104];
    cn_format(text, sizeof(text), "被动 %s", character->passive);
    cn_ui_wrapped(DETAIL_TEXT_X, y, DETAIL_TEXT_W, text, CN_C_PAPER, 3);
}

static void draw_thumb_preview(const uint16_t *pixels)
{
    const int scale = 3;
    const int x = DETAIL_CX - THUMB_W * scale / 2;
    for (int row = 0; row < THUMB_H; ++row) {
        for (int col = 0; col < THUMB_W; ++col) {
            cn_gfx_rect(x + col * scale, 157 + row * scale, scale, scale,
                        pixels[row * THUMB_W + col]);
        }
    }
}

static void draw_detail(int complete)
{
    bool seen = entry_seen(selected);
    char label[32];
    Entry entry = entry_info(selected, seen, label, sizeof(label));
    cn_ui_panel(DETAIL_X, LIST_Y, DETAIL_W, LIST_H, CN_C_INK, CN_C_VIOLET);

    if (tab == TAB_CHAR && seen) {
        draw_character_detail(&entry);
    } else if (tab == TAB_CG && seen) {
        if (thumb_available[selected]) {
            draw_thumb_preview(thumbs[selected]);
        } else {
            cn_art_draw_icon_centered(entry.icon, DETAIL_CX, 223, 2);
        }
        cn_ui_text_center(DETAIL_CX, 304, entry.name, CN_C_PAPER, 2);
        cn_ui_text_center(DETAIL_CX, 336, "点击查看大图", CN_C_ASH, 1);
    } else {
        uint16_t color = seen ? CN_C_PAPER : CN_C_STEEL;
        if (entry.sprite >= 0)
            cn_art_draw_sprite(entry.sprite, DETAIL_CX, 233, false, seen ? 0 : CN_C_STEEL);
        else
            cn_art_draw_icon_centered(entry.icon, DETAIL_CX, 188, 2);
        cn_ui_title(DETAIL_TEXT_X, 246, entry.name, color);
        int y = 279;
        if (entry.desc) {
            cn_ui_wrapped(DETAIL_TEXT_X, y, DETAIL_TEXT_W, entry.desc, color, 3);
            y += cn_ui_wrapped_height(DETAIL_TEXT_W, entry.desc, 3) + 14;
        }
        if (seen && tab == TAB_ENEMY) {
            const CnEnemyDef *enemy = &cn_enemy_defs[selected];
            draw_stat(y, "生命", (int)enemy->hp, "");
            draw_stat(y + 19, "速度", enemy->speed, "");
            draw_stat(y + 38, "接触伤害", enemy->touch, "");
            draw_stat(y + 57, "阶级", enemy->tier, "");
        } else if (seen && tab == TAB_BOSS) {
            const CnBossDef *boss = &cn_bosses[selected];
            draw_stat(y, "生命", (int)boss->hp, "");
            draw_stat(y + 19, "阶段数", boss->phase_count, "");
        } else if (seen && tab == TAB_WEAPON) {
            draw_weapon_stats(selected, y);
        } else if (seen && tab == TAB_CHIP) {
            const CnChipDef *chip = &cn_chips[selected];
            char text[56];
            cn_format(text, sizeof(text), "类别 %s", category_names[chip->cat]);
            cn_ui_text(DETAIL_TEXT_X, y, text, CN_C_PAPER);
            draw_stat(y + 19, "稀有度", chip->rarity, "");
        } else if (tab == TAB_ACHIEVEMENT && !seen) {
            cn_gfx_darken(DETAIL_CX - 32, 156, 64, 64, 15);
        }
    }

    cn_gfx_hline(DETAIL_TEXT_X, DETAIL_TEXT_X + DETAIL_TEXT_W, DETAIL_FOOT_Y, CN_C_SLATE);
    cn_format(label, sizeof(label), "已收录 %d / %d", complete, tabs[tab].count);
    cn_ui_text_center(DETAIL_CX, DETAIL_FOOT_Y + 9, label, CN_C_CYAN, 1);
}

static void draw_full_cg(void)
{
    cn_gfx_clear(CN_C_NIGHT);
    int w, h;
    const uint16_t *image = cn_art_cg(selected, &w, &h);
    if (image) {
        draw_opaque_image(image, w, h, (CN_SCREEN_W - w) / 2, (CN_SCREEN_H - h) / 2);
    } else {
        char label[24];
        cn_format(label, sizeof(label), "CG %d", selected + 1);
        cn_ui_text_center(CN_SCREEN_W / 2, 226, label, CN_C_STEEL, 2);
    }
    cn_ui_text_center(CN_SCREEN_W / 2, 432, "点击关闭", CN_C_ASH, 1);
}

void cn_codex_draw(void)
{
    if (cg_open) {
        draw_full_cg();
        return;
    }

    int w, h;
    const uint16_t *bg = cn_art_bg_dim(CN_BG_HUB, 12, &w, &h);
    if (bg) {
        cn_gfx_blit_dim(bg, w, h, 0, 0, 0);
    } else {
        cn_gfx_clear(CN_C_NIGHT);
    }
    /* A CG thumbnail may replace the backdrop in the shared screen slot. */
    load_list_image();

    int complete = 0;
    for (int id = 0; id < tabs[tab].count; ++id)
        complete += entry_seen(id);
    cn_ui_title(14, 15, "图鉴", CN_C_PAPER);
    if (tab == TAB_ACHIEVEMENT) {
        char label[32];
        cn_format(label, sizeof(label), "成就 %d / %d", complete, tabs[tab].count);
        cn_ui_text_right(372, 21, label, CN_C_YELLOW);
    }
    (void)cn_ui_button(BACK_X, BACK_Y, BACK_W, BACK_H, "返回", true);
    for (int i = 0; i < TAB_COUNT; ++i) {
        int x = TAB_X + i % TAB_COLS * TAB_STEP_X;
        int y = TAB_Y + i / TAB_COLS * TAB_STEP_Y;
        (void)cn_ui_button_accent(x, y, TAB_W, TAB_H, tabs[i].label,
                                  (CodexTab)i == tab ? CN_C_CYAN : CN_C_SLATE, true);
    }

    cn_ui_scroll(LIST_X, LIST_Y, LIST_W, LIST_H, tabs[tab].count * ROW_H, &scroll);
    for (int id = scroll.offset / ROW_H; id < tabs[tab].count && row_y(id) < LIST_Y + LIST_H; ++id)
        draw_list_entry(id, row_y(id));
    draw_detail(complete);
}
