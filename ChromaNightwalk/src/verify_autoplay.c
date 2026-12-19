#ifdef CN_VERIFY_AUTOPLAY

#include "scenes.h"

#include <string.h>

#include "audio.h"
#include "combat.h"
#if CN_PROFILE_PIXELS
#include "gfx.h"
#endif
#include "meta.h"
#include "world.h"

/* Optional second measurement phase: restart the run in another district after
 * CN_VERIFY_SWITCH_MS of run time. 0 disables the switch. */
#ifndef CN_VERIFY_SWITCH_MS
#define CN_VERIFY_SWITCH_MS 0
#endif
#ifndef CN_VERIFY_SWITCH_DISTRICT
#define CN_VERIFY_SWITCH_DISTRICT 4
#endif

enum {
    SCENE_WAIT_MS = 1000,
    ROOM_TIMEOUT_MS = 20000,
    FIGHT_TIMEOUT_MS = 180000,
    TURN_MS = 220,
    DASH_INTERVAL_MS = 3000,
    NAV_STEP = CN_TILE / 2,
    NAV_COLS = CN_SCREEN_W / NAV_STEP,
    NAV_ROWS = CN_SCREEN_H / NAV_STEP,
    NAV_CELLS = NAV_COLS * NAV_ROWS,
};

static CnScene g_scene = CN_SC_COUNT;
static CnScene g_expected = CN_SC_COUNT;
static uint32_t g_scene_since;
static uint32_t g_state_since;
static uint32_t g_fight_ms;
static uint32_t g_last_dash;
static uint32_t g_last_damage_ms;
static int32_t g_damage_dealt;
static int g_room_state = -1;
static int g_layer = -1;
static bool g_stopped;
static bool g_switched;

static const int8_t k_orbit[][2] = {{100, 0}, {70, 70}, {0, 100}, {-70, 70},
                                    {-100, 0}, {-70, -70}, {0, -100}, {70, -70}};

const char *cn_verify_scene_name(CnScene scene)
{
    static const char *const names[CN_SC_COUNT] = {
        [CN_SC_TITLE] = "title", [CN_SC_HUB] = "hub", [CN_SC_LOADOUT] = "loadout",
        [CN_SC_UPGRADE] = "upgrade", [CN_SC_CODEX] = "codex", [CN_SC_STORY] = "story",
        [CN_SC_RUN] = "run", [CN_SC_RESULT] = "result", [CN_SC_ENDING] = "ending",
    };
    return scene >= 0 && scene < CN_SC_COUNT ? names[scene] : "unknown";
}

static void fail(const char *reason)
{
    cn_pl_log("verify_autoplay failed: %s scene=%s expected=%s layer=%d node=%d state=%d x=%d y=%d",
              reason, cn_verify_scene_name(cn_scene_current()), cn_verify_scene_name(g_expected),
              cn_run.layer, cn_run.node, cn_run.state, cn_player.x, cn_player.y);
    g_stopped = true;
}

static void go_to(CnScene next)
{
    g_expected = next;
    cn_goto(next);
}

static void finish_story(void)
{
    CnScene next = cn_story_after();
    int id = cn_story_pending();
    if (next != CN_SC_RUN && next != CN_SC_RESULT && next != CN_SC_ENDING && next != CN_SC_HUB) {
        fail("unexpected story destination");
        return;
    }
    if (id < 0 || id >= CN_STORY_COUNT) {
        fail("invalid story segment");
        return;
    }
    /* The hub reopens its first-visit story until the segment has been seen. */
    cn_meta_see_story(id);
    if (cn_story[id].cg)
        cn_meta_see_cg(cn_story[id].cg - 1);
    cn_meta_save();
    go_to(next);
}

static bool path_clear(int x, int y, int tx, int ty)
{
    int dx = tx - x, dy = ty - y;
    int steps = 1 + cn_max(cn_abs(dx), cn_abs(dy)) / (CN_TILE / 4);
    for (int step = 1; step <= steps; ++step) {
        if (cn_world_blocked(x + dx * step / steps, y + dy * step / steps, cn_player.r))
            return false;
    }
    return true;
}

/* Search only when a solid tile or prop blocks the direct walk to an objective. */
static bool find_waypoint(int x, int y, int *tx, int *ty)
{
    static const int8_t offsets[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int16_t parent[NAV_CELLS];
    uint16_t queue[NAV_CELLS];
    memset(parent, 0xff, sizeof parent);
    int start = (y / NAV_STEP) * NAV_COLS + x / NAV_STEP;
    parent[start] = start;
    queue[0] = start;
    int tail = 1;
    for (int head = 0; head < tail; ++head) {
        int cell = queue[head];
        int col = cell % NAV_COLS, row = cell / NAV_COLS;
        int cx = cell == start ? x : col * NAV_STEP + NAV_STEP / 2;
        int cy = cell == start ? y : row * NAV_STEP + NAV_STEP / 2;
        if (cell != start && cn_abs(cx - *tx) <= CN_TILE && cn_abs(cy - *ty) <= CN_TILE &&
            path_clear(cx, cy, *tx, *ty)) {
            while (!path_clear(x, y, cx, cy)) {
                cell = parent[cell];
                cx = (cell % NAV_COLS) * NAV_STEP + NAV_STEP / 2;
                cy = (cell / NAV_COLS) * NAV_STEP + NAV_STEP / 2;
            }
            *tx = cx;
            *ty = cy;
            return true;
        }
        for (unsigned i = 0; i < sizeof offsets / sizeof offsets[0]; ++i) {
            int nx = col + offsets[i][0], ny = row + offsets[i][1];
            if (nx < 0 || nx >= NAV_COLS || ny < 0 || ny >= NAV_ROWS)
                continue;
            int next = ny * NAV_COLS + nx;
            if (parent[next] < 0 && path_clear(cx, cy, nx * NAV_STEP + NAV_STEP / 2,
                                              ny * NAV_STEP + NAV_STEP / 2)) {
                parent[next] = cell;
                queue[tail++] = next;
            }
        }
    }
    return false;
}

static void set_move(CnControls *ctl, int dx, int dy)
{
    int ax = cn_abs(dx), ay = cn_abs(dy);
    int scale = cn_max(12, cn_max(ax, ay) + cn_min(ax, ay) / 2);
    if (scale == ax)
        dy = 0;
    else if (scale == ay)
        dx = 0;
    ctl->move_x = dx * 100 / scale;
    ctl->move_y = dy * 100 / scale;
}

static void steer_to(CnControls *ctl, int tx, int ty)
{
    int x = cn_player.x, y = cn_player.y;
    if (!path_clear(x, y, tx, ty) && !find_waypoint(x, y, &tx, &ty)) {
        /* Some pickups can be collected from the edge of a solid tile. */
        int px = x, py = y;
        cn_world_move(&px, &py, cn_player.r, tx - x, ty - y);
        tx = px;
        ty = py;
    }
    set_move(ctl, tx - x, ty - y);
}

static const CnPick *find_pick(int kind, int id)
{
    for (int i = 0; i < CN_MAX_PICKS; ++i) {
        const CnPick *pick = &cn_picks[i];
        if (pick->t_ms && pick->kind == kind && pick->id == id)
            return pick;
    }
    return NULL;
}

static void seek_objective(CnControls *ctl)
{
    int chest = cn_world_find_prop(CN_PROP_CHEST_CLOSED);
    if (chest >= 0) {
        steer_to(ctl, cn_props[chest].x, cn_props[chest].y);
        return;
    }

    const CnPick *pick = NULL;
    if (cn_run_rewards_left()) {
        for (int i = 0; i < cn_run.reward_count && !pick; ++i)
            pick = find_pick(cn_run.reward_kind[i], cn_run.reward_id[i]);
    } else {
        pick = find_pick(CN_PK_EXIT, 0);
    }
    if (pick)
        steer_to(ctl, pick->x, pick->y);
    else
        fail("no reward or portal pickup");
}

static int firing_range(const CnWeaponDef *weapon)
{
    if (weapon->kind == CN_WK_ORBIT)
        return weapon->radius;
    return weapon->range ? weapon->range : 205;
}

static int best_weapon(int shield, int distance)
{
    int best = cn_player.active, high = -1;
    for (int i = 0; i < CN_WEAPON_SLOTS; ++i) {
        const CnWeaponDef *weapon = &cn_weapons[cn_player.weapon[i]];
        int count = weapon->kind == CN_WK_SHOTGUN ? 2 : cn_max(1, weapon->count);
        int score = weapon->dmg * count * (60 + 40 * cn_player.weapon_lv[i]) / weapon->cd;
        if (firing_range(weapon) < distance)
            score /= 3;
        if (cn_hue_breaks(weapon->hue, shield))
            score += 200;
        if (score > high) {
            high = score;
            best = i;
        }
    }
    return best;
}

static void steer_in_boss_room(CnControls *ctl, const CnEnemy *enemy)
{
    enum { LOOKAHEAD = 26, NEARBY = 12 };
    const CnShot *shots[NEARBY];
    int n = 0;
    int x = cn_player.x, y = cn_player.y;
    for (int i = 0; i < CN_MAX_SHOTS && n < NEARBY; ++i) {
        const CnShot *shot = &cn_shots[i];
        if (shot->kind && !shot->from_player &&
            cn_abs(x - shot->x) < 80 && cn_abs(y - shot->y) < 80)
            shots[n++] = shot;
    }

    int best = 0, best_score = INT32_MIN;
    for (unsigned i = 0; i < sizeof k_orbit / sizeof k_orbit[0]; ++i) {
        int dx = k_orbit[i][0], dy = k_orbit[i][1];
        int px = x, py = y;
        cn_world_move(&px, &py, cn_player.r, dx * LOOKAHEAD / 100, dy * LOOKAHEAD / 100);
        int score = (ctl->move_x * dx + ctl->move_y * dy) / 20;
        score += (cn_abs(px - x) + cn_abs(py - y)) * 18;
        int ex = px - enemy->x, ey = py - enemy->y;
        int radius = enemy->r + cn_player.r + 36;
        score -= cn_max(0, radius * radius - ex * ex - ey * ey);
        for (int j = 0; j < n; ++j) {
            const CnShot *shot = shots[j];
            int sx = (x + px) / 2 - shot->x - shot->vx * 8 / 100;
            int sy = (y + py) / 2 - shot->y - shot->vy * 8 / 100;
            int r = cn_player.r + shot->r + 8;
            score -= cn_max(0, r * r - sx * sx - sy * sy) * 4;
        }
        if (score > best_score) {
            best = i;
            best_score = score;
        }
    }
    ctl->move_x = k_orbit[best][0];
    ctl->move_y = k_orbit[best][1];
}

static void fight_controls(CnControls *ctl, uint32_t dt_ms)
{
    g_fight_ms += dt_ms;
    unsigned phase = g_fight_ms / TURN_MS % (sizeof k_orbit / sizeof k_orbit[0]);
    int dx = k_orbit[phase][0], dy = k_orbit[phase][1];
    int target = cn_enemy_nearest(cn_player.x, cn_player.y, CN_SCREEN_W + CN_SCREEN_H);
    if (target >= 0) {
        const CnEnemy *enemy = &cn_enemies[target];
        int ex = enemy->x - cn_player.x, ey = enemy->y - cn_player.y;
        int slot = cn_player.active;
        if (cn_run_room_type() == CN_RT_BOSS) {
            slot = best_weapon(enemy->shield_hue, cn_max(cn_abs(ex), cn_abs(ey)));
            ctl->swap_to = slot;
        } else if (enemy->shield_hue != CN_HUE_NONE &&
            !cn_hue_breaks(cn_weapons[cn_player.weapon[slot]].hue, enemy->shield_hue)) {
            for (int i = 0; i < CN_WEAPON_SLOTS; ++i) {
                if (cn_hue_breaks(cn_weapons[cn_player.weapon[i]].hue, enemy->shield_hue)) {
                    slot = i;
                    ctl->swap_to = i;
                    break;
                }
            }
        }

        const CnWeaponDef *weapon = &cn_weapons[cn_player.weapon[slot]];
        int range = cn_min(firing_range(weapon), enemy->boss ? 205 : 160);
        int dist = ex * ex + ey * ey;
        int near = enemy->boss ? cn_min(155, range * 3 / 4) : cn_min(80, range / 2);
        int bias = dist > range * range ? 180 : (dist < near * near ? -180 : 0);
        int scale = cn_max(1, cn_max(cn_abs(ex), cn_abs(ey)));
        dx += ex * bias / scale;
        dy += ey * bias / scale;
        if (enemy->boss) {
            /* Strafe across the boss's aim while the periodic orbit keeps turning. */
            int side = (g_fight_ms / (2 * DASH_INTERVAL_MS)) % 2 ? 140 : -140;
            dx -= ey * side / scale;
            dy += ex * side / scale;
        }
        ctl->skill = !enemy->boss && dist < 120 * 120 && cn_player.skill_cd_ms <= dt_ms;
    }

    /* Turn back into the room before a dash can pin the player to a wall. */
    int left = CN_PLAY_MIN_X + 48, right = CN_PLAY_MAX_X - 48;
    int top = CN_PLAY_MIN_Y + 48, bottom = CN_PLAY_MAX_Y - 48;
    if (cn_player.x < left)
        dx = cn_max(dx, (left - cn_player.x) * 5);
    if (cn_player.x > right)
        dx = cn_min(dx, (right - cn_player.x) * 5);
    if (cn_player.y < top)
        dy = cn_max(dy, (top - cn_player.y) * 5);
    if (cn_player.y > bottom)
        dy = cn_min(dy, (bottom - cn_player.y) * 5);
    set_move(ctl, dx, dy);
    if (target < 0 || g_damage_dealt != cn_player.damage_dealt) {
        g_damage_dealt = cn_player.damage_dealt;
        g_last_damage_ms = g_fight_ms;
    }
    if (target >= 0 && !cn_player.dash_ms) {
        const CnEnemy *enemy = &cn_enemies[target];
        if (cn_run_room_type() == CN_RT_BOSS)
            steer_in_boss_room(ctl, enemy);
        else if (g_fight_ms - g_last_damage_ms > 6500u)
            steer_to(ctl, enemy->x, enemy->y);
    }

    if (g_fight_ms - g_last_dash >= DASH_INTERVAL_MS && cn_player.dash_charges > 0 &&
        !cn_player.dash_ms) {
        ctl->dash = true;
        g_last_dash = g_fight_ms;
    }
    ctl->use_heal = cn_player.heals > 0 && cn_player.hp * 2 <= cn_player.hp_max;
}

CnControls cn_verify_autoplay_controls(uint32_t dt_ms, const CnControls *controls)
{
    if (g_stopped || !cn_run_active() || cn_combat_frozen())
        return *controls;

    CnControls ctl = {.fire = true, .swap_to = -1};
    switch (cn_run.state) {
    case CN_RS_FIGHT:
        fight_controls(&ctl, dt_ms);
        break;
    case CN_RS_CLEARED:
    case CN_RS_REWARD:
    case CN_RS_EXIT:
    case CN_RS_SHOP:
    case CN_RS_REST:
        seek_objective(&ctl);
        break;
    case CN_RS_EVENT:
        if (cn_run.event_result)
            seek_objective(&ctl);
        break;
    default:
        break;
    }
    return ctl;
}

static void update_run(uint32_t now_ms)
{
    if (g_layer != cn_run.layer) {
        g_layer = cn_run.layer;
        cn_pl_log("verify_autoplay room layer=%d node=%d type=%d hp=%d", g_layer,
                  cn_run.node, cn_run_room_type(), cn_player.hp);
        g_room_state = -1;
    }
    bool entered = g_room_state != cn_run.state;
    if (entered) {
        g_room_state = cn_run.state;
        g_state_since = now_ms;
    }
    uint32_t timeout = cn_run.state == CN_RS_FIGHT ? FIGHT_TIMEOUT_MS : ROOM_TIMEOUT_MS;
    if (now_ms - g_state_since >= timeout) {
        fail("room state timed out");
        return;
    }

    if (cn_pending_chip >= 0) {
        if (!cn_player.chip_count || cn_pending_chip >= CN_CHIP_COUNT) {
            fail("invalid chip replacement");
            return;
        }
        cn_player_replace_chip(0, cn_pending_chip);
        cn_pl_log("verify_autoplay replaced chip slot=0 id=%d", cn_pending_chip);
        cn_pending_chip = -1;
        cn_sfx(CN_SFX_SELECT);
        return;
    }

    switch (cn_run.state) {
    case CN_RS_MAP:
        if (!cn_run_choose(0))
            fail("map choice rejected");
        break;
    case CN_RS_REST:
        if (entered) {
            if (cn_player.hp < cn_player.hp_max && !cn_run_rest_heal()) {
                fail("rest heal rejected");
                break;
            }
            int slot = best_weapon(CN_HUE_NONE, 140);
            if (cn_player.weapon_lv[slot] < 3 && !cn_run_rest_upgrade(slot))
                fail("rest upgrade rejected");
        }
        break;
    case CN_RS_SHOP:
        if (entered && cn_player.heals < UINT8_MAX) {
            for (unsigned i = 0; i < sizeof cn_run.shop_kind; ++i) {
                int price = cn_run_shop_price(i);
                if (cn_run.shop_kind[i] == CN_PK_HEAL && price >= 0 && price <= cn_player.pigment &&
                    !cn_run_shop_buy(i))
                    fail("shop heal rejected");
            }
        }
        break;
    case CN_RS_EVENT:
        if (cn_run.event_result)
            break;
        for (int i = 0, count = cn_run_event_choices(); i < count; ++i) {
            if (cn_run_event_choose(i))
                return;
            cn_pl_log("verify_autoplay event choice %d rejected", i);
        }
        fail("no accepted event choice");
        break;
    default:
        break;
    }
}

void cn_verify_autoplay_update(CnScene scene, uint32_t now_ms, bool switching)
{
#if CN_PROFILE_PIXELS
    /* main has already sampled begin/draw/present; don't charge serial output. */
    cn_profile_report();
#endif
    if (g_stopped)
        return;
    if (scene != g_scene) {
        g_scene = scene;
        g_scene_since = now_ms;
        g_state_since = now_ms;
    }
    if (g_expected != CN_SC_COUNT && scene != g_expected) {
        fail("scene transition failed");
        return;
    }
    g_expected = CN_SC_COUNT;
    if (switching)
        return;

    uint32_t elapsed = now_ms - g_scene_since;
    switch (scene) {
    case CN_SC_TITLE:
        if (elapsed >= SCENE_WAIT_MS)
            go_to(CN_SC_HUB);
        break;
    case CN_SC_HUB:
        if (elapsed >= SCENE_WAIT_MS) {
            cn_run_start(1, false, 0x9E3779B9u);
            if (cn_run_active())
                go_to(CN_SC_RUN);
            else
                fail("run start rejected");
        }
        break;
    case CN_SC_RUN:
#if CN_VERIFY_SWITCH_MS > 0
        /* Second half of the measurement: restart the run in another district so
         * one boot compares both without a second deploy. */
        if (!g_switched && now_ms - g_scene_since >= CN_VERIFY_SWITCH_MS) {
            g_switched = true;
            cn_pl_log("verify_autoplay switch district=%d", CN_VERIFY_SWITCH_DISTRICT);
            cn_run_start(CN_VERIFY_SWITCH_DISTRICT, false, 0x9E3779B9u);
            g_layer = -1;
            g_room_state = -1;
            g_state_since = now_ms;
            g_fight_ms = 0;
            g_last_dash = 0;
            g_last_damage_ms = 0;
            g_damage_dealt = 0;
            break;
        }
#endif
        update_run(now_ms);
        break;
    case CN_SC_STORY:
        if (elapsed >= SCENE_WAIT_MS)
            finish_story();
        break;
    case CN_SC_RESULT:
    case CN_SC_ENDING:
        cn_pl_log("verify_autoplay done scene=%s won=%d boss_defeated=%d depth=%d kills=%d",
                  cn_verify_scene_name(scene), (int)cn_run_won(), cn_run.boss_defeated,
                  cn_run_depth(), cn_player.kills);
        g_stopped = true;
        break;
    default:
        fail("unexpected scene");
        break;
    }
}

#endif
