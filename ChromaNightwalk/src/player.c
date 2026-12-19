/* ChromaNightwalk - movement, weapons, skills and run inventory. */
#include "player.h"

#include <string.h>

#include "art.h"
#include "audio.h"
#include "combat.h"
#include "gfx.h"
#include "meta.h"
#include "world.h"

enum {
    DIR_ONE = 1024,
    PLAYER_RADIUS = 12,
    SWAP_MS = 120,
    BURST_MS = 70,
    DASH_MS = 140,
    DASH_TRAIL_MS = 40,
};

typedef struct {
    int x, y;
} PlayerVec;

CnStats cn_run_bonus;

static PlayerVec move_aim;
static PlayerVec move_remainder;
static uint16_t swap_ms;
static int burst_left, burst_ms;

static void add_stats(CnStats *stats, const CnStats *bonus)
{
    stats->dmg_pct += bonus->dmg_pct;
    stats->rate_pct += bonus->rate_pct;
    stats->crit_pct += bonus->crit_pct;
    stats->pierce += bonus->pierce;
    stats->execute_pct += bonus->execute_pct;
    stats->first_pct += bonus->first_pct;
    stats->fever_pct += bonus->fever_pct;
    stats->hp_flat += bonus->hp_flat;
    stats->clear_heal += bonus->clear_heal;
    stats->armor_pct += bonus->armor_pct;
    stats->ward += bonus->ward;
    stats->thorns += bonus->thorns;
    stats->revive += bonus->revive;
    stats->dash_guard_pct += bonus->dash_guard_pct;
    stats->move_pct += bonus->move_pct;
    stats->dash_cd_pct += bonus->dash_cd_pct;
    stats->dash_charge += bonus->dash_charge;
    stats->dash_trail += bonus->dash_trail;
    stats->dash_dist_pct += bonus->dash_dist_pct;
    stats->pickup_pct += bonus->pickup_pct;
    stats->pigment_pct += bonus->pigment_pct;
    stats->discount_pct += bonus->discount_pct;
    stats->luck += bonus->luck;
    stats->reroll += bonus->reroll;
    stats->clear_pigment += bonus->clear_pigment;
    stats->bounty_pct += bonus->bounty_pct;
    stats->break_pct += bonus->break_pct;
    stats->stun_ms += bonus->stun_ms;
    stats->break_dash += bonus->break_dash;
    stats->break_nova += bonus->break_nova;
    stats->seep_pct += bonus->seep_pct;
    stats->prism_pct += bonus->prism_pct;
    stats->resist_pct += bonus->resist_pct;
    stats->skill_cd_pct += bonus->skill_cd_pct;
    stats->break_skill_ms += bonus->break_skill_ms;
    stats->heal_pct += bonus->heal_pct;
    stats->map_reveal += bonus->map_reveal;
    stats->combo_pct += bonus->combo_pct;
    stats->start_heal += bonus->start_heal;
    stats->start_pigment += bonus->start_pigment;
    stats->chip_slot += bonus->chip_slot;
    stats->weapon_level += bonus->weapon_level;
}

void cn_player_recalc_stats(void)
{
    const CnCharDef *character = &cn_chars[cn_player.char_id];
    CnStats *stats = &cn_player.stats;
    cn_meta_player_stats(cn_player.char_id, cn_player.chips, cn_player.chip_count, stats);
    add_stats(stats, &cn_run_bonus);
    cn_player.hp_max = cn_clamp(character->hp + stats->hp_flat, 1, INT16_MAX);
    cn_player.hp = cn_clamp(cn_player.hp, 0, cn_player.hp_max);
    cn_player.dash_max = cn_clamp(2 + stats->dash_charge, 0, INT16_MAX);
    cn_player.dash_charges = cn_clamp(cn_player.dash_charges, 0, cn_player.dash_max);
    cn_player.skill_cd_max = cn_clamp(character->skill_cd * (100 + stats->skill_cd_pct) / 100,
                                      1000, UINT16_MAX);
}

void cn_player_reset(int char_id, const uint8_t *weapons, const uint8_t *levels,
                     const uint8_t *chips, int chip_count)
{
    memset(&cn_player, 0, sizeof(cn_player));
    cn_player.char_id = char_id;
    cn_player.x = CN_PLAY_CX;
    cn_player.y = CN_PLAY_CY;
    cn_player.r = PLAYER_RADIUS;
    cn_player.facing = 1;
    cn_player.aim_x = DIR_ONE;
    move_aim = (PlayerVec){DIR_ONE, 0};
    move_remainder = (PlayerVec){0, 0};
    swap_ms = 0;
    burst_left = 0;
    burst_ms = 0;

    memcpy(cn_player.weapon, weapons, sizeof(cn_player.weapon));
    memcpy(cn_player.weapon_lv, levels, sizeof(cn_player.weapon_lv));
    cn_player.chip_count = cn_clamp(chip_count, 0, CN_MAX_CHIPS);
    if (cn_player.chip_count > 0)
        memcpy(cn_player.chips, chips, cn_player.chip_count);

    cn_player_recalc_stats();
    cn_player.heals = cn_clamp(cn_player.stats.start_heal, 0, UINT8_MAX);
    cn_player.pigment = cn_max(0, cn_player.stats.start_pigment);
    cn_player.revives = cn_clamp(cn_player.stats.revive, 0, UINT8_MAX);
    cn_player.rerolls = cn_clamp(cn_player.stats.reroll, 0, UINT8_MAX);
    cn_player.dash_charges = cn_player.dash_max;
    cn_player.hp = cn_player.hp_max;
}

static uint16_t tick(uint16_t timer, uint32_t dt_ms)
{
    return timer > dt_ms ? timer - dt_ms : 0;
}

static int dash_recharge_ms(void)
{
    return cn_clamp(900 * (100 + cn_player.stats.dash_cd_pct) / 100, 1, UINT16_MAX);
}

static void update_timers(uint32_t dt_ms)
{
    cn_player.invuln_ms = tick(cn_player.invuln_ms, dt_ms);
    cn_player.flash_ms = tick(cn_player.flash_ms, dt_ms);
    cn_player.slow_ms = tick(cn_player.slow_ms, dt_ms);
    cn_player.fever_ms = tick(cn_player.fever_ms, dt_ms);
    cn_player.seep_ms = tick(cn_player.seep_ms, dt_ms);
    cn_player.dash_guard_ms = tick(cn_player.dash_guard_ms, dt_ms);
    cn_player.guard_ms = tick(cn_player.guard_ms, dt_ms);
    cn_player.phase_ms = tick(cn_player.phase_ms, dt_ms);
    cn_player.atk_anim_ms = tick(cn_player.atk_anim_ms, dt_ms);
    cn_player.combo_ms = tick(cn_player.combo_ms, dt_ms);
    if (cn_player.combo_ms == 0)
        cn_player.combo = 0;
    cn_player.skill_cd_ms = tick(cn_player.skill_cd_ms, dt_ms);
    for (int i = 0; i < CN_WEAPON_SLOTS; ++i)
        cn_player.weapon_cd[i] = tick(cn_player.weapon_cd[i], dt_ms);
    swap_ms = tick(swap_ms, dt_ms);

    while (cn_player.dash_charges < cn_player.dash_max) {
        if (cn_player.dash_cd_ms == 0)
            cn_player.dash_cd_ms = dash_recharge_ms();
        if (dt_ms < cn_player.dash_cd_ms) {
            cn_player.dash_cd_ms -= dt_ms;
            return;
        }
        dt_ms -= cn_player.dash_cd_ms;
        cn_player.dash_cd_ms = 0;
        ++cn_player.dash_charges;
    }
    cn_player.dash_cd_ms = 0;
}

static int distance_sq(int dx, int dy)
{
    return dx * dx + dy * dy;
}

/* Directions have 10 fractional bits. Retain extra precision in the length
 * so that short diagonal vectors normalize as accurately as long ones. */
static PlayerVec unit_vector(int dx, int dy, PlayerVec fallback)
{
    if (dx == 0 && dy == 0)
        return fallback;

    uint32_t remainder = (uint32_t)distance_sq(dx, dy) * 4096u;
    uint32_t root = 0;
    for (uint32_t bit = 1u << 30; bit != 0; bit >>= 2) {
        if (remainder >= root + bit) {
            remainder -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
    }
    return (PlayerVec){dx * (DIR_ONE * 64) / (int)root,
                        dy * (DIR_ONE * 64) / (int)root};
}

static int sin_deg(int degrees)
{
    static const int16_t quarter[] = {
        0, 89, 178, 265, 350, 433, 512, 587, 658, 724,
        784, 839, 887, 928, 962, 989, 1008, 1020, 1024,
    };
    degrees %= 360;
    if (degrees < 0)
        degrees += 360;
    int sign = degrees < 180 ? 1 : -1;
    degrees %= 180;
    if (degrees > 90)
        degrees = 180 - degrees;
    int index = degrees / 5;
    if (degrees == 90)
        return sign * quarter[index];
    return sign * (quarter[index] + (quarter[index + 1] - quarter[index]) * (degrees % 5) / 5);
}

static PlayerVec rotate(PlayerVec dir, int degrees)
{
    int sine = sin_deg(degrees);
    int cosine = sin_deg(degrees + 90);
    return (PlayerVec){(dir.x * cosine - dir.y * sine) / DIR_ONE,
                       (dir.x * sine + dir.y * cosine) / DIR_ONE};
}

static PlayerVec player_pos(void)
{
    return (PlayerVec){cn_player.x, cn_player.y};
}

static PlayerVec player_aim(void)
{
    return (PlayerVec){cn_player.aim_x, cn_player.aim_y};
}

static PlayerVec along(PlayerVec origin, PlayerVec dir, int distance)
{
    return (PlayerVec){origin.x + dir.x * distance / DIR_ONE,
                       origin.y + dir.y * distance / DIR_ONE};
}

static void player_zone(int kind, PlayerVec pos, int r, int duration, int damage, int hue)
{
    CnZone *zone = cn_zone_spawn(kind, pos.x, pos.y, r, duration, damage);
    if (zone)
        zone->hue = hue;
}

static int move_speed(void)
{
    int speed = cn_chars[cn_player.char_id].speed * (100 + cn_player.stats.move_pct) / 100;
    return cn_player.slow_ms > 0 ? cn_max(0, speed / 2) : cn_max(0, speed);
}

static void move_for(int vx, int vy, int ms)
{
    move_remainder.x += vx * ms;
    move_remainder.y += vy * ms;
    int x = cn_player.x;
    int y = cn_player.y;
    cn_world_move(&x, &y, cn_player.r, move_remainder.x / 1000, move_remainder.y / 1000);
    cn_player.x = x;
    cn_player.y = y;
    move_remainder.x %= 1000;
    move_remainder.y %= 1000;
}

static void start_dash(PlayerVec dir, int speed)
{
    int dash_speed = speed * 32 / 10;
    int dash_pct = cn_max(0, 100 + cn_player.stats.dash_dist_pct);
    dash_speed = cn_min(dash_speed / 100 * dash_pct + dash_speed % 100 * dash_pct / 100,
                        INT16_MAX);
    cn_player.dash_dx = dir.x * dash_speed / DIR_ONE;
    cn_player.dash_dy = dir.y * dash_speed / DIR_ONE;
    cn_player.dash_ms = DASH_MS;
    cn_player.invuln_ms = cn_max(cn_player.invuln_ms, 220);
    cn_player.dash_guard_ms = 3000;
    cn_fx_burst(cn_player.x, cn_player.y, 4, CN_C_CYAN, 45, 180);
    cn_sfx(CN_SFX_DASH);
}

static void update_movement(int dt_ms, const CnControls *ctl, int hue,
                            PlayerVec dash_dir, int speed)
{
    if (ctl->dash && cn_player.dash_ms == 0 && cn_player.dash_charges > 0) {
        --cn_player.dash_charges;
        if (cn_player.dash_cd_ms == 0)
            cn_player.dash_cd_ms = dash_recharge_ms();
        start_dash(dash_dir, speed);
    }

    while (dt_ms > 0 && cn_player.dash_ms > 0) {
        int elapsed = DASH_MS - cn_player.dash_ms;
        int to_trail = DASH_TRAIL_MS - elapsed % DASH_TRAIL_MS;
        int step = cn_min(dt_ms, cn_min(cn_player.dash_ms, to_trail));
        move_for(cn_player.dash_dx, cn_player.dash_dy, step);
        cn_player.dash_ms -= step;
        dt_ms -= step;
        if (step == to_trail) {
            cn_fx_burst(cn_player.x, cn_player.y, 3, CN_C_CYAN, 35, 180);
            if (cn_player.stats.dash_trail > 0)
                player_zone(CN_Z_AFTERIMAGE, player_pos(), 26, 350, cn_player.stats.dash_trail, hue);
        }
    }
    if (dt_ms > 0)
        move_for(speed * ctl->move_x / 100, speed * ctl->move_y / 100, dt_ms);
}

static int weapon_damage(const CnWeaponDef *weapon, int level)
{
    static const int level_pct[] = {100, 140, 190};
    int damage = weapon->dmg * level_pct[cn_clamp(level, 1, 3) - 1];
    int pct[] = {
        cn_player.stats.dmg_pct,
        cn_player.fever_ms ? cn_player.stats.fever_pct : 0,
        cn_player.seep_ms ? cn_player.stats.seep_pct : 0,
    };
    /* Carry hundredths through the percentage modifiers before rounding. */
    for (unsigned i = 0; i < sizeof(pct) / sizeof(pct[0]); ++i) {
        int factor = cn_max(0, 100 + pct[i]);
        damage = damage / 100 * factor + damage % 100 * factor / 100;
        damage = cn_clamp(damage, 0, 100 * INT16_MAX);
    }
    return damage / 100;
}

static CnShot *spawn_projectile(const CnWeaponDef *weapon, int kind, int damage, int pierce,
                                PlayerVec dir, int speed, int radius, int life_ms)
{
    CnShot *shot = cn_shot_spawn(kind, true, weapon->hue, cn_player.x, cn_player.y,
                                dir.x * speed / DIR_ONE, dir.y * speed / DIR_ONE,
                                radius, damage, life_ms);
    if (shot)
        shot->pierce = cn_clamp(pierce + cn_player.stats.pierce, 0, UINT8_MAX);
    return shot;
}

static int projectile_life(const CnWeaponDef *weapon, int speed)
{
    if (weapon->range <= 0)
        return 2000;
    return cn_clamp(weapon->range * 1000 / cn_max(1, speed), 1, INT16_MAX);
}

static void fire_bullet(const CnWeaponDef *weapon, int damage, PlayerVec dir, int speed)
{
    spawn_projectile(weapon, CN_SH_BULLET, damage, weapon->pierce, dir, speed, 4,
                     projectile_life(weapon, speed));
}

static int spread_offset(const CnWeaponDef *weapon, int index)
{
    if (weapon->count <= 1)
        return 0;
    return weapon->spread * (2 * index - weapon->count + 1) / (2 * (weapon->count - 1));
}

static void beam_particles(PlayerVec from, PlayerVec to, uint16_t color)
{
    int steps = cn_max(cn_abs(to.x - from.x), cn_abs(to.y - from.y)) / 8 + 1;
    for (int i = 0; i <= steps; ++i) {
        int x = from.x + (to.x - from.x) * i / steps;
        int y = from.y + (to.y - from.y) * i / steps;
        cn_fx_burst(x, y, 1, color, 12, 160);
        if (i % 2 == 0)
            cn_fx_burst(x, y, 1, CN_C_WHITE, 8, 100);
    }
}

static void fire_laser(const CnWeaponDef *weapon, int damage, PlayerVec aim)
{
    PlayerVec origin = player_pos();
    int range = 0;
    for (int i = 1; i <= weapon->range; ++i) {
        PlayerVec point = along(origin, aim, i);
        if (cn_world_solid(point.x, point.y))
            break;
        range = i;
    }

    bool hit[CN_MAX_ENEMIES] = {false};
    int limit = cn_clamp(weapon->pierce + cn_player.stats.pierce + 1, 1, CN_MAX_ENEMIES);
    for (int i = 0; i < limit; ++i) {
        int first = -1;
        int first_dist = range * DIR_ONE + 1;
        for (int j = 0; j < CN_MAX_ENEMIES; ++j) {
            const CnEnemy *enemy = &cn_enemies[j];
            if (hit[j] || !enemy->alive || enemy->spawn_ms > 0)
                continue;
            int dx = enemy->x - origin.x;
            int dy = enemy->y - origin.y;
            int dist = dx * aim.x + dy * aim.y;
            int offset = cn_abs(dx * aim.y - dy * aim.x);
            if (dist >= 0 && dist < first_dist && offset < (enemy->r + 6) * DIR_ONE) {
                first = j;
                first_dist = dist;
            }
        }
        if (first < 0)
            break;
        hit[first] = true;
        cn_damage_enemy(first, damage, weapon->hue, origin.x, origin.y);
    }
    beam_particles(origin, along(origin, aim, range), cn_hue_color(weapon->hue));
}

static void arc_particles(PlayerVec origin, PlayerVec aim, int radius, int half_spread,
                          uint16_t color)
{
    int steps = cn_max(1, half_spread / 5);
    for (int i = 0; i <= steps; ++i) {
        int angle = -half_spread + 2 * half_spread * i / steps;
        PlayerVec point = along(origin, rotate(aim, angle), radius);
        cn_fx_burst(point.x, point.y, 1, color, 35, 160);
    }
}

static void fire_blade(const CnWeaponDef *weapon, int damage, PlayerVec aim)
{
    PlayerVec origin = player_pos();
    int half_spread = weapon->spread / 2;
    int min_dot = sin_deg(90 - half_spread) * DIR_ONE;
    for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
        const CnEnemy *enemy = &cn_enemies[i];
        if (!enemy->alive || enemy->spawn_ms > 0)
            continue;
        int dx = enemy->x - origin.x;
        int dy = enemy->y - origin.y;
        if (distance_sq(dx, dy) > weapon->range * weapon->range)
            continue;
        PlayerVec dir = unit_vector(dx, dy, aim);
        if (dir.x * aim.x + dir.y * aim.y >= min_dot)
            cn_damage_enemy(i, damage, weapon->hue, origin.x, origin.y);
    }
    arc_particles(origin, aim, weapon->range, half_spread, cn_hue_color(weapon->hue));
}

static void fire_chain(const CnWeaponDef *weapon, int damage)
{
    bool hit[CN_MAX_ENEMIES] = {false};
    PlayerVec from = player_pos();
    int target = cn_enemy_nearest(from.x, from.y, weapon->range);
    for (int jump = 0; target >= 0 && jump < weapon->count; ++jump) {
        PlayerVec to = {cn_enemies[target].x, cn_enemies[target].y};
        hit[target] = true;
        cn_damage_enemy(target, damage, weapon->hue, from.x, from.y);
        beam_particles(from, to, cn_hue_color(weapon->hue));
        from = to;
        target = -1;
        int best = 110 * 110 + 1;
        for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
            const CnEnemy *enemy = &cn_enemies[i];
            if (hit[i] || !enemy->alive || enemy->spawn_ms > 0)
                continue;
            int dist = distance_sq(enemy->x - from.x, enemy->y - from.y);
            if (dist < best) {
                best = dist;
                target = i;
            }
        }
    }
}

static void maintain_orbit(const CnWeaponDef *weapon, int level)
{
    int count = weapon->kind == CN_WK_ORBIT ?
        cn_clamp(weapon->count, 0, cn_min(CN_MAX_SHOTS, UINT8_MAX + 1)) : 0;
    int damage = count > 0 ? weapon_damage(weapon, level) : 0;
    bool present[CN_MAX_SHOTS] = {false};
    for (int i = 0; i < CN_MAX_SHOTS; ++i) {
        CnShot *shot = &cn_shots[i];
        if (shot->kind != CN_SH_ORBIT || !shot->from_player)
            continue;
        if (shot->owner >= count || shot->life_ms <= 0 || present[shot->owner]) {
            shot->kind = CN_SH_NONE;
            continue;
        }
        present[shot->owner] = true;
        shot->dmg = damage;
    }

    for (int i = 0; i < count; ++i) {
        if (present[i])
            continue;
        CnShot *shot = spawn_projectile(weapon, CN_SH_ORBIT, damage, weapon->pierce,
                                        player_aim(), 0, 8, 500);
        if (!shot)
            break;
        shot->owner = i;
        shot->aux = weapon->radius;
        /* Combat advances the orbit by one turn per 1000 ms in t_ms. */
        shot->t_ms = (cn_now % 1000 + 1000 * i / count) % 1000;
        PlayerVec dir = rotate((PlayerVec){DIR_ONE, 0}, 360 * shot->t_ms / 1000);
        PlayerVec pos = along(player_pos(), dir, weapon->radius);
        shot->x = pos.x;
        shot->y = pos.y;
    }
}

static void fire_nova(const CnWeaponDef *weapon, int damage)
{
    PlayerVec pos = player_pos();
    cn_explode(pos.x, pos.y, weapon->radius, damage, weapon->hue, true);
    /* Reuse the visual ring when the explosion already created one. */
    for (int i = 0; i < CN_MAX_ZONES; ++i) {
        CnZone *zone = &cn_zones[i];
        if (zone->kind == CN_Z_NOVA && zone->t_ms == 0 && zone->dmg == 0 &&
            zone->x == pos.x && zone->y == pos.y && zone->r == weapon->radius &&
            zone->hue == weapon->hue) {
            zone->dur_ms = 250;
            return;
        }
    }
    player_zone(CN_Z_NOVA, pos, weapon->radius, 250, 0, weapon->hue);
}

static void fire_weapon(const CnWeaponDef *weapon, int damage, int aim_target)
{
    PlayerVec aim = player_aim();
    int life = projectile_life(weapon, weapon->speed);
    CnShot *shot;

    switch (weapon->kind) {
    case CN_WK_PISTOL:
    case CN_WK_RAIL:
        fire_bullet(weapon, damage, aim, weapon->speed);
        break;
    case CN_WK_BURST:
        fire_bullet(weapon, damage, rotate(aim, spread_offset(weapon, 0)), weapon->speed);
        burst_left = cn_max(0, weapon->count - 1);
        burst_ms = BURST_MS;
        break;
    case CN_WK_SHOTGUN:
    case CN_WK_HOMING:
        for (int i = 0; i < weapon->count; ++i) {
            PlayerVec dir = rotate(aim, spread_offset(weapon, i));
            if (weapon->kind == CN_WK_SHOTGUN) {
                int speed = weapon->speed * cn_rng_range(&cn_rng, 90, 110) / 100;
                fire_bullet(weapon, damage, dir, speed);
            } else {
                spawn_projectile(weapon, CN_SH_HOMING, damage, weapon->pierce,
                                 dir, weapon->speed, 5, life);
            }
        }
        break;
    case CN_WK_RAPID:
        aim = rotate(aim, cn_rng_range(&cn_rng, -weapon->spread, weapon->spread));
        fire_bullet(weapon, damage, aim, weapon->speed);
        break;
    case CN_WK_LASER:
        fire_laser(weapon, damage, aim);
        break;
    case CN_WK_BLADE:
        fire_blade(weapon, damage, aim);
        break;
    case CN_WK_BOOMERANG:
        life = cn_clamp(2 * weapon->range * 1000 / cn_max(1, weapon->speed), 1, INT16_MAX);
        shot = spawn_projectile(weapon, CN_SH_BOOMERANG, damage, weapon->pierce,
                                aim, weapon->speed, 8, life);
        if (shot)
            shot->t_total = life;
        break;
    case CN_WK_ORBIT:
        /* The blades are maintained every frame, including between attacks. */
        break;
    case CN_WK_LOB: {
        PlayerVec target = along(player_pos(), aim, weapon->range);
        if (aim_target >= 0) {
            const CnEnemy *enemy = &cn_enemies[aim_target];
            int dist = distance_sq(enemy->x - cn_player.x, enemy->y - cn_player.y);
            if (dist <= weapon->range * weapon->range)
                target = (PlayerVec){enemy->x, enemy->y};
        }
        shot = spawn_projectile(weapon, CN_SH_LOB, damage, weapon->pierce, aim, 0, 5, 520);
        if (shot) {
            shot->tx = target.x;
            shot->ty = target.y;
            shot->t_total = 520;
            shot->aux = weapon->radius;
        }
        break;
    }
    case CN_WK_CHAIN:
        fire_chain(weapon, damage);
        break;
    case CN_WK_NOVA:
        fire_nova(weapon, damage);
        break;
    case CN_WK_HEAVY:
        shot = spawn_projectile(weapon, CN_SH_HEAVY, damage, 1, aim, weapon->speed, 9, life);
        if (shot)
            shot->aux = weapon->radius;
        break;
    case CN_WK_WAVE:
        spawn_projectile(weapon, CN_SH_WAVE, damage, weapon->pierce,
                         aim, weapon->speed, weapon->radius, life);
        break;
    }
}

static void update_fire(const CnWeaponDef *weapon, int aim_target, int dt_ms, bool fire)
{
    int slot = cn_player.active;
    int level = cn_player.weapon_lv[slot];
    if (swap_ms > 0)
        return;

    if (burst_left > 0) {
        burst_ms -= dt_ms;
        if (burst_ms <= 0) {
            int index = weapon->count - burst_left;
            PlayerVec aim = rotate(player_aim(), spread_offset(weapon, index));
            --burst_left;
            burst_ms += BURST_MS;
            fire_bullet(weapon, weapon_damage(weapon, level), aim, weapon->speed);
            cn_player.atk_anim_ms = 160;
            cn_sfx(CN_SFX_SHOOT);
        }
    } else if (fire && cn_player.weapon_cd[slot] == 0) {
        fire_weapon(weapon, weapon_damage(weapon, level), aim_target);
        int cd = weapon->cd * (level >= 3 ? 90 : 100);
        cn_player.weapon_cd[slot] = cn_clamp(cd / cn_max(1, 100 + cn_player.stats.rate_pct),
                                             1, UINT16_MAX);
        cn_player.atk_anim_ms = 160;
        cn_sfx(CN_SFX_SHOOT);
    }
}

static void use_skill(int hue, PlayerVec dash_dir, int speed)
{
    PlayerVec pos = player_pos();
    switch (cn_chars[cn_player.char_id].skill) {
    case CN_SK_AFTERIMAGE:
        player_zone(CN_Z_AFTERIMAGE, pos, 60, 700, 45, hue);
        start_dash(dash_dir, speed);
        break;
    case CN_SK_SPIN:
        cn_player.guard_ms = 600;
        /* Use invulnerability for the spin's super-armour window. */
        cn_player.invuln_ms = cn_max(cn_player.invuln_ms, 600);
        for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
            const CnEnemy *enemy = &cn_enemies[i];
            if (enemy->alive && enemy->spawn_ms == 0 &&
                distance_sq(enemy->x - pos.x, enemy->y - pos.y) <= 92 * 92)
                cn_damage_enemy(i, 60, hue, pos.x, pos.y);
        }
        arc_particles(pos, (PlayerVec){DIR_ONE, 0}, 92, 180, cn_hue_color(hue));
        break;
    case CN_SK_TURRETS:
        player_zone(CN_Z_TURRET, (PlayerVec){pos.x - 36, pos.y}, 14, 10000, 8, hue);
        player_zone(CN_Z_TURRET, (PlayerVec){pos.x + 36, pos.y}, 14, 10000, 8, hue);
        break;
    case CN_SK_HOOK: {
        int target = cn_enemy_nearest(pos.x, pos.y, 240);
        PlayerVec end = along(pos, player_aim(), 160);
        if (target >= 0)
            end = (PlayerVec){cn_enemies[target].x, cn_enemies[target].y};
        player_zone(CN_Z_HOOK, end, 52, 500, 45, hue);
        break;
    }
    case CN_SK_MIST:
        player_zone(CN_Z_MIST, pos, 84, 6000, 8, hue);
        break;
    case CN_SK_PHASE:
        cn_player.phase_ms = 2500;
        break;
    }
    cn_player.skill_cd_ms = cn_player.skill_cd_max;
    cn_sfx(CN_SFX_SKILL);
}

static void reflect_touching_shots(int hue)
{
    for (int i = 0; i < CN_MAX_SHOTS; ++i) {
        CnShot *shot = &cn_shots[i];
        if (shot->kind == CN_SH_NONE || shot->from_player)
            continue;
        int r = cn_player.r + shot->r;
        if (distance_sq(shot->x - cn_player.x, shot->y - cn_player.y) > r * r)
            continue;

        int vx = -shot->vx;
        int vy = -shot->vy;
        if (vx == 0 && vy == 0) {
            vx = cn_player.aim_x * 300 / DIR_ONE;
            vy = cn_player.aim_y * 300 / DIR_ONE;
        }
        /* Reuse the freed slot through combat so its collision state is reset. */
        shot->kind = CN_SH_NONE;
        cn_shot_spawn(CN_SH_BULLET, true, hue, shot->x, shot->y, vx, vy,
                      shot->r, shot->dmg, cn_max(1, shot->life_ms));
    }
}

void cn_player_update(uint32_t dt_ms, const CnControls *ctl)
{
    update_timers(dt_ms);
    if (ctl->swap_to >= 0 && ctl->swap_to < CN_WEAPON_SLOTS && ctl->swap_to != cn_player.active) {
        cn_player.active = ctl->swap_to;
        burst_left = 0;
        swap_ms = SWAP_MS;
        cn_sfx(CN_SFX_MOVE);
    }

    const CnWeaponDef *weapon = &cn_weapons[cn_player.weapon[cn_player.active]];
    if (ctl->move_x != 0)
        cn_player.facing = ctl->move_x > 0;
    PlayerVec facing = {cn_player.facing ? DIR_ONE : -DIR_ONE, 0};
    PlayerVec dash_dir = unit_vector(ctl->move_x, ctl->move_y, facing);
    if (ctl->move_x != 0 || ctl->move_y != 0)
        move_aim = dash_dir;
    int speed = move_speed();
    PlayerVec start = player_pos();
    bool phased = cn_player.phase_ms > 0;
    if (phased)
        reflect_touching_shots(weapon->hue);
    update_movement(dt_ms, ctl, weapon->hue, dash_dir, speed);

    int target = cn_enemy_nearest(cn_player.x, cn_player.y, 260);
    PlayerVec aim = move_aim;
    if (target >= 0)
        aim = unit_vector(cn_enemies[target].x - cn_player.x,
                          cn_enemies[target].y - cn_player.y, move_aim);
    cn_player.aim_x = aim.x;
    cn_player.aim_y = aim.y;

    if (weapon->kind != CN_WK_ORBIT || swap_ms == 0)
        maintain_orbit(weapon, cn_player.weapon_lv[cn_player.active]);
    update_fire(weapon, target, dt_ms, ctl->fire);
    if (ctl->skill && cn_player.skill_cd_ms == 0)
        use_skill(weapon->hue, dash_dir, speed);
    if (cn_player.phase_ms > 0 && (!phased || start.x != cn_player.x || start.y != cn_player.y))
        reflect_touching_shots(weapon->hue);
    if (ctl->use_heal && cn_player.heals > 0 && cn_player.hp < cn_player.hp_max) {
        --cn_player.heals;
        cn_player_heal(cn_player.hp_max * 35 / 100 * (100 + cn_player.stats.heal_pct) / 100);
        cn_sfx(CN_SFX_PICKUP);
    }
}

void cn_player_heal(int amount)
{
    int missing = cn_player.hp_max - cn_player.hp;
    cn_player.hp += cn_clamp(amount, 0, missing);
}

void cn_player_add_pigment(int amount)
{
    if (amount <= 0)
        return;
    int combo_pct = cn_clamp(cn_player.combo * cn_player.stats.combo_pct, 0, 50);
    int factor = cn_max(0, 100 + cn_player.stats.pigment_pct + combo_pct);
    amount = cn_min(amount, INT16_MAX);
    amount = amount * factor / 100;
    cn_player.pigment = cn_min(cn_player.pigment + amount, INT16_MAX);
    cn_player.pigment_earned += cn_min(amount, INT32_MAX - cn_player.pigment_earned);
}

bool cn_player_take_chip(int chip_id)
{
    if (chip_id < 0 || chip_id >= CnChipId_COUNT)
        return false;
    for (int i = 0; i < cn_player.chip_count; ++i) {
        /* The pickup caller treats false as a request to swap chips. */
        if (cn_player.chips[i] == chip_id)
            return true;
    }
    if (cn_player.chip_count >= CN_MAX_CHIPS)
        return false;
    cn_player.chips[cn_player.chip_count++] = chip_id;
    cn_player_recalc_stats();
    cn_sfx(CN_SFX_PICKUP);
    return true;
}

void cn_player_replace_chip(int slot, int chip_id)
{
    if (slot < 0 || slot >= cn_player.chip_count || chip_id < 0 || chip_id >= CnChipId_COUNT)
        return;
    cn_player.chips[slot] = chip_id;
    cn_player_recalc_stats();
}

bool cn_player_take_weapon(int weapon_id)
{
    if (weapon_id < 0 || weapon_id >= CnWeaponId_COUNT)
        return false;
    const CnWeaponDef *weapon = &cn_weapons[weapon_id];
    for (int i = 0; i < CN_WEAPON_SLOTS; ++i) {
        if (cn_player.weapon[i] == weapon_id) {
            cn_player.weapon_lv[i] = cn_min(cn_player.weapon_lv[i] + 1, 3);
            return true;
        }
    }
    for (int i = 0; i < CN_WEAPON_SLOTS; ++i) {
        if (cn_weapons[cn_player.weapon[i]].hue == weapon->hue) {
            cn_player.weapon[i] = weapon_id;
            cn_player.weapon_lv[i] = 1;
            cn_player.weapon_cd[i] = 0;
            if (i == cn_player.active)
                burst_left = 0;
            cn_fx_popup(cn_player.x, cn_player.y - cn_player.r, weapon->name,
                        cn_hue_color(weapon->hue), false);
            return true;
        }
    }
    return false;
}

void cn_player_on_room_enter(void)
{
    cn_player.ward = cn_player.stats.ward;
    cn_player.dash_charges = cn_player.dash_max;
    cn_player.dash_cd_ms = 0;
    cn_player.dash_ms = 0;
    move_remainder = (PlayerVec){0, 0};
    burst_left = 0;
}

void cn_player_on_room_clear(void)
{
    cn_player_heal(cn_player.stats.clear_heal);
    cn_player_add_pigment(cn_player.stats.clear_pigment);
}

void cn_player_draw(void)
{
    int x = cn_player.x;
    int y = cn_player.y;
    int r = cn_player.r;
    int frame = cn_player.atk_anim_ms > 0 ? 2 : (int)((cn_now / 400) % 2);
    int sprite = cn_char_sprite[cn_player.char_id] + frame;
    bool flip = cn_player.facing == 0;
    if (cn_player.dash_ms > 0)
        cn_art_draw_sprite(sprite, x - cn_player.dash_dx / 50,
                           y + r - cn_player.dash_dy / 50, flip, CN_C_CYAN);
    if (cn_player.invuln_ms == 0 || cn_player.flash_ms > 0 || (cn_now / 64) % 2 == 0)
        cn_art_draw_sprite(sprite, x, y + r, flip, cn_player.flash_ms > 0 ? CN_C_WHITE : 0);
    if (cn_player.ward > 0)
        cn_gfx_ring(x, y, r + 4, CN_C_PAPER);
    if (cn_player.phase_ms > 0)
        cn_gfx_ring(x, y, r + 7, CN_C_PURPLE);
    PlayerVec aim = player_aim();
    PlayerVec start = along(player_pos(), aim, 18);
    PlayerVec end = along(player_pos(), aim, 22);
    int hue = cn_weapons[cn_player.weapon[cn_player.active]].hue;
    cn_gfx_line(start.x, start.y, end.x, end.y, cn_hue_color(hue));
}
