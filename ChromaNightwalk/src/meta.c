#include "meta.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

CnProfile cn_profile;

enum { ACHIEVEMENT_CAPACITY = 32, STORY_CAPACITY = 64, ENDING_COUNT = 3 };

static int g_saved_slot = -1;
static uint32_t g_saved_seq;
static int g_unlocked[ACHIEVEMENT_CAPACITY];
static int g_unlocked_count;

_Static_assert(CN_ACH_COUNT <= ACHIEVEMENT_CAPACITY, "Achievement bits exhausted");

/* CnStats member offsets in cn_stat_names order. */
#define STAT_OFFSET(field) offsetof(CnStats, field)
static const size_t k_stat_offsets[] = {
    STAT_OFFSET(dmg_pct), STAT_OFFSET(rate_pct), STAT_OFFSET(crit_pct),
    STAT_OFFSET(pierce), STAT_OFFSET(execute_pct), STAT_OFFSET(first_pct),
    STAT_OFFSET(fever_pct), STAT_OFFSET(hp_flat), STAT_OFFSET(clear_heal),
    STAT_OFFSET(armor_pct), STAT_OFFSET(ward), STAT_OFFSET(thorns),
    STAT_OFFSET(revive), STAT_OFFSET(dash_guard_pct), STAT_OFFSET(move_pct),
    STAT_OFFSET(dash_cd_pct), STAT_OFFSET(dash_charge), STAT_OFFSET(dash_trail),
    STAT_OFFSET(dash_dist_pct), STAT_OFFSET(pickup_pct), STAT_OFFSET(pigment_pct),
    STAT_OFFSET(discount_pct), STAT_OFFSET(luck), STAT_OFFSET(reroll),
    STAT_OFFSET(clear_pigment), STAT_OFFSET(bounty_pct), STAT_OFFSET(break_pct),
    STAT_OFFSET(stun_ms), STAT_OFFSET(break_dash), STAT_OFFSET(break_nova),
    STAT_OFFSET(seep_pct), STAT_OFFSET(prism_pct), STAT_OFFSET(resist_pct),
    STAT_OFFSET(skill_cd_pct), STAT_OFFSET(break_skill_ms), STAT_OFFSET(heal_pct),
    STAT_OFFSET(map_reveal), STAT_OFFSET(combo_pct), STAT_OFFSET(start_heal),
    STAT_OFFSET(start_pigment), STAT_OFFSET(chip_slot), STAT_OFFSET(weapon_level),
};
#undef STAT_OFFSET

_Static_assert(sizeof(k_stat_offsets) / sizeof(k_stat_offsets[0]) == CN_STAT_COUNT,
               "CnStats offset table must match cn_stat_names");

/* Per-level gains from data/upgrades.json, omitted from CnUpgradeDef. */
static const int8_t k_upgrade_gain[CN_UPGRADE_COUNT] = {
    [CN_UPG_VITAL] = 5,
    [CN_UPG_POWER] = 3,
    [CN_UPG_SWIFT] = 2,
    [CN_UPG_DASH] = -4,
    [CN_UPG_BOTTLE] = 5,
    [CN_UPG_HAGGLE] = 3,
    [CN_UPG_REROLL] = 1,
    [CN_UPG_AID] = 1,
    [CN_UPG_REVIVE] = 1,
    [CN_UPG_COOLDOWN] = -4,
    [CN_UPG_CRIT] = 2,
    [CN_UPG_IMPACT] = 5,
    [CN_UPG_MAGNET] = 10,
    [CN_UPG_PURSE] = 20,
    [CN_UPG_SLOT] = 1,
    [CN_UPG_LUCK] = 1,
    [CN_UPG_WARD] = 3,
    [CN_UPG_MEND] = 1,
    [CN_UPG_SHARP] = 1,
    [CN_UPG_COMBO] = 2,
};

static uint32_t profile_crc(const CnProfile *profile)
{
    return cn_crc32((const uint8_t *)profile, offsetof(CnProfile, crc));
}

static void init_profile(void)
{
    memset(&cn_profile, 0, sizeof(cn_profile));
    g_unlocked_count = 0;
    cn_profile.version = CN_PROFILE_VERSION;
    cn_profile.seq = 1;
    cn_profile.music_vol = 70;
    cn_profile.sfx_vol = 80;
    cn_profile.shake = 1;
    cn_profile.auto_fire = 1;

    for (int i = 0; i < CN_CHAR_COUNT; ++i) {
        if (cn_chars[i].unlock_type == 0) {
            cn_profile.char_unlocked |= 1u << i;
            for (int slot = 0; slot < CN_WEAPON_SLOTS; ++slot)
                cn_meta_grant_weapon(cn_chars[i].starters[slot]);
        }
    }

    cn_profile.loadout_char = CN_CHAR_REI;
    for (int slot = 0; slot < CN_WEAPON_SLOTS; ++slot) {
        cn_profile.loadout_weapon[slot] = cn_chars[CN_CHAR_REI].starters[slot];
        cn_profile.loadout_weapon_lv[slot] = 1;
    }
}

static bool read_profile(int slot, CnProfile *profile)
{
    /* The extra byte lets capped reads distinguish oversized slots. */
    uint8_t bytes[sizeof(*profile) + 1];
    if (cn_pl_slot_read(slot, bytes, sizeof(bytes)) != sizeof(*profile))
        return false;

    memcpy(profile, bytes, sizeof(*profile));
    return profile->version == CN_PROFILE_VERSION && profile_crc(profile) == profile->crc;
}

bool cn_meta_load(void)
{
    g_saved_slot = -1;
    g_saved_seq = 0;
    g_unlocked_count = 0;

    for (int slot = 0; slot < 2; ++slot) {
        CnProfile candidate;
        if (read_profile(slot, &candidate) && (g_saved_slot < 0 || candidate.seq > g_saved_seq)) {
            memcpy(&cn_profile, &candidate, sizeof(cn_profile));
            g_saved_slot = slot;
            g_saved_seq = candidate.seq;
        }
    }

    if (g_saved_slot < 0) {
        init_profile();
        return false;
    }
    if (cn_profile.seq == 0) {
        cn_profile.seq = 1;
        cn_profile.crc = profile_crc(&cn_profile);
    }
    return true;
}

bool cn_meta_save(void)
{
    uint32_t old_seq = cn_profile.seq;
    uint32_t old_crc = cn_profile.crc;

    /* A reset profile still needs to supersede the previous disk save. */
    if (cn_profile.seq < g_saved_seq)
        cn_profile.seq = g_saved_seq;
    ++cn_profile.seq;

    /* A normalized or misplaced old sequence may have the wrong parity. */
    if ((int)(cn_profile.seq & 1u) == g_saved_slot)
        ++cn_profile.seq;
    int slot = (int)(cn_profile.seq & 1u);
    cn_profile.crc = profile_crc(&cn_profile);

    bool saved = cn_pl_slot_write(slot, &cn_profile, sizeof(cn_profile));
    if (saved) {
        g_saved_slot = slot;
        g_saved_seq = cn_profile.seq;
    } else {
        cn_profile.seq = old_seq;
        cn_profile.crc = old_crc;
    }
    return saved;
}

void cn_meta_reset(void)
{
    const CnProfile previous = cn_profile;
    init_profile();
    cn_profile.music_vol = previous.music_vol;
    cn_profile.sfx_vol = previous.sfx_vol;
    cn_profile.shake = previous.shake;
    cn_profile.auto_fire = previous.auto_fire;
    cn_profile.show_fps = previous.show_fps;
}

static int16_t *stat_field(CnStats *stats, int index)
{
    return (int16_t *)((char *)stats + k_stat_offsets[index]);
}

void cn_meta_player_stats(int char_id, const uint8_t *chips, int chip_count, CnStats *out)
{
    if (char_id < 0 || char_id >= CN_CHAR_COUNT)
        char_id = CN_CHAR_REI;
    *out = cn_chars[char_id].stats;

    for (int id = 0; id < CN_UPGRADE_COUNT; ++id) {
        int index = cn_upgrades[id].stat;
        if (index < CN_STAT_COUNT)
            *stat_field(out, index) += k_upgrade_gain[id] * cn_profile.upgrade[id];
    }

    for (int i = 0; chips && i < chip_count; ++i) {
        int id = chips[i];
        if (id >= CN_CHIP_COUNT)
            continue;
        const char *stats = (const char *)&cn_chips[id].stats;
        for (int j = 0; j < CN_STAT_COUNT; ++j)
            *stat_field(out, j) += *(const int16_t *)(stats + k_stat_offsets[j]);
    }
}

int cn_meta_upgrade_level(int id)
{
    if (id < 0 || id >= CN_UPGRADE_COUNT)
        return 0;
    return cn_profile.upgrade[id];
}

int cn_meta_upgrade_cost(int id)
{
    if (id < 0 || id >= CN_UPGRADE_COUNT)
        return -1;
    const CnUpgradeDef *upgrade = &cn_upgrades[id];
    int level = cn_profile.upgrade[id];
    if (level >= upgrade->max)
        return -1;
    return upgrade->cost + upgrade->step * level;
}

bool cn_meta_buy_upgrade(int id)
{
    int cost = cn_meta_upgrade_cost(id);
    if (cost < 0 || cn_profile.pigment < (uint32_t)cost)
        return false;

    cn_profile.pigment -= (uint32_t)cost;
    ++cn_profile.upgrade[id];
    return true;
}

int cn_meta_chip_slots(void)
{
    return 3 + cn_meta_upgrade_level(CN_UPG_SLOT);
}

static uint32_t bit_for(int id)
{
    return UINT32_C(1) << id;
}

static bool district_cleared(int district)
{
    return district >= 1 && district <= CN_DISTRICT_COUNT &&
           (cn_profile.district_cleared & bit_for(district)) != 0;
}

bool cn_meta_char_unlocked(int id)
{
    if (id < 0 || id >= CN_CHAR_COUNT)
        return false;

    const CnCharDef *character = &cn_chars[id];
    bool unlocked = character->unlock_type == 0 ||
                    (character->unlock_type == 1 && district_cleared(character->unlock_arg)) ||
                    (character->unlock_type == 2 && district_cleared(5));
    if (unlocked)
        cn_profile.char_unlocked |= bit_for(id);
    return unlocked;
}

bool cn_meta_district_unlocked(int id)
{
    return id == 1 || (id <= CN_DISTRICT_COUNT && id >= 2 && district_cleared(id - 1));
}

bool cn_meta_weapon_owned(int id)
{
    return id >= 0 && id < 32 && (cn_profile.weapon_owned & bit_for(id)) != 0;
}

void cn_meta_grant_weapon(int id)
{
    if (id >= 0 && id < 32)
        cn_profile.weapon_owned |= bit_for(id);
}

bool cn_meta_chip_owned(int id)
{
    return id >= 0 && id < CN_CHIP_COUNT &&
           (cn_profile.chip_owned[id / 32] & bit_for(id % 32)) != 0;
}

void cn_meta_grant_chip(int id)
{
    if (id >= 0 && id < CN_CHIP_COUNT)
        cn_profile.chip_owned[id / 32] |= bit_for(id % 32);
}

void cn_meta_see_enemy(int id)
{
    if (id >= 0 && id < CN_ENEMY_COUNT)
        cn_profile.seen_enemy[id / 32] |= bit_for(id % 32);
}

void cn_meta_see_boss(int id)
{
    if (id >= 0 && id < CN_BOSS_COUNT)
        cn_profile.seen_boss |= bit_for(id);
}

void cn_meta_see_chip(int id)
{
    if (id >= 0 && id < CN_CHIP_COUNT)
        cn_profile.seen_chip[id / 32] |= bit_for(id % 32);
}

void cn_meta_see_cg(int id)
{
    if (id >= 0 && id < CnCgId_COUNT)
        cn_profile.seen_cg |= bit_for(id);
}

void cn_meta_see_story(int id)
{
    if (id >= 0 && id < STORY_CAPACITY)
        cn_profile.seen_story[id / 32] |= bit_for(id % 32);
}

bool cn_meta_story_seen(int id)
{
    return id >= 0 && id < STORY_CAPACITY &&
           (cn_profile.seen_story[id / 32] & bit_for(id % 32)) != 0;
}

bool cn_meta_has_ending(int id)
{
    return id >= 0 && id < ENDING_COUNT && (cn_profile.endings & bit_for(id)) != 0;
}

void cn_meta_set_ending(int id)
{
    if (id >= 0 && id < ENDING_COUNT)
        cn_profile.endings |= bit_for(id);
}

void cn_meta_add_pigment(int amount)
{
    if (amount > 0)
        cn_profile.pigment += (uint32_t)amount;
}

void cn_meta_add_play_ms(uint32_t ms)
{
    cn_profile.play_ms += ms;
}

void cn_meta_run_finished(bool won, int district, const CnPlayer *player, uint32_t play_ms)
{
    ++cn_profile.runs;
    if (won)
        ++cn_profile.wins;
    else
        ++cn_profile.deaths;

    cn_profile.kills += (uint32_t)player->kills;
    cn_profile.breaks += (uint32_t)player->breaks;
    cn_meta_add_pigment(player->pigment);
    cn_profile.pigment_total += (uint32_t)player->pigment_earned;
    if (player->combo > 0 && (uint32_t)player->combo > cn_profile.best_combo)
        cn_profile.best_combo = (uint32_t)player->combo;
    cn_meta_add_play_ms(play_ms);

    if (won && district >= 1 && district <= CN_DISTRICT_COUNT) {
        cn_profile.district_cleared |= bit_for(district);
        if (district == 6 && cn_meta_last_depth > cn_profile.endless_best)
            cn_profile.endless_best = (uint8_t)cn_min(cn_meta_last_depth, UINT8_MAX);
    }

    cn_meta_check_achievements();
    cn_meta_save();
}

static int count_bits(uint32_t bits)
{
    int count = 0;
    while (bits) {
        bits &= bits - 1u;
        ++count;
    }
    return count;
}

static int stat_counter(uint32_t count)
{
    return count > INT_MAX ? INT_MAX : (int)count;
}

int cn_meta_stat_value(int stat)
{
    switch (stat) {
    case CN_AS_KILLS: return stat_counter(cn_profile.kills);
    case CN_AS_BREAKS: return stat_counter(cn_profile.breaks);
    case CN_AS_RUNS: return stat_counter(cn_profile.runs);
    case CN_AS_WINS: return stat_counter(cn_profile.wins);
    case CN_AS_DEATHS: return stat_counter(cn_profile.deaths);
    case CN_AS_PIGMENT_TOTAL: return stat_counter(cn_profile.pigment_total);
    case CN_AS_DISTRICT_CLEAR: return cn_profile.district_cleared != 0;
    case CN_AS_ENDLESS_DEPTH: return cn_profile.endless_best;
    case CN_AS_CHIPS_OWNED:
        return count_bits(cn_profile.chip_owned[0]) + count_bits(cn_profile.chip_owned[1]);
    case CN_AS_WEAPONS_OWNED: return count_bits(cn_profile.weapon_owned);
    case CN_AS_ENDINGS: return count_bits(cn_profile.endings);
    case CN_AS_CG_SEEN: return count_bits(cn_profile.seen_cg);
    case CN_AS_BOSS_SEEN: return count_bits(cn_profile.seen_boss);
    case CN_AS_ENEMY_SEEN:
        return count_bits(cn_profile.seen_enemy[0]) + count_bits(cn_profile.seen_enemy[1]);
    case CN_AS_COMBO: return stat_counter(cn_profile.best_combo);
    case CN_AS_UPGRADES: {
        int levels = 0;
        for (int id = 0; id < CN_UPGRADE_COUNT; ++id)
            levels += cn_profile.upgrade[id];
        return levels;
    }
    case CN_AS_REVIVES: return stat_counter(cn_profile.revives);
    case CN_AS_NO_HIT_BOSS: return stat_counter(cn_profile.boss_no_hit);
    default: return 0;
    }
}

void cn_meta_check_achievements(void)
{
    for (int id = 0; id < CN_ACH_COUNT; ++id) {
        const CnAchDef *achievement = &cn_achievements[id];
        uint32_t bit = bit_for(id);
        if (!achievement->name || (cn_profile.achievements & bit))
            continue;

        bool earned = achievement->stat == CN_AS_DISTRICT_CLEAR
                          ? district_cleared(achievement->value)
                          : cn_meta_stat_value(achievement->stat) >= achievement->value;
        if (earned) {
            cn_profile.achievements |= bit;
            if (g_unlocked_count < ACHIEVEMENT_CAPACITY)
                g_unlocked[g_unlocked_count++] = id;
        }
    }
}

int cn_meta_take_unlocked(int *out, int max)
{
    if (!out || max <= 0)
        return 0;

    int count = cn_min(max, g_unlocked_count);
    memcpy(out, g_unlocked, (size_t)count * sizeof(*out));
    g_unlocked_count -= count;
    memmove(g_unlocked, g_unlocked + count, (size_t)g_unlocked_count * sizeof(*g_unlocked));
    return count;
}
