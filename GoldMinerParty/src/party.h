/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef GOLD_PARTY_H
#define GOLD_PARTY_H
#include <stddef.h>
#include <stdint.h>

enum { SEATS = 4, MAX_ORES = 36, ORE_KINDS = 14, TICKS_PER_SECOND = 25,
       TICK_MS = 40, ANCHOR_Y = 30, PLATFORM_Y = 40, WIRE_VERSION = 5,
       HINT_TICKS = 3,
       COUNTDOWN_TICKS = 75, SHOP_TICKS = 275, RUSH_TICKS = 200, NO_TARGET = 255 };
enum { LOBBY, COUNTDOWN, PLAY, BREAK, FINAL, HAUL };
enum { AIM, OUT, BACK };
enum { OPEN_SEAT, HUMAN, ROBOT, RELIEF, FINISHED };
enum { RACE, COOP, TEAMS, BOUNTY, MODE_COUNT };
enum { NONE_EQUIPPED, STRONG, ROCK_BOOK, POLISH, POWDER, GEAR_COUNT };
enum { POWER_WAIT, POWER_HIT, POWER_MISS };
enum { NO_RAID, RAID_WON, RAID_LOST };
enum { CREATE = 1, JOIN, START, FIRE, RETURN_LOBBY, CONFIG, READY_UP, BOT, TOOL,
       REEL, BOMB, REJOIN };
enum { RULE_MODE, RULE_ROUNDS, RULE_TIME, RULE_SKILL, RULE_PAIRS };
enum { OK_GAME, BAD_WIRE, NO_ROOM, FULL_ROOM, BUSY_ROOM, HOST_ONLY, NEED_TWO,
       TOO_MANY, NOT_READY, NEED_FOUR, SEAT_LOST, RULE_CHANGED };
enum { O_SMALL = 1, O_GOLD, O_MID, O_BIG, O_PEBBLE, O_ROCK, O_BOULDER, O_GEM,
       O_BAG, O_MOLE, O_GEM_MOLE, O_SKULL, O_BONE, O_TNT };

/* Public state contains no pointers, RNG, hidden loot or private inputs. Both
 * producers are wasm32 little endian. The C client validates every packet. */
typedef struct {
    uint32_t score, round_score;
    uint16_t anchor, x, points, burst_x, catches;
    uint8_t status, y, hook, carried, age, combo, bombs, gear, choice, ready;
    uint8_t power, reel, burst_age, burst_y, best_combo, lode, wins, exposed;
    uint16_t steals;
    uint8_t raid, raid_age;
    uint8_t reserved; /* keep the v5 hint offsets unchanged */
    uint8_t hint[HINT_TICKS]; /* latest first, zero or target seat + 1 */
} seat_t;

typedef struct {
    uint16_t x;
    uint8_t y, kind;  /* zero is a vacant position, stable IDs for interpolation */
} ore_t;

typedef struct {
    uint8_t version, type, you, host, phase, round;
    char code[5];
    uint8_t interrupted;
    uint16_t timer, tick;
    uint8_t mode, rounds, duration, difficulty;
    uint8_t bg, stage, ore_count, target, target_time, stars, turn, team_mask;
    uint16_t goal, serial;
    seat_t seats[SEATS];
    ore_t ores[MAX_ORES];
} snapshot_t;

enum { BASE_SIZE = offsetof(snapshot_t, ores), TICKET_SIZE = 8 };
_Static_assert(sizeof(ore_t) == 4 && sizeof(seat_t) == 44, "party wire record");
_Static_assert(offsetof(seat_t, status) == 18 && offsetof(snapshot_t, seats) == 32,
               "party wire offsets");
_Static_assert(sizeof(snapshot_t) == 352 && BASE_SIZE == 208, "party wire bounds");

static inline int active(const seat_t *p)
{
    return p->status == HUMAN || p->status == ROBOT || p->status == RELIEF;
}

static inline int participants(const snapshot_t *s)
{
    int n = 0;
    for (int i = 0; i < SEATS; ++i) n += active(&s->seats[i]);
    return n;
}

static inline unsigned team(const snapshot_t *s, unsigned i)
{
    return (s->team_mask >> i) & 1u;
}

static inline int rivals(const snapshot_t *s, unsigned i, unsigned j)
{
    return i != j && s->mode != COOP &&
           (s->mode != TEAMS || team(s, i) != team(s, j));
}

static inline unsigned earnings(const snapshot_t *s, int side, int current_round)
{
    unsigned total = 0;
    for (int i = 0; i < SEATS; ++i)
        if (side < 0 || (int)team(s, i) == side)
            total += current_round ? s->seats[i].round_score : s->seats[i].score;
    return total;
}

static inline int is_match(int phase)
{
    return phase == COUNTDOWN || phase == PLAY || phase == HAUL;
}

static inline int sweet_spot(const seat_t *p)
{
    return p->hook == BACK && p->carried && p->power == POWER_WAIT &&
           p->reel >= 32 && p->reel <= 72;
}

/* Private simulation, shared by the embedded app and the standalone WS host. */
typedef struct {
    float dx, dy, length, grabbed, previous_length;
    uint16_t idle_since, caught_at, combo_until, value, sweet_history, shield_until;
    uint8_t mass, decision, think, reaction;
} arm_t;

typedef struct {
    snapshot_t s;
    arm_t arms[SEATS];
    int8_t motion[MAX_ORES];
    uint32_t rng;
    uint8_t maps[5], local_players;
} match_t;

extern const uint8_t ore_width[ORE_KINDS + 1], ore_height[ORE_KINDS + 1];
void match_new(match_t *m, unsigned code, uint32_t seed, unsigned local_players);
int match_join(match_t *m);
void match_leave(match_t *m, unsigned id);
int match_rejoin(match_t *m, unsigned id);
int match_command(match_t *m, unsigned id, unsigned action, unsigned arg, unsigned seen);
void match_tick(match_t *m);
void aim_direction(unsigned tick, unsigned round, unsigned anchor, unsigned mode, float *x, float *y);
int raid_target(const snapshot_t *s, int id, unsigned tick);
int can_start(const snapshot_t *s);
int snapshot_valid(const snapshot_t *s, unsigned len);
#endif
