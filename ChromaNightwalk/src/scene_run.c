/* ChromaNightwalk - run scene controls, HUD and room overlays. */
#include "scenes.h"

#include <string.h>

#include "art.h"
#include "audio.h"
#include "combat.h"
#include "gfx.h"
#include "input.h"
#include "meta.h"
#include "platform.h"
#include "run.h"
#include "ui.h"
#include "world.h"

enum {
    STICK_RIGHT = 288, STICK_R = 56,
    SLOT_X = 152, SLOT_Y = 442, SLOT_W = 56, SLOT_H = 34, SLOT_STEP = 60,
    ROOM_LABEL_MS = 2000, RESULT_DELAY_MS = 1200,
    SHOP_OFFERS = 4, WEAPON_MAX_LV = 3,
};

typedef struct { int x, y, w, h; } Rect;
typedef struct { int x, y, r; } Round;

static const Round k_fire = {414, 384, 34};
static const Round k_dash = {344, 410, 24};
static const Round k_skill = {424, 304, 24};
static const Round k_heal = {290, 456, 16};
static const Round k_pause = {458, 14, 10};

static const Rect k_panel = {24, 64, 432, 352};
static const Rect k_leave = {314, 362, 122, 38};
static const Rect k_continue = {162, 362, 156, 38};
static const Rect k_reroll = {44, 362, 156, 38};
static const Rect k_rest_heal = {72, 143, 336, 48};
static const Rect k_pause_panel = {72, 111, 336, 258};
static const Rect k_resume = {118, 163, 244, 44};
static const Rect k_auto_fire = {118, 221, 244, 44};
static const Rect k_abandon = {118, 279, 244, 44};

static const int k_node_icons[] = {
    [CN_RT_START] = CN_ICO_NODE_START,
    [CN_RT_BATTLE] = CN_ICO_NODE_BATTLE,
    [CN_RT_ELITE] = CN_ICO_NODE_ELITE,
    [CN_RT_CHEST] = CN_ICO_NODE_CHEST,
    [CN_RT_SHOP] = CN_ICO_NODE_SHOP,
    [CN_RT_REST] = CN_ICO_NODE_REST,
    [CN_RT_EVENT] = CN_ICO_NODE_EVENT,
    [CN_RT_BOSS] = CN_ICO_NODE_BOSS,
};

static const char *const k_room_names[] = {
    [CN_RT_START] = "起点",
    [CN_RT_BATTLE] = "战斗",
    [CN_RT_ELITE] = "精英",
    [CN_RT_CHEST] = "宝箱",
    [CN_RT_SHOP] = "商店",
    [CN_RT_REST] = "休整",
    [CN_RT_EVENT] = "事件",
    [CN_RT_BOSS] = "首领",
};

uint32_t cn_result_ms;

static bool g_boss_story, g_mid_story, g_paused, g_finished;
static bool g_rest_healed, g_rest_upgraded;
static uint32_t g_play_ms, g_result_delay, g_room_label_ms;
static int g_last_district, g_last_layer, g_last_node;
static int g_stick = -1;
static uint32_t g_stick_down_ms;
static int g_stick_dx, g_stick_dy;

static bool tapped(Rect r)
{
    return cn_input_pressed(r.x, r.y, r.w, r.h);
}

static bool round_touch(Round r, bool pressed)
{
    for (int i = 0; i < CN_MAX_POINTERS; ++i) {
        const CnPointer *p = &cn_pointers[i];
        int dx = p->start_x - r.x;
        int dy = p->start_y - r.y;
        if (cn_abs(dx) > r.r || cn_abs(dy) > r.r || dx * dx + dy * dy > r.r * r.r)
            continue;
        if (pressed ? cn_input_pressed(p->start_x, p->start_y, 1, 1) : p->down)
            return true;
    }
    return false;
}

static Rect weapon_slot(int slot)
{
    return (Rect){SLOT_X + SLOT_STEP * slot, SLOT_Y, SLOT_W, SLOT_H};
}

static Rect map_card(int option, int count)
{
    const int width = 118, gap = 12;
    int left = (CN_SCREEN_W - count * (width + gap) + gap) / 2;
    return (Rect){left + option * (width + gap), 177, width, 125};
}

static Rect shop_card(int slot)
{
    return (Rect){40 + (slot % 2) * 204, 121 + (slot / 2) * 108, 196, 98};
}

static Rect rest_slot(int slot)
{
    return (Rect){48 + slot * 132, 228, 120, 86};
}

static Rect event_choice(int choice)
{
    return (Rect){58, 221 + choice * 54, 364, 44};
}

static Rect chip_slot(int slot)
{
    return (Rect){40 + (slot % 2) * 204, 141 + (slot / 2) * 51, 196, 43};
}

static void update_room_label(uint32_t dt_ms)
{
    int district = cn_run_district();
    if (district != g_last_district || cn_run.layer != g_last_layer ||
        cn_run.node != g_last_node) {
        g_last_district = district;
        g_last_layer = cn_run.layer;
        g_last_node = cn_run.node;
        g_room_label_ms = ROOM_LABEL_MS;
        g_rest_healed = false;
        g_rest_upgraded = false;
    } else {
        g_room_label_ms = dt_ms < g_room_label_ms ? g_room_label_ms - dt_ms : 0;
    }
}

void cn_run_scene_enter(void)
{
    if (!cn_run_active()) {
#ifdef CN_VERIFY_CAPTURE
        cn_run_start(cn_next_district, cn_next_endless, 0x9E3779B9u);
#else
        cn_run_start(cn_next_district, cn_next_endless, cn_now ^ 0x9E3779B9u);
#endif
        g_boss_story = false;
        g_mid_story = false;
        g_paused = false;
        g_finished = false;
        g_play_ms = 0;
        g_result_delay = 0;
        g_last_district = -1;
        update_room_label(0);
    }
    g_stick = -1;
}

static void update_stick(CnControls *ctl)
{
    if (g_stick >= 0 && (!cn_pointers[g_stick].down ||
                         cn_pointers[g_stick].down_ms != g_stick_down_ms))
        g_stick = -1;
    if (g_stick < 0) {
        uint32_t age = 0;
        for (int i = 0; i < CN_MAX_POINTERS; ++i) {
            const CnPointer *p = &cn_pointers[i];
            uint32_t finger_age = cn_now - p->down_ms;
            if (p->down && p->start_x >= 0 && p->start_x < STICK_RIGHT &&
                p->start_y >= CN_PLAY_MIN_Y && p->start_y <= CN_PLAY_MAX_Y &&
                (g_stick < 0 || finger_age > age)) {
                g_stick = i;
                g_stick_down_ms = p->down_ms;
                age = finger_age;
            }
        }
    }
    if (g_stick < 0)
        return;

    const CnPointer *p = &cn_pointers[g_stick];
    int dx = cn_clamp(p->x, 0, CN_SCREEN_W - 1) - p->start_x;
    int dy = cn_clamp(p->y, 0, CN_SCREEN_H - 1) - p->start_y;
    int dist_sq = dx * dx + dy * dy;
    int radius = STICK_R;
    if (dist_sq > STICK_R * STICK_R) {
        /* Find the ceiling length to keep the normalized vector inside the circle. */
        int hi = cn_abs(dx) + cn_abs(dy);
        while (radius < hi) {
            int mid = (radius + hi) / 2;
            if (mid * mid < dist_sq)
                radius = mid + 1;
            else
                hi = mid;
        }
    }
    ctl->move_x = dx * 100 / radius;
    ctl->move_y = dy * 100 / radius;
    g_stick_dx = dx * STICK_R / radius;
    g_stick_dy = dy * STICK_R / radius;
}

static bool fire_held(void)
{
    return round_touch(k_fire, false) || (cn_profile.auto_fire && cn_enemy_count() > 0);
}

static void read_controls(CnControls *ctl)
{
    update_stick(ctl);
    ctl->fire = fire_held();
    ctl->dash = round_touch(k_dash, true);
    ctl->skill = round_touch(k_skill, true);
    ctl->use_heal = round_touch(k_heal, true);
    for (int i = 0; i < CN_WEAPON_SLOTS; ++i) {
        Rect slot = weapon_slot(i);
        /* Heal overlaps the last slot. Its right edge remains a swap target. */
        if (i == CN_WEAPON_SLOTS - 1 && ctl->use_heal) {
            slot.w -= k_heal.x + k_heal.r + 1 - slot.x;
            slot.x = k_heal.x + k_heal.r + 1;
        }
        if (tapped(slot)) {
            ctl->swap_to = i;
            break;
        }
    }
}

static bool chapter_story(const char *part, CnScene after)
{
    char key[24];
    cn_format(key, sizeof key, "ch%d_%s", cn_run_district(), part);
    for (int i = 0; i < CnStoryId_COUNT; ++i) {
        if (cn_story[i].key && cn_story[i].line_count && strcmp(cn_story[i].key, key) == 0) {
            cn_story_play(i, after);
            return true;
        }
    }
    return false;
}

static void check_room_story(void)
{
    if (!g_boss_story && cn_run_room_type() == CN_RT_BOSS) {
        g_boss_story = true;
        if (chapter_story("boss", CN_SC_RUN))
            return;
    }
    int district = cn_run_district();
    if (!g_mid_story && district >= 1 && district <= CN_DISTRICT_COUNT &&
        cn_run.depth >= cn_districts[district - 1].rooms / 2) {
        g_mid_story = true;
        chapter_story("mid", CN_SC_RUN);
    }
}

static void finish_run(bool won)
{
    if (g_finished)
        return;
    g_finished = true;
    cn_result_ms = g_play_ms;
    int district = cn_run_district();
    cn_meta_run_finished(won, district, &cn_player, g_play_ms);
    CnScene after = won && !cn_run_endless() && district == 5 ? CN_SC_ENDING : CN_SC_RESULT;
    if (!won || !chapter_story("end", after))
        cn_goto(after);
}

static void update_pause(void)
{
    if (tapped(k_resume)) {
        cn_sfx(CN_SFX_SELECT);
        g_paused = false;
    } else if (tapped(k_auto_fire)) {
        cn_sfx(CN_SFX_SELECT);
        cn_profile.auto_fire = !cn_profile.auto_fire;
        cn_meta_save();
    } else if (tapped(k_abandon)) {
        cn_sfx(CN_SFX_SELECT);
        g_paused = false;
        cn_run.state = CN_RS_DEAD;
        finish_run(false);
    }
}

static void update_chip_swap(void)
{
    if (tapped(k_continue)) {
        cn_sfx(CN_SFX_SELECT);
        cn_pending_chip = -1;
        return;
    }
    for (int i = 0; i < cn_min(cn_player.chip_count, CN_MAX_CHIPS); ++i) {
        if (tapped(chip_slot(i))) {
            cn_player_replace_chip(i, cn_pending_chip);
            cn_pending_chip = -1;
            cn_sfx(CN_SFX_SELECT);
            return;
        }
    }
}

static void update_map(void)
{
    int count = cn_clamp(cn_run_option_count(), 0, CN_MAX_NODES);
    for (int i = 0; i < count; ++i) {
        if (tapped(map_card(i, count))) {
            if (cn_run_choose(i))
                cn_sfx(CN_SFX_SELECT);
            return;
        }
    }
}

static void leave_room(void)
{
    cn_sfx(CN_SFX_SELECT);
    cn_run_leave();
}

static void update_shop(void)
{
    if (tapped(k_leave)) {
        leave_room();
    } else if (tapped(k_reroll) && cn_run.rerolls_left) {
        cn_sfx(cn_run_shop_reroll() ? CN_SFX_SELECT : CN_SFX_ERROR);
    } else {
        for (int i = 0; i < SHOP_OFFERS; ++i) {
            if (!cn_run.shop_sold[i] && tapped(shop_card(i))) {
                cn_sfx(cn_run_shop_buy(i) ? CN_SFX_SELECT : CN_SFX_ERROR);
                return;
            }
        }
    }
}

static void update_rest(void)
{
    if (tapped(k_leave)) {
        leave_room();
    } else if (tapped(k_rest_heal) && !g_rest_healed && cn_player.hp < cn_player.hp_max) {
        g_rest_healed = cn_run_rest_heal();
        cn_sfx(g_rest_healed ? CN_SFX_SELECT : CN_SFX_ERROR);
    } else if (!g_rest_upgraded) {
        for (int i = 0; i < CN_WEAPON_SLOTS; ++i) {
            if (cn_player.weapon_lv[i] < WEAPON_MAX_LV && tapped(rest_slot(i))) {
                g_rest_upgraded = cn_run_rest_upgrade(i);
                cn_sfx(g_rest_upgraded ? CN_SFX_SELECT : CN_SFX_ERROR);
                return;
            }
        }
    }
}

static void update_event(void)
{
    if (cn_run_event_result()) {
        if (tapped(k_continue))
            leave_room();
        return;
    }
    int count = cn_clamp(cn_run_event_choices(), 0, 3);
    for (int i = 0; i < count; ++i) {
        if (tapped(event_choice(i))) {
            cn_sfx(cn_run_event_choose(i) ? CN_SFX_SELECT : CN_SFX_ERROR);
            return;
        }
    }
}

static bool room_has_panel(int state)
{
    return state == CN_RS_MAP || state == CN_RS_SHOP ||
           state == CN_RS_REST || state == CN_RS_EVENT;
}

void cn_run_scene_update(uint32_t dt_ms)
{
    if (g_paused) {
        update_pause();
        return;
    }
    if (cn_run.state == CN_RS_DEAD || cn_run.state == CN_RS_WON) {
        g_result_delay += dt_ms;
        if (g_result_delay >= RESULT_DELAY_MS)
            finish_run(cn_run.state == CN_RS_WON);
        return;
    }
    if (round_touch(k_pause, true)) {
        cn_sfx(CN_SFX_SELECT);
        g_stick = -1;
        g_paused = true;
        return;
    }
    g_play_ms += dt_ms;
    if (cn_pending_chip >= 0) {
        g_stick = -1;
        update_chip_swap();
        return;
    }

    int state = cn_run.state;
    CnControls ctl = {.swap_to = -1};
    if (room_has_panel(state))
        g_stick = -1;
    else
        read_controls(&ctl);
    cn_run_update(dt_ms, &ctl);
    update_room_label(dt_ms);

    /* A control press must not activate a panel opened by that same update. */
    if (cn_pending_chip < 0 && state == cn_run.state) {
        switch (state) {
        case CN_RS_MAP: update_map(); break;
        case CN_RS_SHOP: update_shop(); break;
        case CN_RS_REST: update_rest(); break;
        case CN_RS_EVENT: update_event(); break;
        default: break;
        }
        update_room_label(0);
    }
    if (cn_pending_chip < 0 && !cn_run_over())
        check_room_story();
}

static void draw_icon(int id, int cx, int cy, int limit)
{
    int w = 0, h = 0;
    const uint16_t *icon = cn_art_icon(id, &w, &h);
    if (!icon || cn_max(w, h) <= limit) {
        cn_art_draw_icon_centered(id, cx, cy, 1);
        return;
    }

    /* HUD icons may be smaller than the 32 px originals. */
    uint16_t small[32 * 32];
    int side = cn_max(w, h);
    int sw = cn_max(1, w * limit / side);
    int sh = cn_max(1, h * limit / side);
    for (int y = 0; y < sh; ++y) {
        for (int x = 0; x < sw; ++x)
            small[y * sw + x] = icon[(y * h / sh) * w + x * w / sw];
    }
    cn_gfx_blit(small, sw, sh, cx - sw / 2, cy - sh / 2);
}

static void draw_button(Rect r, const char *label, uint16_t accent, bool enabled)
{
    cn_ui_panel(r.x, r.y, r.w, r.h, CN_C_DEEP, enabled ? accent : CN_C_SLATE);
    cn_ui_text_center(r.x + r.w / 2, r.y + (r.h - CN_UI_TEXT_H) / 2,
                      label, enabled ? CN_C_PAPER : CN_C_ASH, 1);
}

static void draw_panel(Rect r, const char *title, uint16_t accent)
{
    cn_ui_dim_around(r.x, r.y, r.w, r.h, 19);
    cn_ui_card(r.x, r.y, r.w, r.h, CN_C_INK, CN_C_SLATE, accent);
    cn_ui_text_center(r.x + r.w / 2, r.y + 16, title, accent, 2);
}

static void draw_pips(int x, int y, int count, int filled, int width, uint16_t color)
{
    for (int i = 0; i < count; ++i)
        cn_gfx_rect(x + i * (width + 2), y, width, 3, i < filled ? color : CN_C_SLATE);
}

static void draw_round(Round r, int dx, int dy, int icon, uint16_t color, bool held)
{
    if (r.r >= 24) {
        cn_ui_round_button(r.x + dx, r.y + dy, r.r, icon, color, held);
    } else {
        cn_gfx_disc(r.x + dx, r.y + dy, r.r, color);
        if (!held)
            cn_gfx_disc(r.x + dx, r.y + dy, r.r - 2, CN_C_INK);
        draw_icon(icon, r.x + dx, r.y + dy, r.r * 2 - 6);
    }
}

static void draw_weapons(int dx, int dy)
{
    for (int i = 0; i < CN_WEAPON_SLOTS; ++i) {
        Rect r = weapon_slot(i);
        int x = r.x + dx, y = r.y + dy;
        int id = cn_player.weapon[i];
        cn_ui_panel(x, y, r.w, r.h, CN_C_INK,
                    cn_player.active == i ? CN_C_WHITE : CN_C_SLATE);
        if (id >= CN_WEAPON_COUNT)
            continue;

        const CnWeaponDef *weapon = &cn_weapons[id];
        uint16_t hue = cn_hue_color(weapon->hue);
        int level = cn_player.weapon_lv[i];
        int cd = cn_max(1, weapon->cd * (level >= 3 ? 90 : 100) /
                            cn_max(1, 100 + cn_player.stats.rate_pct));
        if (i == CN_WEAPON_SLOTS - 1) {
            draw_icon(cn_weapon_icon[id], x + 44, y + 11, 16);
            cn_ui_hue_chip(x + 35, y + 19, 6, weapon->hue);
        } else {
            draw_icon(cn_weapon_icon[id], x + 17, y + 14, 22);
            cn_ui_hue_chip(x + 34, y + 6, 8, weapon->hue);
        }
        draw_pips(x + 34, y + (i == CN_WEAPON_SLOTS - 1 ? 25 : 19),
                  WEAPON_MAX_LV, level, 4, hue);
        cn_ui_bar(x + 3, y + r.h - 5, r.w - 6, 4,
                  cd - cn_player.weapon_cd[i], cd, hue, CN_C_SLATE);
    }
}

static void draw_controls(int dx, int dy)
{
    if (g_stick >= 0 && cn_pointers[g_stick].down) {
        int x = cn_pointers[g_stick].start_x + dx;
        int y = cn_pointers[g_stick].start_y + dy;
        cn_gfx_ring(x, y, STICK_R, CN_C_SLATE);
        cn_gfx_ring(x, y, STICK_R - 1, CN_C_PAPER);
        cn_gfx_disc(x + g_stick_dx, y + g_stick_dy, 13, CN_C_CYAN);
        cn_gfx_disc(x + g_stick_dx, y + g_stick_dy, 10, CN_C_INK);
    }

    int id = cn_player.active < CN_WEAPON_SLOTS ? cn_player.weapon[cn_player.active] : -1;
    int fire_icon = CN_ICO_UI_SWAP;
    uint16_t fire_color = CN_C_PAPER;
    if (id >= 0 && id < CN_WEAPON_COUNT) {
        fire_icon = cn_weapon_icon[id];
        fire_color = cn_hue_color(cn_weapons[id].hue);
    }
    draw_round(k_fire, dx, dy, fire_icon, fire_color, fire_held());
    draw_round(k_dash, dx, dy, CN_ICO_UI_DASH, CN_C_CYAN, round_touch(k_dash, false));
    draw_round(k_skill, dx, dy, CN_ICO_UI_SKILL, CN_C_YELLOW, round_touch(k_skill, false));
    draw_round(k_heal, dx, dy, CN_ICO_UI_HEART,
               cn_player.heals ? CN_C_MAGENTA : CN_C_SLATE, round_touch(k_heal, false));
    draw_round(k_pause, dx, dy, CN_ICO_UI_PAUSE, CN_C_PAPER, round_touch(k_pause, false));

    int charges = cn_clamp(cn_player.dash_max, 0, 8);
    draw_pips(k_dash.x + dx - (charges * 6 - 2) / 2, k_dash.y + dy - k_dash.r - 7,
              charges, cn_player.dash_charges, 4, CN_C_CYAN);
    int skill_cd = cn_max(1, cn_player.skill_cd_max);
    cn_ui_bar(k_skill.x + dx - 24, k_skill.y + dy + k_skill.r + 5, 48, 5,
              skill_cd - cn_player.skill_cd_ms, skill_cd, CN_C_YELLOW, CN_C_SLATE);
}

static void draw_hud(int dx, int dy)
{
    char value[32];
    cn_ui_bar(24 + dx, 6 + dy, 150, 10, cn_player.hp, cn_player.hp_max,
              CN_C_MAGENTA, CN_C_SLATE);
    cn_format(value, sizeof value, "%d / %d", cn_player.hp, cn_player.hp_max);
    cn_ui_text_center(99 + dx, 5 + dy, value, CN_C_WHITE, 1);
    if (cn_player.ward > 0)
        cn_ui_bar(24 + dx, 18 + dy, 150, 4, cn_player.ward, cn_player.stats.ward,
                  CN_C_CYAN, CN_C_SLATE);

    draw_icon(CN_ICO_UI_COIN, 198 + dx, 12 + dy, 16);
    cn_format(value, sizeof value, "%d", cn_player.pigment);
    cn_ui_text(210 + dx, 6 + dy, value, CN_C_YELLOW);
    draw_icon(CN_ICO_UI_HEART, 276 + dx, 12 + dy, 16);
    cn_format(value, sizeof value, "%u", (unsigned)cn_player.heals);
    cn_ui_text(288 + dx, 6 + dy, value, CN_C_PAPER);
    if (cn_player.combo > 1) {
        cn_format(value, sizeof value, "x%d", cn_player.combo);
        cn_ui_text(332 + dx, 6 + dy, value, CN_C_CYAN);
    }

    int room_y = 24;
    for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
        const CnEnemy *boss = &cn_enemies[i];
        if (!boss->alive || !boss->boss || boss->def >= CN_BOSS_COUNT)
            continue;
        cn_ui_bar(60 + dx, 30 + dy, 360, 14, boss->hp, boss->hp_max,
                  CN_C_RED, CN_C_SLATE);
        cn_ui_text_center(240 + dx, 31 + dy, cn_bosses[boss->def].name, CN_C_PAPER, 1);
        room_y = 49;
        break;
    }
    if (g_room_label_ms) {
        const char *name = cn_run_room_name();
        if (name)
            cn_ui_text_center(240 + dx, room_y + dy, name, CN_C_PAPER, 1);
    }

    draw_weapons(dx, dy);
    draw_controls(dx, dy);
}

static void draw_map(void)
{
    draw_panel(k_panel, "选择下一间", CN_C_CYAN);
    char layer[32];
    int next_layer = cn_run.layer + 1;
    cn_format(layer, sizeof layer, "第 %d / %d 层", next_layer + 1, cn_run.layer_count);
    cn_ui_text_center(240, 120, layer, CN_C_PAPER, 1);
    int count = cn_clamp(cn_run_option_count(), 0, CN_MAX_NODES);
    for (int i = 0; i < count; ++i) {
        Rect r = map_card(i, count);
        int node = cn_run_option(i);
        int type = -1;
        if (next_layer < cn_run.layer_count && next_layer < CN_MAX_LAYERS &&
            node >= 0 && node < cn_run.layer_size[next_layer] && node < CN_MAX_NODES)
            type = cn_run.nodes[next_layer][node].type;
        bool known = type >= CN_RT_START && type <= CN_RT_BOSS &&
                     (cn_player.stats.map_reveal > 0 || type == CN_RT_BOSS || type == CN_RT_START);
        cn_ui_card(r.x, r.y, r.w, r.h, CN_C_DEEP, CN_C_SLATE, CN_C_CYAN);
        cn_art_draw_icon_centered(known ? k_node_icons[type] : CN_ICO_UI_UNKNOWN,
                                  r.x + r.w / 2, r.y + 46, 1);
        cn_ui_text_center(r.x + r.w / 2, r.y + 86,
                          known ? k_room_names[type] : "未知", CN_C_PAPER, 1);
    }
}

static void draw_shop(void)
{
    draw_panel(k_panel, "商店", CN_C_YELLOW);
    for (int i = 0; i < SHOP_OFFERS; ++i) {
        Rect r = shop_card(i);
        int id = cn_run.shop_item[i], kind = cn_run.shop_kind[i];
        int icon = CN_ICO_ITEM_HEAL;
        const char *name = "回复道具";
        const char *desc = "增加一次随身治疗。";
        if (kind == CN_PK_CHIP && id < CN_CHIP_COUNT) {
            icon = cn_chip_icon[id];
            name = cn_chips[id].name;
            desc = cn_chips[id].desc;
        } else if (kind == CN_PK_WEAPON && id < CN_WEAPON_COUNT) {
            icon = cn_weapon_icon[id];
            name = cn_weapons[id].name;
            desc = cn_weapons[id].desc;
        }
        bool sold = cn_run.shop_sold[i];
        cn_ui_card(r.x, r.y, r.w, r.h, CN_C_DEEP, CN_C_SLATE,
                   sold ? CN_C_STEEL : CN_C_YELLOW);
        draw_icon(icon, r.x + 24, r.y + 21, 26);
        cn_ui_text(r.x + 45, r.y + 15, name, sold ? CN_C_ASH : CN_C_PAPER);
        cn_ui_wrapped(r.x + 12, r.y + 38, r.w - 24, desc, CN_C_ASH, 1);
        if (sold) {
            cn_ui_text_right(r.x + r.w - 10, r.y + 78, "售出", CN_C_ASH);
        } else {
            char price[16];
            cn_format(price, sizeof price, "%d 色料", cn_run_shop_price(i));
            cn_ui_text_right(r.x + r.w - 10, r.y + 78, price, CN_C_YELLOW);
        }
    }
    char label[24];
    cn_format(label, sizeof label, "重掷 (%u)", (unsigned)cn_run.rerolls_left);
    draw_button(k_reroll, label, CN_C_YELLOW, cn_run.rerolls_left > 0);
    draw_button(k_leave, "离开", CN_C_PAPER, true);
}

static void draw_rest(void)
{
    draw_panel(k_panel, "休整", CN_C_GREEN);
    draw_button(k_rest_heal, g_rest_healed ? "已休整" : "休整 回复四成生命",
                CN_C_GREEN, !g_rest_healed && cn_player.hp < cn_player.hp_max);
    for (int i = 0; i < CN_WEAPON_SLOTS; ++i) {
        Rect r = rest_slot(i);
        int id = cn_player.weapon[i];
        bool enabled = !g_rest_upgraded && cn_player.weapon_lv[i] < WEAPON_MAX_LV;
        cn_ui_panel(r.x, r.y, r.w, r.h, CN_C_DEEP, enabled ? CN_C_GREEN : CN_C_SLATE);
        if (id < CN_WEAPON_COUNT) {
            draw_icon(cn_weapon_icon[id], r.x + r.w / 2, r.y + 22, 24);
            cn_ui_text_center(r.x + r.w / 2, r.y + 39, cn_weapons[id].name, CN_C_ASH, 1);
        }
        cn_ui_text_center(r.x + r.w / 2, r.y + 61, "磨砺",
                          enabled ? CN_C_PAPER : CN_C_ASH, 1);
    }
    draw_button(k_leave, "离开", CN_C_PAPER, true);
}

static void draw_event(void)
{
    if (cn_run.event_id >= CN_EVENT_COUNT)
        return;
    const CnEventDef *event = &cn_events[cn_run.event_id];
    draw_panel(k_panel, event->title, CN_C_CYAN);
    const char *result = cn_run_event_result();
    cn_ui_wrapped(60, 137, 360, result ? result : event->text, CN_C_PAPER, 4);
    if (result) {
        draw_button(k_continue, "继续", CN_C_CYAN, true);
    } else {
        int count = cn_clamp(cn_run_event_choices(), 0, event->choice_count);
        for (int i = 0; i < count; ++i)
            draw_button(event_choice(i), event->choice[i].label, CN_C_CYAN, true);
    }
}

static void draw_chip_swap(void)
{
    draw_panel(k_panel, "替换芯片", CN_C_CYAN);
    if (cn_pending_chip < CN_CHIP_COUNT)
        cn_ui_text_center(240, 115, cn_chips[cn_pending_chip].name, CN_C_YELLOW, 1);
    for (int i = 0; i < cn_min(cn_player.chip_count, CN_MAX_CHIPS); ++i) {
        Rect r = chip_slot(i);
        int id = cn_player.chips[i];
        if (id >= CN_CHIP_COUNT)
            continue;
        cn_ui_panel(r.x, r.y, r.w, r.h, CN_C_DEEP, CN_C_SLATE);
        draw_icon(cn_chip_icon[id], r.x + 24, r.y + r.h / 2, 26);
        cn_ui_text(r.x + 46, r.y + 15, cn_chips[id].name, CN_C_PAPER);
    }
    draw_button(k_continue, "放弃", CN_C_PAPER, true);
}

static void draw_pause(void)
{
    draw_panel(k_pause_panel, "暂停", CN_C_CYAN);
    draw_button(k_resume, "继续", CN_C_CYAN, true);
    draw_button(k_auto_fire, cn_profile.auto_fire ? "自动开火 开" : "自动开火 关",
                CN_C_PAPER, true);
    draw_button(k_abandon, "放弃夜行", CN_C_MAGENTA, true);
}

void cn_run_scene_draw(void)
{
    CN_PROFILE_BUCKET(FOG_SETUP);
    int district = cn_run_district();
    if (district >= 1 && district <= CN_DISTRICT_COUNT) {
        int fog = cn_districts[district - 1].fog;
        if (fog > 0)
            cn_gfx_set_fog(cn_player.x, cn_player.y, fog, CN_RUN_FOG_AMOUNT);
    }
    CN_PROFILE_BUCKET(WORLD);
    cn_run_draw();
    CN_PROFILE_BUCKET(OTHER);
    cn_gfx_clear_fog();
    int dx = 0, dy = 0;
    if (cn_profile.shake)
        cn_ui_shake(&dx, &dy);
    CN_PROFILE_BUCKET(HUD);
    draw_hud(dx, dy);

    CN_PROFILE_BUCKET(PANELS);
    if (g_paused) {
        draw_pause();
    } else if (cn_run.state == CN_RS_DEAD || cn_run.state == CN_RS_WON) {
        bool won = cn_run.state == CN_RS_WON;
        uint16_t accent = won ? CN_C_YELLOW : CN_C_MAGENTA;
        cn_ui_dim_around(66, 188, 348, 104, 19);
        cn_ui_card(66, 188, 348, 104, CN_C_INK, accent, accent);
        cn_ui_text_center(240, 218, won ? "归还成功" : "褪色", accent, 3);
    } else if (cn_pending_chip >= 0) {
        draw_chip_swap();
    } else {
        switch (cn_run.state) {
        case CN_RS_MAP: draw_map(); break;
        case CN_RS_SHOP: draw_shop(); break;
        case CN_RS_REST: draw_rest(); break;
        case CN_RS_EVENT: draw_event(); break;
        default: break;
        }
    }
    CN_PROFILE_BUCKET(FLASH);
    cn_ui_flash();
    CN_PROFILE_DRAW_DONE();
}
