/* SPDX-License-Identifier: GPL-3.0-or-later
 * Fixed-step mine simulation. No OS calls, clock, network, I/O or allocations.
 * The server and offline app compile this exact translation unit. */
#include "party.h"
#include "mines.h"
#include "levels.h"

const uint8_t ore_width[]  = {0,10,15,20,32,15,22,32,10,20,18,18,18,20,26};
const uint8_t ore_height[] = {0, 8,13,18,29,11,19,28, 8,23,13,13,17,13,33};
static const uint16_t values[] = {0, 50,100,250,500,11,20,100,600,50,2,602,20,7,0};
static const uint8_t mass2[] = {0, 4,7,10,14,11,14,20,3,2,3,3,4,6,2};
static const uint16_t anchors[][SEATS] = {
    {0}, {80}, {80,240}, {45,113,240}, {45,113,194,262}
};
/* Only moving cargo gets the wider reach. Buried ores still use their
 * original silhouettes, so it remains possible to shoot through gaps. */
enum { REST = 15, MAX_DELAY = 12, EXTEND = 5, BLAST = 52, RAID_REACH = 18,
       SAFE_HEIGHT = 56, SAFE_LENGTH = 40, RAID_SHIELD = 8 };

static unsigned roll(match_t *m, unsigned max)
{
    uint32_t x = m->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    m->rng = x;
    return x % max;
}

static int clamp(int v, int low, int high)
{
    return v < low ? low : v > high ? high : v;
}

static int square(int x) { return x * x; }
static int cx(const ore_t *o) { return o->x + ore_width[o->kind] / 2; }
static int cy(const ore_t *o) { return o->y + ore_height[o->kind] / 2; }
static int stone(int kind) { return kind >= O_PEBBLE && kind <= O_BOULDER; }
static int valuable(int kind)
{
    return (kind >= O_SMALL && kind <= O_BIG) || kind == O_GEM ||
           kind == O_BAG || kind == O_GEM_MOLE;
}

static void take_seat(snapshot_t *s, int i, int type)
{
    s->seats[i] = (seat_t){.status = type, .age = 255, .burst_age = 255,
        .ready = type == ROBOT || i == s->host, .choice = STRONG};
}

void match_new(match_t *m, unsigned code, uint32_t seed, unsigned local_players)
{
    *m = (match_t){0};
    m->s = (snapshot_t){.version = WIRE_VERSION, .type = 1, .host = SEATS,
        .rounds = 3, .duration = 35, .difficulty = 1,
        .target = NO_TARGET, .team_mask = 10};
    m->rng = seed ? seed : 0xe93779b9u;
    for (int j = 3; j >= 0; --j, code /= 10)
        m->s.code[j] = (char)('0' + code % 10);
    if (local_players == 1 || local_players == 2) {
        m->local_players = local_players;
        match_join(m);
        if (local_players == 2) {
            int id = match_join(m);
            m->s.seats[id].ready = 1;
        } else take_seat(&m->s, 1, ROBOT);
    }
}

int match_join(match_t *m)
{
    snapshot_t *s = &m->s;
    if (s->phase != LOBBY) return -1;
    int empty = -1;
    for (int i = 0; i < SEATS; ++i) {
        if (s->seats[i].status == OPEN_SEAT) { empty = i; break; }
        if (s->seats[i].status == ROBOT && empty < 0) empty = i;
    }
    if (empty >= 0) {
        if (s->host == SEATS) s->host = empty;
        take_seat(s, empty, HUMAN);
        s->interrupted = 0;
    }
    return empty;
}

void match_leave(match_t *m, unsigned id)
{
    snapshot_t *s = &m->s;
    if (id >= SEATS || s->seats[id].status != HUMAN) return;
    if (s->phase == LOBBY)
        s->seats[id] = (seat_t){0};
    else
        s->seats[id].status = s->phase == FINAL ? FINISHED : RELIEF;
    if (id == s->host) {
        s->host = SEATS;
        for (int i = 0; i < SEATS; ++i) {
            if (s->seats[i].status == HUMAN) {
                s->host = i;
                s->seats[i].ready = 1;
                break;
            }
        }
    }
    s->interrupted = 1;
}

int match_rejoin(match_t *m, unsigned id)
{
    snapshot_t *s = &m->s;
    if (id >= SEATS || (s->seats[id].status != RELIEF && s->seats[id].status != FINISHED))
        return 0;
    s->seats[id].status = HUMAN;
    if (s->host == SEATS) s->host = id;
    return 1;
}

int can_start(const snapshot_t *s)
{
    int count = 0;
    for (int i = 0; i < SEATS; ++i) {
        const seat_t *p = s->seats + i;
        if (p->status == HUMAN && !p->ready) return NOT_READY;
        count += p->status == HUMAN || p->status == ROBOT;
    }
    if (s->mode == TEAMS && count != 4) return NEED_FOUR;
    return count >= 2 ? OK_GAME : NEED_TWO;
}

static void lobby(match_t *m)
{
    snapshot_t *s = &m->s;
    s->phase = LOBBY;
    s->round = s->timer = s->tick = s->ore_count = s->goal = s->stars = 0;
    s->interrupted = 0;
    s->target = NO_TARGET;
    for (int i = 0; i < SEATS; ++i) {
        seat_t *p = &s->seats[i];
        if (p->status == HUMAN || p->status == ROBOT) {
            unsigned keep = p->gear;
            take_seat(s, i, p->status);
            if (m->local_players) p->ready = 1;
            if (keep) p->choice = keep;
        } else *p = (seat_t){0};
    }
}

static void new_bounty(match_t *m)
{
    snapshot_t *s = &m->s;
    int old = s->target, count = 0;
    s->target = NO_TARGET;
    if (s->mode != BOUNTY) return;
    for (int i = 0; i < s->ore_count; ++i) {
        if (i != old && valuable(s->ores[i].kind) && !roll(m, ++count))
            s->target = i;
    }
    if (!count && old < s->ore_count && valuable(s->ores[old].kind)) s->target = old;
    s->target_time = 7 * TICKS_PER_SECOND;
}

static void add_ore(match_t *m, int k, int x, int y, int dir)
{
    snapshot_t *s = &m->s;
    if (s->ore_count == MAX_ORES) return;
    int i = s->ore_count++;
    s->ores[i] = (ore_t){clamp(x, 2, 318 - ore_width[k]),
                         clamp(y, 60, 238 - ore_height[k]), k};
    m->motion[i] = dir;
}

static int fits(const snapshot_t *s, int x, int y, int w, int h, int gap)
{
    if (x < 2 || y < 60 || x + w > 318 || y + h > 238) return 0;
    if ((x < 53 || x + w > 267) && y + h > 204) return 0;
    for (int i = 0; i < s->ore_count; ++i) {
        const ore_t *o = &s->ores[i];
        if (o->kind && x + w + gap > o->x && o->x + ore_width[o->kind] + gap > x &&
            y + h + gap > o->y && o->y + ore_height[o->kind] + gap > y) return 0;
    }
    return 1;
}

/* Solo layouts have a few partially buried edge sprites. A multiplayer map
 * must work with both button layouts. Move only obstructed ore, searching
 * outwards in small rings so all seams stay as close as possible to the seed. */
static void place_seed(match_t *m, int kind, int x, int y, int direction)
{
    int w = ore_width[kind], h = ore_height[kind];
    x = clamp(x, 2, 318 - w);
    y = clamp(y, 60, 238 - h);
    for (int d = 0; d <= 320; d += 3) {
        for (int k = 0; k <= d; k += 3) {
            const int ox[8] = {k, -k, k, -k, d, d, -d, -d};
            const int oy[8] = {-d, -d, d, d, k, -k, k, -k};
            for (int j = 0; j < 8; ++j) {
                if (fits(&m->s, x + ox[j], y + oy[j], w, h, 1)) {
                    add_ore(m, kind, x + ox[j], y + oy[j], direction);
                    return;
                }
            }
        }
    }
}

/* Additional pockets keep a crowded shaft playable. */
static void pocket(match_t *m, int kind)
{
    snapshot_t *s = &m->s;
    if (s->ore_count >= MAX_ORES) return;
    int w = ore_width[kind], h = ore_height[kind];
    for (int attempt = 0; attempt < 64; ++attempt) {
        int x = 12 + roll(m, 296 - w), y = 69 + roll(m, 156 - h);
        if (fits(s, x, y, w, h, 4)) {
            add_ore(m, kind, x, y, x > 160 ? -1 : 1);
            return;
        }
    }
}

static void install_map(match_t *m)
{
    snapshot_t *s = &m->s;
    s->stage = m->maps[s->round - 1];
    const Level *level = &levels[s->stage];
    s->bg = level->bg;
    s->ore_count = 0;
    int mirror = roll(m, 2), movers = 0, barrels = 0;
    for (unsigned j = 0; j < level->n; ++j) {
        const Seed *p = &level->seeds[j];
        unsigned kind = p->type + 1;
        int x = mirror ? 320 - p->x - ore_width[kind] : p->x;
        place_seed(m, kind, x, p->y, mirror ? -p->dir : p->dir);
        movers += kind == O_MOLE || kind == O_GEM_MOLE;
        barrels += kind == O_TNT;
    }
    if (!movers) pocket(m, O_GEM_MOLE);
    if (!barrels) pocket(m, O_TNT);
    int n = participants(s);
    for (int j = 2; j < n; ++j) {
        pocket(m, O_GEM);
        pocket(m, O_MID);
        pocket(m, O_BAG);
    }
    s->target = NO_TARGET;
    new_bounty(m);
}

static void point(match_t *m, int id)
{
    seat_t *p = &m->s.seats[id];
    const arm_t *a = m->arms + id;
    p->x = clamp((int)(p->anchor + a->dx * a->length + .5f), 0, 319);
    p->y = clamp((int)(ANCHOR_Y + a->dy * a->length + .5f), 0, 239);
}

/* Mirrored sweeps. The competitive pace leaves time to line up a steal.
 * Cooperative play keeps its original timing. The polynomial is within
 * 0.001 px at 320 px and needs no JS/libm imports on the room server. */
void aim_direction(unsigned tick, unsigned round, unsigned anchor, unsigned mode, float *x, float *y)
{
    unsigned step = mode == COOP ? 26 : 17;
    int wave = (tick * step + 750 - (round - 1) * 130) % 3000;
    float t = (wave < 1500 ? wave - 750 : 2250 - wave) * .001745329252f;
    float z = t * t;
    float dx = t * (1 - z * (1.f/6 - z * (1.f/120 - z * (1.f/5040 - z/362880))));
    *x = anchor < 160 ? dx : -dx;
    *y = __builtin_sqrtf(1 - dx * dx);
}

static void aim(match_t *m, int id, unsigned seen)
{
    seat_t *p = &m->s.seats[id];
    arm_t *a = m->arms + id;
    aim_direction(seen, m->s.round, p->anchor, m->s.mode, &a->dx, &a->dy);
    a->length = REST;
    p->hook = AIM;
    p->carried = p->lode = p->reel = p->power = p->exposed = 0;
    point(m, id);
}

static void prepare_round(match_t *m)
{
    snapshot_t *s = &m->s;
    s->phase = COUNTDOWN;
    s->timer = COUNTDOWN_TICKS;
    s->tick = 0;
    int n = participants(s), pos = 0;
    install_map(m);
    s->goal = n * (1050 + 125 * s->round + (s->duration - 25) * 40);
    for (int i = 0; i < SEATS; ++i) {
        seat_t *p = s->seats + i;
        if (!active(p)) continue;
        p->gear = p->choice ? p->choice : STRONG;
        p->choice = 0;
        p->bombs = p->gear == POWDER ? 3 : 1;
        p->age = p->burst_age = 255;
        p->raid = NO_RAID;
        p->raid_age = 255;
        for (int age = 0; age < HINT_TICKS; ++age) p->hint[age] = 0;
        p->combo = p->points = p->round_score = 0;
        int slot = (pos + (m->local_players == 2 ? 0 : s->round - 1)) % n;
        /* Keep player 1 on the left and player 2 on the right for shared touch. */
        if (m->local_players == 2 && n > 2) {
            if (pos == 1) slot = n - 1;
            else if (pos > 1) slot = pos - 1;
        }
        p->anchor = anchors[n][slot];
        ++pos;
        m->arms[i] = (arm_t){.think = 9 + roll(m, 16)};
        aim(m, i, 0);
    }
}

static int start(match_t *m)
{
    snapshot_t *s = &m->s;
    int err = can_start(s);
    if (err) return err;
    if (s->phase == FINAL) {
        lobby(m);
        for (int i = 0; i < SEATS; ++i)
            if (s->seats[i].status == HUMAN) s->seats[i].ready = 1;
    }
    s->round = 1;
    s->interrupted = s->stars = 0;
    ++s->serial;
    s->turn = roll(m, 12);
    /* One layout from each successive difficulty band, never a repeat. */
    for (unsigned i = 0; i < s->rounds; ++i) {
        int begin = 30 * i / s->rounds, end = 30 * (i + 1) / s->rounds;
        m->maps[i] = 1 + begin + roll(m, end - begin);
    }
    prepare_round(m);
    return OK_GAME;
}

static void credit(match_t *m, int id, unsigned amount)
{
    seat_t *p = m->s.seats + id;
    p->score += amount;
    p->round_score += amount;
    p->points = amount;
    p->age = 0;
}

static void deliver(match_t *m, int id)
{
    snapshot_t *s = &m->s;
    seat_t *p = s->seats + id;
    arm_t *a = m->arms + id;
    int k = p->carried;
    unsigned v = a->value;
    if (stone(k) && p->gear == ROCK_BOOK) v *= 6;
    if (p->gear == POLISH) {
        if (k == O_GEM || k == O_GEM_MOLE) v += 400;
        if (k == O_BAG && v < 500) v = 500;
    }
    if (valuable(k) || (stone(k) && p->gear == ROCK_BOOK)) {
        p->combo = clamp(p->combo + 1, 1, 5);
        if (p->combo > p->best_combo) p->best_combo = p->combo;
        a->combo_until = s->tick + 6 * TICKS_PER_SECOND;
        v = v * (100 + (p->combo - 1) * 10) / 100;
    } else p->combo = 0;
    if (p->power == POWER_HIT) v += v / 4;
    if (p->lode) v += 500;
    ++p->catches;
    credit(m, id, v);
}

static void blast(match_t *m, int id, int x, int y)
{
    snapshot_t *s = &m->s;
    seat_t *p = &s->seats[id];
    arm_t *a = &m->arms[id];
    p->burst_x = x;
    p->burst_y = y;
    p->burst_age = 0;
    p->hook = BACK;
    p->carried = p->reel = p->lode = p->power = p->exposed = 0;
    p->combo = 0;
    a->mass = 0;
    /* Each barrel can only be queued once, even in a cycle of overlapping blasts. */
    int qx[MAX_ORES + 1], qy[MAX_ORES + 1], count = 1;
    unsigned salvage = 0;
    qx[0] = x;
    qy[0] = y;
    for (int which = 0; which < count; ++which) {
        for (int j = 0; j < s->ore_count; ++j) {
            ore_t *o = s->ores + j;
            if (!o->kind || square(cx(o) - qx[which]) + square(cy(o) - qy[which]) > BLAST * BLAST)
                continue;
            if (o->kind == O_TNT) {
                qx[count] = cx(o);
                qy[count++] = cy(o);
            } else salvage += values[o->kind] / 2;
            o->kind = 0;
        }
    }
    if (salvage) credit(m, id, salvage);
    if (s->target < s->ore_count && !s->ores[s->target].kind) new_bounty(m);
}

static void attach(match_t *m, int id, float length, int k, int lode,
                   unsigned mass, unsigned value, unsigned protection)
{
    seat_t *p = m->s.seats + id;
    arm_t *a = m->arms + id;
    a->length = a->grabbed = a->previous_length = length;
    a->caught_at = m->s.tick;
    a->shield_until = m->s.tick + protection;
    a->sweet_history = a->decision = 0;
    a->mass = mass;
    a->value = value;
    p->hook = BACK;
    p->carried = k;
    p->lode = lode;
    p->reel = p->power = p->exposed = 0;
    point(m, id);
}

static void latch(match_t *m, int id, int j, float length)
{
    snapshot_t *s = &m->s;
    ore_t *o = s->ores + j;
    int k = o->kind, x = cx(o), y = cy(o);
    o->kind = 0;
    if (k == O_TNT) {
        m->arms[id].length = length;
        point(m, id);
        blast(m, id, x, y);
        return;
    }
    unsigned mass = k == O_BAG ? 2 + roll(m, 13) : mass2[k];
    unsigned value = k == O_BAG ? 50 + 50 * roll(m, 16) : values[k];
    attach(m, id, length, k, j == s->target, mass, value, 1);
    if (j == s->target) new_bounty(m);
}

static void intercept(match_t *m, int id, int owner, float length)
{
    seat_t *p = &m->s.seats[id], *victim = &m->s.seats[owner];
    arm_t *old = &m->arms[owner];
    /* The physical load changes hands. Its bag roll and bounty follow it,
     * while skill multipliers and gear belong to the miner who lands it. */
    attach(m, id, length, victim->carried, victim->lode, old->mass, old->value, RAID_SHIELD);
    ++p->steals;
    p->raid = RAID_WON;
    victim->raid = RAID_LOST;
    victim->raid_age = p->raid_age = 0;
    victim->carried = victim->lode = victim->power = victim->reel = 0;
    victim->combo = victim->exposed = 0;
    old->mass = old->value = old->sweet_history = 0;
}

static float haul_speed(const match_t *m, int id)
{
    const snapshot_t *s = &m->s;
    const seat_t *p = s->seats + id;
    if (s->phase == HAUL) return 12;
    if (!p->carried) return 7;
    float speed = (s->mode == COOP ? 19.f : 11.4f) / m->arms[id].mass;
    if (p->gear == STRONG) speed *= 1.55f;
    if (s->mode != COOP && speed > 2.4f) speed = 2.4f;
    if (p->power == POWER_HIT) speed *= 2.2f;
    if (s->timer <= RUSH_TICKS) speed *= 1.6f;
    return speed;
}

/* Play and the red-claw forecast both reel from the first step after contact. */
static void move_load(match_t *m, int id)
{
    snapshot_t *s = &m->s;
    seat_t *p = s->seats + id;
    arm_t *a = m->arms + id;
    a->previous_length = a->length;
    a->length -= haul_speed(m, id);
    point(m, id);
    p->exposed = p->carried && s->phase == PLAY && s->mode != COOP &&
        s->tick >= a->shield_until && p->y > SAFE_HEIGHT && a->length > SAFE_LENGTH;
}

static void retrieve(match_t *m, int id)
{
    snapshot_t *s = &m->s;
    seat_t *p = s->seats + id;
    arm_t *a = m->arms + id;
    move_load(m, id);
    if (a->length <= REST) {
        if (p->carried) deliver(m, id);
        a->idle_since = s->tick;
        a->think = 6 + (2 - s->difficulty) * 6 + roll(m, 14);
        a->reaction = 0;
        aim(m, id, s->tick);
    } else {
        if (p->carried)
            p->reel = clamp((int)(100 * (a->grabbed - a->length) / (a->grabbed - REST)), 0, 100);
        a->sweet_history = (uint16_t)((a->sweet_history << 1) | sweet_spot(p));
    }
}

static float extension_limit(const seat_t *p, const arm_t *a)
{
    float length = (237 - ANCHOR_Y) / a->dy;
    if (a->dx > 0 && p->anchor + length * a->dx > 318) length = (318 - p->anchor) / a->dx;
    if (a->dx < 0 && p->anchor + length * a->dx < 2) length = (2 - p->anchor) / a->dx;
    return length;
}

static int touches_ore(const arm_t *a, unsigned anchor, const ore_t *o, float from, float *to)
{
    int k = o->kind;
    if (!k) return 0;
    float ox = cx(o) - (int)anchor, oy = cy(o) - ANCHOR_Y;
    float along = ox * a->dx + oy * a->dy;
    float radius = (ore_width[k] + ore_height[k]) * .25f + 2;
    if (along + radius < from || along - radius > *to) return 0;
    float side = ox * a->dy - oy * a->dx;
    float disc = radius * radius - side * side;
    if (disc < 0) return 0;
    float chord = __builtin_sqrtf(disc);
    if (along + chord < from || along - chord > *to) return 0;
    *to = along - chord < from ? from : along - chord;
    return 1;
}

/* First swept contact on a ray interval. A fast hook cannot pass through gems. */
static int contact(const match_t *m, int id, float from, float *to)
{
    const snapshot_t *s = &m->s;
    const arm_t *a = m->arms + id;
    int hit = -1;
    for (int j = 0; j < s->ore_count; ++j)
        if (touches_ore(a, s->seats[id].anchor, &s->ores[j], from, to)) hit = j;
    return hit;
}

/* The hook tip and the centre of a returning sprite are both moving. Solve
 * first contact in their relative frame. The rope itself never hits a load. */
static int cargo_contact(const match_t *m, int id, float from, float *to)
{
    const snapshot_t *s = &m->s;
    const arm_t *arm = m->arms + id;
    int hit = -1;
    if (s->mode == COOP || s->phase != PLAY) return -1;
    for (int i = 0; i < SEATS; ++i) {
        const seat_t *p = s->seats + i;
        if (!p->exposed || !rivals(s, id, i) || !p->carried || p->hook != BACK) continue;
        const arm_t *held = m->arms + i;
        int k = p->carried;
        float old = held->previous_length;
        float pull = old - held->length;
        /* The visual pivot is a third of the way down the sprite. */
        float center = old + ore_height[k] / 6.f;
        float ax = s->seats[id].anchor + arm->dx * from - (p->anchor + held->dx * center);
        float ay = arm->dy * from - held->dy * center;
        float vx = arm->dx * EXTEND + held->dx * pull;
        float vy = arm->dy * EXTEND + held->dy * pull;
        float radius = (ore_width[k] + ore_height[k]) * .25f + RAID_REACH;
        float c = ax * ax + ay * ay - radius * radius, time = 0;
        if (c > 0) {
            float b = ax * vx + ay * vy, a = vx * vx + vy * vy;
            float disc = b * b - a * c;
            if (b >= 0 || a < .0001f || disc < 0) continue;
            time = (-b - __builtin_sqrtf(disc)) / a;
        }
        float at = from + EXTEND * time;
        if (at > *to || at < from) continue;
        *to = at;
        hit = i;
    }
    return hit;
}

static void extend(match_t *m)
{
    snapshot_t *s = &m->s;
    for (;;) {
        int tied[SEATS], count = 0, ore = -1;
        float nearest = EXTEND + 1.f;
        for (int id = 0; id < SEATS; ++id) {
            seat_t *p = s->seats + id;
            if (!active(p) || p->hook != OUT) continue;
            arm_t *a = m->arms + id;
            float end = extension_limit(p, a), to = a->length + EXTEND;
            if (end < to) to = end;
            int hit = contact(m, id, a->length, &to);
            int owner = cargo_contact(m, id, a->length, &to);
            if (owner >= 0) hit = MAX_ORES + owner;
            if (hit < 0) continue;
            float distance = to - a->length;
            if (distance < nearest - .0001f) {
                nearest = distance;
                ore = hit;
                count = 0;
            }
            if (hit == ore && distance <= nearest + .0001f)
                tied[count++] = id;
        }
        if (!count) break;
        /* A vacant seat must never give the adjacent player an extra turn.
         * Rotate only across miners tied at this ore, irrespective of tick. */
        int winner = tied[count == 1 ? 0 : s->turn++ % count];
        /* Resolve the earliest hit, then re-sweep the remaining hooks. This also
         * handles nearby ores disappearing in a chain explosion. */
        float length = m->arms[winner].length + nearest;
        if (ore >= MAX_ORES) intercept(m, winner, ore - MAX_ORES, length);
        else latch(m, winner, ore, length);
    }
    for (int id = 0; id < SEATS; ++id) {
        seat_t *p = s->seats + id;
        if (!active(p) || p->hook != OUT) continue;
        arm_t *a = m->arms + id;
        float end = extension_limit(p, a);
        a->length += EXTEND;
        if (a->length >= end) {
            a->length = end;
            p->hook = BACK;
            p->combo = 0;
        }
        point(m, id);
    }
}

static void step_mole(match_t *m, int j)
{
    ore_t *o = m->s.ores + j;
    if ((m->s.tick + j * 11) % 116 >= 85) return;
    int x = o->x + m->motion[j];
    if (x < 3 || x > 317 - ore_width[o->kind] ||
        (o->y > 191 && (x < 53 || x > 249))) m->motion[j] *= -1;
    else o->x = x;
}

/* Follow only the moving parts of a hypothetical cast. Boosts, rush,
 * the safe zone, rocks and even crossing moles use the same steps as play.
 * The copy contains no sockets. It consumes no RNG and never claims an ore. */
static int forecast(const match_t *m, int id, unsigned lead, unsigned lag)
{
    const snapshot_t *s = &m->s;
    unsigned targets = 0;
    for (int i = 0; i < SEATS; ++i)
        if (s->seats[i].exposed && rivals(s, id, i)) targets |= 1u << i;
    if (!targets || s->phase != PLAY || s->seats[id].hook != AIM) return -1;
    match_t future = *m;
    if (lead) aim(&future, id, s->tick + lead);
    lag += lead;
    const arm_t *arm = &future.arms[id];
    unsigned anchor = s->seats[id].anchor;
    float limit = extension_limit(&s->seats[id], arm);
    uint8_t movers[MAX_ORES];
    int count = 0;
    /* Raycast static blockers once, even on a very long throw. */
    for (int j = 0; j < s->ore_count; ++j) {
        const ore_t *o = s->ores + j;
        if (o->kind == O_MOLE || o->kind == O_GEM_MOLE) movers[count++] = j;
        else touches_ore(arm, anchor, o, REST, &limit);
    }
    float from = REST;
    while (future.s.timer && from < limit) {
        ++future.s.tick;
        for (int j = 0; j < count; ++j) step_mole(&future, movers[j]);
        for (int i = 0; i < SEATS; ++i) {
            if (!(targets & (1u << i))) continue;
            move_load(&future, i);
            if (!future.s.seats[i].exposed) targets &= ~(1u << i);
        }
        if (!targets) return -1;
        --future.s.timer;
        if (lag) { --lag; continue; }
        float end = from + EXTEND;
        if (end > limit) end = limit;
        int owner = cargo_contact(&future, id, from, &end);
        for (int j = 0; j < count; ++j) {
            float hit = end;
            if (touches_ore(arm, anchor, future.s.ores + movers[j], from, &hit) &&
                (owner < 0 || hit < end)) return -1;
        }
        if (owner >= 0) return owner;
        from = end;
    }
    return -1;
}

/* Snapshots can span two ticks. Keep the result for each angle that the
 * renderer may actually display, dropping a cue if ownership changed. */
int raid_target(const snapshot_t *s, int id, unsigned tick)
{
    if ((unsigned)id >= SEATS || s->phase != PLAY || tick > s->tick ||
        s->tick - tick >= HINT_TICKS || s->seats[id].hook != AIM) return -1;
    int owner = (int)s->seats[id].hint[s->tick - tick] - 1;
    if ((unsigned)owner >= SEATS || !rivals(s, id, owner) ||
        !s->seats[owner].exposed) return -1;
    return owner;
}

static int reachable(const match_t *m, int id, unsigned lead)
{
    int owner = forecast(m, id, lead, 0);
    /* Online the displayed angle trails the server. Only light up if this
     * cast also catches the same load after a normal three-tick delay. */
    if (owner >= 0 && !m->local_players && forecast(m, id, lead, 3) != owner) return -1;
    return owner;
}

static void update_hints(match_t *m)
{
    snapshot_t *s = &m->s;
    for (int i = 0; i < SEATS; ++i) {
        seat_t *p = &s->seats[i];
        int owner = -1;
        if (s->phase == PLAY && p->status == HUMAN && p->hook == AIM) {
            owner = reachable(m, i, 0);
            /* Suppress isolated flashes on the edge of a rock. Look ahead
             * on entry, never prolong a signal once a shot would miss. */
            if (owner >= 0 && p->hint[0] != owner + 1) {
                for (unsigned lead = 1; lead <= 3; ++lead) {
                    if (reachable(m, i, lead) != owner) { owner = -1; break; }
                }
            }
        }
        for (int age = HINT_TICKS - 1; age > 0; --age)
            p->hint[age] = p->hook == AIM ? p->hint[age - 1] : 0;
        p->hint[0] = owner + 1;
    }
}

static void boost(match_t *m, unsigned id)
{
    m->s.seats[id].power = POWER_HIT;
    /* Interpolated aim ticks refer to the old haul speed. Revoke only the
     * affected predictions before either a local or a network redraw. */
    for (int j = 0; j < SEATS; ++j) {
        seat_t *p = m->s.seats + j;
        for (int k = 0; k < HINT_TICKS; ++k)
            if (p->hint[k] == id + 1) p->hint[k] = 0;
    }
}

static void robot(match_t *m, int id)
{
    snapshot_t *s = &m->s;
    seat_t *p = s->seats + id;
    arm_t *a = m->arms + id;
    static const int accuracy[] = {19, 40, 75};
    static const int timing[] = {8, 35, 76};
    if (p->hook == AIM) {
        /* The rig keeps swinging while a bot reacts. Casual opponents can
         * miss a narrow seam just like a new player, without changing points. */
        if (a->reaction) {
            if (--a->reaction == 0) p->hook = OUT;
            return;
        }
        if (a->think) { --a->think; return; }
        float end = extension_limit(p, a);
        int j = contact(m, id, REST, &end);
        int owner = forecast(m, id, 0, 0);
        if (j < 0 && owner < 0) return;
        int k = owner >= 0 ? s->seats[owner].carried : s->ores[j].kind;
        int chance = accuracy[s->difficulty];
        if (stone(k) && p->gear == ROCK_BOOK) chance += 12;
        else if (!valuable(k)) chance = s->difficulty == 0 ? 13 : 4;
        if (k == O_BIG || k == O_GEM || (owner < 0 && j == s->target)) chance += 18;
        if (owner >= 0 && valuable(k)) chance += 10;
        if ((int)roll(m, 100) < chance) {
            a->reaction = s->difficulty == 0 ? roll(m, 4) :
                          s->difficulty == 1 ? roll(m, 2) : 0;
            if (!a->reaction) p->hook = OUT;
        } else a->think = 3;
    } else if (p->hook == BACK && p->carried && !a->decision) {
        if (p->bombs && p->gear != ROCK_BOOK && stone(p->carried) && p->reel > 10) {
            --p->bombs;
            blast(m, id, p->x, p->y);
        } else if (sweet_spot(p)) {
            a->decision = 1;
            if ((int)roll(m, 100) < timing[s->difficulty]) boost(m, id);
        }
    }
}

static void finish(match_t *m)
{
    snapshot_t *s = &m->s;
    if (s->mode == COOP && earnings(s, -1, 1) >= s->goal) ++s->stars;
    unsigned best = 0;
    for (int i = 0; i < SEATS; ++i)
        if (s->seats[i].round_score > best) best = s->seats[i].round_score;
    for (int i = 0; i < SEATS; ++i) {
        seat_t *p = &s->seats[i];
        if (!active(p)) continue;
        if (p->round_score == best && best) ++p->wins;
        if (s->round < s->rounds && p->status != HUMAN) p->choice = 1 + roll(m, 4);
    }
    s->phase = s->round == s->rounds ? FINAL : BREAK;
    s->timer = s->phase == BREAK ? SHOP_TICKS : 0;
}

static void move_moles(match_t *m)
{
    snapshot_t *s = &m->s;
    for (int j = 0; j < s->ore_count; ++j) {
        ore_t *o = &s->ores[j];
        if (o->kind != O_MOLE && o->kind != O_GEM_MOLE) continue;
        step_mole(m, j);
    }
}

void match_tick(match_t *m)
{
    snapshot_t *s = &m->s;
    if (s->phase == COUNTDOWN) {
        if (!--s->timer) {
            s->phase = PLAY;
            s->timer = s->duration * TICKS_PER_SECOND;
        }
        return;
    }
    if (s->phase == BREAK) {
        if (!--s->timer) {
            ++s->round;
            prepare_round(m);
        }
        return;
    }
    if (s->phase != PLAY && s->phase != HAUL) return;
    ++s->tick;
    if (s->phase == PLAY) {
        move_moles(m);
        if (s->mode == BOUNTY && !--s->target_time) new_bounty(m);
    }
    int busy = 0;
    for (int i = 0; i < SEATS; ++i) {
        seat_t *p = s->seats + i;
        if (!active(p)) continue;
        if (p->age < 255) ++p->age;
        if (p->burst_age < 255) ++p->burst_age;
        if (p->raid_age < 255) ++p->raid_age;
        if (p->combo && s->tick > m->arms[i].combo_until) p->combo = 0;
        if (p->hook == AIM) aim(m, i, s->tick);
        else if (p->hook == BACK) retrieve(m, i);
        busy |= p->carried;
    }
    if (s->phase == HAUL) {
        if (!busy) finish(m);
        return;
    }
    extend(m);
    if (s->tick >= 4 * TICKS_PER_SECOND && s->tick % TICKS_PER_SECOND == 0) {
        int left = 0;
        for (int i = 0; i < s->ore_count; ++i) left += valuable(s->ores[i].kind);
        if (left < participants(s) && s->timer > 4 * TICKS_PER_SECOND) {
            /* Refill a depleted seam. Recycle vacant indices only once full. */
            if (s->ore_count == MAX_ORES) {
                for (int i = 0; i < MAX_ORES; ++i) {
                    if (s->ores[i].kind) continue;
                    int last = --s->ore_count;
                    s->ores[i] = s->ores[last];
                    m->motion[i] = m->motion[last];
                    if (s->target == last) s->target = i;
                    break;
                }
            }
            pocket(m, roll(m, 2) ? O_MID : O_GEM);
            if (s->mode == BOUNTY && s->target == NO_TARGET) new_bounty(m);
        }
    }
    if (!--s->timer) {
        /* Pay for everything actually latched before the bell. */
        s->phase = HAUL;
        for (int i = 0; i < SEATS; ++i)
            if (s->seats[i].hook == OUT) s->seats[i].hook = BACK;
        for (int i = 0; i < SEATS; ++i) s->seats[i].exposed = 0;
    } else {
        for (int i = 0; i < SEATS; ++i)
            if (active(s->seats + i) && s->seats[i].status != HUMAN) robot(m, i);
    }
    update_hints(m);
}

static void configure(match_t *m, unsigned rule)
{
    snapshot_t *s = &m->s;
    ++s->serial;
    switch (rule) {
    case RULE_MODE:
        s->mode = (s->mode + 1) % MODE_COUNT;
        if (s->mode == TEAMS)
            for (int i = 0; i < SEATS; ++i)
                if (!s->seats[i].status) take_seat(s, i, ROBOT);
        break;
    case RULE_ROUNDS: s->rounds = s->rounds == 5 ? 1 : s->rounds + 2; break;
    case RULE_TIME: s->duration = s->duration == 35 ? 55 : s->duration == 55 ? 25 : 35; break;
    case RULE_SKILL: s->difficulty = (s->difficulty + 1) % 3; break;
    case RULE_PAIRS:
        if (s->mode == TEAMS) s->team_mask = s->team_mask == 10 ? 12 : s->team_mask == 12 ? 6 : 10;
        break;
    }
    for (int i = 0; i < SEATS; ++i)
        if (!m->local_players && i != s->host && s->seats[i].status == HUMAN)
            s->seats[i].ready = 0;
}

int match_command(match_t *m, unsigned id, unsigned action, unsigned arg, unsigned seen)
{
    snapshot_t *s = &m->s;
    if (id >= SEATS || s->seats[id].status != HUMAN) return BAD_WIRE;
    seat_t *p = s->seats + id;
    arm_t *a = m->arms + id;
    if ((action == START || action == RETURN_LOBBY || action == CONFIG || action == BOT) &&
        s->host != id) return HOST_ONLY;
    if (action == START && (s->phase == LOBBY || s->phase == FINAL)) return start(m);
    if (action == RETURN_LOBBY && s->phase == FINAL) {
        lobby(m);
        return OK_GAME;
    }
    if (action == CONFIG && s->phase == LOBBY && arg <= RULE_PAIRS) {
        configure(m, arg);
        return OK_GAME;
    }
    if (action == READY_UP && s->phase == LOBBY && id != s->host && arg <= 1) {
        if (seen != s->serial) return RULE_CHANGED;
        p->ready = arg;
        return OK_GAME;
    }
    if (action == BOT && s->phase == LOBBY && arg < SEATS) {
        if (s->seats[arg].status == OPEN_SEAT) take_seat(s, arg, ROBOT);
        else if (s->seats[arg].status == ROBOT) s->seats[arg] = (seat_t){0};
        else return BUSY_ROOM;
        return OK_GAME;
    }
    if (action == TOOL && (s->phase == LOBBY || s->phase == BREAK) &&
        seen == s->round && arg >= STRONG && arg < GEAR_COUNT) {
        p->choice = arg;
        return OK_GAME;
    }
    if (s->phase != PLAY || arg != s->round || seen < a->idle_since ||
        seen > s->tick || s->tick - seen > MAX_DELAY) return BUSY_ROOM;
    if (action == FIRE && p->hook == AIM) {
        aim(m, id, seen);
        p->hook = OUT;
        return OK_GAME;
    }
    if (action == REEL && p->hook == OUT) {
        p->hook = BACK;
        p->combo = 0;
        return OK_GAME;
    }
    if (p->hook != BACK || !p->carried || seen < a->caught_at) return BUSY_ROOM;
    if (action == BOMB && p->bombs) {
        --p->bombs;
        blast(m, id, p->x, p->y);
        return OK_GAME;
    }
    if (action == REEL && !p->power) {
        /* Judge the frame the player saw, not a future frame after a Wi-Fi hop. */
        if ((a->sweet_history >> (s->tick - seen)) & 1) boost(m, id);
        else p->power = POWER_MISS;
        return OK_GAME;
    }
    return BUSY_ROOM;
}

int snapshot_valid(const snapshot_t *s, unsigned len)
{
    if (len < BASE_SIZE || s->version != WIRE_VERSION || s->type != 1 ||
        s->you >= SEATS || s->host >= SEATS || s->phase > HAUL ||
        s->ore_count > MAX_ORES || len != BASE_SIZE + s->ore_count * sizeof(ore_t) ||
        s->bg > 4 || s->stage >= LEVEL_COUNT || s->mode >= MODE_COUNT ||
        (s->rounds != 1 && s->rounds != 3 && s->rounds != 5) ||
        s->round > s->rounds || ((s->phase == LOBBY) != (s->round == 0)) ||
        (s->duration != 25 && s->duration != 35 && s->duration != 55) ||
        s->difficulty > 2 || s->code[4] || s->stars > s->rounds ||
        (s->target != NO_TARGET && s->target >= s->ore_count) ||
        s->seats[s->you].status != HUMAN || s->seats[s->host].status != HUMAN)
        return 0;
    for (int i = 0; i < SEATS; ++i) {
        const seat_t *p = s->seats + i;
        if (s->code[i] < '0' || s->code[i] > '9' || p->status > FINISHED ||
            p->x > 319 || p->y > 239 || p->anchor > 319 || p->hook > BACK ||
            p->carried > ORE_KINDS || p->power > POWER_MISS || p->reel > 100 ||
            p->gear >= GEAR_COUNT || p->choice >= GEAR_COUNT || p->burst_x > 319 ||
            p->burst_y > 239 || p->combo > 5 || p->best_combo > 5 || p->bombs > 3 ||
            p->raid > RAID_LOST || p->exposed > 1 || (p->exposed && (!p->carried || p->hook != BACK)))
            return 0;
        for (int age = 0; age < HINT_TICKS; ++age)
            if (p->hint[age] > SEATS) return 0;
    }
    for (int j = 0; j < s->ore_count; ++j) {
        const ore_t *o = s->ores + j;
        if (o->kind > ORE_KINDS || o->x >= 320 || o->y < 40 || o->y >= 240) return 0;
    }
    return 1;
}
