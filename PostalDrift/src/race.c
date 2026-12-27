#include "road.h"

Race r;
static const float lanes[] = {-.57f, 0, .57f, -.46f, .46f, 0};
static const char *const ambushes[6] = {"贺浪  /  追着浪花来！", "阿橘  /  当心橘子！",
                                        "严松  /  看准木桩。",   "苏闪  /  该切歌啦！",
                                        "叶冬  /  前方有冰！",   "乔岚  /  小心横风。"};

static void add(int kind, int z, float x, int skin, float speed) {
    if (r.n >= ITEMS) return;
    r.item[r.n] =
        (Prop){.kind = kind, .z = z, .x = x, .origin = x, .skin = skin, .speed = speed, .id = r.n};
    ++r.n;
}
static void layout(void) {
    const Order *def = orders + r.id;
    int n = 0;
    bool short_run = v.mode == MARATHON || v.mode == CRUISE;
    for (const char *p = def->route; *p; p += 2) {
        if (*p == '|') {
            if (short_run) break;
            r.stage_end[r.segments++] = n;
            ++p;
        }
        int d = 24 * (*p - '0'), t = p[1];
        float k = t == 'l' ? -.70f : t == 'r' ? .70f : t == 'L' ? -1.08f : t == 'R' ? 1.08f : 0;
        int terrain = t == 'c' ? COAST : t == 't' ? TUNNEL : t == 'b' ? BRIDGE : t == 'f' ? FORK : OPEN;
        r.arc[r.count++] = (Section){n, n + d, k, terrain};
        n += d;
    }
    r.stage_end[r.segments++] = n;
    r.end = n;
    // Front-load a small launch allowance. The rest must be earned by
    // reaching each checkpoint. Spare time carries to the next sector.
    int lead = r.id == 0 ? 420 : r.difficulty == EASY ? 455 : 180;
    FOR (j, r.segments) r.grant[j] = lead + (r.limit - lead) * r.stage_end[j] / n;
    int spots = (n - 108) / (short_run ? 86 : 93 - (def->rating * 2));
    int goal = def->goal;
    int feature = r.task == FLAGS     ? GATE
                  : r.task == AIR     ? RAMP
                  : r.task == LETTERS ? ENVELOPE
                  : r.task == SPRINT  ? CLOCKBOX
                                      : -1;
    int special = feature == CLOCKBOX   ? max(4, n / 185)
                  : feature == ENVELOPE ? goal + 8
                                        : goal + 5 + (r.difficulty == EASY ? 2 : 0);
    if (feature >= 0) spots = max(spots, special);
    int salt = (r.id * 193 + 42) + (v.mode == MARATHON ? v.relay * 31 : 0);
    // Countable objectives are spread evenly across the road. A hazard is
    // never assigned to the same station as the required gate or jump.
    int serial = 0;
    for (int i = 0; i < spots; i++) {
        int z = 84 + i * (n - 145) / (spots - 1);
        FOR (j, r.segments - 1) {
            int gap = z - r.stage_end[j];
            if (mag(gap) < 36) z = r.stage_end[j] + (gap < 0 ? -36 : 36);
        }
        unsigned h = noise(salt + i * 313u);
        int lane = (int)(h % 6);
        int type = COIN;
        if (feature != -1 && (i + 1) * special / spots != i * special / spots) {
            type = feature;
            lane = (serial * 5 + r.region + 1) % 6;
            serial++;
        } else if ((i % 9) == 3)
            type = JET;
        else if (i % 10 == 5 && r.task != AIR)
            type = RAMP;
        else if ((i % 3 == 2 && r.task != LETTERS) || (r.id == 0 && i % 4 == 0))
            type = ENVELOPE;
        if (r.id == 0 && r.task != SPRINT && i < 3) {
            lane = 1;
            type = i == 2 ? JET : ENVELOPE;
        }
        if (r.task == VS && i % 5 == 2) type = JET;
        if (r.task == VS && i % 6 == 4) type = ENVELOPE;
        float x = lanes[lane];
        if (type == GATE || type == RAMP || type == CLOCKBOX) x *= .84f;
        if (type == COIN) {
            for (int j = -1; j <= 1; j++) add(COIN, z + j * 11, x, 0, 0);
        } else {
            add(type, z, x, 0, 0);
            if (type == ENVELOPE || type == RAMP) add(COIN, z - 15, x, 0, 0);
        }
        if ((!r.id && i < 6) || type == GATE || type == RAMP || type == CLOCKBOX || i < 1) continue;
        if (i % 4 == 1 || (int)(h % 12) < def->rating + 1 + r.hard) {
            float pos = x < 0 ? .56f : x > 0 ? -.56f : (h & 1 ? .57f : -.57f);
            add((i + r.id) % 3 == 1 ? BLOCK : HAZARD, z, pos, (h >> 12) % 7, 0);
        }
    }
    FOR (i, r.count)
        if (r.arc[i].type == FORK) {
            int begin = r.arc[i].begin, end = r.arc[i].end;
            FOR (j, r.n)
                if (r.item[j].z >= begin - 6 && r.item[j].z <= end + 6) {
                    Prop *p = r.item + j;
                    if (p->kind == HAZARD || p->kind == BLOCK)
                        p->used = 1;
                    else if (absf(p->x) < .35f)
                        p->x = p->origin = .52f;
                }
            for (int k = begin + 16; k < end; k += 24) add(BLOCK, k, 0, 1, 0);
            add(JET, begin + 20, -.53f, 0, 0);
            add(ENVELOPE, end - 26, .53f, 0, 0);
        }
    int traffic = short_run ? max(2, def->traffic / 3) : def->traffic;
    if (v.mode == MARATHON)
        traffic += min(v.relay + 1, 6);
    else if (!short_run && r.hard)
        traffic += 4;
    else if (!short_run && r.difficulty == EASY && r.task != PASS && r.task != TRAIL)
        traffic = traffic * 2 / 3;
    // Place each car by intended meeting point. Run it from just beyond the
    // visible road rather than letting the last half of the convoy despawn
    // when a player has crashed early. Neighbouring pairs leave a clear lane.
    int last_lane = -1;
    FOR (i, traffic) {
        unsigned h = noise(117u * i + (unsigned)salt + 604u);
        int lane = (h >> 15) % 3;
        if (lane == last_lane) lane = (lane + 1 + (int)(h % 2)) % 3;
        last_lane = lane;
        bool tow = r.task == TRAIL;
        int speed = tow ? 24 + (int)(h % 6) : 17 + (int)(h % 10);
        int ahead = r.id == 0 ? 680 : 270;
        int meeting = ahead + (n - ahead - 168) * (i + 1) / (traffic + 1);
        if (i % 5 == 2 && r.id > 1) meeting -= 57;
        float x = lanes[lane];
        if (r.arc[section_at(meeting)].type == FORK && lane == 1) x = (i & 1) ? -.56f : .56f;
        int z = max(114, meeting - 176 * speed / (53 - speed));
        int idx = r.n;
        add(VAN, z, x, h % 7, speed);
        if (r.n == idx) break;
        if (!tow && r.id > 0 && i % 4 == 2 && r.arc[section_at(meeting)].type != FORK) {
            r.item[idx].change = (absf(x) > .2f ? -x : ((h & 1) ? .54f : -.54f));
        }
    }
    if (r.task == VS) {
        // The opponent's signature attacks are laid on the road so their
        // warnings, collisions and visual telegraphs share the same clock.
        for (int i = 1; i <= 3; i++) {
            int z = (r.end * i) / 4;
            Section a = r.arc[section_at(z)];
            if (a.type == FORK) z = a.end + 24;
            add(HAZARD, z, (i & 1) ? .41f : -.41f, 10 + i, 0);
        }
    }
}

int section_at(float z) {
    int i = clamp(r.bend, 0, r.count - 1);
    while (i > 0 && z < r.arc[i].begin) --i;
    while (i < r.count - 1 && z >= r.arc[i].end) ++i;
    return i;
}
float curvature(float z) {
    Section *a = r.arc + section_at(z);
    float fade = limit(low(z - a->begin, a->end - z) / 15, 0, 1);
    return a->k * fade * (2 - fade);
}
static void dec(int *t) {
    if (*t > 0) (*t)--;
}
static void boost(int ticks) {
    r.boost = max(r.boost, ticks);
    if (ticks > 30) {
        // A short impulse is visible on release, even if two boosts overlap.
        r.surge = 1.f;
        if (!r.brake) r.speed = low(r.speed + 7.f, 82.f);
        play_fx(FX_BOOST, 60000 + min(26000, r.combo * 820), 28800);
    }
}
static void chain(int score) {
    r.combo++;
    r.combo_t = 175;
    r.best_combo = max(r.best_combo, r.combo);
    r.points += score * (min(10, r.combo) + 3) / 4;
}
static void charge(int amount) {
    if (r.difficulty != EASY) amount = (amount * 3 + 3) / 5;
    if (r.skill && r.car != 4) amount = (amount + 2) / 3;
    r.energy = min(100, r.energy + amount + (r.tune[2] * amount + 5) / 10);
}
void shout(const char *s, Ink c) {
    r.ticker = 56;
    r.shout_color = c;
    format(r.shout, "%s", s);
}
void intercom(const char *s) {
    r.announcement = 105;
    format(r.call, "%s", s);
}
void race_init(int id, int car) {
    const Order *q = orders + id;
    r = (Race){.id = id,
               .region = zone_of(id),
               .car = car,
               .paint = save.paint[car],
               .task = q->task,
               .goal = q->goal,
               .ready = 144,
               .energy = 36,
               .difficulty = save.slows,
               .rival = zone_of(id) + 1,
               .limit = race_limit(id),
               .gold = race_gold(id),
               .foe_z = 6,
               .foe_x = .48f};
    FOR (i, 3) r.tune[i] = save.gear[i];
    r.equipped = save.equipped;
    if (v.mode == MARATHON) {
        r.task = SPRINT;
        r.limit = v.relay_bonus;
        r.ready = 105;
    }
    if (v.mode == CRUISE) {
        r.paint = v.paint;
        r.ready = 64;
        r.energy = 100;
        r.task = CLOCK;
        r.limit = 99999;
    }
    clip_begin();
    if (r.task == VS) r.energy = 58;
    if (r.equipped == 1) r.energy = min(100, r.energy + 36);
    if (r.equipped == 3) r.guard = 1;
    if (v.mode == MARATHON) {
        r.guard += v.relay_pick[1];
        r.tune[0] += v.relay_pick[5];
        if (v.relay_pick[2]) r.energy = min(100, r.energy + v.relay_pick[2] * 32);
    }
    r.hard = r.difficulty == HARD;
    layout();
    world_load(r.region);
    car_load(car, 0);
    if (r.task == VS) rival_load(r.rival);
    r.bend = 0;
}
int task_value(Task t) {
    switch (t) {
        case LETTERS:
            return r.post;
        case CORNERS:
            return r.bends;
        case CARE:
        case PATROL:
            return r.hurt;
        case FLAGS:
            return r.gates;
        case AIR:
            return r.jumps;
        case PASS:
            return r.passes;
        case TRAIL:
            return r.tows / 60;
        case VS:
            if (r.foe_move > 0 && r.foe_move < r.t) return 0;
            // The finish occupies a fraction of the last physics tick.
            // Compare time past the stripe, not distance beyond it.
            if (r.z >= r.end && r.foe_z >= r.end)
                return (r.z - r.end) * r.foe_speed >= (r.foe_z - r.end) * r.speed;
            return r.z >= r.foe_z;
        case SPRINT:
            return r.clocks;
        default:
            return r.centis;
    }
}
int race_time(void) {
    return (r.segments > 1 ? r.grant[r.sector] : r.limit) + r.clock_gain - r.centis;
}
static bool primary_ok(void) {
    if (race_time() < 0) return false;
    if (r.task == CLOCK || r.task == SPRINT) return true;
    int n = task_value(r.task);
    if (r.task == VS) return n != 0;
    if (r.task == CARE || r.task == PATROL) return n <= r.goal;
    return n >= r.goal;
}
int target_full(void) {
    return extra_goal(r.id);
}
int target_value(void) {
    if (r.task == CLOCK || r.task == PATROL) return r.bends;
    if (r.task == VS) return r.hurt;
    return task_value(r.task);
}
int pass_count(void) {
    return (r.task == VS || r.task == CARE) ? target_value() == 0 : target_value() >= target_full();
}
static void collide(int side) {
    if (r.air || r.hit || r.grace) return;
    if (r.shield || r.guard) {
        if (!r.shield) r.guard--;
        r.grace = 22;
        if (r.car == 3 && r.skill) {
            boost(80);
            shout("铁壁反冲", MINT);
        } else if (r.car == 4 && r.skill) {
            charge(20);
            shout("相移穿越", PINK);
        } else
            shout("护盾格挡", MINT);
        sparks(player_center(), player_height(), MINT, 10, 1);
        play_fx(FX_NEAR, 59800, 31000);
        return;
    }
    r.hurt++;
    r.combo = r.combo_t = r.boost = r.charge = 0;
    r.drift = 0;
    r.surge = 0;
    r.heat = max(0, r.heat - 185);
    r.speed = high(10, r.speed * (r.equipped == 5 ? .75f : r.difficulty == EASY ? .60f : .46f));
    r.vx = side * .64f;
    r.hit = 30;
    r.grace = 63;
    play_fx(FX_CRASH, 63000, 34400);
    sparks(player_center(), player_height(), SUN, 14, 1);
    shout(r.task == CARE || r.task == PATROL ? "货物受损" : "擦撞减速", CORAL);
}
static void use_skill(void) {
    if (r.skill || r.energy < 100) return;
    static const int hold[] = {170, 145, 200, 360, 245, 162, 220};
    r.energy = 0;
    r.aim = 0;
    r.skill = hold[r.car];
    r.shield = r.skill;
    r.power = 60;
    boost(r.car == 1 ? 145 : r.car == 3 ? 55 : r.car == 5 ? 65 : 103);
    if (r.car == 5) {
        r.air = r.max_air = 75;
        cue(FX_JUMP);
    }
    shout(tricks[r.car], hue[r.car]);
    sparks(player_center(), player_height(), hue[r.car], 20, 1);
}
static void release_drift(void) {
    if (r.charge >= 24 && r.lock == 0 && r.stage != r.counter) {
        r.counter = r.stage;
        bool gold = r.charge >= 50 && r.streak <= 7;
        int extra =
            r.tune[1] * 4 + (r.equipped == 2 ? 12 : 0) + (v.mode == MARATHON ? v.relay_pick[3] * 9 : 0);
        boost((gold ? 77 : 38) + extra);
        r.bends++;
        r.lock = 12;
        if (gold) {
            r.perfect++;
            r.heat = max(0, r.heat - 245);
        } else
            r.heat = max(0, r.heat - 80);
        charge(gold ? 27 : 16);
        chain(gold ? 190 : 110);
        shout(gold ? "金焰漂移" : "漂移喷射", gold ? SUN : MINT);
        sparks(player_center(), player_height() + 24, gold ? SUN : MINT, 15, 0);
    }
    r.charge = 0;
}
static void slide(int steer) {
    float k = absf(r.curve);
    bool drift = key_down(DRIFT) && r.speed > 13 && !r.hit && !r.air && !r.brake;
    // Credit only a deliberate release. A jump, brake input, or collision
    // while the button is still down cannot cash in a charged slide.
    if (!key_down(DRIFT))
        release_drift();
    else if (r.brake || r.hit)
        r.charge = 0;
    else if (drift && !r.lock) {
        // A corner pays once, regardless of how fast a key is tapped. A
        // change of curvature opens the next award. Sliding still steers.
        if (k > .17f && r.counter != r.bend + 1) {
            r.stage = r.bend + 1;
            int prev = r.charge;
            r.charge = min(68, r.charge + 1);
            if ((prev < 24 && r.charge >= 24) || (prev < 50 && r.charge >= 50)) {
                play_fx(FX_CHIME, r.charge >= 50 ? 83500 : 63000, 27600);
                sparks(player_center(), player_height() + 24, r.charge >= 50 ? SUN : MINT, 8, 0);
            }
        } else if (steer && k < .17f && r.charge < 12)
            r.charge++;
        if (k > .17f || steer)
            r.drift = approach(r.drift, 1, .09f);
        else
            r.drift = approach(r.drift, 0, .05f);
    }
    if (!drift) r.drift = approach(r.drift, 0, .13f);
    r.streak = r.charge == 68 ? min(180, r.streak + 1) : 0;
    if (r.streak == 8) shout("蓄力过久", CORAL);
}
static void throttle(void) {
    dec(&r.overheat);
    r.throttle = key_down(UP) && !r.brake && !r.overheat && !r.hit && !r.air;
    if (r.throttle) {
        r.heat += r.boost ? 4 : 3;
        if (r.heat >= 1000) {
            r.heat = 1000;
            r.throttle = 0;
            r.overheat = 144;
            r.boost = 0;
            r.combo = r.combo_t = 0;
            shout("过热断油", CORAL);
            play_fx(FX_ERR, 52000, 34700);
        }
    } else
        r.heat = max(0, r.heat - (r.overheat ? 7 : r.brake ? 9 : key_down(DRIFT) ? 4 : 2));
    r.spool = approach(r.spool, r.throttle ? 1 : 0, r.throttle ? .075f : .105f);
    r.surge = approach(r.surge, r.boost ? .23f : 0, .026f);
    dec(&r.whip);
    dec(&r.split_fx);
}
static void drive(void) {
    int steer = key_down(RIGHT) - key_down(LEFT);
    r.brake = key_down(DOWN);
    float previous = r.curve;
    r.curve = curvature(r.z);
    if (r.car == 6 && r.skill && !r.aim && absf(previous) > .14f && absf(r.curve) <= .14f) {
        boost(92);
        r.aim = 1;
        shout("出弯追日", SUN);
    }
    throttle();
    if (key_tap(POWER)) use_skill();
    slide(steer);
    float k = r.curve, strength = absf(k);
    float grip = (motor_specs[r.car][2] + r.tune[1] * 2) * .0119f;
    float cruise = (motor_specs[r.car][0] + r.tune[0] * 3) * .2777778f;
    float speed = cruise + 11 * r.spool + (r.boost ? (r.skill && r.car == 1 ? 25 : 19.5f) : 0);
    if (r.equipped == 6 && r.combo >= 5) speed += 2;
    if (r.draft > .01f) speed += 3;
    if (!r.boost) speed -= strength * (3.0f + 1.3f * r.hard);
    if (r.overheat && !r.skill) speed = low(speed, 32);
    if (key_down(DRIFT) && !r.air) {
        speed -= strength > .1f ? 1.6f : 6.2f;
        if (r.streak > 46) speed -= low(13, (r.streak - 46) * .23f);
    }
    if (r.brake) speed = r.air ? speed : r.draft > .25f ? high(15, r.turn) : 15;
    if (r.hit) speed = low(speed, 26);
    bool outside = absf(r.x) > .87f && !r.shield && !r.air;
    r.shoulder = approach(r.shoulder, outside ? 1 : 0, outside ? .027f : .060f);
    if (outside) speed = low(speed, 21 - 11 * r.shoulder);
    if (r.slip) speed *= .82f;
    float accel = motor_specs[r.car][1] * .23f + r.tune[0] * 1.1f + r.spool * 7.f;
    if (r.boost) accel = 47;
    r.speed = approach(r.speed, speed, (r.speed < speed ? accel : r.brake ? 36 : 19) / 60);
    float rate = r.speed / 45.f;
    float assist = r.difficulty == EASY ? .62f : r.hard ? 1.04f : .9f;
    float pull = k * low(1.75f, rate * rate) * assist;
    float turn = r.drift > 0 ? (strength > .15f ? k : steer) : steer;
    float intent = steer * grip * (1.47f - r.drift * .25f);
    if (strength > .2f && steer * k > 0) intent *= .93f;
    if (r.skill && r.car == 6) {
        pull = 0;
        intent = steer ? intent : -r.x * 2.8f;
    }
    // The rear axle rotates more freely on the handbrake, but the driver
    // still has to hold the line. Overdriving a hairpin invokes understeer.
    float catch_slide = r.difficulty == EASY ? .90f : r.hard ? .44f : r.id == 0 ? .80f : .62f;
    pull *= 1 - catch_slide * r.drift;
    if (strength > .85f && r.spool > .35f && !r.brake) pull *= 1 + .14f * r.spool;
    if (r.wind) intent += (r.wind > 34 ? .48f : -.44f);
    if (r.slip) intent *= .76f;
    if (steer || key_down(DRIFT)) r.reminder = 48;
    if (!steer && r.difficulty == EASY && r.reminder > 0) {
        intent -= r.x * .64f;
        r.reminder--;
    }
    float target = (intent - pull) * limit(rate, .25f, 1.16f);
    float response = r.slip ? .055f : r.region == 4 ? .11f : .17f;
    if (r.hit < 21) r.vx = mix(r.vx, target, response);
    r.x += r.vx / 60;
    if (absf(r.x) > 1) {
        int side = r.x > 0 ? -1 : 1;
        if (!r.shield && !r.air) collide(side);
        r.x = side * -.966f;
        r.vx = side * .26f;
    }
    r.yaw = mix(r.yaw, limit(k * 1.05f + steer * 1.62f + turn * r.drift * 5.02f, -8, 8), .145f);
    r.banking = mix(r.banking, limit(k * .7f + r.vx * .39f, -1, 1), .065f);
    r.cam = mix(r.cam, r.x * .50f, .12f);
    r.heading = limit(r.heading * .9968f + r.speed * k * .020f, -139, 139);
    r.z += r.speed / 60;
    r.fastest = max(r.fastest, nearest(r.speed * 3.6f));
    if (!r.rev) {
        static const int engine_note[] = {0, 3800, -3600, -6200, 4200, -1800, 1600};
        int gears = r.speed > 64 ? 4 : r.speed > 49 ? 3 : r.speed > 35 ? 2 : r.speed > 20 ? 1 : 0;
        int pitch = 51800 + (int)(r.speed * 1650) - gears * 15300 + engine_note[r.car];
        engine(pitch - (r.brake ? 7200 : 0), r.air        ? 10000
                                             : r.boost    ? 28600
                                             : r.brake    ? 13000
                                             : r.throttle ? 24900
                                                          : 19500);
        r.rev = 4;
    }
    if (r.drift > .42f && !r.skid) {
        play_fx(FX_SKID, r.region == 4 ? 80000 : 68000, 19500);
        r.skid = 18;
    }
}

// The rival follows the same bend table as the projection and player. The
// lead/lag term is capped, so even the final opponent can be left behind.
static void contest(void) {
    int d = r.region;
    float gap = r.foe_z - r.z;
    float k = curvature(r.foe_z);
    int phase = (r.t + (d * 51)) % 495;
    int timing = phase < 73;
    float pace = 51.0f + 1.04f * d + (r.id >= ORDERS ? 1.4f : 0);
    if (r.difficulty == EASY) pace -= 8.5f;
    if (r.hard) pace += 3.2f;
    float attack = timing ? (d == 0 ? 10 : 7) : 0;
    if (d == 2) pace += 2 * absf(k);
    if (d == 3) attack = phase % 186 < 38 ? 6 : 0;
    if (d == 4) pace += absf(k);
    if (r.end - r.foe_z < 340) attack = 5.8f + d * .88f;
    float v0 = pace - absf(k) * 2.9f + attack;
    // Close up in the middle of the race within the acceleration limits.
    // From the final approach each driver is on merit.
    if (r.end - high(r.foe_z, r.z) > 340) {
        float chase = gap < 0 ? -gap * .39f : -gap * .16f;
        v0 += limit(chase, -7.5f, 24);
    }
    v0 = low(81, v0);
    r.foe_speed =
        approach(r.foe_speed, v0, r.foe_speed < v0 ? (attack > 0 || gap < -12 ? .60f : .40f) : .36f);
    r.foe_z += r.foe_speed / 60;
    float line = limit(k * .48f + wave((r.t * 2 + d * 64) & 1023) * .00029f, -.58f, .58f);
    if (r.foe_z < 90) line = .48f;
    // Commit to one side when closing. With just a frame-by-frame avoidance
    // target the opponent could zigzag through the player during a pass.
    float sep = absf(r.foe_z - r.z);
    if (sep > 21) r.foe_side = 0;
    if (!r.foe_side && sep < 16) {
        r.foe_side = r.x > .48f ? -1 : r.x < -.48f ? 1 : (r.foe_x > r.x ? 1 : -1);
    }
    float x0 = r.foe_x;
    if (r.foe_side) {
        float target = limit(r.x + r.foe_side * .49f, -.79f, .79f);
        float w = limit((21 - sep) / 12, 0, 1);
        line = mix(line, target, w);
    }
    r.foe_x = approach(r.foe_x, line, r.foe_side ? .021f : .009f);
    if (sep < 5.4f && !r.air && !(r.skill && r.car == 4)) {
        int side = r.foe_side;
        // Keep the inside car between the outside one and the guardrail.
        // If the user squeezes the gap, the two cars run shoulder to shoulder.
        float margin = .365f * limit((5.4f - sep) / 2.2f, 0, 1);
        if ((r.foe_x - r.x) * side < margin) {
            float edge = side * .93f;
            r.foe_x = side * low(.93f, r.x * side + margin);
            if ((edge - r.x) * side < margin) {
                r.x = edge - side * margin;
                r.vx = side * low(0, r.vx * side);
            }
        }
    }
    r.foe_yaw = mix(r.foe_yaw, k * 3.7f + limit((r.foe_x - x0) * 66, -2, 2), .13f);
    r.foe_fx = attack > 0;
    if (r.foe_z >= r.end && !r.foe_move) r.foe_move = r.t;
}
static void got(int bonus) {
    chain(bonus);
    charge(5);
    sparks(player_center(), player_height() - 22, SUN, 5, 1);
}
static float collection_range(void) {
    if (r.skill && (r.car == 0 || r.car == 2)) return 2.1f;
    return (r.difficulty == EASY ? .43f
            : r.hard             ? .245f
                                 : .28f) +
           (r.boost ? .085f : 0) + (r.equipped == 4 ? .15f : 0);
}
static void collect(Prop *p, float dx) {
    bool direct = dx < .295f;
    switch (p->kind) {
        case COIN:
            if (dx < collection_range()) {
                r.cash++;
                got(25);
                play_fx(FX_COIN, 62000 + (r.combo % 7) * 4300, 31000);
            }
            break;
        case ENVELOPE:
            if (dx < collection_range() + .045f) {
                r.post++;
                got(90);
                charge(10);
                play_fx(FX_MAIL, 64200 + (r.post % 4) * 3700, 37900);
                if (r.car == 2 && r.skill) {
                    boost(min(168, r.boost + 37));
                    r.cash += 3;
                }
                if (r.task == LETTERS && r.post == r.goal) shout("来信收齐", MINT);
            }
            break;
        case GATE:
        case CLOCKBOX:
            if (dx < (r.difficulty == EASY ? .51f
                      : r.hard             ? .273f
                                           : .325f) +
                         (r.task == SPRINT ? v.relay_pick[4] * .065f : 0)) {
                r.gates++;
                got(120);
                if (p->kind == CLOCKBOX) {
                    int bonus = max(300, 460 - min(v.relay, 10) * 16);
                    r.clock_gain += bonus;
                    r.clocks++;
                    format(r.shout, "时间 +%d.%d", bonus / 100, (bonus / 10) % 10);
                    r.shout_color = MINT;
                    r.ticker = 48;
                } else
                    shout("精准投递", MINT);
                play_fx(FX_STAMP, 64500 + r.gates * 2400, 38400);
                boost(25);
            } else
                shout("错过蓝门", CORAL);
            break;
        case JET:
            if (dx < .34f) {
                got(45);
                boost(80);
                shout("顺风带", MINT);
            }
            break;
        case RAMP:
            if (dx < (r.difficulty == EASY ? .44f : r.hard ? .277f : .33f)) {
                r.air = r.max_air = 62;
                r.jumps++;
                r.land = 1;
                got(100);
                play_fx(FX_JUMP, 62500, 32600);
                shout("起飞！", SUN);
            } else if (r.task == AIR)
                shout("错过跳台", CORAL);
            break;
        case BLOCK:
        case HAZARD:
            if (r.air > 0) break;
            if ((direct || dx < .31f) && !r.grace) {
                int side = r.x > p->x ? 1 : -1;
                if (p->kind == BLOCK || r.shield || r.guard)
                    collide(side);
                else if (r.region == 0 || r.region == 3 || r.region == 4) {
                    r.slip = r.region == 4 ? 68 : 38;
                    r.vx += .4f * side;
                    play_fx(FX_SKID, 63500, 28900);
                    shout(r.region == 4 ? "冰面打滑" : "积水减速", CORAL);
                } else if (r.region == 5) {
                    r.wind = 67;
                    shout("横风！", SUN);
                    play_fx(FX_SKID, 45700, 27900);
                } else
                    collide(side);
            } else if (dx < .49f && r.grace == 0) {
                r.near++;
                charge(10);
                chain(60);
                play_fx(FX_NEAR, 73800, 31400);
            }
            break;
        default:
            break;
    }
}
static bool slipstream(float ahead, float x) {
    return !r.hit && !r.air && absf(r.x) < .845f && ahead > 3.6f && ahead < 48 && absf(x - r.x) < .395f;
}
static void events(void) {
    bool drafting = r.task == VS && slipstream(r.foe_z - r.z, r.foe_x);
    r.turn = drafting ? r.foe_speed : 0;
    FOR (i, r.n) {
        Prop *p = r.item + i;
        if (p->used == 1) continue;
        float z = p->z - r.z;
        if (p->kind == VAN) {
            if (z > 176) continue;
            p->z += p->speed / 60;
            z = p->z - r.z;
            if (p->change != 0) {
                // 30 m of turn signal before moving. Freeze the chosen
                // destination while the cars are side by side.
                p->blinker = (z < 103 && z > 25) ? (p->change > 0 ? 1 : -1) : 0;
                if (z < 73) {
                    float t = limit((73 - z) / 43.f, 0, 1);
                    float target = p->origin + p->change * t * t * (3 - 2 * t);
                    if ((p->change > 0 && p->x < target) || (p->change < 0 && p->x > target)) p->x = target;
                }
            }
            if (z < 48) {
                if (slipstream(z, p->x)) {
                    drafting = true;
                    r.turn = p->speed;
                }
                float d = absf(r.x - p->x);
                if (z < 2.5f && !p->used && !r.air && d < .276f) {
                    int hurt = r.hurt;
                    collide(r.x > p->x ? 1 : -1);
                    if (hurt != r.hurt) p->used = 2;
                }
                if (z < -1) {
                    if (!p->used && !r.hit && !r.air && d >= .276f && d < .46f) {
                        r.near++;
                        got(150);
                        charge(21);
                        r.heat = max(0, r.heat - 170);
                        r.whip = 24;
                        r.pass_side = p->x > r.x ? 1 : -1;
                        play_fx(FX_NEAR, 73000, 39500);
                        if (r.speed > 46) {
                            boost(26);
                            shout("贴身超车", SUN);
                        } else
                            shout("擦肩回能", MINT);
                    }
                    if (!p->used && !r.hit && absf(r.x) < .855f) r.passes++;
                    p->used = 1;
                }
            }
            continue;
        }
        if (z > 110) continue;
        if (p->kind == HAZARD) {
            if (p->skin > 9 && !r.warning && z > 70) {
                intercom(ambushes[r.region]);
                r.warning = 111;
                play_fx(FX_TURN, 53700, 29000);
            }
            if (r.region == 1) p->x = p->origin + wave(r.t * 4 + p->id * 20) * .00019f;
            if (r.region == 5) p->x = p->origin + wave(r.t * 3) * .00022f;
        }
        if (z < .75f) {
            collect(p, absf(r.x - p->x));
            p->used = 1;
        }
    }
    r.draft = approach(r.draft, drafting ? 1 : 0, .067f);
    if (drafting) {
        r.tows++;
        if (r.tows % 10 == 0) charge(2);
        if (r.tows % 60 == 0) {
            chain(85);
            play_fx(FX_CHIME, 65000, 30800);
            shout("借风 +1 秒", MINT);
        }
    }
}
static void particles(void) {
    FOR (i, FX_LIMIT) {
        Particle *p = r.fx + i;
        if (p->age >= p->life) continue;
        p->x += p->vx;
        p->y += p->vy;
        p->age++;
        if (p->kind == 1) p->vy += .19f;
    }
    if (r.t % 2 == 0 && !r.air && r.drift > .28f) burnout_particles();
}
static void tips(void) {
    if (r.id == 0 && v.mode == MAIN && v.scene != FILM && !(save.flags & TUTORIAL_DONE)) {
        if (r.t == 10) intercom("自动加油，左右键调整车道");
        if (!r.bends && r.curve != 0 && !r.air) {
            if (!r.teacher) r.teacher = r.t;
            if (r.t - r.teacher < 158) {
                if (r.charge >= 24)
                    intercom("松开！把火花变成喷射");
                else if (key_down(DRIFT))
                    intercom("保持，等火花变蓝");
                else
                    intercom("现在按住空格或漂移键");
                r.announcement = 15;
            }
        }
        if (r.t == 148) intercom("看箭头，变绿时按住漂移");
        if (r.t == 355) intercom("长按 W 或速度数字，直道加油");
        if (r.t == 512) intercom("红温前松油，金焰漂移降温");
        if (r.t == 660 && r.energy >= 90) intercom("能量满了，试试右下车技");
    }
    if (r.segments > 1 && r.t == 30 && (r.id == 1 || r.id == 2))
        intercom("直道按住 W 或速度数字，松油降温");
    if (r.segments > 1 && r.t == 390 && r.id == 2) intercom("弯中按住漂移，亮金松手降温");
    if (r.goal > 0 && !r.goal_reached && r.task != CARE && primary_ok()) {
        r.goal_reached = 1;
        intercom("委托达标，守住分段倒计时！");
    }
}
static void progress_clock(void) {
    if (r.segments == 1 || r.sector + 1 >= r.segments || race_time() < 0) return;
    int distance = r.stage_end[r.sector] - (int)r.z;
    if (distance <= 240 && !r.warning_sfx) {
        play_fx(FX_TURN, 78600, 29300);
        r.warning_sfx = 1;
    }
    if (distance > 0 || race_time() < 0) return;
    int before = race_time();
    r.bonus_gate = absf(r.x - chrono_lane(r.sector)) < .29f && !r.hit;
    if (r.bonus_gate) {
        r.clock_gain += 150;
        charge(13);
        chain(170);
        r.heat = max(0, r.heat - 270);
    }
    ++r.sector;
    r.warning_sfx = 0;
    r.split_added = race_time() - before;
    r.split_fx = 83;
    r.announcement = 0;
    play_fx(FX_STAR, r.bonus_gate ? 82000 : 66000, 39500);
    if (r.bonus_gate) boost(46);
}
static void end_drive(void) {
    r.won = v.mode == CRUISE || primary_ok();
    r.lost = !r.won;
    r.reason = race_time() < 0 ? 1 : r.task == VS ? 2 : r.task == CARE || r.task == PATROL ? 3 : 4;
    r.stars = r.won ? (1 + (r.centis <= r.gold) + pass_count()) : 0;
    if (r.task == SPRINT && r.won) r.stars = 1 + (r.gates >= 4) + (r.hurt == 0);
    r.ticker = r.announcement = r.power = 0;
    if (v.scene != FILM) finish_line();
}
void race_tick(void) {
    r.frames++;
    if (v.scene == DRIVE) clip_capture();
    particles();
    if (r.ready > 0) {
        if (r.ready == 144 || r.ready == 96 || r.ready == 48) play_fx(FX_COUNTIN, 65536, 33000);
        if (key_tap(DRIFT) && r.ready <= 21) r.active = 1;
        if (--r.ready == 0) {
            cue(FX_GO);
            r.speed = 14;
            if (r.task == VS) r.foe_speed = 21;
            if (r.active) {
                boost(69);
                shout("弹射起跑", SUN);
            }
        }
        return;
    }
    if (r.won || r.lost) return;
    r.t++;
    r.centis = (r.t * 100 + 30) / 60;
    dec(&r.boost);
    dec(&r.shield);
    dec(&r.skill);
    dec(&r.power);
    dec(&r.slip);
    dec(&r.hit);
    dec(&r.grace);
    dec(&r.skid);
    dec(&r.rev);
    dec(&r.wind);
    dec(&r.lock);
    dec(&r.combo_t);
    dec(&r.ticker);
    dec(&r.announcement);
    dec(&r.warning);
    if (r.air && !--r.air) {
        boost(r.car == 5 && r.skill ? 100 : 59);
        charge(12);
        if (r.land) shout("落地喷射", SUN);
        r.land = 0;
    }
    if (!r.combo_t) r.combo = 0;
    r.bend = section_at(r.z);
    drive();
    if (r.task == VS) contest();
    events();
    progress_clock();
    tips();
    if (r.z >= r.end || race_time() < 0 || (r.task == VS && r.foe_move && r.t > r.foe_move + 70))
        end_drive();
}
