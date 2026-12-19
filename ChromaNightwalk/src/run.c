/* ChromaNightwalk - map generation and room flow. */

#include "run.h"

#include "audio.h"
#include "combat.h"
#include "enemies.h"
#include "meta.h"
#include "world.h"

#include <string.h>

int cn_meta_last_depth;

enum {
    ENTER_MS = 500,
    WAVE_PAUSE_MS = 700,
    HAZARD_MS = 500,
    TRAIN_INTERVAL_MS = 9000,
    REWARD_GROUP = 1,
    REWARD_SLOTS = 3,
    SHOP_SLOTS = 4,
    EXIT_Y = CN_PLAY_MIN_Y + 44,
    ENTRY_Y = CN_PLAY_MAX_Y - 40,
};

static uint16_t hazard_ms;
static int reward_slots[REWARD_SLOTS];
static bool rest_healed, rest_upgraded;
static int shop_rerolls_used;
static bool granted_chips[CN_CHIP_COUNT];
static bool granted_weapons[CN_WEAPON_COUNT];
static bool seen_enemies[CN_ENEMY_COUNT];
static bool seen_bosses[CN_BOSS_COUNT];

static int roll(int lo, int hi)
{
    return cn_rng_range(&cn_run.rng, lo, hi);
}

static const CnDistrictDef *district_def(void)
{
    return &cn_districts[cn_run.district - 1];
}

static CnMapNode *current_node(void)
{
    return &cn_run.nodes[cn_run.layer][cn_run.node];
}

static bool fight_room(int type)
{
    return type == CN_RT_BATTLE || type == CN_RT_ELITE || type == CN_RT_BOSS;
}

static int roll_room_type(int layer, int boss_layer)
{
    const int weights[] = {
        55, layer > 2 ? 12 : 0, 10, 8, layer < boss_layer - 2 ? 7 : 0, 8,
    };
    int total = 0;
    for (int i = 0; i < CN_RT_BOSS - CN_RT_BATTLE; ++i)
        total += weights[i];
    int ticket = roll(0, total - 1);
    for (int type = CN_RT_BATTLE; type < CN_RT_BOSS; ++type) {
        ticket -= weights[type - CN_RT_BATTLE];
        if (ticket < 0)
            return type;
    }
    return CN_RT_BATTLE;
}

static void ensure_room_type(int type, int last_layer, int preserve)
{
    int boss_layer = cn_run.layer_count - 1;
    for (int layer = 1; layer < boss_layer; ++layer) {
        for (int node = 0; node < cn_run.layer_size[layer]; ++node) {
            if (cn_run.nodes[layer][node].type == type)
                return;
        }
    }

    CnMapNode *candidates[CN_MAX_LAYERS * CN_MAX_NODES];
    int count = 0;
    for (int layer = 1; layer <= last_layer; ++layer) {
        for (int node = 0; node < cn_run.layer_size[layer]; ++node) {
            CnMapNode *candidate = &cn_run.nodes[layer][node];
            if (candidate->type != preserve)
                candidates[count++] = candidate;
        }
    }
    if (count)
        candidates[roll(0, count - 1)]->type = type;
}

static void connect_layers(int layer)
{
    int a = cn_run.layer_size[layer];
    int b = cn_run.layer_size[layer + 1];
    bool reached[CN_MAX_NODES] = {false};
    for (int i = 0; i < a; ++i) {
        CnMapNode *node = &cn_run.nodes[layer][i];
        int first = i * b / a;
        node->next[node->next_count++] = first;
        reached[first] = true;
        if (first + 1 < b) {
            node->next[node->next_count++] = first + 1;
            reached[first + 1] = true;
        }
    }
    for (int i = 0; i < b; ++i) {
        if (!reached[i]) {
            CnMapNode *node = &cn_run.nodes[layer][i * a / b];
            node->next[node->next_count++] = i;
        }
    }
}

static void cn_run_generate_map(void)
{
    memset(cn_run.nodes, 0, sizeof(cn_run.nodes));
    memset(cn_run.layer_size, 0, sizeof(cn_run.layer_size));
    cn_run.layer = 0;
    cn_run.node = 0;
    cn_run.boss_defeated = 0;
    cn_run.layer_count = cn_min(district_def()->rooms + 2, CN_MAX_LAYERS);

    int boss_layer = cn_run.layer_count - 1;
    cn_run.layer_size[0] = 1;
    cn_run.nodes[0][0].type = CN_RT_START;
    cn_run.layer_size[boss_layer] = 1;
    cn_run.nodes[boss_layer][0].type = CN_RT_BOSS;
    for (int layer = 1; layer < boss_layer; ++layer) {
        bool middle = layer > 1 && layer < boss_layer - 1;
        int width = roll(1, 100) <= (middle ? 15 : 40) ? 1 : roll(2, CN_MAX_NODES);
        cn_run.layer_size[layer] = width;
        for (int node = 0; node < width; ++node)
            cn_run.nodes[layer][node].type = roll_room_type(layer, boss_layer);
    }

    ensure_room_type(CN_RT_REST, boss_layer - 3, CN_RT_START);
    ensure_room_type(CN_RT_SHOP, boss_layer - 1, CN_RT_REST);
    for (int layer = 0; layer < boss_layer; ++layer)
        connect_layers(layer);
}

static bool carries_chip(int id)
{
    for (int i = 0; i < cn_player.chip_count; ++i) {
        if (cn_player.chips[i] == id)
            return true;
    }
    return false;
}

static int weapon_slot(int id)
{
    for (int slot = 0; slot < CN_WEAPON_SLOTS; ++slot) {
        if (cn_player.weapon[slot] == id)
            return slot;
    }
    return -1;
}

static int roll_rarity(void)
{
    int shift = 10 * cn_player.stats.luck;
    int common = cn_max(0, 60 - 2 * shift);
    int uncommon = cn_max(0, 30 + shift);
    int rare = cn_max(0, 10 + shift);
    int ticket = roll(0, common + uncommon + rare - 1);
    if (ticket < common)
        return 1;
    return ticket < common + uncommon ? 2 : 3;
}

static int roll_chip(int rarity, int exclude_a, int exclude_b, bool allow_other_rarity)
{
    int candidates[CN_CHIP_COUNT];
    int count = 0;
    int best_distance = allow_other_rarity ? 2 : 0;
    for (int id = 0; id < CN_CHIP_COUNT; ++id) {
        int distance = cn_abs(cn_chips[id].rarity - rarity);
        if (distance > best_distance || id == exclude_a || id == exclude_b || carries_chip(id))
            continue;
        if (distance < best_distance) {
            best_distance = distance;
            count = 0;
        }
        candidates[count++] = id;
    }
    return count ? candidates[roll(0, count - 1)] : -1;
}

static int roll_weapon(void)
{
    int candidates[CN_WEAPON_COUNT];
    int count = 0;
    int best_preference = 0;
    for (int id = 0; id < CN_WEAPON_COUNT; ++id) {
        int slot = weapon_slot(id);
        int preference;
        if (slot < 0)
            preference = cn_meta_weapon_owned(id) ? 1 : 3;
        else if (cn_player.weapon_lv[slot] < 3)
            preference = 2;
        else
            continue;
        if (preference < best_preference)
            continue;
        if (preference > best_preference) {
            best_preference = preference;
            count = 0;
        }
        candidates[count++] = id;
    }
    return count ? candidates[roll(0, count - 1)] : -1;
}

/* Combat stores group IDs privately and allocates the first slot with t_ms == 0. */
static int spawn_pick(int kind, int id, int x, int y, int value, int group)
{
    int slot = 0;
    while (slot < CN_MAX_PICKS && cn_picks[slot].t_ms)
        ++slot;
    if (slot == CN_MAX_PICKS) {
        /* Make room for pedestals and exits when enemy drops filled the pool. */
        for (int i = 0; i < CN_MAX_PICKS; ++i) {
            if (cn_picks[i].kind == CN_PK_PIGMENT &&
                i != reward_slots[0] && i != reward_slots[1] && i != reward_slots[2]) {
                slot = i;
                cn_picks[i].t_ms = 0;
                break;
            }
        }
    }
    if (slot == CN_MAX_PICKS)
        return -1;
    cn_pick_spawn(kind, id, x, y, value, group);
    return cn_picks[slot].t_ms ? slot : -1;
}

static void spawn_exit(void)
{
    spawn_pick(CN_PK_EXIT, 0, CN_PLAY_CX, EXIT_Y, 0, 0);
}

static void reward(int column, int kind, int id, int value)
{
    if (id < 0)
        return;
    int slot = spawn_pick(kind, id, CN_PLAY_CX + (column - 1) * 44,
                          CN_PLAY_CY + 24, value, REWARD_GROUP);
    if (slot >= 0) {
        int index = cn_run.reward_count++;
        reward_slots[index] = slot;
        cn_run.reward_kind[index] = kind;
        cn_run.reward_id[index] = id;
    }
}

static void drop_rewards(int type)
{
    if (type == CN_RT_BATTLE) {
        int first = roll_chip(roll_rarity(), -1, -1, true);
        int second = roll_chip(roll_rarity(), first, -1, true);
        int third = roll_chip(roll_rarity(), first, second, true);
        reward(0, CN_PK_CHIP, first, 0);
        reward(1, CN_PK_CHIP, second, 0);
        reward(2, CN_PK_CHIP, third, 0);
        return;
    }

    int rarity = cn_min(3, roll_rarity() + (type == CN_RT_ELITE));
    reward(0, CN_PK_CHIP, roll_chip(rarity, -1, -1, true), 0);
    reward(1, CN_PK_WEAPON, roll_weapon(), 0);
    if (type == CN_RT_ELITE)
        reward(2, CN_PK_HEAL, 0, 25);
    else
        reward(2, CN_PK_PIGMENT, 0, type == CN_RT_BOSS ? 60 : 40);
}

static int shop_offer_price(int kind, int id)
{
    int price = 30;
    if (kind == CN_PK_CHIP)
        price = cn_chips[id].price;
    else if (kind == CN_PK_WEAPON)
        price = 60 + 70 * cn_weapons[id].tier;
    int discount = cn_clamp(cn_player.stats.discount_pct, 0, 100);
    return price * (100 - discount) / 100;
}

static void fill_shop(void)
{
    int first = roll_chip(roll_rarity(), -1, -1, true);
    int second = roll_chip(roll_rarity(), first, -1, true);
    int weapon = roll_weapon();
    const int items[SHOP_SLOTS] = {first, second, weapon, 0};
    const int kinds[SHOP_SLOTS] = {CN_PK_CHIP, CN_PK_CHIP, CN_PK_WEAPON, CN_PK_HEAL};
    for (int slot = 0; slot < SHOP_SLOTS; ++slot) {
        cn_run.shop_sold[slot] = items[slot] < 0;
        cn_run.shop_item[slot] = cn_max(0, items[slot]);
        cn_run.shop_kind[slot] = kinds[slot];
        cn_run.shop_price[slot] = items[slot] < 0 ? -1 : shop_offer_price(kinds[slot], items[slot]);
    }
}

static void add_room_props(int type)
{
    switch (type) {
    case CN_RT_CHEST:
        cn_world_add_prop(CN_PROP_CHEST_CLOSED, CN_PLAY_CX, CN_PLAY_CY, false);
        break;
    case CN_RT_SHOP:
        cn_world_add_prop(CN_PROP_SHOP, CN_PLAY_CX, CN_PLAY_MIN_Y + 100, false);
        break;
    case CN_RT_REST:
        cn_world_add_prop(CN_PROP_REST, CN_PLAY_CX, CN_PLAY_CY, false);
        break;
    case CN_RT_EVENT:
        cn_world_add_prop(CN_PROP_EVENT, CN_PLAY_CX, CN_PLAY_CY, false);
        break;
    case CN_RT_BATTLE:
    case CN_RT_ELITE:
    case CN_RT_BOSS: {
        int first = roll(0, 3);
        int count = roll(2, 4);
        for (int i = 0; i < count; ++i) {
            int corner = (first + i) % 4;
            int x = (corner & 1) ? CN_PLAY_MAX_X - 36 : CN_PLAY_MIN_X + 36;
            int y = (corner & 2) ? CN_PLAY_MAX_Y - 60 : CN_PLAY_MIN_Y + 60;
            int prop = roll(0, 1) ? CN_PROP_CRATE : CN_PROP_BARREL;
            cn_world_add_prop(prop, x, y, true);
        }
        break;
    }
    default:
        break;
    }
}

static void clear_landing(int y)
{
    /* Pillars can generate on the fixed player and portal positions. */
    int r = cn_max(16, cn_player.r);
    for (int row = (y - r) / CN_TILE; row <= (y + r) / CN_TILE; ++row) {
        for (int col = (CN_PLAY_CX - r) / CN_TILE; col <= (CN_PLAY_CX + r) / CN_TILE; ++col) {
            if (row >= 0 && row < CN_ROOM_ROWS && col >= 0 && col < CN_ROOM_COLS &&
                cn_room[row][col] == CN_T_PILLAR)
                cn_room[row][col] = CN_T_FLOOR;
        }
    }
}

static void enter_room(void)
{
    int type = current_node()->type;
    cn_run.room_type = type;
    cn_combat_reset();
    cn_exit_reached = false;
    cn_pending_chip = -1;

    uint32_t position = cn_run.layer * 7919u + cn_run.node * 104729u + (uint32_t)cn_meta_last_depth;
    cn_world_generate(cn_run.district, cn_run.seed ^ position, type);
    cn_player.x = CN_PLAY_CX;
    cn_player.y = ENTRY_Y;
    cn_player_on_room_enter();
    clear_landing(ENTRY_Y);
    clear_landing(EXIT_Y);
    add_room_props(type);
    cn_world_refresh();
    cn_music(type == CN_RT_BOSS ? CN_MUS_BOSS : cn_music_from_name(district_def()->music));

    cn_run.state = CN_RS_ENTER;
    cn_run.state_ms = ENTER_MS;
    cn_run.wave = 0;
    cn_run.wave_ms = WAVE_PAUSE_MS;
    cn_run.wave_max = 0;
    if (type == CN_RT_BATTLE)
        cn_run.wave_max = roll(district_def()->wave_min, district_def()->wave_max);
    else if (fight_room(type))
        cn_run.wave_max = 1;
    hazard_ms = HAZARD_MS;
    cn_run.train_ms = TRAIN_INTERVAL_MS;
    cn_run.reward_count = 0;
    cn_run.reward_taken = 0;
    for (int i = 0; i < REWARD_SLOTS; ++i)
        reward_slots[i] = -1;
    cn_run.event_id = 0;
    cn_run.event_result = 0;
    rest_healed = false;
    rest_upgraded = false;
    shop_rerolls_used = 0;
}

static void record_progress(void)
{
    for (int i = 0; i < cn_player.chip_count; ++i) {
        int id = cn_player.chips[i];
        if (id < CN_CHIP_COUNT && !granted_chips[id]) {
            granted_chips[id] = true;
            cn_meta_grant_chip(id);
            cn_meta_see_chip(id);
        }
    }
    for (int slot = 0; slot < CN_WEAPON_SLOTS; ++slot) {
        int id = cn_player.weapon[slot];
        if (id < CN_WEAPON_COUNT && !granted_weapons[id]) {
            granted_weapons[id] = true;
            cn_meta_grant_weapon(id);
        }
    }
    for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
        const CnEnemy *enemy = &cn_enemies[i];
        if (!enemy->alive)
            continue;
        int id = enemy->def;
        if (enemy->boss) {
            if (id < CN_BOSS_COUNT && !seen_bosses[id]) {
                seen_bosses[id] = true;
                cn_meta_see_boss(id);
            }
        } else if (id < CN_ENEMY_COUNT && !seen_enemies[id]) {
            seen_enemies[id] = true;
            cn_meta_see_enemy(id);
        }
    }
    cn_run.rerolls_left = cn_player.rerolls;
}

void cn_run_start(int district, bool endless, uint32_t seed)
{
    if (district < 1 || district > CN_DISTRICT_COUNT)
        return;

    memset(&cn_run, 0, sizeof(cn_run));
    memset(&cn_run_bonus, 0, sizeof(cn_run_bonus));
    memset(granted_chips, 0, sizeof(granted_chips));
    memset(granted_weapons, 0, sizeof(granted_weapons));
    memset(seen_enemies, 0, sizeof(seen_enemies));
    memset(seen_bosses, 0, sizeof(seen_bosses));
    cn_run.district = district;
    cn_run.endless = endless;
    cn_run.seed = seed;
    cn_rng_seed(&cn_run.rng, seed);
    cn_rng_seed(&cn_rng, seed);
    cn_meta_last_depth = 0;
    cn_world_hazard_pct = district_def()->hazard;

    int character = cn_profile.loadout_char < CN_CHAR_COUNT ? cn_profile.loadout_char : CN_CHAR_REI;
    uint8_t weapons[CN_WEAPON_SLOTS], levels[CN_WEAPON_SLOTS];
    for (int slot = 0; slot < CN_WEAPON_SLOTS; ++slot) {
        int id = cn_profile.loadout_weapon[slot];
        int level = cn_profile.loadout_weapon_lv[slot];
        weapons[slot] = id < CN_WEAPON_COUNT && level ? id : cn_chars[character].starters[slot];
        levels[slot] = cn_clamp(level, 1, 3);
    }
    cn_player_reset(character, weapons, levels, cn_profile.loadout_chip, cn_profile.loadout_chip_count);
    cn_run_generate_map();
    enter_room();
    record_progress();
}

static void advance_depth(void)
{
    if (cn_meta_last_depth < INT32_MAX)
        ++cn_meta_last_depth;
    cn_run.depth = cn_min(cn_meta_last_depth, UINT8_MAX);
}

static void complete_node(void)
{
    if (!current_node()->cleared) {
        current_node()->cleared = 1;
        if (cn_run.room_type != CN_RT_START)
            advance_depth();
    }
}

static void clear_room(void)
{
    int type = cn_run.room_type;
    cn_run.state = CN_RS_CLEARED;
    cn_player_on_room_clear();
    cn_sfx(CN_SFX_DOOR);
    drop_rewards(type);
    spawn_exit();
    complete_node();
    if (type == CN_RT_BOSS)
        cn_run.boss_defeated = 1;
}

static int pool_enemy(void)
{
    const CnDistrictDef *district = district_def();
    const CnSpawnWeight *pool = cn_spawn_pool + district->pool_off;
    int total = 0;
    for (int i = 0; i < district->pool_len; ++i)
        total += pool[i].weight;
    int ticket = roll(0, total - 1);
    for (int i = 0; i < district->pool_len; ++i) {
        ticket -= pool[i].weight;
        if (ticket < 0)
            return pool[i].enemy;
    }
    return CN_EN_GRUNT;
}

static int32_t scaled_hp(int32_t hp)
{
    hp = hp * (100 + 12 * cn_run.layer) / 100;
    int32_t boost = hp * 15;
    /* Split depth so only the result needs to saturate, even in a long run. */
    int32_t tail = boost * (cn_meta_last_depth % 100) / 100;
    int blocks = cn_meta_last_depth / 100;
    if (boost > 0 && blocks > (INT32_MAX - hp - tail) / boost)
        return INT32_MAX;
    return hp + tail + boost * blocks;
}

static void spawn_enemy(int id, bool boss, int delay_ms)
{
    int x = CN_PLAY_CX, y = CN_PLAY_CY;
    int free_x, free_y;
    if (cn_world_free_spot(&cn_run.rng, cn_enemy_radius(id, boss), &free_x, &free_y)) {
        x = free_x;
        y = free_y;
    }
    int slot = boss ? cn_enemy_spawn_boss(id, x, y) : cn_enemy_spawn(id, x, y, delay_ms);
    if (slot >= 0 && slot < CN_MAX_ENEMIES) {
        CnEnemy *enemy = &cn_enemies[slot];
        enemy->hp = enemy->hp_max = scaled_hp(enemy->hp_max);
    }
}

static void spawn_elite(void)
{
    spawn_enemy(district_def()->elites[roll(0, 2)], false, WAVE_PAUSE_MS);
}

static void spawn_wave(void)
{
    int type = cn_run.room_type;
    if (type == CN_RT_BOSS) {
        spawn_enemy(district_def()->boss, true, 0);
    } else {
        int count = cn_min(8, 3 + cn_run.wave + cn_run.depth / 2);
        int first = 0;
        if (type == CN_RT_ELITE) {
            spawn_elite();
            first = 1;
            count = 4;
        }
        for (int i = first; i < count; ++i)
            spawn_enemy(pool_enemy(), false, WAVE_PAUSE_MS + 150 * i);
    }
    ++cn_run.wave;
    cn_run.wave_ms = WAVE_PAUSE_MS;
}

static bool elapsed(uint16_t *timer, uint32_t dt_ms)
{
    *timer = dt_ms < *timer ? *timer - dt_ms : 0;
    return *timer == 0;
}

static void update_enter(uint32_t dt_ms)
{
    if (!elapsed(&cn_run.state_ms, dt_ms))
        return;
    int type = cn_run.room_type;
    if (fight_room(type)) {
        cn_run.state = CN_RS_FIGHT;
        return;
    }
    switch (type) {
    case CN_RT_SHOP:
        fill_shop();
        cn_run.state = CN_RS_SHOP;
        break;
    case CN_RT_REST:
        cn_run.state = CN_RS_REST;
        break;
    case CN_RT_EVENT:
        cn_run.event_id = roll(0, CN_EVENT_COUNT - 1);
        cn_run.state = CN_RS_EVENT;
        break;
    case CN_RT_CHEST:
        cn_run.state = CN_RS_CLEARED;
        return;
    default:
        cn_run.state = CN_RS_CLEARED;
        break;
    }
    spawn_exit();
}

static void update_fight(uint32_t dt_ms)
{
    if (cn_enemy_count() != 0)
        return;
    if (cn_run.wave < cn_run.wave_max) {
        if (elapsed(&cn_run.wave_ms, dt_ms))
            spawn_wave();
    } else if (cn_run.room_type == CN_RT_EVENT) {
        cn_run.state = CN_RS_EVENT;
    } else {
        clear_room();
    }
}

static void update_chest(void)
{
    int index = cn_world_find_prop(CN_PROP_CHEST_CLOSED);
    if (index < 0)
        return;
    int dx = cn_player.x - cn_props[index].x;
    int dy = cn_player.y - cn_props[index].y;
    if (cn_abs(dx) <= 34 && cn_abs(dy) <= 34 && dx * dx + dy * dy <= 34 * 34) {
        cn_world_set_prop(index, CN_PROP_CHEST_OPEN);
        cn_world_refresh();
        clear_room();
    }
}

static void update_hazard(uint32_t dt_ms)
{
    int x = cn_player.x, y = cn_player.y;
    if (cn_player.dash_ms || x < 0 || x >= CN_ROOM_COLS * CN_TILE ||
        y < 0 || y >= CN_ROOM_ROWS * CN_TILE || cn_room[y / CN_TILE][x / CN_TILE] != CN_T_HAZARD) {
        hazard_ms = HAZARD_MS;
        return;
    }
    if (dt_ms < hazard_ms) {
        hazard_ms -= dt_ms;
        return;
    }
    hazard_ms = HAZARD_MS - (dt_ms - hazard_ms) % HAZARD_MS;
    cn_damage_player(6, x, y);
}

static void update_trains(uint32_t dt_ms)
{
    int train = district_def()->train;
    if (!train || cn_run.state != CN_RS_FIGHT || !fight_room(cn_run.room_type))
        return;
    if (dt_ms < cn_run.train_ms) {
        cn_run.train_ms -= dt_ms;
        return;
    }

    cn_run.train_ms = TRAIN_INTERVAL_MS - (dt_ms - cn_run.train_ms) % TRAIN_INTERVAL_MS;
    int rows[15];
    for (int i = 0; i < 15; ++i)
        rows[i] = i + 2;
    for (int i = 0; i < train && i < 15; ++i) {
        int index = roll(i, 14);
        int row = rows[index];
        rows[index] = rows[i];
        CnZone *zone = cn_zone_spawn(CN_Z_TRAIN, CN_PLAY_CX, row * CN_TILE + CN_TILE / 2, 0, 1200, 20);
        if (zone)
            zone->len = row;
    }
}

void cn_run_update(uint32_t dt_ms, const CnControls *ctl)
{
    if (cn_combat_frozen()) {
        cn_combat_update(dt_ms);
        return;
    }
    if (!cn_run_active() || cn_run.state == CN_RS_MAP)
        return;

    cn_player_update(dt_ms, ctl);
    cn_enemies_update(dt_ms);
    cn_combat_update(dt_ms);
    update_hazard(dt_ms);
    update_trains(dt_ms);

    /* Combat resolves any revive before reporting the remaining HP. */
    if (cn_player.hp <= 0) {
        cn_run.state = CN_RS_DEAD;
        cn_exit_reached = false;
    } else {
        switch (cn_run.state) {
        case CN_RS_ENTER:
            update_enter(dt_ms);
            break;
        case CN_RS_FIGHT:
            update_fight(dt_ms);
            break;
        case CN_RS_CLEARED:
            if (cn_run.room_type == CN_RT_CHEST && !current_node()->cleared)
                update_chest();
            break;
        default:
            break;
        }
        if (cn_exit_reached) {
            cn_exit_reached = false;
            cn_run_leave();
        }
    }
    if (cn_run.reward_count && !cn_run_rewards_left())
        cn_run.reward_taken = 1;
    record_progress();
}

void cn_run_leave(void)
{
    if (!cn_run_active() || cn_player.hp <= 0)
        return;
    int type = cn_run.room_type;
    switch (cn_run.state) {
    case CN_RS_FIGHT:
        if (type != CN_RT_EVENT)
            return;
        break;
    case CN_RS_CLEARED:
    case CN_RS_REWARD:
    case CN_RS_EXIT:
        if (type != CN_RT_START && !current_node()->cleared)
            return;
        break;
    case CN_RS_SHOP:
    case CN_RS_REST:
    case CN_RS_EVENT:
        break;
    default:
        return;
    }

    complete_node();
    record_progress();
    if (type != CN_RT_BOSS) {
        cn_run.state = CN_RS_MAP;
    } else if (!cn_run.endless) {
        cn_run.state = CN_RS_WON;
    } else {
        advance_depth();
        cn_run_generate_map();
        enter_room();
    }
}

void cn_run_draw(void)
{
    cn_world_draw(cn_now);
    cn_combat_draw_under();
    cn_enemies_draw();
    cn_player_draw();
    cn_combat_draw_over();
}

bool cn_run_over(void)
{
    return cn_run.state == CN_RS_DEAD || cn_run.state == CN_RS_WON;
}

bool cn_run_won(void)
{
    return cn_run.state == CN_RS_WON;
}

bool cn_run_active(void)
{
    return cn_run.layer_count > 0 && !cn_run_over();
}

int cn_run_district(void)
{
    return cn_run.district;
}

bool cn_run_endless(void)
{
    return cn_run.endless != 0;
}

int cn_run_depth(void)
{
    return cn_meta_last_depth;
}

int cn_run_option_count(void)
{
    if (!cn_run_active() || cn_run.layer + 1 >= cn_run.layer_count)
        return 0;
    return current_node()->next_count;
}

int cn_run_option(int i)
{
    if (i < 0 || i >= cn_run_option_count())
        return -1;
    return current_node()->next[i];
}

bool cn_run_choose(int option)
{
    if (cn_run.state != CN_RS_MAP)
        return false;
    int node = cn_run_option(option);
    if (node < 0 || node >= cn_run.layer_size[cn_run.layer + 1])
        return false;
    ++cn_run.layer;
    cn_run.node = node;
    enter_room();
    return true;
}

const char *cn_run_room_name(void)
{
    static const char *const names[] = {
        "入口", "战斗", "精英", "宝箱", "商店", "休息", "事件", "Boss",
    };
    static char name[96];
    if (!cn_run.layer_count)
        return "";
    cn_format(name, sizeof(name), "%s / %s", district_def()->name, names[cn_run.room_type]);
    return name;
}

int cn_run_room_type(void)
{
    return cn_run.room_type;
}

int cn_run_rewards_left(void)
{
    if (cn_run.reward_taken)
        return 0;
    int count = 0;
    for (int i = 0; i < cn_run.reward_count; ++i) {
        const CnPick *pick = &cn_picks[reward_slots[i]];
        if (pick->t_ms && pick->kind == cn_run.reward_kind[i] && pick->id == cn_run.reward_id[i])
            ++count;
    }
    return count;
}

int cn_run_shop_price(int slot)
{
    if (cn_run.state != CN_RS_SHOP || slot < 0 || slot >= SHOP_SLOTS || cn_run.shop_sold[slot])
        return -1;
    return cn_run.shop_price[slot];
}

bool cn_run_shop_buy(int slot)
{
    int price = cn_run_shop_price(slot);
    if (price < 0 || cn_player.pigment < price)
        return false;

    int id = cn_run.shop_item[slot];
    switch (cn_run.shop_kind[slot]) {
    case CN_PK_CHIP:
        if (!cn_player_take_chip(id))
            return false;
        break;
    case CN_PK_WEAPON:
        if (!cn_player_take_weapon(id))
            return false;
        break;
    case CN_PK_HEAL:
        if (cn_player.heals == UINT8_MAX)
            return false;
        ++cn_player.heals;
        break;
    default:
        return false;
    }
    cn_player.pigment -= price;
    cn_run.shop_sold[slot] = 1;
    return true;
}

bool cn_run_shop_reroll(void)
{
    int cost = 15 + 10 * shop_rerolls_used;
    if (cn_run.state != CN_RS_SHOP || !cn_player.rerolls || cn_player.pigment < cost)
        return false;
    cn_player.pigment -= cost;
    --cn_player.rerolls;
    cn_run.rerolls_left = cn_player.rerolls;
    ++shop_rerolls_used;
    fill_shop();
    return true;
}

bool cn_run_rest_heal(void)
{
    if (cn_run.state != CN_RS_REST || rest_healed || cn_player.hp >= cn_player.hp_max)
        return false;
    int heal = cn_player.hp_max * 40 / 100;
    cn_player_heal(heal * (100 + cn_player.stats.heal_pct) / 100);
    rest_healed = true;
    return true;
}

bool cn_run_rest_upgrade(int weapon_slot)
{
    if (cn_run.state != CN_RS_REST || rest_upgraded || weapon_slot < 0 ||
        weapon_slot >= CN_WEAPON_SLOTS || cn_player.weapon_lv[weapon_slot] >= 3)
        return false;
    ++cn_player.weapon_lv[weapon_slot];
    rest_upgraded = true;
    return true;
}

int cn_run_event_choices(void)
{
    if (cn_run.state != CN_RS_EVENT || cn_run.event_result)
        return 0;
    return cn_events[cn_run.event_id].choice_count;
}

bool cn_run_event_choose(int choice)
{
    if (choice < 0 || choice >= cn_run_event_choices())
        return false;
    const CnEventChoice *effect = &cn_events[cn_run.event_id].choice[choice];
    int value = effect->value;
    switch (effect->effect) {
    case CN_EE_NONE:
        break;
    case CN_EE_PIGMENT:
        if (value < 0) {
            if (cn_player.pigment < -value)
                return false;
            cn_player.pigment += value;
        } else {
            cn_player_add_pigment(value);
        }
        break;
    case CN_EE_HP:
        if (value < 0)
            cn_damage_player(-value, cn_player.x, cn_player.y);
        else
            cn_player_heal(value);
        break;
    case CN_EE_MAXHP:
        cn_run_bonus.hp_flat = cn_clamp(cn_run_bonus.hp_flat + value, INT16_MIN, INT16_MAX);
        cn_player_recalc_stats();
        break;
    case CN_EE_CHIP: {
        int id = roll_chip(value, -1, -1, false);
        if (id < 0 || cn_pending_chip >= 0)
            return false;
        if (!cn_player_take_chip(id))
            cn_pending_chip = id;
        break;
    }
    case CN_EE_WEAPON_LEVEL:
        for (int i = 0; i < CN_WEAPON_SLOTS; ++i) {
            int slot = (cn_player.active + i) % CN_WEAPON_SLOTS;
            if (cn_player.weapon_lv[slot] < 3) {
                cn_player.weapon_lv[slot] = cn_min(3, cn_player.weapon_lv[slot] + value);
                break;
            }
        }
        break;
    case CN_EE_REROLL:
        cn_player.rerolls = cn_clamp(cn_player.rerolls + value, 0, UINT8_MAX);
        cn_run.rerolls_left = cn_player.rerolls;
        break;
    case CN_EE_HEAL_ITEM:
        cn_player.heals = cn_clamp(cn_player.heals + value, 0, UINT8_MAX);
        break;
    case CN_EE_DMG_PCT:
        cn_run_bonus.dmg_pct = cn_clamp(cn_run_bonus.dmg_pct + value, INT16_MIN, INT16_MAX);
        cn_player_recalc_stats();
        break;
    case CN_EE_ELITE:
        spawn_elite();
        cn_run.state = CN_RS_FIGHT;
        break;
    default:
        return false;
    }
    cn_run.event_result = choice + 1;
    return true;
}

const char *cn_run_event_result(void)
{
    if (!cn_run.event_result)
        return NULL;
    return cn_events[cn_run.event_id].choice[cn_run.event_result - 1].result;
}
