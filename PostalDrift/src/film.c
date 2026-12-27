#include "road.h"

// One byte per 60 Hz step captures controls, including sub-frame launch and
// special-attack edges. A separate 10 Hz position track is used for the
// personal best shadow. The optional recording cannot invalidate a save.
enum { TAPE_REV = 0x504c4410, MAX_TICKS = 18000, RATE = 6 };
typedef struct {
    uint16_t z;
    int8_t x, yaw;
    uint8_t air, pad;
} Position;
typedef struct {
    uint32_t tag;
    int id, car, paint, centis, frames, limit, gear[3], perk, pace;
    uint8_t keys[MAX_TICKS];
    Position pos[MAX_TICKS / RATE + 2];
    uint32_t crc;
} Reel;
static Reel run, best;
static bool shadow, loaded;
static int available = -1, rate, review;
static void filename(char *name, int n, int id) {
    aster_snprintf(name, n, "/data/long-%02d.pdr", id + 1);
}
bool clip_load(int id) {
    if ((unsigned)id >= COUNT(orders) || save.best[id] <= 0) return false;
    if (available == id && (!loaded || best.centis == save.best[id])) return loaded;
    char name[48];
    filename(name, sizeof name, id);
    loaded = false;
    available = id;
    if (!read_file(name, 0, &best, sizeof best) || best.tag != TAPE_REV || best.id != id ||
        best.frames < 145 || best.frames > MAX_TICKS || (unsigned)best.pace > HARD ||
        best.centis != save.best[id] || (unsigned)best.car >= CARS || (unsigned)best.paint > 3 ||
        (unsigned)best.perk > 6 || best.limit <= 0 || best.limit > 28200 ||
        crc32(&best, offsetof(Reel, crc)) != best.crc)
        return false;
    FOR (i, 3)
        if ((unsigned)best.gear[i] > 3) return false;
    loaded = true;
    return true;
}
void clip_begin(void) {
    shadow = false;
    if (v.scene == FILM) {
        r.paint = best.paint;
        r.difficulty = best.pace;
        r.limit = best.limit;
        r.equipped = best.perk;
        FOR (i, 3) r.tune[i] = best.gear[i];
        return;
    }
    if (v.mode != MAIN && v.mode != EXTRA) return;
    run = (Reel){.tag = TAPE_REV,
                 .id = r.id,
                 .car = r.car,
                 .paint = r.paint,
                 .pace = r.difficulty,
                 .limit = r.limit,
                 .perk = r.equipped};
    FOR (i, 3) run.gear[i] = r.tune[i];
    if (save.flags & GHOST && clip_load(r.id)) shadow = shadow_load(best.car);
}
void clip_capture(void) {
    if (v.mode != MAIN && v.mode != EXTRA) return;
    if (r.frames > MAX_TICKS) return;
    run.keys[r.frames - 1] =
        (uint8_t)((v.held & 63) | (key_tap(DRIFT) ? 64 : 0) | (key_tap(POWER) ? 128 : 0));
    if (!r.ready && r.t % RATE == 0)
        run.pos[r.t / RATE] = (Position){
            .z = (uint16_t)nearest(r.z * 4),
            .x = (int8_t)nearest(100 * r.x),
            .yaw = (int8_t)nearest(r.yaw),
            .air = (uint8_t)(r.air ? 68 * 4 * r.air * (r.max_air - r.air) / (r.max_air * r.max_air) : 0)};
}
void clip_finish(void) {
    shadow = false;
    if (v.failed || r.frames > MAX_TICKS || !r.won || !v.record || run.id != r.id ||
        (v.mode != MAIN && v.mode != EXTRA))
        return;
    run.frames = r.frames;
    run.centis = r.centis;
    run.pos[(r.t + RATE - 1) / RATE] =
        (Position){.z = (uint16_t)nearest(r.z * 4), .x = (int8_t)nearest(100 * r.x)};
    run.crc = crc32(&run, offsetof(Reel, crc));
    char name[48];
    filename(name, sizeof name, r.id);
    available = -1;
    if (!write_file(name, &run, sizeof run)) {
        aster_errfmt("Best time stored, no space for recording %d", r.id);
        return;
    }
    best = run;
    loaded = true;
    available = r.id;
}
bool visible_shadow(float *gap, float *x, int *pose, int *lift) {
    if (!shadow || r.ready || r.frames >= best.frames) return false;
    int i = r.t / RATE;
    const Position *a = &best.pos[i], *b = a + 1;
    float t = (r.t % RATE) / (float)RATE;
    *gap = mix(a->z, b->z, t) * .25f - r.z;
    if (*gap < -.25f || *gap > 120) return false;
    *x = mix(a->x, b->x, t) * .01f;
    *pose = nearest(mix(a->yaw, b->yaw, t));
    *lift = nearest(mix(a->air, b->air, t));
    return true;
}
int shadow_time(void) {
    if (!shadow || r.ready || r.t < 60) return -9999;
    int lo = 0, hi = (best.frames - 144 + RATE - 1) / RATE;
    while (lo + 1 < hi) {
        int mid = (lo + hi) / 2;
        if (best.pos[mid].z < r.z * 4)
            lo = mid;
        else
            hi = mid;
    }
    int dz = max(1, best.pos[hi].z - best.pos[lo].z);
    return clamp(lo * 10 + nearest((r.z * 4 - best.pos[lo].z) * 10 / dz) - r.centis, -9998, 9998);
}
static void start_film(void) {
    if (!clip_load(v.order)) {
        message("刷新本关纪录后即可回看");
        return;
    }
    review = 1;
    rate = 1;
    v.freeze = false;
    show(FILM);
    race_init(v.order, best.car);
    music(r.task == VS ? 8 + r.region : 2 + r.region);
}
void film_event(int type) {
    if (type == 0) {
        show(DETAILS);
        return;
    }
    if (type == 1) {
        start_film();
        return;
    }
    if (type == 2) {
        if (r.won || r.lost) {
            start_film();
            return;
        }
        v.freeze = !v.freeze;
        if (v.freeze) engine(0, 0);
    } else if (type == 3)
        rate = rate == 1 ? 2 : rate == 2 ? 4 : 1;
    else if (type == 4)
        v.hidden = !v.hidden;
}
void clip_step(int dt) {
    if (v.freeze) return;
    v.accum += dt * 60 * rate;
    int held = v.held, pressed = v.pressed;
    while (v.accum >= 1000 && !v.freeze) {
        if (r.frames >= best.frames) {
            v.freeze = true;
            break;
        }
        v.accum -= 1000;
        uint8_t bits = best.keys[r.frames];
        v.held = bits & 63;
        v.pressed = (bits & 64 ? bit(DRIFT) : 0) | (bits & 128 ? bit(POWER) : 0);
        race_tick();
        if (r.won || r.lost || r.frames == best.frames) {
            v.freeze = true;
            v.hidden = false;
            engine(0, 0);
            review = (r.won && r.centis == best.centis && r.frames == best.frames) ? 1 : 0;
        }
    }
    v.held = held;
    v.pressed = pressed;
}
void clip_camera(void) {
    if (v.hidden) return;
    char s[50], t[18];
    save_clock(t, sizeof t, r.centis);
    format(s, "%s   /   %s",
           v.freeze ? r.won || r.lost ? review ? "冲线" : "录像已过期" : "已暂停" : "回放", t);
    plate(8, 375, 175, 31, 6, INK);
    center(96, 381, S, MINT, s);
    button(8, 414, 106, 51, "返回", NAVY, PREVIEW, 0);
    button(118, 414, 100, 51, "全景", PETROL, PREVIEW, 4);
    format(s, "%d 倍", rate);
    button(222, 414, 98, 51, s, BLUE, PREVIEW, 3);
    button(324, 414, 147, 51, v.freeze ? r.won || r.lost ? "重看" : "播放" : "暂停", SUN, PREVIEW, 2);
    focus(PREVIEW, 2);
}
void route_card(void) {
    int id = v.order, d = zone_of(id);
    const Order *o = orders + id;
    char s[92], time[24];
    bool has = clip_load(id);
    strip(0, 480);
    horizon(165, -16, 205);
    header("投递记录", "PERSONAL BEST");
    plate(0, 83, 280, 78, 14, INK);
    text(22, 94, L, PAPER, o->name);
    format(s, "%s   /   %d m", region_names[d], length_of(id));
    text(21, 130, S, MINT, s);
    postage(d, 361, 79, 79);
    paper(11, 184, 458, 158);
    if (save.best[id]) {
        save_clock(time, sizeof time, save.best[id]);
        format(s, "最佳  %s", time);
    } else if (save.short_best[id]) {
        save_clock(time, sizeof time, save.short_best[id]);
        format(s, "旧短线  %s", time);
    } else
        format(s, "等待第一次送达");
    text(24, 203, M, NAVY, s);
    draw_stars(400, 212, save.stars[id], 11);
    goal_text(s, sizeof s, id);
    text(25, 235, M, INK, s);
    save_clock(time, sizeof time, race_gold(id));
    format(s, "快送  %s", time);
    right(453, 236, M, PETROL, s);
    char goal[64];
    star_text(goal, sizeof goal, id);
    format(s, "额外一星    %s", goal);
    text(25, 267, S, NAVY, s);
    if (has)
        format(s, "录像    %s  /  %s", car_names[best.car],
               best.pace == HARD   ? "竞速"
               : best.pace == EASY ? "悠闲"
                                   : "标准");
    else
        format(s, "首次通关或刷新用时后，自动保存最佳录像。");
    text(25, 306, S, GREY, s);
    button(11, 353, 219, 43, has ? "观看最佳录像" : "暂无录像", has ? BLUE : GREY, PREVIEW, 1);
    button(234, 353, 235, 43, save.flags & GHOST ? "影车  ·  开" : "影车  ·  关",
           save.flags & GHOST ? MINT : NAVY, VOLUME, GHOST);
    button(12, 410, 172, 53, "选关", NAVY, RETURN, 0);
    button(188, 410, 279, 53, "出车", SUN, PLAY, 0);
    focus(PLAY, 0);
}
