/* ChromaNightwalk - enemy movement, attacks, and drawing. */
#include "enemies.h"

#include "art.h"
#include "audio.h"
#include "combat.h"
#include "gfx.h"
#include "world.h"

enum {
    MOVE_IDLE, MOVE_WINDUP, MOVE_CHARGE,
    MOVE_STATE_MASK = 0x03,
    BOMBER_EXPLODED = 0x20,
    SHIELD_REGEN_READY = 0x40,
    BOSS_SHIFT_INVULN = 0x80,
};

enum { BOSS_PAUSE, BOSS_PATTERN, BOSS_LASER };

enum {
    DIRECTION_SCALE = 1024,
    ENEMY_BULLET_RADIUS = 3,
    ENEMY_BULLET_LIFE = 5000,
    BOSS_TOUCH = 12,
    BOSS_CHARGE_WINDUP = 600,
};

typedef struct {
    int16_t x, y;
} MoveRemainder;

/* Keep subpixel motion at both low speeds and short frame times. */
static MoveRemainder move_remainders[CN_MAX_ENEMIES];

static const int16_t sine_quadrant[] = {
       0,   18,   36,   54,   71,   89,  107,  125,  143,  160,
     178,  195,  213,  230,  248,  265,  282,  299,  316,  333,
     350,  367,  384,  400,  417,  433,  449,  465,  481,  496,
     512,  527,  543,  558,  573,  587,  602,  616,  630,  644,
     658,  672,  685,  698,  711,  724,  737,  749,  761,  773,
     784,  796,  807,  818,  828,  839,  849,  859,  868,  878,
     887,  896,  904,  912,  920,  928,  935,  943,  949,  956,
     962,  968,  974,  979,  984,  989,  994,  998, 1002, 1005,
    1008, 1011, 1014, 1016, 1018, 1020, 1022, 1023, 1023, 1024,
    1024,
};

static int sin_deg(int angle)
{
    angle %= 360;
    if (angle < 0)
        angle += 360;
    if (angle < 90)
        return sine_quadrant[angle];
    if (angle < 180)
        return sine_quadrant[180 - angle];
    if (angle < 270)
        return -sine_quadrant[angle - 180];
    return -sine_quadrant[360 - angle];
}

static int cos_deg(int angle)
{
    return sin_deg(angle + 90);
}

static int angle_to(int dx, int dy)
{
    int x = cn_abs(dx), y = cn_abs(dy);
    int lo = 0, hi = 90;
    while (hi - lo > 1) {
        int mid = (lo + hi) / 2;
        if (x * sine_quadrant[mid] < y * sine_quadrant[90 - mid])
            lo = mid;
        else
            hi = mid;
    }
    int lo_error = cn_abs(x * sine_quadrant[lo] - y * sine_quadrant[90 - lo]);
    int hi_error = cn_abs(x * sine_quadrant[hi] - y * sine_quadrant[90 - hi]);
    int angle = lo_error <= hi_error ? lo : hi;
    if (dx < 0)
        angle = 180 - angle;
    return dy < 0 ? (360 - angle) % 360 : angle;
}

static int player_angle(const CnEnemy *enemy)
{
    return angle_to(cn_player.x - enemy->x, cn_player.y - enemy->y);
}

static int length_sq(int dx, int dy)
{
    return dx * dx + dy * dy;
}

static bool in_range(int distance_sq, int range)
{
    return range == 0 || distance_sq <= range * range;
}

static uint16_t tick_timer(uint16_t timer, uint32_t dt)
{
    return timer > dt ? (uint16_t)(timer - dt) : 0;
}

static uint8_t random_shield(void)
{
    return (uint8_t)cn_rng_range(&cn_rng, CN_HUE_CYAN, CN_HUE_YELLOW);
}

static uint16_t attack_cooldown(int cd)
{
    int jitter = cd * 15 / 100;
    return (uint16_t)(cd + cn_rng_range(&cn_rng, -jitter, jitter));
}

int cn_enemy_radius(int def, bool boss)
{
    return boss ? 40 : cn_enemy_defs[def].size * 3 / 10;
}

void cn_enemy_boss_shift(int index)
{
    if (index < 0 || index >= CN_MAX_ENEMIES || !cn_enemies[index].alive)
        return;
    CnEnemy *enemy = &cn_enemies[index];
    int hue = enemy->shield_hue;
    if (hue >= CN_HUE_CYAN && hue <= CN_HUE_YELLOW) {
        hue = CN_HUE_CYAN + (hue - CN_HUE_CYAN + cn_rng_range(&cn_rng, 1, 2)) % 3;
    } else {
        hue = random_shield();
    }
    enemy->shield_hue = (uint8_t)hue;
    enemy->shield_regen_ms = 0;
    enemy->move_state &= ~SHIELD_REGEN_READY;
}

static void move_enemy(CnEnemy *enemy, int dx, int dy)
{
    int x = enemy->x, y = enemy->y;
    cn_world_move(&x, &y, enemy->r, dx, dy);
    enemy->x = (int16_t)x;
    enemy->y = (int16_t)y;
}

/* Return which axes hit geometry so a charge can stop or reflect. */
static int move_velocity(CnEnemy *enemy, int vx, int vy, int dt)
{
    MoveRemainder *rem = &move_remainders[enemy - cn_enemies];
    int x = enemy->x, y = enemy->y;
    int step_x = rem->x + vx * dt / DIRECTION_SCALE;
    int step_y = rem->y + vy * dt / DIRECTION_SCALE;
    int dx = step_x / 1000, dy = step_y / 1000;
    if (dx || dy)
        move_enemy(enemy, dx, dy);
    int hit_x = enemy->x != x + dx;
    int hit_y = enemy->y != y + dy;
    rem->x = hit_x ? 0 : (int16_t)(step_x % 1000);
    rem->y = hit_y ? 0 : (int16_t)(step_y % 1000);
    return hit_x | (hit_y << 1);
}

static void walk_angle(CnEnemy *enemy, int angle, int speed, int dt)
{
    move_velocity(enemy, cos_deg(angle) * speed, sin_deg(angle) * speed, dt);
}

static void walk_to(CnEnemy *enemy, int x, int y, int speed, int dt)
{
    if (x != enemy->x || y != enemy->y)
        walk_angle(enemy, angle_to(x - enemy->x, y - enemy->y), speed, dt);
}

static void lock_charge(CnEnemy *enemy, int angle)
{
    enemy->ax = (int16_t)cos_deg(angle);
    enemy->ay = (int16_t)sin_deg(angle);
    move_remainders[enemy - cn_enemies] = (MoveRemainder){0, 0};
}

static void set_move_state(CnEnemy *enemy, int state)
{
    enemy->move_state = (uint8_t)((enemy->move_state & ~MOVE_STATE_MASK) | state);
}

static void enemy_zone(const CnEnemy *enemy, int kind, int x, int y, int r,
                       int duration, int damage)
{
    CnZone *zone = cn_zone_spawn(kind, x, y, r, duration, damage);
    if (zone)
        zone->hue = enemy->shield_hue;
}

static void fire_laser(const CnEnemy *enemy, int angle, int rotation, int duration, int damage)
{
    CnZone *zone = cn_zone_spawn(CN_Z_LASER, enemy->x, enemy->y, 0, duration, damage);
    if (zone) {
        zone->hue = enemy->shield_hue;
        zone->a0 = (int16_t)angle;
        zone->a1 = (int16_t)rotation;
        zone->len = 480;
    }
}

static void finish_dash(CnEnemy *enemy, const CnEnemyDef *def)
{
    set_move_state(enemy, MOVE_IDLE);
    enemy->move_ms = 0;
    enemy->atk_ms = attack_cooldown(def->cd);
    if (def->atk == CN_EA_SLAM)
        enemy_zone(enemy, CN_Z_SHOCK, enemy->x, enemy->y, 90, 500, def->touch);
}

static void dash_move(CnEnemy *enemy, const CnEnemyDef *def, int speed, int distance_sq,
                      int windup_before, int move_before, int dt)
{
    int state = enemy->move_state & MOVE_STATE_MASK;
    if (state == MOVE_IDLE) {
        if (enemy->atk_ms == 0 && in_range(distance_sq, def->range)) {
            lock_charge(enemy, player_angle(enemy));
            set_move_state(enemy, MOVE_WINDUP);
            enemy->windup_ms = 450;
        } else {
            walk_to(enemy, cn_player.x, cn_player.y, speed, dt);
        }
        return;
    }

    int remaining = cn_min(dt, move_before);
    if (state == MOVE_WINDUP) {
        if (enemy->windup_ms)
            return;
        remaining = dt - cn_min(dt, windup_before);
        set_move_state(enemy, MOVE_CHARGE);
        enemy->move_ms = (uint16_t)(500 - remaining);
        enemy->spin = 0;
    }

    int hit = 0;
    if (remaining > 0) {
        int dash_speed = speed * 16 / 5;
        hit = move_velocity(enemy, enemy->ax * dash_speed, enemy->ay * dash_speed, remaining);
    }
    if (enemy->move_ms == 0 || (hit && (enemy->def != CN_EN_SAW || enemy->spin == 3))) {
        finish_dash(enemy, def);
    } else if (hit) {
        if (hit & 1)
            enemy->ax = (int16_t)-enemy->ax;
        if (hit & 2)
            enemy->ay = (int16_t)-enemy->ay;
        ++enemy->spin;
    }
}

static bool free_near(int cx, int cy, int min_dist, int max_dist, int r, int *x, int *y)
{
    for (int attempt = 0; attempt < 24; ++attempt) {
        int dx = cn_rng_range(&cn_rng, -max_dist, max_dist);
        int dy = cn_rng_range(&cn_rng, -max_dist, max_dist);
        int d2 = length_sq(dx, dy);
        if (d2 < min_dist * min_dist || d2 > max_dist * max_dist)
            continue;
        int px = cx + dx, py = cy + dy;
        if (px >= CN_PLAY_MIN_X && px <= CN_PLAY_MAX_X &&
            py >= CN_PLAY_MIN_Y && py <= CN_PLAY_MAX_Y && !cn_world_blocked(px, py, r)) {
            *x = px;
            *y = py;
            return true;
        }
    }
    return false;
}

static void blink_move(CnEnemy *enemy, const CnEnemyDef *def, int speed, int dt)
{
    if ((enemy->move_state & MOVE_STATE_MASK) == MOVE_WINDUP) {
        if (enemy->windup_ms == 0) {
            int x, y;
            if (free_near(cn_player.x, cn_player.y, enemy->r + cn_player.r, 44,
                          enemy->r, &x, &y)) {
                cn_fx_burst(enemy->x, enemy->y, 10, CN_C_PURPLE, 65, 280);
                enemy->x = (int16_t)x;
                enemy->y = (int16_t)y;
                cn_fx_burst(x, y, 10, CN_C_PURPLE, 65, 280);
                move_remainders[enemy - cn_enemies] = (MoveRemainder){0, 0};
            }
            set_move_state(enemy, MOVE_IDLE);
        }
    } else if (enemy->move_ms == 0) {
        set_move_state(enemy, MOVE_WINDUP);
        enemy->move_ms = (uint16_t)def->cd;
        enemy->windup_ms = 300;
        cn_fx_burst(enemy->x, enemy->y, 8, CN_C_PURPLE, 45, 300);
    } else {
        walk_to(enemy, cn_player.x, cn_player.y, speed / 2, dt);
    }
}

static void regular_move(CnEnemy *enemy, const CnEnemyDef *def, int dt,
                         int windup_before, int move_before)
{
    int speed = enemy->slow_ms ? def->speed / 2 : def->speed;
    int dx = cn_player.x - enemy->x, dy = cn_player.y - enemy->y;
    int distance_sq = length_sq(dx, dy);
    switch (def->move) {
    case CN_EM_CHASE:
        walk_to(enemy, cn_player.x, cn_player.y, speed, dt);
        break;
    case CN_EM_SWARM:
        if (enemy->move_ms == 0) {
            enemy->spin = (int16_t)cn_rng_range(&cn_rng, -40, 40);
            enemy->move_ms = 400;
        }
        walk_angle(enemy, angle_to(dx, dy) + enemy->spin, speed, dt);
        break;
    case CN_EM_KEEP: {
        int near = cn_max(0, def->range - 20);
        int angle = angle_to(dx, dy);
        if (distance_sq < near * near) {
            angle += 180;
        } else if (in_range(distance_sq, def->range)) {
            angle += (enemy - cn_enemies) % 2 ? 90 : -90;
            speed /= 2;
        }
        walk_angle(enemy, angle, speed, dt);
        break;
    }
    case CN_EM_ORBIT: {
        int angle = angle_to(dx, dy);
        int correction = distance_sq < 110 * 110 ? 40 : (distance_sq > 130 * 130 ? -40 : 0);
        int side = (enemy - cn_enemies) % 2 ? 1 : -1;
        walk_angle(enemy, angle + side * (90 + correction), speed, dt);
        break;
    }
    case CN_EM_DASH:
        dash_move(enemy, def, speed, distance_sq, windup_before, move_before, dt);
        break;
    case CN_EM_WANDER:
        if (enemy->move_ms == 0) {
            int x = enemy->x, y = enemy->y;
            cn_world_free_spot(&cn_rng, enemy->r, &x, &y);
            enemy->tx = (int16_t)x;
            enemy->ty = (int16_t)y;
            enemy->move_ms = 2000;
        }
        walk_to(enemy, enemy->tx, enemy->ty, speed, dt);
        break;
    case CN_EM_BLINK:
        blink_move(enemy, def, speed, dt);
        break;
    case CN_EM_STILL:
        break;
    }
}

static void fire_shot(const CnEnemy *enemy, int kind, int x, int y, int angle,
                      int speed, int damage)
{
    int vx = cos_deg(angle) * speed / DIRECTION_SCALE;
    int vy = sin_deg(angle) * speed / DIRECTION_SCALE;
    CnShot *shot = cn_shot_spawn(kind, false, enemy->shield_hue, x, y, vx, vy,
                                ENEMY_BULLET_RADIUS, damage, ENEMY_BULLET_LIFE);
    if (shot && kind == CN_SH_SPLIT)
        shot->split = 8;
}

static void fire_fan(const CnEnemy *enemy, int kind, int angle, int count,
                     int spread, int speed, int damage)
{
    for (int i = 0; i < count; ++i) {
        int offset = count > 1 ? spread * (2 * i - count + 1) / (2 * (count - 1)) : 0;
        fire_shot(enemy, kind, enemy->x, enemy->y, angle + offset, speed, damage);
    }
}

static void drop_mine(const CnEnemy *enemy, int x, int y, int radius, int damage)
{
    CnShot *mine = cn_shot_spawn(CN_SH_MINE, false, enemy->shield_hue,
                                x, y, 0, 0, 8, damage, 9000);
    if (mine)
        mine->aux = (int16_t)radius;
}

static int district_enemy(void)
{
    if (cn_run.district < 1 || cn_run.district > CN_DISTRICT_COUNT)
        return -1;
    const CnDistrictDef *district = &cn_districts[cn_run.district - 1];
    const CnSpawnWeight *pool = cn_spawn_pool + district->pool_off;
    int total = 0;
    for (int i = 0; i < district->pool_len; ++i)
        total += pool[i].weight;
    if (total == 0)
        return -1;
    int roll = cn_rng_range(&cn_rng, 0, total - 1);
    for (int i = 0; i < district->pool_len; ++i) {
        roll -= pool[i].weight;
        if (roll < 0)
            return pool[i].enemy;
    }
    return -1;
}

static void summon_near(const CnEnemy *enemy, int def)
{
    if (def < 0 || def >= CN_ENEMY_COUNT)
        return;
    int r = cn_enemy_radius(def, false);
    int distance = enemy->r + r + 4;
    int x, y;
    if (free_near(enemy->x, enemy->y, distance, distance + 32, r, &x, &y))
        cn_enemy_spawn(def, x, y, 350);
}

static void shield_allies(const CnEnemy *enemy)
{
    int remaining = 3;
    for (int i = 0; i < CN_MAX_ENEMIES && remaining > 0; ++i) {
        CnEnemy *ally = &cn_enemies[i];
        int dx = ally->x - enemy->x, dy = ally->y - enemy->y;
        if (ally == enemy || !ally->alive || ally->spawn_ms || ally->shield_hue ||
            length_sq(dx, dy) > 140 * 140)
            continue;
        cn_enemy_boss_shift(i);
        for (int step = 1; step <= 8; ++step) {
            cn_fx_burst(enemy->x + dx * step / 8, enemy->y + dy * step / 8,
                        1, cn_hue_color(ally->shield_hue), 15, 260);
        }
        --remaining;
    }
}

static void explode_bomber(CnEnemy *enemy, const CnEnemyDef *def)
{
    enemy->move_state |= BOMBER_EXPLODED;
    enemy->hp = 0;
    enemy->alive = 0;
    cn_explode(enemy->x, enemy->y, def->range, def->touch, CN_HUE_NONE, false);
}

static void explode_dead_bomber(CnEnemy *enemy)
{
    /* Combat leaves the dead slot's definition and position until reuse. */
    if (!enemy->alive && !enemy->boss && enemy->def < CN_ENEMY_COUNT &&
        enemy->hp_max > 0 && enemy->hp <= 0 && !(enemy->move_state & BOMBER_EXPLODED)) {
        const CnEnemyDef *def = &cn_enemy_defs[enemy->def];
        if (def->atk == CN_EA_BLAST)
            explode_bomber(enemy, def);
    }
}

static void regular_attack(CnEnemy *enemy, const CnEnemyDef *def)
{
    if (enemy->atk_state) {
        if (enemy->windup_ms == 0) {
            fire_laser(enemy, player_angle(enemy), 0, 2000, def->touch * 2);
            enemy->atk_state = 0;
            enemy->atk_ms = attack_cooldown(def->cd);
        }
        return;
    }
    int dx = cn_player.x - enemy->x, dy = cn_player.y - enemy->y;
    if (enemy->atk_ms || !in_range(length_sq(dx, dy), def->range))
        return;

    switch (def->atk) {
    case CN_EA_NONE:
    case CN_EA_DRAIN:
    case CN_EA_SLAM:
        return;
    case CN_EA_SHOT:
    case CN_EA_SPREAD:
        fire_fan(enemy, CN_SH_ENEMY, angle_to(dx, dy), def->count,
                 def->atk == CN_EA_SPREAD ? def->spread : 0, def->proj, def->touch);
        break;
    case CN_EA_LOB:
        enemy_zone(enemy, CN_Z_BLAST, cn_player.x, cn_player.y, 38, 1100, def->touch);
        break;
    case CN_EA_LASER:
        enemy->atk_state = 1;
        enemy->windup_ms = 1000;
        return;
    case CN_EA_SUMMON:
        for (int i = 0; i < def->count && cn_enemy_count() < 40; ++i)
            summon_near(enemy, CN_EN_MITE);
        break;
    case CN_EA_MINE:
        drop_mine(enemy, enemy->x, enemy->y, 40, def->touch);
        break;
    case CN_EA_FIELD:
        enemy_zone(enemy, CN_Z_SLOW, enemy->x, enemy->y, 56, 4000, 0);
        break;
    case CN_EA_SIGIL:
        enemy_zone(enemy, CN_Z_SIGIL, cn_player.x, cn_player.y, 40, 1000, def->touch * 2);
        break;
    case CN_EA_SHIELD_ALLY:
        shield_allies(enemy);
        break;
    case CN_EA_CALL:
        for (int i = 0; i < def->count && cn_enemy_count() < CN_MAX_ENEMIES; ++i)
            summon_near(enemy, district_enemy());
        break;
    case CN_EA_FLAME: {
        int aim = angle_to(dx, dy);
        for (int i = -2; i <= 2; ++i) {
            int angle = aim + def->spread * i / 4;
            int reach = cn_rng_range(&cn_rng, def->range / 3, def->range);
            int x = enemy->x + cos_deg(angle) * reach / DIRECTION_SCALE;
            int y = enemy->y + sin_deg(angle) * reach / DIRECTION_SCALE;
            cn_fx_burst(x, y, 2, CN_C_ORANGE, 30, 190);
        }
        /* The in-range player is on the cone's aim axis. */
        cn_damage_player(def->touch / 2, enemy->x, enemy->y);
        break;
    }
    case CN_EA_MIRROR:
        fire_shot(enemy, CN_SH_ENEMY, enemy->x, enemy->y, angle_to(dx, dy), def->proj, def->touch);
        fire_shot(enemy, CN_SH_ENEMY, enemy->x, enemy->y,
                  angle_to(2 * CN_PLAY_CX - cn_player.x - enemy->x,
                           2 * CN_PLAY_CY - cn_player.y - enemy->y), def->proj, def->touch);
        break;
    case CN_EA_BLAST:
        explode_bomber(enemy, def);
        return;
    }
    enemy->atk_ms = attack_cooldown(def->cd);
}

static int boss_pattern_ms(const CnBossPattern *pattern)
{
    switch (pattern->type) {
    case CN_BP_CHARGE: return BOSS_CHARGE_WINDUP + 700;
    case CN_BP_SLAM: return 500;
    case CN_BP_SPIRAL: return 3000;
    case CN_BP_LASER: return 4000;
    default: return 2600;
    }
}

static int boss_bullet_speed(const CnBossPattern *pattern)
{
    return pattern->speed ? pattern->speed : 150;
}

static void boss_volley(const CnEnemy *enemy, const CnBossPattern *pattern, int volley)
{
    int count = pattern->count;
    int speed = boss_bullet_speed(pattern);
    switch (pattern->type) {
    case CN_BP_RING:
    case CN_BP_SPIRAL: {
        int offset = pattern->type == CN_BP_SPIRAL ? volley * 14 : (volley % 2) * 180 / count;
        for (int i = 0; i < count; ++i)
            fire_shot(enemy, CN_SH_ENEMY, enemy->x, enemy->y, offset + i * 360 / count,
                      speed, pattern->dmg);
        break;
    }
    case CN_BP_FAN:
        fire_fan(enemy, CN_SH_ENEMY, player_angle(enemy), count, pattern->spread, speed, pattern->dmg);
        break;
    case CN_BP_STREAM:
        fire_shot(enemy, CN_SH_ENEMY, enemy->x, enemy->y, player_angle(enemy), speed, pattern->dmg);
        break;
    }
}

static void boss_wall(const CnEnemy *enemy, const CnBossPattern *pattern)
{
    int side = cn_rng_range(&cn_rng, 0, 3);
    bool horizontal = side % 2 == 0;
    int lanes = pattern->count + 2;
    int gap = cn_rng_range(&cn_rng, 0, lanes - 2);
    int inset = ENEMY_BULLET_RADIUS + 1;
    int along_min = (horizontal ? CN_PLAY_MIN_X : CN_PLAY_MIN_Y) + inset;
    int along_max = (horizontal ? CN_PLAY_MAX_X : CN_PLAY_MAX_Y) - inset;
    for (int i = 0; i < lanes; ++i) {
        if (i == gap || i == gap + 1)
            continue;
        int along = along_min + (along_max - along_min) * i / (lanes - 1);
        int x = horizontal ? along : (side == 1 ? CN_PLAY_MAX_X - inset : CN_PLAY_MIN_X + inset);
        int y = horizontal ? (side == 0 ? CN_PLAY_MIN_Y + inset : CN_PLAY_MAX_Y - inset) : along;
        fire_shot(enemy, CN_SH_ENEMY, x, y, 90 + side * 90, boss_bullet_speed(pattern), pattern->dmg);
    }
}

static void start_boss_pattern(CnEnemy *enemy, const CnBossPattern *pattern)
{
    enemy->atk_state = BOSS_PATTERN;
    enemy->pat_ms = (uint16_t)boss_pattern_ms(pattern);
    switch (pattern->type) {
    case CN_BP_RING:
    case CN_BP_FAN:
    case CN_BP_STREAM:
    case CN_BP_SPIRAL:
        if (pattern->count > 0)
            boss_volley(enemy, pattern, 0);
        break;
    case CN_BP_WALL:
        boss_wall(enemy, pattern);
        break;
    case CN_BP_CHARGE:
        enemy->windup_ms = BOSS_CHARGE_WINDUP;
        enemy->ax = 0;
        enemy->ay = 0;
        break;
    case CN_BP_SLAM:
        enemy->tx = cn_player.x;
        enemy->ty = cn_player.y;
        enemy->ax = enemy->x;
        enemy->ay = enemy->y;
        break;
    case CN_BP_LASER: {
        int angle = player_angle(enemy);
        enemy->atk_state = BOSS_LASER;
        fire_laser(enemy, angle, 40, 4000, pattern->dmg);
        fire_laser(enemy, (angle + 180) % 360, 40, 4000, pattern->dmg);
        break;
    }
    case CN_BP_MINES:
        for (int i = 0; i < pattern->count; ++i) {
            int x, y;
            if (free_near(enemy->x, enemy->y, 12, 90, 8, &x, &y))
                drop_mine(enemy, x, y, 44, pattern->dmg);
        }
        break;
    case CN_BP_SUMMON:
        for (int i = 0; i < pattern->count && cn_enemy_count() < CN_MAX_ENEMIES; ++i)
            summon_near(enemy, pattern->enemy);
        break;
    case CN_BP_SHIFT:
        cn_enemy_boss_shift((int)(enemy - cn_enemies));
        break;
    case CN_BP_BOLT:
        fire_fan(enemy, CN_SH_SPLIT, player_angle(enemy), pattern->count, pattern->spread,
                 boss_bullet_speed(pattern), pattern->dmg);
        break;
    }
}

static int advance_boss_pattern(CnEnemy *enemy, const CnBossPattern *pattern, int pat_before)
{
    int duration = boss_pattern_ms(pattern);
    int before = duration - pat_before;
    int now = duration - enemy->pat_ms;
    int interval = 0, volleys = 0;
    switch (pattern->type) {
    case CN_BP_RING:
        interval = 400;
        volleys = 3;
        break;
    case CN_BP_FAN:
        interval = 500;
        volleys = 3;
        break;
    case CN_BP_STREAM:
        interval = 90;
        volleys = pattern->count;
        break;
    case CN_BP_SPIRAL:
        interval = 80;
        volleys = (duration + interval - 1) / interval;
        break;
    case CN_BP_CHARGE:
        if (now >= BOSS_CHARGE_WINDUP) {
            if (!enemy->ax && !enemy->ay)
                lock_charge(enemy, player_angle(enemy));
            int speed = boss_bullet_speed(pattern);
            if (enemy->slow_ms)
                speed /= 2;
            move_velocity(enemy, enemy->ax * speed, enemy->ay * speed,
                          now - cn_max(before, BOSS_CHARGE_WINDUP));
            return pattern->dmg;
        }
        break;
    case CN_BP_SLAM: {
        int x = enemy->ax + (enemy->tx - enemy->ax) * now / duration;
        int y = enemy->ay + (enemy->ty - enemy->ay) * now / duration;
        move_enemy(enemy, x - enemy->x, y - enemy->y);
        if (enemy->pat_ms == 0)
            enemy_zone(enemy, CN_Z_SHOCK, enemy->x, enemy->y, 110, 600, pattern->dmg);
        break;
    }
    }
    if (interval && pattern->count > 0) {
        for (int volley = before / interval + 1; volley <= now / interval && volley < volleys; ++volley)
            boss_volley(enemy, pattern, volley);
    }
    return BOSS_TOUCH;
}

static int boss_phase(const CnEnemy *enemy, int phases)
{
    int max_hp = enemy->hp_max;
    if (max_hp <= 0)
        return 0;
    int lost = max_hp - cn_clamp(enemy->hp, 0, max_hp);
    int phase = phases - 1;
    /* Compare against the phase thresholds without multiplying HP by phases. */
    while (phase > 0 && lost < (max_hp / phases) * phase +
                              ((max_hp % phases) * phase + phases - 1) / phases)
        --phase;
    return phase;
}

static void boss_phase_shift(CnEnemy *enemy, int phase)
{
    enemy->phase = (uint8_t)phase;
    enemy->pat = 0;
    enemy->pat_ms = 0;
    enemy->atk_state = BOSS_PAUSE;
    enemy->windup_ms = 0;
    enemy->flash_ms = 600;
    enemy->move_state |= BOSS_SHIFT_INVULN;
    /* Combat uses spawn_ms to reject damage. The flag keeps the shift's
     * white flash and contact behavior separate from rift emergence. */
    enemy->spawn_ms = enemy->flash_ms;
    cn_enemy_boss_shift((int)(enemy - cn_enemies));
    cn_sfx(CN_SFX_BREAK);
    for (int angle = 0; angle < 360; angle += 30) {
        int r = enemy->r + 5;
        int x = enemy->x + cos_deg(angle) * r / DIRECTION_SCALE;
        int y = enemy->y + sin_deg(angle) * r / DIRECTION_SCALE;
        cn_fx_burst(x, y, 2, cn_hue_color(enemy->shield_hue), 90, 500);
    }
}

static int update_boss(CnEnemy *enemy, int dt, int pat_before)
{
    const CnBossDef *def = &cn_bosses[enemy->def];
    if (enemy->move_state & BOSS_SHIFT_INVULN)
        return BOSS_TOUCH;

    int phase = boss_phase(enemy, def->phase_count);
    if (phase != enemy->phase) {
        boss_phase_shift(enemy, phase);
        return BOSS_TOUCH;
    }

    int count = def->phase_len[phase];
    if (count == 0 || (enemy->atk_state == BOSS_PAUSE && enemy->pat_ms)) {
        walk_to(enemy, cn_player.x, cn_player.y, enemy->slow_ms ? 15 : 30, dt);
        return BOSS_TOUCH;
    }

    int first = 0;
    for (int i = 0; i < phase; ++i)
        first += def->phase_len[i];
    const CnBossPattern *pattern = &def->patterns[first + enemy->pat];
    if (enemy->atk_state == BOSS_PAUSE) {
        start_boss_pattern(enemy, pattern);
        return BOSS_TOUCH;
    }

    int touch = advance_boss_pattern(enemy, pattern, pat_before);
    if (enemy->pat_ms == 0) {
        enemy->atk_state = BOSS_PAUSE;
        enemy->pat_ms = 700;
        enemy->pat = (uint8_t)((enemy->pat + 1) % count);
    }
    return touch;
}

static void enemy_contact(CnEnemy *enemy, const CnEnemyDef *def, int touch)
{
    int range = enemy->r + cn_player.r;
    if (enemy->contact_ms || length_sq(enemy->x - cn_player.x, enemy->y - cn_player.y) > range * range)
        return;

    enemy->contact_ms = 600;
    cn_damage_player(touch, enemy->x, enemy->y);
    if (def && def->atk == CN_EA_DRAIN) {
        cn_player.pigment -= (int16_t)cn_clamp(cn_player.pigment, 0, 3);
        enemy->hp += cn_min(20, enemy->hp_max - enemy->hp);
    }

    if (cn_player.stats.thorns > 0) {
        int hue = CN_HUE_NONE;
        if (cn_player.active < CN_WEAPON_SLOTS) {
            int weapon = cn_player.weapon[cn_player.active];
            if (weapon < CN_WEAPON_COUNT)
                hue = cn_weapons[weapon].hue;
        }
        cn_damage_enemy((int)(enemy - cn_enemies), cn_player.stats.thorns, hue,
                        cn_player.x, cn_player.y);
        explode_dead_bomber(enemy);
    }
}

static bool enemy_anchored(const CnEnemy *enemy)
{
    return enemy->boss && enemy->atk_state == BOSS_LASER;
}

static int round_direction(int component, int distance)
{
    int bias = component < 0 ? -DIRECTION_SCALE / 2 : DIRECTION_SCALE / 2;
    return (component * distance + bias) / DIRECTION_SCALE;
}

static void separate_enemies(const bool *ready)
{
    for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
        CnEnemy *a = &cn_enemies[i];
        if (!a->alive || !ready[i])
            continue;
        for (int j = i + 1; j < CN_MAX_ENEMIES; ++j) {
            CnEnemy *b = &cn_enemies[j];
            if (!b->alive || !ready[j])
                continue;
            int dx = b->x - a->x, dy = b->y - a->y;
            int r = a->r + b->r;
            int distance_sq = length_sq(dx, dy);
            if (distance_sq >= r * r)
                continue;
            int angle = dx || dy ? angle_to(dx, dy) : 90 * ((i + j) % 4);
            int step = distance_sq < (r - 2) * (r - 2) ? 2 : 1;
            int push_x = round_direction(cos_deg(angle), step);
            int push_y = round_direction(sin_deg(angle), step);
            if (!enemy_anchored(a))
                move_enemy(a, -push_x, -push_y);
            if (!enemy_anchored(b))
                move_enemy(b, push_x, push_y);
        }
    }
}

void cn_enemies_update(uint32_t dt_ms)
{
    int dt = dt_ms > 50 ? 50 : (int)dt_ms;
    if (dt == 0)
        return;

    for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
        if (!cn_enemies[i].alive) {
            explode_dead_bomber(&cn_enemies[i]);
            move_remainders[i] = (MoveRemainder){0, 0};
        }
    }

    bool separation_ready[CN_MAX_ENEMIES] = {0};
    for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
        CnEnemy *enemy = &cn_enemies[i];
        if (!enemy->alive)
            continue;

        int pat_before = enemy->pat_ms;
        int move_before = enemy->move_ms;
        int windup_before = enemy->windup_ms;
        int shield_before = enemy->shield_regen_ms;
        enemy->flash_ms = tick_timer(enemy->flash_ms, dt);
        enemy->contact_ms = tick_timer(enemy->contact_ms, dt);
        enemy->shield_regen_ms = tick_timer(enemy->shield_regen_ms, dt);
        enemy->pat_ms = tick_timer(enemy->pat_ms, dt);
        enemy->move_ms = tick_timer(enemy->move_ms, dt);
        enemy->atk_ms = tick_timer(enemy->atk_ms, dt);
        enemy->windup_ms = tick_timer(enemy->windup_ms, dt);
        enemy->slow_ms = tick_timer(enemy->slow_ms, dt);
        if (shield_before && enemy->shield_regen_ms == 0)
            enemy->move_state |= SHIELD_REGEN_READY;

        if (enemy->spawn_ms) {
            enemy->spawn_ms = tick_timer(enemy->spawn_ms, dt);
            if (!(enemy->move_state & BOSS_SHIFT_INVULN)) {
                move_remainders[i] = (MoveRemainder){0, 0};
                continue;
            }
        }
        if (enemy->flash_ms == 0)
            enemy->move_state &= ~BOSS_SHIFT_INVULN;
        separation_ready[i] = true;
        if (enemy->stun_ms) {
            enemy->stun_ms = tick_timer(enemy->stun_ms, dt);
            continue;
        }
        if (enemy->move_state & SHIELD_REGEN_READY) {
            if ((enemy->elite || enemy->boss) && enemy->shield_hue == CN_HUE_NONE)
                cn_enemy_boss_shift(i);
            enemy->move_state &= ~SHIELD_REGEN_READY;
        }

        const CnEnemyDef *def = NULL;
        int touch;
        if (enemy->boss) {
            touch = update_boss(enemy, dt, pat_before);
        } else {
            def = &cn_enemy_defs[enemy->def];
            touch = def->touch;
            regular_move(enemy, def, dt, windup_before, move_before);
            regular_attack(enemy, def);
        }
        if (enemy->alive) {
            enemy->facing = cn_player.x > enemy->x;
            enemy_contact(enemy, def, touch);
        }
    }

    separate_enemies(separation_ready);
}

static void draw_shield(const CnEnemy *enemy)
{
    int r = enemy->r + 5;
    uint16_t color = cn_hue_color(enemy->shield_hue);
    cn_gfx_ring(enemy->x, enemy->y, r, color);
    cn_gfx_ring(enemy->x, enemy->y, r + 1, color);
    r += 4;
    for (int arc = 0; arc < 360; arc += 90) {
        int start = arc + 31;
        int x = enemy->x + cos_deg(start) * r / DIRECTION_SCALE;
        int y = enemy->y + sin_deg(start) * r / DIRECTION_SCALE;
        for (int angle = start + 7; angle <= start + 28; angle += 7) {
            int nx = enemy->x + cos_deg(angle) * r / DIRECTION_SCALE;
            int ny = enemy->y + sin_deg(angle) * r / DIRECTION_SCALE;
            cn_gfx_line(x, y, nx, ny, color);
            x = nx;
            y = ny;
        }
    }
}

static void draw_health(const CnEnemy *enemy, int head_y)
{
    if (enemy->hp_max <= 0 || (!enemy->boss && !enemy->elite && enemy->hp >= enemy->hp_max))
        return;

    int width = enemy->boss ? 64 : (enemy->elite ? 36 : 20);
    int x = enemy->x - width / 2;
    int y = head_y - 6;
    int hp = cn_clamp(enemy->hp, 0, enemy->hp_max), max_hp = enemy->hp_max;
    if (max_hp > INT32_MAX / width) {
        hp /= width;
        max_hp /= width;
    }
    int fill = hp * width / max_hp;
    cn_gfx_rect(x - 1, y - 1, width + 2, 5, CN_C_INK);
    if (fill)
        cn_gfx_rect(x, y, fill, 3, enemy->boss || enemy->elite ? CN_C_MAGENTA : CN_C_RED);

    if (enemy->boss) {
        int phases = cn_bosses[enemy->def].phase_count;
        for (int i = 0; i < phases; ++i) {
            int pip_x = enemy->x + 6 * i - 3 * (phases - 1);
            uint16_t color = i < enemy->phase ? CN_C_SLATE : (i == enemy->phase ? CN_C_YELLOW : CN_C_PAPER);
            cn_gfx_disc(pip_x, y - 5, 2, color);
        }
    }
}

static void draw_enemy(const CnEnemy *enemy)
{
    int sprite = enemy->boss ? cn_boss_sprite[enemy->def] : cn_enemy_sprite[enemy->def];
    sprite += (int)(cn_now / 300 % 2);
    int bottom = enemy->y + enemy->r;
    uint16_t tint = 0;
    if (enemy->spawn_ms && !(enemy->move_state & BOSS_SHIFT_INVULN)) {
        int rift = cn_now / 200 % 2 ? CN_PROP_RIFT1 : CN_PROP_RIFT0;
        cn_art_draw_prop(rift, enemy->x, bottom, 0);
        cn_art_draw_sprite(sprite, enemy->x, bottom, enemy->facing == 0, CN_C_VIOLET);
        return;
    }
    if (enemy->flash_ms)
        tint = CN_C_WHITE;
    else if (enemy->windup_ms)
        tint = cn_now / 75 % 2 ? CN_C_WHITE : CN_C_YELLOW;

    cn_art_draw_sprite(sprite, enemy->x, bottom, enemy->facing == 0, tint);
    if (enemy->shield_hue)
        draw_shield(enemy);
    int w = 0, h = 0;
    if (!cn_art_sprite(sprite, &w, &h))
        h = 20;
    int head = bottom - h;
    draw_health(enemy, head);
    if (enemy->stun_ms) {
        int angle = (int)(cn_now % 720 / 2);
        for (int i = 0; i < 3; ++i, angle += 120) {
            int x = enemy->x + cos_deg(angle) * 11 / DIRECTION_SCALE;
            int y = head - (enemy->boss ? 18 : 12) + sin_deg(angle) * 4 / DIRECTION_SCALE;
            cn_gfx_disc(x, y, 2, CN_C_YELLOW);
        }
    }
}

void cn_enemies_draw(void)
{
    int sorted[CN_MAX_ENEMIES];
    int count = 0;
    for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
        if (!cn_enemies[i].alive)
            continue;
        int j = count;
        while (j > 0 && cn_enemies[sorted[j - 1]].y > cn_enemies[i].y) {
            sorted[j] = sorted[j - 1];
            --j;
        }
        sorted[j] = i;
        ++count;
    }
    for (int i = 0; i < count; ++i)
        draw_enemy(&cn_enemies[sorted[i]]);
}
