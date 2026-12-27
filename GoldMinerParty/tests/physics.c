/* SPDX-License-Identifier: GPL-3.0-or-later
 * Deterministic physics tests. No Aster runtime, ports or SD card needed. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/party.c"

static match_t fresh(void)
{
    match_t m;
    match_new(&m, 42, 1234567, 2);
    assert(match_command(&m, 0, START, 0, 0) == 0);
    while (m.s.phase != PLAY) match_tick(&m);
    m.s.ore_count = 0;
    return m;
}

static void both_hooks(void)
{
    match_t m = fresh();
    add_ore(&m, O_GEM, 155, 126, 1);
    for (int i = 0; i < 2; ++i) {
        assert(match_command(&m, i, FIRE, 1, 0) == 0);
        assert(match_command(&m, i, FIRE, 1, 0) != 0);
        float d = __builtin_sqrtf(80 * 80 + 100 * 100);
        m.arms[i].dx = (i ? -80 : 80) / d;
        m.arms[i].dy = 100 / d;
    }
    seat_t *a = &m.s.seats[0], *b = &m.s.seats[1];
    for (int n = 0; n < 25; ++n) match_tick(&m);
    assert((a->carried == O_GEM) != (b->carried == O_GEM));
    assert(!a->score && !b->score && m.s.ores[0].kind == 0);
    for (int n = 0; n < 50; ++n) match_tick(&m);
    assert(a->score + b->score == 600);
    assert(a->catches + b->catches == 1);
    puts("Contested ore has one owner, one payout on landing");
}

static void fair_ties(void)
{
    for (int n = 2; n <= 4; ++n) {
        match_t m = fresh();
        int ids[] = {0, 3, 2, 1}, wins[SEATS] = {0};
        memset(m.s.seats, 0, sizeof m.s.seats);
        for (int trial = 0; trial <= 120; ++trial) {
            m.s.ore_count = 0;
            add_ore(&m, O_GEM, 155, 126, 1);
            ++m.s.tick;
            for (int j = 0; j < n; ++j) {
                int i = ids[j];
                take_seat(&m.s, i, HUMAN);
                m.s.seats[i].anchor = 160;
                m.s.seats[i].hook = OUT;
                m.arms[i] = (arm_t){.dy = 1, .length = 91};
            }
            if (trial == 120) m.arms[3].length = 93;
            extend(&m);
            int winner = -1;
            for (int i = 0; i < SEATS; ++i) if (m.s.seats[i].carried) {
                assert(winner == -1);
                winner = i;
            }
            assert(winner != -1);
            if (trial < 120) ++wins[winner];
            else assert(winner == 3);
        }
        for (int i = 0; i < n; ++i) assert(wins[ids[i]] == 120 / n);
    }
    puts("Sparse and full rooms: fair 2/3/4-way ties, earlier contact wins");
}

static void layouts(void)
{
    for (int i = 1; i < LEVEL_COUNT; ++i) for (int mirror = 0; mirror < 2; ++mirror) {
        match_t m;
        match_new(&m, 1234, mirror ? 1 : 2, 2);
        take_seat(&m.s, 2, ROBOT);
        take_seat(&m.s, 3, ROBOT);
        m.s.round = 1;
        m.maps[0] = i;
        install_map(&m);
        snapshot_t *s = &m.s;
        assert(s->ore_count >= levels[i].n);
        for (int a = 0; a < s->ore_count; ++a) {
            ore_t o = s->ores[a];
            int w = ore_width[o.kind], h = ore_height[o.kind];
            assert(o.x >= 2 && o.y >= 60 && o.x + w <= 318 && o.y + h <= 238);
            assert(o.y + h <= 204 || (o.x >= 53 && o.x + w <= 267));
            for (int b = 0; b < a; ++b) {
                ore_t other = s->ores[b];
                assert(o.x + w <= other.x || other.x + ore_width[other.kind] <= o.x ||
                       o.y + h <= other.y || other.y + ore_height[other.kind] <= o.y);
            }
        }
    }
    puts("All 30 stages and mirrors: seed count preserved, no overlapping objects or controls");
}

static void reel_and_blast(void)
{
    match_t m = fresh();
    seat_t *p = m.s.seats;
    add_ore(&m, O_BIG, 64, 180, 1);
    assert(match_command(&m, 0, FIRE, 1, 0) == OK_GAME);
    for (int t = 0; t < 100 && !sweet_spot(p); ++t) match_tick(&m);
    assert(sweet_spot(p));
    unsigned seen = m.s.tick;
    for (int t = 0; t < 7; ++t) match_tick(&m);
    assert(!match_command(&m, 0, REEL, 1, seen));
    assert(p->power == POWER_HIT && match_command(&m, 0, REEL, 1, seen) != OK_GAME);
    while (p->hook != AIM) match_tick(&m);
    assert(p->score == 625 && p->combo == 1);
    assert(match_command(&m, 0, FIRE, 1, 0) == BUSY_ROOM);
    assert(match_command(&m, 0, FIRE, 1, m.s.tick + 1) == BUSY_ROOM);
    assert(match_command(&m, 0, FIRE, 2, m.s.tick) == BUSY_ROOM);
    assert(!match_command(&m, 0, FIRE, 1, m.s.tick));
    assert(!match_command(&m, 0, REEL, 1, m.s.tick));
    assert(!p->combo && p->hook == BACK);
    match_tick(&m);
    assert(p->hook == AIM);
    assert(match_command(&m, 0, BOMB, 1, m.s.tick) != 0 && p->bombs == 1);
    m.s.ore_count = 0;
    add_ore(&m, O_ROCK, 70, 100, 1);
    add_ore(&m, O_TNT, 104, 94, 1);
    add_ore(&m, O_TNT, 148, 94, 1);
    add_ore(&m, O_GEM, 189, 106, 1);
    add_ore(&m, O_BIG, 259, 148, 1);
    m.arms[0].dx = 0;
    m.arms[0].dy = 1;
    latch(&m, 0, 0, 80);
    assert(!match_command(&m, 0, BOMB, 1, m.s.tick));
    assert(p->bombs == 0 && p->burst_age == 0 && p->carried == 0 && !p->power);
    assert(!m.s.ores[1].kind && !m.s.ores[2].kind && !m.s.ores[3].kind);
    assert(m.s.ores[4].kind == O_BIG && p->score == 925);
    assert(match_command(&m, 0, BOMB, 1, m.s.tick) == BUSY_ROOM);
    puts("Timed pull, stale commands, retract, limited charges and chained explosives");
}

static void bonuses_and_bell(void)
{
    match_t m = fresh();
    snapshot_t *s = &m.s;
    seat_t *p = s->seats;
    s->mode = BOUNTY;
    add_ore(&m, O_GEM, 75, 222, 1);
    add_ore(&m, O_MID, 235, 138, 1);
    s->target = 0;
    s->target_time = 11;
    s->timer = 1;
    p->gear = POLISH;
    latch(&m, 0, 0, 190);
    assert(s->target == 1);
    match_tick(&m);
    assert(s->phase == HAUL && p->carried && p->score == 0);
    assert(match_command(&m, 1, FIRE, 1, s->tick) == BUSY_ROOM);
    for (int t = 0; t < 19; ++t) match_tick(&m);
    assert(s->phase == BREAK && p->score == 1500 && p->wins == 1);
    assert(match_command(&m, 1, TOOL, ROCK_BOOK, 0) != OK_GAME);
    assert(match_command(&m, 1, TOOL, ROCK_BOOK, 1) == OK_GAME);
    assert(match_command(&m, 0, TOOL, POWDER, 1) == OK_GAME);
    while (s->phase != PLAY) match_tick(&m);
    assert(s->round == 2 && p->bombs == 3 && p->score == 1500 && !p->round_score);
    assert(s->seats[1].gear == ROCK_BOOK);
    assert(p->anchor == 80 && s->seats[1].anchor == 240);
    m.arms[1].value = 100;
    s->seats[1].carried = O_BOULDER;
    deliver(&m, 1);
    assert(s->seats[1].points == 600);
    s->mode = COOP;
    s->seats[1].round_score = s->goal;
    finish(&m);
    assert(s->stars == 1);
    puts("Bounty, final haul, 2P loadouts, local positions and shared quota");
}

static void advance_by(match_t *m, unsigned n)
{
    while (n--) match_tick(m);
}

static void raid_match(void)
{
    /* Reproducible, unmodified mine. The second shot is well after P1 latches. */
    match_t m;
    match_new(&m, 42, 15, 2);
    assert(!match_command(&m, 0, START, 0, 0));
    advance_by(&m, COUNTDOWN_TICKS + 55);
    assert(!match_command(&m, 0, FIRE, 1, 55));
    advance_by(&m, 103 - 55);
    seat_t *p = &m.s.seats[0], *q = &m.s.seats[1];
    assert(p->carried == O_BIG && !p->score && !q->carried);
    /* The very first return step and every step that follows must shorten
     * the line, without changing the established weight/gear speed. */
    for (int i = 0; i < 20; ++i) {
        float before = m.arms[0].length;
        float speed = haul_speed(&m, 0);
        match_tick(&m);
        assert(speed > 0 && m.arms[0].length == before - speed);
        assert(p->carried == O_BIG && p->exposed && p->power == POWER_WAIT);
    }
    assert(p->reel > 0);
    advance_by(&m, 185 - m.s.tick);
    for (int lag = 0; lag < HINT_TICKS; ++lag)
        assert(raid_target(&m.s, 1, m.s.tick - lag) == 0);
    assert(raid_target(&m.s, 1, m.s.tick - 3) == -1);
    assert(raid_target(&m.s, 1, m.s.tick + 1) == -1);
    assert(p->exposed && !match_command(&m, 1, FIRE, 1, 185));
    advance_by(&m, 10);
    assert(raid_target(&m.s, 1, m.s.tick) < 0);
    assert(p->raid == RAID_LOST && q->raid == RAID_WON);
    assert(!p->carried && p->hook == BACK && q->carried == O_BIG && q->steals == 1);
    assert(!p->score && !q->score && !p->catches && !q->catches);
    assert(match_command(&m, 0, BOMB, 1, 195) == BUSY_ROOM);
    float transferred = m.arms[1].length;
    match_tick(&m);
    assert(m.arms[1].length < transferred);
    advance_by(&m, RAID_SHIELD - 2);
    assert(!q->exposed);
    match_tick(&m);
    assert(q->exposed);
    advance_by(&m, 170);
    assert(!p->score && !p->catches && q->score == 500 && q->catches == 1);
    puts("Real map: immediate haul, red claw, one steal and one payout of 500");
}

static match_t raid_fixture(int mode)
{
    match_t m = fresh();
    m.s.mode = mode;
    m.s.target_time = 175;
    float d = __builtin_sqrtf(80 * 80 + 100 * 100);
    m.arms[0].dx = 80 / d;
    m.arms[0].dy = 100 / d;
    attach(&m, 0, d, O_BAG, mode == BOUNTY, 12, 350, 1);
    m.arms[1].dx = -80 / d;
    m.arms[1].dy = 100 / d;
    m.arms[1].length = 110;
    m.s.seats[1].hook = OUT;
    return m;
}

static void raid_limits(void)
{
    match_t m = raid_fixture(COOP);
    advance_by(&m, 12);
    assert(m.s.seats[0].carried && !m.s.seats[1].steals && !m.s.seats[0].exposed);
    m = raid_fixture(TEAMS);
    m.s.team_mask = 12;
    advance_by(&m, 12);
    assert(m.s.seats[0].carried && !m.s.seats[1].steals);
    m = raid_fixture(TEAMS);
    m.s.team_mask = 10;
    advance_by(&m, 12);
    assert(!m.s.seats[0].carried && m.s.seats[1].steals == 1);
    m = raid_fixture(RACE);
    m.arms[1].dx = -.963f;
    m.arms[1].dy = .2695f;
    advance_by(&m, 12);
    assert(m.s.seats[0].carried && !m.s.seats[1].steals); /* only crossed the rope */
    m = raid_fixture(RACE);
    m.arms[1].length = 50;
    add_ore(&m, O_ROCK, 188, 72, 1);
    advance_by(&m, 6);
    assert(m.s.seats[1].carried == O_ROCK && m.s.seats[0].carried == O_BAG);
    m = raid_fixture(RACE);
    m.s.seats[1].anchor = 80;
    m.arms[0].dx = m.arms[1].dx = 0;
    m.arms[0].dy = m.arms[1].dy = 1;
    m.arms[0].length = 34;
    m.arms[1].length = 28;
    match_tick(&m);
    assert(!m.s.seats[0].exposed && !m.s.seats[1].carried);
    m = raid_fixture(RACE);
    assert(match_command(&m, 0, BOMB, 1, 0) == OK_GAME);
    advance_by(&m, 10);
    assert(!m.s.seats[1].steals && !m.s.seats[0].carried);
    m = raid_fixture(BOUNTY);
    m.s.seats[0].power = POWER_HIT;
    advance_by(&m, 3);
    assert(m.s.seats[1].lode && m.arms[1].value == 350 && m.arms[1].mass == 12);
    assert(m.s.seats[1].power == POWER_WAIT && m.s.seats[1].reel < 10);
    m.s.timer = 1;
    advance_by(&m, 30);
    assert(m.s.phase == BREAK && m.s.seats[0].score == 0 && m.s.seats[1].score == 850);
    /* Two attackers on the same step cannot fork the load. */
    m = raid_fixture(RACE);
    m.s.seats[2] = m.s.seats[1];
    m.arms[2] = m.arms[1];
    advance_by(&m, 6);
    assert(m.s.seats[1].steals + m.s.seats[2].steals == 1);
    assert(!!m.s.seats[1].carried + !!m.s.seats[2].carried == 1);
    advance_by(&m, 90);
    assert(earnings(&m.s, -1, 0) == 350);
    puts("Friendly protection, ropes, terrain, safe zone, bombs, single transfer and original bounty");
}

static void hint_limits(void)
{
    match_t m = fresh();
    m.s.tick = 80;
    m.s.seats[1].anchor = 100;
    m.arms[0].dx = m.arms[1].dx = 0;
    m.arms[0].dy = m.arms[1].dy = 1;
    attach(&m, 0, 150, O_BIG, 0, 14, 500, 1);
    ++m.s.tick;
    move_load(&m, 0);
    /* A 20px offset misses the original 19.25px radius. */
    assert(forecast(&m, 1, 0, 0) == 0);
    match_t held = m;
    add_ore(&m, O_ROCK, 89, 72, 1);
    assert(forecast(&m, 1, 0, 0) == -1);
    m = held;
    add_ore(&m, O_MOLE, 75, 112, 1);
    /* At tick 85 the mole pauses outside this ray. If still running it
     * crosses at the same time as the extending hook. */
    assert(forecast(&m, 1, 0, 0) == 0);
    m.s.tick = 21;
    m.arms[0].caught_at = 20;
    m.arms[0].shield_until = 21;
    assert(forecast(&m, 1, 0, 0) == -1);
    m.s.seats[1].hook = OUT;
    advance_by(&m, 16);
    assert(m.s.seats[1].carried == O_MOLE && !m.s.seats[1].steals);
    m = held;
    m.s.mode = COOP;
    assert(forecast(&m, 1, 0, 0) == -1);
    m.s.mode = TEAMS;
    m.s.team_mask = 12;
    assert(forecast(&m, 1, 0, 0) == -1);
    m = held;
    m.s.timer = 10;
    assert(forecast(&m, 1, 0, 0) == -1);
    m = held;
    m.s.seats[1].anchor = 117;
    assert(forecast(&m, 1, 0, 0) == -1);
    m = held;
    m.s.seats[1].hook = OUT;
    advance_by(&m, 24);
    assert(m.s.seats[1].carried == O_BIG && m.s.seats[1].steals == 1);
    puts("Wider reach, obstacles, moving mole, allies, clock and interception match the prediction");
}

static void wire_bounds(void)
{
    match_t m = fresh();
    add_ore(&m, O_GOLD, 45, 80, 1);
    snapshot_t s = m.s;
    assert(snapshot_valid(&s, BASE_SIZE + 4));
    for (unsigned i = 0; i < sizeof(s) + 2; ++i)
        if (i != BASE_SIZE + 4) assert(!snapshot_valid(&s, i));
    s.ores[0].kind = 255;
    assert(!snapshot_valid(&s, BASE_SIZE + 4));
    s = m.s;
    s.seats[1].choice = 5;
    assert(!snapshot_valid(&s, BASE_SIZE + 4));
    s = m.s;
    s.host = 4;
    assert(!snapshot_valid(&s, BASE_SIZE + 4));
    s = m.s;
    s.code[4] = '1';
    assert(!snapshot_valid(&s, BASE_SIZE + 4));
    s = m.s;
    s.seats[0].hint[2] = SEATS + 1;
    assert(!snapshot_valid(&s, BASE_SIZE + 4));
    s = m.s;
    s.seats[0].exposed = 1;
    assert(!snapshot_valid(&s, BASE_SIZE + 4));
    puts("Wire bounds, enum checks and room code termination");
}

static void seed_sweep(void)
{
    unsigned maps[LEVEL_COUNT] = {0}, high = 0, quotas[3] = {0}, totals[3] = {0};
    unsigned bot_scores[3] = {0}, games[3] = {0};
    for (unsigned seed = 1; seed <= 360; ++seed) {
        match_t m;
        match_new(&m, seed, seed * 27644437u, 1);
        snapshot_t *s = &m.s;
        s->mode = seed % MODE_COUNT;
        s->rounds = (unsigned[]){1, 3, 5}[seed / 4 % 3];
        s->duration = (unsigned[]){25, 35, 55}[seed / 12 % 3];
        int n = s->mode == TEAMS ? 4 : 2 + (seed / 7) % 3;
        for (int i = 2; i < n; ++i) assert(!match_command(&m, 0, BOT, i, 0));
        int level = s->difficulty = (seed / 36) % 3;
        assert(!match_command(&m, 0, START, 0, 0));
        s->seats[0].status = ROBOT;
        int steps = 0, round = 0;
        while (s->phase != FINAL) {
            assert(steps++ < 9000);
            if (s->round != round) {
                round = s->round;
                ++maps[s->stage];
                for (int i = 0; i < round - 1; ++i) assert(s->stage != m.maps[i]);
            }
            match_tick(&m);
            assert(s->ore_count <= MAX_ORES);
            if (s->target != NO_TARGET)
                assert(s->target < s->ore_count && valuable(s->ores[s->target].kind));
            for (int i = 0; i < n; ++i) {
                const seat_t *p = &s->seats[i];
                assert(p->x < 320 && p->y < 240 && p->anchor > 25 && p->anchor < 295);
                assert(!p->carried || p->hook == BACK);
                assert(p->score >= p->round_score && p->combo <= 5 && p->power <= POWER_MISS);
                assert(p->bombs <= 3 && p->reel <= 100);
                if (p->score > high) high = p->score;
            }
        }
        assert(s->round == s->rounds && earnings(s, -1, 0) > 0);
        if (s->mode == COOP) {
            quotas[level] += s->stars;
            totals[level] += s->rounds;
        }
        bot_scores[level] += earnings(s, -1, 0);
        games[level] += n * s->rounds;
    }
    for (int i = 1; i < LEVEL_COUNT; ++i) assert(maps[i]);
    printf("360 complete matches / 30 maps, max score %u\n", high);
    for (int i = 0; i < 3; ++i)
        printf("AI %d mean %u per player-round, coop %u/%u shifts\n", i,
               bot_scores[i]/games[i], quotas[i], totals[i]);
}

int main(void)
{
    both_hooks();
    fair_ties();
    layouts();
    reel_and_blast();
    bonuses_and_bell();
    raid_match();
    raid_limits();
    hint_limits();
    wire_bounds();
    seed_sweep();
    return 0;
}
