/* ChromaNightwalk - combat pools and rules. */
#include "combat.h"

#include "art.h"
#include "audio.h"
#include "font.h"
#include "gfx.h"
#include "player.h"
#include "world.h"

#include <string.h>

enum {
    DIR_SCALE = 1024,
    POPUP_MS = 700,
    ORBIT_HIT_MS = 300,
    TRAIN_MS = 500,
    TRAIN_WIDTH = 96,
    LASER_HALF_WIDTH = 5,
    MASK_WORDS = (CN_MAX_ENEMIES + 31) / 32,
};

typedef struct { int x, y; } Point;
typedef struct { int16_t x, y; } MotionRemainder;

typedef struct {
    MotionRemainder motion;
    int16_t origin_x, origin_y;
    uint16_t turn_remainder;
    uint16_t speed;
    bool spawned_this_frame;
    uint32_t hits[2][MASK_WORDS];
} ShotState;

typedef struct {
    int16_t train_ms;
    uint32_t hits[MASK_WORDS];
} ZoneState;

typedef struct { int x, y, dmg, hue; } BreakNova;

int cn_pending_chip = -1;
bool cn_exit_reached;

static ShotState shot_state[CN_MAX_SHOTS];
/* Largest remaining shot life at which each target can be hit again. */
static int16_t orbit_hit_after[CN_MAX_SHOTS][CN_MAX_ENEMIES];
static ZoneState zone_state[CN_MAX_ZONES];
static MotionRemainder particle_motion[CN_MAX_PARTICLES];
static MotionRemainder pick_motion[CN_MAX_PICKS];
/* A nonzero pickup t_ms marks its slot live, since pigment has kind zero. */
static int pick_groups[CN_MAX_PICKS];
static int pending_pick = -1;
static bool updating_shots;
static BreakNova break_novas[CN_MAX_ENEMIES];
static int break_nova_count;

static const int16_t quarter_sine[] = {
    0, 18, 36, 54, 71, 89, 107, 125, 143, 160, 178, 195, 213, 230,
    248, 265, 282, 299, 316, 333, 350, 367, 384, 400, 416, 433, 449, 465,
    481, 496, 512, 527, 543, 558, 573, 587, 602, 616, 630, 644, 658, 672,
    685, 698, 711, 724, 737, 749, 761, 773, 784, 796, 807, 818, 828, 839,
    849, 859, 868, 878, 887, 896, 904, 912, 920, 928, 935, 943, 949, 956,
    962, 968, 974, 979, 984, 989, 994, 998, 1002, 1005, 1008, 1011, 1014, 1016,
    1018, 1020, 1022, 1023, 1023, 1024, 1024,
};

static int sine(int degrees)
{
    int a = degrees % 360;
    if (a < 0)
        a += 360;
    if (a >= 180)
        return -quarter_sine[a <= 270 ? a - 180 : 360 - a];
    return quarter_sine[a <= 90 ? a : 180 - a];
}

static Point direction(int degrees)
{
    return (Point){sine(degrees + 90), sine(degrees)};
}

static int direction_angle(int dx, int dy)
{
    int x = cn_abs(dx), y = cn_abs(dy);
    int lo = 0, hi = 90;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (quarter_sine[mid] * x < quarter_sine[90 - mid] * y)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (dx < 0)
        lo = 180 - lo;
    return dy < 0 ? 360 - lo : lo;
}

static bool within(int dx, int dy, int r)
{
    return r >= 0 && (int64_t)dx * dx + (int64_t)dy * dy <= (int64_t)r * r;
}

static int length(int dx, int dy)
{
    uint32_t n = (uint32_t)dx * (uint32_t)dx + (uint32_t)dy * (uint32_t)dy;
    uint32_t root = 0;
    uint32_t bit = 1u << 30;
    while (bit > n)
        bit >>= 2;
    while (bit) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return (int)root;
}

static int short_value(int value)
{
    return cn_clamp(value, INT16_MIN, INT16_MAX);
}

static int remaining(int timer, int dt)
{
    return cn_max(0, timer - dt);
}

static int displacement(int velocity, int dt, int16_t *remainder)
{
    int travel = velocity * dt + *remainder;
    *remainder = travel % 1000;
    return travel / 1000;
}

static int scale_percent(int value, int percent)
{
    if (percent <= 0)
        return 0;
    int whole = value / 100;
    int fraction = value % 100 * percent / 100;
    if (whole > (INT32_MAX - fraction) / percent)
        return INT32_MAX;
    return whole * percent + fraction;
}

static bool roll_percent(int percent)
{
    return percent > 0 && cn_rng_range(&cn_rng, 1, 100) <= percent;
}

static bool enemy_ready(const CnEnemy *enemy)
{
    return enemy->alive && !enemy->spawn_ms;
}

static bool marked(const uint32_t *mask, int index)
{
    return (mask[index / 32] & (1u << (index % 32))) != 0;
}

static void mark(uint32_t *mask, int index)
{
    mask[index / 32] |= 1u << (index % 32);
}

void cn_combat_reset(void)
{
    memset(cn_enemies, 0, sizeof cn_enemies);
    memset(cn_shots, 0, sizeof cn_shots);
    memset(cn_zones, 0, sizeof cn_zones);
    memset(cn_picks, 0, sizeof cn_picks);
    memset(cn_particles, 0, sizeof cn_particles);
    memset(cn_popups, 0, sizeof cn_popups);
    pending_pick = -1;
    cn_pending_chip = -1;
    cn_exit_reached = false;
    cn_shake_ms = cn_flash_ms = cn_flash_color = cn_hitstop_ms = 0;
    break_nova_count = 0;
    updating_shots = false;
}

CnShot *cn_shot_spawn(int kind, bool from_player, int hue, int x, int y, int vx, int vy,
                      int r, int dmg, int life_ms)
{
    if (kind <= CN_SH_NONE || kind > CN_SH_ENEMY)
        return NULL;
    for (int i = 0; i < CN_MAX_SHOTS; ++i) {
        if (cn_shots[i].kind)
            continue;
        int life = cn_clamp(life_ms, 1, INT16_MAX);
        cn_shots[i] = (CnShot){
            .kind = kind, .from_player = from_player, .hue = hue,
            .x = short_value(x), .y = short_value(y),
            .vx = short_value(vx), .vy = short_value(vy),
            .r = cn_clamp(r, 1, CN_SCREEN_W), .dmg = short_value(dmg),
            .life_ms = life, .t_total = life,
            .hit_a = -1, .hit_b = kind == CN_SH_ORBIT ? 0 : -1,
        };
        CnShot *shot = &cn_shots[i];
        shot_state[i] = (ShotState){
            .origin_x = shot->x, .origin_y = shot->y,
            .spawned_this_frame = updating_shots,
        };
        if (kind == CN_SH_ORBIT) {
            for (int j = 0; j < CN_MAX_ENEMIES; ++j)
                orbit_hit_after[i][j] = INT16_MAX;
        } else if (kind == CN_SH_LOB) {
            shot->tx = short_value(shot->x + shot->vx * life / 1000);
            shot->ty = short_value(shot->y + shot->vy * life / 1000);
        }
        return shot;
    }
    return NULL;
}

CnZone *cn_zone_spawn(int kind, int x, int y, int r, int dur_ms, int dmg)
{
    if (kind <= CN_Z_NONE || kind > CN_Z_HOOK)
        return NULL;
    for (int i = 0; i < CN_MAX_ZONES; ++i) {
        if (cn_zones[i].kind)
            continue;
        cn_zones[i] = (CnZone){
            .kind = kind, .x = short_value(x), .y = short_value(y),
            .r = cn_clamp(r, 0, CN_SCREEN_W), .dmg = short_value(dmg),
            .dur_ms = cn_clamp(dur_ms, 1, INT16_MAX),
        };
        zone_state[i] = (ZoneState){0};
        return &cn_zones[i];
    }
    return NULL;
}

static CnPick *allocate_pick(int kind, int id, int x, int y, int value, int group)
{
    if (kind < CN_PK_PIGMENT || kind > CN_PK_EXIT ||
        (kind == CN_PK_CHIP && (id < 0 || id >= CN_CHIP_COUNT)) ||
        (kind == CN_PK_WEAPON && (id < 0 || id >= CN_WEAPON_COUNT)))
        return NULL;
    for (int i = 0; i < CN_MAX_PICKS; ++i) {
        if (cn_picks[i].t_ms || i == pending_pick)
            continue;
        cn_picks[i] = (CnPick){
            .kind = kind, .id = id, .x = short_value(x), .y = short_value(y),
            .value = short_value(value), .t_ms = 1,
        };
        pick_groups[i] = group;
        pick_motion[i] = (MotionRemainder){0};
        return &cn_picks[i];
    }
    return NULL;
}

void cn_pick_spawn(int kind, int id, int x, int y, int value, int group)
{
    allocate_pick(kind, id, x, y, value, group);
}

void cn_pick_drop(int kind, int id, int x, int y, int value)
{
    CnPick *pick = allocate_pick(kind, id, x, y, value, 0);
    if (pick) {
        Point dir = direction(cn_rng_range(&cn_rng, 0, 359));
        int speed = cn_rng_range(&cn_rng, 70, 150);
        pick->vx = dir.x * speed / DIR_SCALE;
        pick->vy = dir.y * speed / DIR_SCALE;
    }
}

void cn_fx_burst(int x, int y, int count, uint16_t color, int speed, int life_ms)
{
    int life = cn_clamp(life_ms, 0, INT16_MAX);
    if (!life || count <= 0)
        return;
    speed = cn_clamp(speed, 0, INT16_MAX);
    for (int i = 0; i < CN_MAX_PARTICLES && count > 0; ++i) {
        if (cn_particles[i].life)
            continue;
        Point dir = direction(cn_rng_range(&cn_rng, 0, 359));
        int velocity = cn_rng_range(&cn_rng, speed / 2, speed);
        cn_particles[i] = (CnParticle){
            .x = short_value(x), .y = short_value(y),
            .vx = dir.x * velocity / DIR_SCALE, .vy = dir.y * velocity / DIR_SCALE,
            .life = life, .max_life = life, .color = color,
            .size = cn_rng_range(&cn_rng, 1, 3),
        };
        particle_motion[i] = (MotionRemainder){0};
        --count;
    }
}

void cn_fx_popup(int x, int y, const char *text, uint16_t color, bool big)
{
    if (!text)
        return;
    int slot = 0;
    for (int i = 1; i < CN_MAX_POPUPS && cn_popups[slot].life; ++i) {
        if (cn_popups[i].life < cn_popups[slot].life)
            slot = i;
    }
    CnPopup *popup = &cn_popups[slot];
    *popup = (CnPopup){.x = short_value(x), .y = short_value(y),
                       .life = POPUP_MS, .color = color, .big = big};
    size_t n = 0;
    while (n < sizeof popup->text - 1 && text[n])
        ++n;
    if (n == sizeof popup->text - 1) {
        while (n && ((uint8_t)text[n] & 0xc0u) == 0x80u)
            --n;
    }
    memcpy(popup->text, text, n);
}

void cn_fx_popup_num(int x, int y, int value, uint16_t color, bool big)
{
    char text[sizeof cn_popups[0].text];
    cn_format(text, sizeof text, "%d", value);
    cn_fx_popup(x, y, text, color, big);
}

void cn_fx_shake(int ms)
{
    cn_shake_ms = cn_clamp(ms, cn_shake_ms, UINT16_MAX);
}

void cn_fx_flash(int ms, uint16_t color)
{
    if (ms > 0 && ms >= cn_flash_ms) {
        cn_flash_ms = cn_min(ms, UINT16_MAX);
        cn_flash_color = color;
    }
}

void cn_fx_hitstop(int ms)
{
    cn_hitstop_ms = cn_clamp(ms, cn_hitstop_ms, UINT16_MAX);
}

bool cn_combat_frozen(void)
{
    return cn_hitstop_ms > 0;
}

bool cn_fx_busy(void)
{
    return cn_shake_ms || cn_flash_ms || cn_hitstop_ms;
}

static int allocate_enemy(int def, int x, int y, bool boss)
{
    for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
        if (cn_enemies[i].alive)
            continue;
        cn_enemies[i] = (CnEnemy){
            .alive = 1, .boss = boss, .def = def, .x = short_value(x), .y = short_value(y),
        };
        /* A new occupant of this slot is a distinct target. */
        uint32_t keep = ~(1u << (i % 32));
        for (int j = 0; j < CN_MAX_SHOTS; ++j) {
            shot_state[j].hits[0][i / 32] &= keep;
            shot_state[j].hits[1][i / 32] &= keep;
            orbit_hit_after[j][i] = INT16_MAX;
        }
        for (int j = 0; j < CN_MAX_ZONES; ++j)
            zone_state[j].hits[i / 32] &= keep;
        return i;
    }
    return -1;
}

int cn_enemy_spawn(int def, int x, int y, int spawn_ms)
{
    if (def < 0 || def >= CN_ENEMY_COUNT)
        return -1;
    int slot = allocate_enemy(def, x, y, false);
    if (slot >= 0) {
        const CnEnemyDef *data = &cn_enemy_defs[def];
        CnEnemy *enemy = &cn_enemies[slot];
        enemy->hp = enemy->hp_max = data->hp;
        enemy->r = data->size * 3 / 10;
        enemy->elite = data->elite;
        enemy->spawn_ms = cn_clamp(spawn_ms, 0, UINT16_MAX);
        if (roll_percent(data->shield))
            enemy->shield_hue = cn_rng_range(&cn_rng, CN_HUE_CYAN, CN_HUE_YELLOW);
    }
    return slot;
}

int cn_enemy_spawn_boss(int def, int x, int y)
{
    if (def < 0 || def >= CN_BOSS_COUNT)
        return -1;
    int slot = allocate_enemy(def, x, y, true);
    if (slot >= 0) {
        CnEnemy *enemy = &cn_enemies[slot];
        enemy->hp = enemy->hp_max = cn_bosses[def].hp;
        enemy->r = 40;
        enemy->shield_hue = cn_rng_range(&cn_rng, CN_HUE_CYAN, CN_HUE_YELLOW);
    }
    return slot;
}

int cn_enemy_count(void)
{
    int count = 0;
    for (int i = 0; i < CN_MAX_ENEMIES; ++i)
        count += cn_enemies[i].alive != 0;
    return count;
}

int cn_enemy_nearest(int x, int y, int max_dist)
{
    if (max_dist < 0)
        return -1;
    int nearest = -1;
    uint64_t best = (uint64_t)max_dist * max_dist;
    for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
        const CnEnemy *enemy = &cn_enemies[i];
        if (!enemy_ready(enemy))
            continue;
        int64_t dx = (int64_t)enemy->x - x;
        int64_t dy = (int64_t)enemy->y - y;
        uint64_t d = (uint64_t)(dx * dx) + (uint64_t)(dy * dy);
        if (d <= best && (nearest < 0 || d < best)) {
            best = d;
            nearest = i;
        }
    }
    return nearest;
}

static int lose_enemy_hp(CnEnemy *enemy, int dmg, uint16_t color, bool big)
{
    int dealt = cn_min(dmg, enemy->hp);
    enemy->hp -= dealt;
    enemy->flash_ms = cn_max(enemy->flash_ms, 80);
    cn_player.damage_dealt += cn_min(INT32_MAX - cn_player.damage_dealt, dealt);
    cn_fx_popup_num(enemy->x, enemy->y - enemy->r, dealt, color, big);
    if (enemy->hp > 0)
        return dealt;

    enemy->alive = 0;
    ++cn_player.kills;
    cn_player.combo = cn_min(cn_player.combo + 1, INT16_MAX);
    cn_player.combo_ms = 3000;
    /* Boss definitions have no pigment field. */
    int pigment = enemy->boss ? 40 : cn_enemy_defs[enemy->def].pigment;
    if (enemy->boss || enemy->elite)
        pigment = scale_percent(pigment, 100 + cn_player.stats.bounty_pct);
    if (pigment > 0)
        cn_pick_drop(CN_PK_PIGMENT, 0, enemy->x, enemy->y, pigment);
    cn_fx_burst(enemy->x, enemy->y, enemy->boss ? 85 : 14, color,
                enemy->boss ? 290 : 150, enemy->boss ? 900 : 380);
    if (enemy->boss) {
        cn_fx_shake(300);
        cn_sfx(CN_SFX_EXPLODE);
    }
    return dealt;
}

static void shield_break(CnEnemy *enemy, int hue)
{
    const CnStats *stats = &cn_player.stats;
    enemy->shield_hue = CN_HUE_NONE;
    enemy->stun_ms = cn_max(enemy->stun_ms, 1200 + stats->stun_ms);
    if (enemy->elite || enemy->boss)
        enemy->shield_regen_ms = 6000;
    ++cn_player.breaks;
    cn_player.fever_ms = cn_player.seep_ms = 4000;
    cn_player.dash_charges = cn_min(cn_player.dash_max,
                                    cn_player.dash_charges + cn_max(0, stats->break_dash));
    if (cn_player.dash_charges == cn_player.dash_max && stats->break_dash > 0)
        cn_player.dash_cd_ms = 0;
    cn_player.skill_cd_ms = remaining(cn_player.skill_cd_ms, cn_max(0, stats->break_skill_ms));

    uint16_t color = cn_hue_color(hue);
    CnZone *ring = cn_zone_spawn(CN_Z_BREAK, enemy->x, enemy->y, enemy->r + 25, 300, 0);
    if (ring)
        ring->hue = hue;
    cn_fx_burst(enemy->x, enemy->y, 25, color, 220, 420);
    cn_fx_flash(100, color);
    cn_fx_shake(100);
    cn_fx_hitstop(80);
    cn_sfx(CN_SFX_BREAK);
    if (stats->break_nova > 0 && break_nova_count < CN_MAX_ENEMIES) {
        break_novas[break_nova_count++] =
            (BreakNova){enemy->x, enemy->y, stats->break_nova, hue};
    }
}

static int apply_enemy_damage(int index, int dmg, int hue)
{
    CnEnemy *enemy = &cn_enemies[index];
    if (!enemy_ready(enemy) || enemy->hp <= 0 || dmg <= 0)
        return 0;

    const CnStats *stats = &cn_player.stats;
    bool broken = false;
    if (enemy->shield_hue != CN_HUE_NONE) {
        if (cn_hue_breaks(hue, enemy->shield_hue) || roll_percent(stats->prism_pct)) {
            if (hue == CN_HUE_NONE)
                hue = enemy->shield_hue;
            dmg = scale_percent(dmg, 3 * (100 + stats->break_pct));
            shield_break(enemy, hue);
            broken = true;
        } else {
            dmg = scale_percent(dmg, stats->resist_pct > 0 ? stats->resist_pct : 30);
        }
    }
    if (!enemy->first_hit) {
        enemy->first_hit = 1;
        dmg = scale_percent(dmg, 100 + stats->first_pct);
    }
    if ((int64_t)enemy->hp * 10 < (int64_t)enemy->hp_max * 3)
        dmg = scale_percent(dmg, 100 + stats->execute_pct);
    bool crit = roll_percent(stats->crit_pct);
    if (crit)
        dmg = scale_percent(dmg, 200);
    uint16_t color = broken ? cn_hue_color(hue) : (crit ? CN_C_YELLOW : CN_C_WHITE);
    return lose_enemy_hp(enemy, cn_max(1, dmg), color, broken || crit);
}

void cn_damage_player(int dmg, int src_x, int src_y)
{
    (void)src_x;
    (void)src_y;
    if (dmg <= 0 || cn_player.hp <= 0 || cn_player.invuln_ms ||
        cn_player.dash_ms || cn_player.phase_ms)
        return;
    int mitigation = cn_player.stats.armor_pct;
    if (cn_player.dash_guard_ms)
        mitigation += cn_player.stats.dash_guard_pct;
    dmg = scale_percent(dmg, cn_clamp(100 - mitigation, 0, 1000));
    if (!dmg)
        return;
    int ward = cn_min(cn_max(0, cn_player.ward), dmg);
    cn_player.ward -= ward;
    cn_player.hp -= cn_min(cn_player.hp, dmg - ward);
    cn_player.invuln_ms = 600;
    cn_player.flash_ms = cn_max(cn_player.flash_ms, 80);
    cn_fx_flash(70, CN_C_PAPER);
    cn_fx_shake(120);
    cn_sfx(CN_SFX_HIT);
    if (cn_player.hp == 0 && cn_player.revives) {
        --cn_player.revives;
        cn_player.hp = cn_max(1, cn_player.hp_max * 40 / 100);
        cn_player.invuln_ms = 1800;
        cn_fx_burst(cn_player.x, cn_player.y, 42, CN_C_WHITE, 220, 650);
    }
}

static void apply_explosion(int x, int y, int r, int dmg, int hue, bool from_player)
{
    uint16_t color = from_player ? cn_hue_color(hue) : CN_C_ASH;
    CnZone *ring = cn_zone_spawn(CN_Z_NOVA, x, y, r, 270, 0);
    if (ring)
        ring->hue = from_player ? hue : CN_HUE_NONE;
    cn_fx_burst(x, y, 20, color, 190, 420);
    cn_sfx(CN_SFX_EXPLODE);
    if (from_player) {
        for (int i = 0; i < CN_MAX_SHOTS; ++i) {
            CnShot *shot = &cn_shots[i];
            if (shot->kind && !shot->from_player && within(shot->x - x, shot->y - y, r))
                shot->kind = CN_SH_NONE;
        }
        for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
            const CnEnemy *enemy = &cn_enemies[i];
            if (enemy_ready(enemy) && within(enemy->x - x, enemy->y - y, r + enemy->r))
                apply_enemy_damage(i, dmg, hue);
        }
    } else if (within(cn_player.x - x, cn_player.y - y, r + cn_player.r)) {
        cn_damage_player(dmg, x, y);
    }
}

static void resolve_break_novas(void)
{
    /* A blast can break more shields. Each live enemy can enqueue once
     * during this resolution, so the worklist is bounded by the enemy pool. */
    for (int i = 0; i < break_nova_count; ++i) {
        BreakNova nova = break_novas[i];
        apply_explosion(nova.x, nova.y, 56, nova.dmg, nova.hue, true);
    }
    break_nova_count = 0;
}

int cn_damage_enemy(int index, int dmg, int hue, int src_x, int src_y)
{
    (void)src_x;
    (void)src_y;
    if (index < 0 || index >= CN_MAX_ENEMIES)
        return 0;
    int dealt = apply_enemy_damage(index, dmg, hue);
    resolve_break_novas();
    return dealt;
}

void cn_explode(int x, int y, int r, int dmg, int hue, bool from_player)
{
    apply_explosion(short_value(x), short_value(y), cn_clamp(r, 0, CN_SCREEN_W),
                    dmg, hue, from_player);
    resolve_break_novas();
}

static bool in_play_area(int x, int y)
{
    return x >= CN_PLAY_MIN_X && x < CN_PLAY_MAX_X &&
           y >= CN_PLAY_MIN_Y && y < CN_PLAY_MAX_Y;
}

static void split_shot(CnShot shot)
{
    int speed = cn_max(150, length(shot.vx, shot.vy));
    for (int i = 0; i < shot.split; ++i) {
        Point dir = direction(i * 360 / shot.split);
        if (!cn_shot_spawn(CN_SH_ENEMY, false, shot.hue, shot.x, shot.y,
                           dir.x * speed / DIR_SCALE, dir.y * speed / DIR_SCALE,
                           4, shot.dmg, 1800))
            break;
    }
}

static void finish_shot(CnShot *shot, bool impact)
{
    CnShot old = *shot;
    shot->kind = CN_SH_NONE;
    if (old.kind == CN_SH_SPLIT && !old.from_player)
        split_shot(old);
    if (old.kind == CN_SH_LOB || old.kind == CN_SH_MINE ||
        (impact && old.kind == CN_SH_HEAVY)) {
        int radius = old.aux > 0 ? old.aux : old.r;
        cn_explode(old.x, old.y, radius, old.dmg, old.hue, old.from_player);
    }
}

static int wave_bend(int side, int half_width)
{
    return side * side / (2 * cn_max(1, half_width));
}

static bool shot_overlaps(const CnShot *shot, Point dir, int x, int y, int r)
{
    int dx = x - shot->x, dy = y - shot->y;
    if (shot->kind != CN_SH_WAVE)
        return within(dx, dy, shot->r + r);
    int side = (dy * dir.x - dx * dir.y) / DIR_SCALE;
    int forward = (dx * dir.x + dy * dir.y) / DIR_SCALE;
    if (cn_abs(side) > shot->r + r)
        return false;
    return cn_abs(forward + wave_bend(cn_min(cn_abs(side), shot->r), shot->r)) <= r + 4;
}

static bool shot_hits(int index, Point dir, bool returning)
{
    CnShot *shot = &cn_shots[index];
    if (!shot->from_player) {
        if (!shot_overlaps(shot, dir, cn_player.x, cn_player.y, cn_player.r))
            return false;
        /* Leave a touching projectile for the player's reflection pass. */
        if (cn_player.phase_ms)
            return true;
        if (shot->kind != CN_SH_HEAVY)
            cn_damage_player(shot->dmg, shot->x, shot->y);
        finish_shot(shot, true);
        return true;
    }

    uint32_t *hits = shot_state[index].hits[returning];
    for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
        const CnEnemy *enemy = &cn_enemies[i];
        if (!enemy_ready(enemy))
            continue;
        if (shot->kind == CN_SH_ORBIT) {
            if (shot->life_ms > orbit_hit_after[index][i])
                continue;
        } else if (marked(hits, i)) {
            continue;
        }
        if (!shot_overlaps(shot, dir, enemy->x, enemy->y, enemy->r))
            continue;
        if (shot->kind == CN_SH_HEAVY) {
            finish_shot(shot, true);
            return true;
        }
        cn_damage_enemy(i, shot->dmg, shot->hue, shot->x, shot->y);
        if (shot->kind == CN_SH_ORBIT) {
            orbit_hit_after[index][i] = shot->life_ms - ORBIT_HIT_MS;
            shot->hit_a = i;
            shot->hit_b = ORBIT_HIT_MS;
            continue;
        }
        mark(hits, i);
        if (shot->kind == CN_SH_BOOMERANG) {
            if (returning)
                shot->hit_b = i;
            else
                shot->hit_a = i;
            continue;
        }
        if (shot->kind == CN_SH_HOMING || !shot->pierce) {
            finish_shot(shot, true);
            return true;
        }
        --shot->pierce;
    }
    return false;
}

static bool move_shot(int index, int dt, bool returning)
{
    CnShot *shot = &cn_shots[index];
    ShotState *state = &shot_state[index];
    int dx = displacement(shot->vx, dt, &state->motion.x);
    int dy = displacement(shot->vy, dt, &state->motion.y);
    int steps = cn_max(1, (cn_max(cn_abs(dx), cn_abs(dy)) + 3) / 4);
    int x = shot->x, y = shot->y;
    int base_x = dx / steps, base_y = dy / steps;
    int extra_x = dx % steps, extra_y = dy % steps;
    int rem_x = 0, rem_y = 0;
    Point dir = {DIR_SCALE, 0};
    if (shot->kind == CN_SH_WAVE)
        dir = direction(direction_angle(shot->vx, shot->vy));

    /* Sweep in short steps so a fast rail shot still hits small targets
     * and stops at a wall before reaching a target behind it. */
    for (int i = 0; i < steps; ++i) {
        rem_x += extra_x;
        rem_y += extra_y;
        x += base_x + rem_x / steps;
        y += base_y + rem_y / steps;
        rem_x %= steps;
        rem_y %= steps;
        if (shot->kind == CN_SH_BOOMERANG) {
            x = cn_clamp(x, CN_PLAY_MIN_X, CN_PLAY_MAX_X - 1);
            y = cn_clamp(y, CN_PLAY_MIN_Y, CN_PLAY_MAX_Y - 1);
        } else if (!in_play_area(x, y) || cn_world_solid(x, y)) {
            finish_shot(shot, true);
            return true;
        }
        shot->x = x;
        shot->y = y;
        if (shot_hits(index, dir, returning))
            return true;
        if (returning && within(cn_player.x - x, cn_player.y - y, cn_player.r + shot->r)) {
            shot->kind = CN_SH_NONE;
            return true;
        }
    }
    return false;
}

static void steer_shot(int index, int dt)
{
    CnShot *shot = &cn_shots[index];
    ShotState *state = &shot_state[index];
    int target = cn_enemy_nearest(shot->x, shot->y, CN_SCREEN_W + CN_SCREEN_H);
    if (target < 0)
        return;
    if (!state->speed)
        state->speed = length(shot->vx, shot->vy);
    int angle = direction_angle(shot->vx, shot->vy) % 360;
    int aim = direction_angle(cn_enemies[target].x - shot->x,
                              cn_enemies[target].y - shot->y);
    int turn = (aim - angle + 540) % 360 - 180;
    int budget = state->turn_remainder + dt * 360;
    int max_turn = budget / 1000;
    state->turn_remainder = budget % 1000;
    Point dir = direction(angle + cn_clamp(turn, -max_turn, max_turn));
    shot->vx = short_value(dir.x * state->speed / DIR_SCALE);
    shot->vy = short_value(dir.y * state->speed / DIR_SCALE);
}

static void update_shot(int index, int dt)
{
    CnShot *shot = &cn_shots[index];
    ShotState *state = &shot_state[index];
    int frame = cn_min(dt, cn_max(0, shot->life_ms));
    shot->life_ms = remaining(shot->life_ms, dt);
    switch (shot->kind) {
    case CN_SH_LOB: {
        int total = cn_max(1, shot->t_total);
        int elapsed = cn_min(total, shot->t_ms + dt);
        shot->t_ms = elapsed;
        shot->x = state->origin_x + (shot->tx - state->origin_x) * elapsed / total;
        shot->y = state->origin_y + (shot->ty - state->origin_y) * elapsed / total;
        if (elapsed == total)
            finish_shot(shot, false);
        return;
    }
    case CN_SH_MINE:
        if (!shot->t_ms && within(shot->x - cn_player.x, shot->y - cn_player.y, 30))
            shot->t_ms = 400;
        if (shot->t_ms) {
            shot->t_ms = remaining(shot->t_ms, dt);
            if (!shot->t_ms)
                finish_shot(shot, false);
        } else if (!shot->life_ms) {
            shot->kind = CN_SH_NONE;
        }
        return;
    case CN_SH_BOOMERANG: {
        int half = shot->t_total / 2;
        int outbound = cn_clamp(half - shot->t_ms, 0, dt);
        if (!state->speed)
            state->speed = cn_max(100, length(shot->vx, shot->vy));
        shot->t_ms = cn_clamp(shot->t_ms + dt, 0, INT16_MAX);
        if (outbound && move_shot(index, outbound, false))
            return;
        if (outbound == dt)
            return;
        int dx = cn_player.x - shot->x, dy = cn_player.y - shot->y;
        Point dir = direction(direction_angle(dx, dy));
        shot->vx = short_value(dir.x * state->speed / DIR_SCALE);
        shot->vy = short_value(dir.y * state->speed / DIR_SCALE);
        move_shot(index, dt - outbound, true);
        return;
    }
    case CN_SH_ORBIT: {
        shot->t_ms = (cn_max(0, shot->t_ms) + frame) % 1000;
        shot->hit_b = remaining(shot->hit_b, frame);
        Point dir = direction(shot->t_ms * 360 / 1000);
        shot->x = short_value(cn_player.x + dir.x * shot->aux / DIR_SCALE);
        shot->y = short_value(cn_player.y + dir.y * shot->aux / DIR_SCALE);
        if (in_play_area(shot->x, shot->y))
            shot_hits(index, dir, false);
        if (!shot->life_ms)
            shot->kind = CN_SH_NONE;
        return;
    }
    case CN_SH_HOMING:
        if (shot->from_player)
            steer_shot(index, frame);
        break;
    default:
        break;
    }
    if (!move_shot(index, frame, false) && !shot->life_ms)
        finish_shot(shot, false);
}

static int train_front(int t_ms)
{
    return CN_PLAY_MIN_X + (CN_PLAY_MAX_X - CN_PLAY_MIN_X + TRAIN_WIDTH) * t_ms / TRAIN_MS;
}

static int train_y(const CnZone *zone)
{
    return cn_clamp(zone->len, 0, CN_ROOM_ROWS - 1) * CN_TILE + CN_TILE / 2;
}

static bool in_train(int x, int y, int r, int row_y, int left, int right)
{
    return cn_abs(y - row_y) <= CN_TILE / 2 + r && x + r >= left && x - r <= right;
}

static void advance_train(int index, int dt)
{
    CnZone *zone = &cn_zones[index];
    ZoneState *state = &zone_state[index];
    int before = state->train_ms;
    state->train_ms = cn_min(TRAIN_MS, before + dt);
    int left = cn_max(CN_PLAY_MIN_X, train_front(before) - TRAIN_WIDTH);
    int right = cn_min(CN_PLAY_MAX_X, train_front(state->train_ms));
    int y = train_y(zone);
    if (left <= right) {
        if (!zone->hit_done && in_train(cn_player.x, cn_player.y, cn_player.r, y, left, right)) {
            zone->hit_done = true;
            cn_damage_player(zone->dmg, right, y);
        }
        for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
            CnEnemy *enemy = &cn_enemies[i];
            if (enemy_ready(enemy) && enemy->hp > 0 && !marked(state->hits, i) &&
                in_train(enemy->x, enemy->y, enemy->r, y, left, right)) {
                mark(state->hits, i);
                lose_enemy_hp(enemy, 30, CN_C_WHITE, false);
            }
        }
    }
    if (state->train_ms == TRAIN_MS)
        zone->kind = CN_Z_NONE;
}

static int laser_angle(const CnZone *zone, int time)
{
    return zone->a0 + zone->a1 * time / 1000;
}

static bool laser_touches(const CnZone *zone, int angle)
{
    Point dir = direction(angle);
    int dx = cn_player.x - zone->x, dy = cn_player.y - zone->y;
    int along = cn_clamp((dx * dir.x + dy * dir.y) / DIR_SCALE, 0, cn_max(0, zone->len));
    int beam_x = dir.x * along / DIR_SCALE;
    int beam_y = dir.y * along / DIR_SCALE;
    return within(dx - beam_x, dy - beam_y, cn_player.r + LASER_HALF_WIDTH);
}

static void advance_laser(CnZone *zone, int before)
{
    int warning = zone->dur_ms / 2;
    if (zone->hit_done || zone->t_ms < warning)
        return;
    int first = laser_angle(zone, cn_max(before, warning));
    int last = laser_angle(zone, zone->t_ms);
    int step = last < first ? -1 : 1;
    int sweep = cn_min(359, cn_abs(last - first));
    for (int i = 0; i <= sweep; ++i) {
        if (laser_touches(zone, first + i * step)) {
            zone->hit_done = true;
            cn_damage_player(zone->dmg, zone->x, zone->y);
            return;
        }
    }
}

static void fire_turret(const CnZone *zone)
{
    int target = cn_enemy_nearest(zone->x, zone->y, 220);
    if (target < 0)
        return;
    const CnEnemy *enemy = &cn_enemies[target];
    Point dir = direction(direction_angle(enemy->x - zone->x, enemy->y - zone->y));
    cn_shot_spawn(CN_SH_BULLET, true, zone->hue, zone->x, zone->y,
                  dir.x * 420 / DIR_SCALE, dir.y * 420 / DIR_SCALE, 4, zone->dmg, 650);
}

static void tick_zone(CnZone *zone, int dt)
{
    int period = zone->kind == CN_Z_MIST ? 300 : 500;
    int elapsed = zone->tick_ms + dt;
    while (elapsed >= period) {
        elapsed -= period;
        if (zone->kind == CN_Z_TURRET) {
            fire_turret(zone);
        } else {
            for (int i = 0; i < CN_MAX_ENEMIES; ++i) {
                const CnEnemy *enemy = &cn_enemies[i];
                if (enemy_ready(enemy) && within(enemy->x - zone->x, enemy->y - zone->y, zone->r))
                    cn_damage_enemy(i, zone->dmg, zone->hue, zone->x, zone->y);
            }
        }
    }
    zone->tick_ms = elapsed;
}

static bool pull_player(const CnZone *zone, int dt)
{
    int x = cn_player.x, y = cn_player.y;
    int dx = zone->x - x, dy = zone->y - y;
    int dist = length(dx, dy);
    if (dist > 4) {
        int step = cn_min(dist, 780 * dt / 1000);
        cn_world_move(&x, &y, cn_player.r, dx * step / dist, dy * step / dist);
        cn_player.x = short_value(x);
        cn_player.y = short_value(y);
    }
    return within(zone->x - x, zone->y - y, 4);
}

static void update_zone(int index, int dt)
{
    CnZone *zone = &cn_zones[index];
    int before = zone->t_ms;
    int duration = cn_max(1, zone->dur_ms);
    zone->t_ms = cn_min(duration, before + dt);
    bool ended = zone->t_ms >= duration;
    int dx = cn_player.x - zone->x, dy = cn_player.y - zone->y;
    switch (zone->kind) {
    case CN_Z_SLOW:
        if (within(dx, dy, zone->r))
            cn_player.slow_ms = cn_max(cn_player.slow_ms, 300);
        break;
    case CN_Z_MIST:
    case CN_Z_TURRET:
        tick_zone(zone, zone->t_ms - before);
        break;
    case CN_Z_SHOCK: {
        int inner = cn_max(0, zone->r * before / duration - cn_player.r);
        int outer = zone->r * zone->t_ms / duration + cn_player.r;
        if (!zone->hit_done && within(dx, dy, outer) && !within(dx, dy, inner - 1)) {
            zone->hit_done = true;
            cn_damage_player(zone->dmg, zone->x, zone->y);
        }
        break;
    }
    case CN_Z_TRAIN:
        if (ended)
            advance_train(index, dt - (zone->t_ms - before));
        return;
    case CN_Z_LASER:
        advance_laser(zone, before);
        break;
    case CN_Z_HOOK:
        ended = pull_player(zone, zone->t_ms - before) || ended;
        break;
    default:
        break;
    }
    if (ended) {
        int kind = zone->kind;
        zone->kind = CN_Z_NONE;
        if (kind == CN_Z_SIGIL || kind == CN_Z_BLAST)
            cn_explode(zone->x, zone->y, zone->r, zone->dmg, CN_HUE_NONE, false);
        else if (kind == CN_Z_AFTERIMAGE || kind == CN_Z_HOOK)
            cn_explode(zone->x, zone->y, zone->r, zone->dmg, zone->hue, true);
    }
}

static void collect_pick(int index)
{
    cn_picks[index].t_ms = 0;
    int group = pick_groups[index];
    if (group) {
        for (int i = 0; i < CN_MAX_PICKS; ++i) {
            if (pick_groups[i] == group)
                cn_picks[i].t_ms = 0;
        }
    }
    cn_sfx(CN_SFX_PICKUP);
}

static int decay_velocity(int velocity, int dt)
{
    int speed = cn_abs(velocity);
    speed = remaining(speed, cn_max(1, speed * dt / 180));
    return velocity < 0 ? -speed : speed;
}

static void collect_pigment(int value)
{
    if (value <= 0)
        return;
    int combo_bonus = cn_clamp(cn_player.combo * cn_player.stats.combo_pct, 0, 50);
    int combo_factor = 100 + combo_bonus;
    int base = value * cn_max(0, 100 + cn_player.stats.pigment_pct);
    /* Apply both factors before rounding, using 32-bit arithmetic. */
    int amount = base / 10000 * combo_factor + base % 10000 * combo_factor / 10000;
    cn_player.pigment = cn_min(INT16_MAX, cn_player.pigment + amount);
    cn_player.pigment_earned += cn_min(INT32_MAX - cn_player.pigment_earned, amount);
}

static void update_pick(int index, int dt)
{
    CnPick *pick = &cn_picks[index];
    bool pigment = pick->kind == CN_PK_PIGMENT;
    int x = pick->x, y = pick->y;
    int dx = cn_player.x - x, dy = cn_player.y - y;
    int reach = pigment ? 14 : 16;
    int magnet = scale_percent(48, 100 + cn_player.stats.pickup_pct);
    if (pigment && within(dx, dy, magnet) && !within(dx, dy, reach)) {
        int speed = 280;
        int dist = cn_max(1, length(dx, dy));
        pick->vx = dx * speed / dist;
        pick->vy = dy * speed / dist;
    }
    MotionRemainder *motion = &pick_motion[index];
    int step_x = displacement(pick->vx, dt, &motion->x);
    int step_y = displacement(pick->vy, dt, &motion->y);
    if (pigment && within(dx, dy, magnet)) {
        if (cn_abs(step_x) > cn_abs(dx))
            step_x = dx;
        if (cn_abs(step_y) > cn_abs(dy))
            step_y = dy;
    }
    if (step_x || step_y)
        cn_world_move(&x, &y, 2, step_x, step_y);
    pick->x = short_value(x);
    pick->y = short_value(y);
    pick->vx = decay_velocity(pick->vx, dt);
    pick->vy = decay_velocity(pick->vy, dt);
    pick->t_ms = (pick->t_ms - 1 + dt) % 2000 + 1;
    if (!within(dx, dy, reach) && !within(cn_player.x - x, cn_player.y - y, reach))
        return;
    if (pending_pick >= 0 && pick_groups[index] && pick_groups[index] == pick_groups[pending_pick])
        return;

    switch (pick->kind) {
    case CN_PK_PIGMENT:
        collect_pigment(pick->value);
        break;
    case CN_PK_HEAL:
        cn_player_heal(pick->value);
        break;
    case CN_PK_CHIP:
        if (cn_pending_chip >= 0)
            return;
        if (!cn_player_take_chip(pick->id)) {
            pending_pick = index;
            cn_pending_chip = pick->id;
            return;
        }
        break;
    case CN_PK_WEAPON:
        if (!cn_player_take_weapon(pick->id))
            return;
        break;
    case CN_PK_EXIT:
        cn_exit_reached = true;
        break;
    default:
        return;
    }
    collect_pick(index);
}

static void update_effects(int dt)
{
    for (int i = 0; i < CN_MAX_PARTICLES; ++i) {
        CnParticle *p = &cn_particles[i];
        if (!p->life)
            continue;
        p->life = remaining(p->life, dt);
        if (p->life) {
            p->x = short_value(p->x + displacement(p->vx, dt, &particle_motion[i].x));
            p->y = short_value(p->y + displacement(p->vy, dt, &particle_motion[i].y));
        }
    }
    for (int i = 0; i < CN_MAX_POPUPS; ++i)
        cn_popups[i].life = remaining(cn_popups[i].life, dt);
}

void cn_combat_update(uint32_t dt_ms)
{
    int dt = dt_ms > INT16_MAX ? INT16_MAX : (int)dt_ms;
    if (!dt)
        return;
    cn_shake_ms = remaining(cn_shake_ms, dt);
    cn_flash_ms = remaining(cn_flash_ms, dt);
    if (cn_combat_frozen()) {
        cn_hitstop_ms = remaining(cn_hitstop_ms, dt);
        update_effects(dt);
        return;
    }

    for (int i = 0; i < CN_MAX_SHOTS; ++i)
        shot_state[i].spawned_this_frame = false;
    updating_shots = true;
    for (int i = 0; i < CN_MAX_SHOTS; ++i) {
        if (cn_shots[i].kind && !shot_state[i].spawned_this_frame)
            update_shot(i, dt);
    }
    updating_shots = false;
    for (int i = 0; i < CN_MAX_ZONES; ++i) {
        if (cn_zones[i].kind)
            update_zone(i, dt);
    }
    if (pending_pick >= 0 && cn_pending_chip < 0) {
        collect_pick(pending_pick);
        pending_pick = -1;
    }
    for (int i = 0; i < CN_MAX_PICKS; ++i) {
        if (cn_picks[i].t_ms && i != pending_pick)
            update_pick(i, dt);
    }
    update_effects(dt);
}

static uint16_t dim_color(uint16_t color, int divisor)
{
    unsigned r = (color >> 11) / divisor;
    unsigned g = ((color >> 5) & 63u) / divisor;
    unsigned b = (color & 31u) / divisor;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static void draw_train(int index)
{
    const CnZone *zone = &cn_zones[index];
    int y = train_y(zone);
    if (zone->t_ms < zone->dur_ms) {
        int top = y - CN_TILE / 2;
        cn_gfx_add_rect(CN_PLAY_MIN_X, top, CN_PLAY_MAX_X - CN_PLAY_MIN_X,
                        CN_TILE, dim_color(CN_C_STEEL, 4));
        cn_gfx_hline(CN_PLAY_MIN_X, CN_PLAY_MAX_X - 1, top, CN_C_ASH);
        cn_gfx_hline(CN_PLAY_MIN_X, CN_PLAY_MAX_X - 1, top + CN_TILE - 1, CN_C_ASH);
        for (int x = CN_PLAY_MIN_X; x < CN_PLAY_MAX_X; x += 16)
            cn_gfx_hline(x, x + 7, y, CN_C_STEEL);
        return;
    }
    int front = train_front(zone_state[index].train_ms);
    int left = cn_max(CN_PLAY_MIN_X, front - TRAIN_WIDTH);
    int right = cn_min(CN_PLAY_MAX_X, front);
    if (right <= left)
        return;
    cn_gfx_rect(left, y - 12, right - left, 24, CN_C_STEEL);
    cn_gfx_rect(left, y - 8, right - left, 16, CN_C_ASH);
    cn_gfx_hline(left, right - 1, y - 8, CN_C_WHITE);
    cn_gfx_hline(left, right - 1, y + 7, CN_C_WHITE);
    if (front < CN_PLAY_MAX_X)
        cn_gfx_vline(right - 1, y - 12, y + 11, CN_C_WHITE);
}

static void draw_laser(const CnZone *zone)
{
    Point dir = direction(laser_angle(zone, zone->t_ms));
    int end_x = zone->x + dir.x * zone->len / DIR_SCALE;
    int end_y = zone->y + dir.y * zone->len / DIR_SCALE;
    bool firing = zone->t_ms >= zone->dur_ms / 2;
    if (firing) {
        for (int i = -LASER_HALF_WIDTH; i <= LASER_HALF_WIDTH; ++i) {
            int dx = -i * dir.y / DIR_SCALE, dy = i * dir.x / DIR_SCALE;
            cn_gfx_line(zone->x + dx, zone->y + dy, end_x + dx, end_y + dy,
                        cn_abs(i) <= 2 ? CN_C_WHITE : CN_C_ASH);
        }
    } else {
        cn_gfx_line(zone->x, zone->y, end_x, end_y, CN_C_ASH);
    }
}

static void draw_zone(int index)
{
    const CnZone *zone = &cn_zones[index];
    int x = zone->x, y = zone->y, r = zone->r;
    int radius = r * zone->t_ms / cn_max(1, zone->dur_ms);
    uint16_t hue = cn_hue_color(zone->hue);
    switch (zone->kind) {
    case CN_Z_SLOW:
    case CN_Z_MIST: {
        uint16_t color = zone->kind == CN_Z_SLOW ? CN_C_ASH : hue;
        cn_gfx_add_disc(x, y, r, dim_color(color, 7));
        cn_gfx_ring(x, y, r, dim_color(color, 2));
        break;
    }
    case CN_Z_SIGIL:
    case CN_Z_BLAST:
    case CN_Z_AFTERIMAGE: {
        uint16_t color = zone->kind == CN_Z_AFTERIMAGE ? hue : CN_C_ASH;
        cn_gfx_ring(x, y, r, color);
        cn_gfx_ring(x, y, cn_max(1, r - radius), color);
        cn_gfx_disc(x, y, 2, color);
        break;
    }
    case CN_Z_TURRET:
        cn_gfx_ring(x, y, r, hue);
        cn_gfx_disc(x, y, cn_max(1, r / 2), hue);
        cn_gfx_disc(x, y, 3, CN_C_WHITE);
        break;
    case CN_Z_SHOCK:
        cn_gfx_ring(x, y, radius, CN_C_WHITE);
        cn_gfx_ring(x, y, cn_max(0, radius - 3), CN_C_ASH);
        break;
    case CN_Z_TRAIN:
        draw_train(index);
        break;
    case CN_Z_LASER:
        draw_laser(zone);
        break;
    case CN_Z_HOOK:
        cn_gfx_line(cn_player.x, cn_player.y, x, y, hue);
        cn_gfx_ring(x, y, r, hue);
        break;
    case CN_Z_NOVA:
    case CN_Z_BREAK:
        cn_gfx_ring(x, y, radius, hue);
        cn_gfx_ring(x, y, cn_max(0, radius - 2), dim_color(hue, 2));
        if (zone->kind == CN_Z_BREAK && zone->t_ms < zone->dur_ms / 2)
            cn_gfx_ring(x, y, radius / 2, CN_C_WHITE);
        break;
    default:
        break;
    }
}

static void draw_pick(const CnPick *pick)
{
    static const uint8_t prop_ids[] = {
        [CN_PK_PIGMENT] = CN_PROP_PICK_PIGMENT,
        [CN_PK_HEAL] = CN_PROP_PICK_HEAL,
        [CN_PK_CHIP] = CN_PROP_PICK_CHIP,
        [CN_PK_WEAPON] = CN_PROP_PICK_WEAPON,
        [CN_PK_EXIT] = CN_PROP_EXIT,
    };
    static const uint16_t colors[] = {
        [CN_PK_PIGMENT] = CN_C_YELLOW,
        [CN_PK_HEAL] = CN_C_GREEN,
        [CN_PK_CHIP] = CN_C_PURPLE,
        [CN_PK_WEAPON] = CN_C_CYAN,
        [CN_PK_EXIT] = CN_C_WHITE,
    };
    if (pick->kind > CN_PK_EXIT)
        return;
    int x = pick->x, y = pick->y;
    uint16_t color = colors[pick->kind];
    int w = 0, h = 0;
    const uint16_t *sprite = cn_art_prop(prop_ids[pick->kind], &w, &h);
    if (pick->kind == CN_PK_EXIT)
        cn_gfx_ring(x, y, 14, color);
    else {
        cn_gfx_disc(x, y + 4, 5, CN_C_INK);
        y -= 2 + sine(pick->t_ms * 360 / 800) * 2 / DIR_SCALE;
    }
    if (sprite)
        cn_gfx_blit(sprite, w, h, x - w / 2, y - h / 2);
    else {
        cn_gfx_disc(x, y, pick->kind == CN_PK_PIGMENT ? 4 : 7, color);
        cn_gfx_disc(x, y, 2, CN_C_WHITE);
    }
}

void cn_combat_draw_under(void)
{
    for (int i = 0; i < CN_MAX_ZONES; ++i) {
        if (cn_zones[i].kind)
            draw_zone(i);
    }
    for (int i = 0; i < CN_MAX_PICKS; ++i) {
        if (cn_picks[i].t_ms)
            draw_pick(&cn_picks[i]);
    }
}

static Point wave_point(const CnShot *shot, Point dir, int side)
{
    int bend = wave_bend(side, shot->r);
    return (Point){
        shot->x - (dir.y * side + dir.x * bend) / DIR_SCALE,
        shot->y + (dir.x * side - dir.y * bend) / DIR_SCALE,
    };
}

static void draw_wave(const CnShot *shot, uint16_t color)
{
    Point dir = direction(direction_angle(shot->vx, shot->vy));
    Point prev = wave_point(shot, dir, -shot->r);
    int dx = dir.x / DIR_SCALE, dy = dir.y / DIR_SCALE;
    if (!dx && !dy) {
        dx = dir.x < 0 ? -1 : 1;
        dy = dir.y < 0 ? -1 : 1;
    }
    for (int i = 1; i <= 8; ++i) {
        Point next = wave_point(shot, dir, -shot->r + i * 2 * shot->r / 8);
        cn_gfx_line(prev.x - dx, prev.y - dy, next.x - dx, next.y - dy, color);
        cn_gfx_line(prev.x + dx, prev.y + dy, next.x + dx, next.y + dy, color);
        cn_gfx_line(prev.x, prev.y, next.x, next.y, CN_C_WHITE);
        prev = next;
    }
}

static void draw_shot(const CnShot *shot)
{
    int x = shot->x, y = shot->y, r = shot->r;
    uint16_t color = shot->from_player ? cn_hue_color(shot->hue) : CN_C_ASH;
    if (shot->kind == CN_SH_WAVE) {
        draw_wave(shot, color);
        return;
    }
    if (shot->kind == CN_SH_LOB) {
        int t = cn_clamp(shot->t_ms * 128 / cn_max(1, shot->t_total), 0, 128);
        cn_gfx_disc(x, y, cn_max(2, r - 1), CN_C_INK);
        y -= 4 * 44 * t * (128 - t) / (128 * 128);
    }
    if (!shot->from_player)
        cn_gfx_disc(x, y, r + 2, CN_C_INK);
    cn_gfx_disc(x, y, r, color);
    cn_gfx_disc(x, y, cn_max(1, r / 2), CN_C_WHITE);
    if (shot->kind == CN_SH_MINE && shot->t_ms) {
        cn_gfx_ring(x, y, r + 4, CN_C_WHITE);
        cn_gfx_ring(x, y, r + (400 - shot->t_ms) * 12 / 400, color);
    }
}

void cn_combat_draw_over(void)
{
    for (int i = 0; i < CN_MAX_SHOTS; ++i) {
        if (cn_shots[i].kind)
            draw_shot(&cn_shots[i]);
    }
    for (int i = 0; i < CN_MAX_PARTICLES; ++i) {
        const CnParticle *p = &cn_particles[i];
        if (p->life) {
            uint16_t color = p->life * 3 < p->max_life ? dim_color(p->color, 2) : p->color;
            cn_gfx_disc(p->x, p->y, p->size, color);
        }
    }
    for (int i = 0; i < CN_MAX_POPUPS; ++i) {
        const CnPopup *p = &cn_popups[i];
        if (p->life) {
            int scale = p->big ? 2 : 1;
            int x = p->x - cn_font_text_width(p->text, scale) / 2;
            int y = p->y - (POPUP_MS - p->life) * 30 / POPUP_MS;
            cn_font_draw_outline(x, y, p->text, p->color, CN_C_INK, scale);
        }
    }
}
