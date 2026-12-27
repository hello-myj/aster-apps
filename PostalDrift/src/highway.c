#include "road.h"
#include "../tools/motors/anchors.h"

// Camera above and behind the rear axle. Distance, curvature, road-relative
// position and heading come from the same metre table as collision detection.
enum { FAR = 236, BACK_EDGE = 5, MAX_SPRITES = 236 };
typedef struct {
    int x, y, w, k, terrain;
} Scan;
typedef struct {
    int type, id, side;
    float z;
} Sprite;
static Scan rows[481], curve[FAR + BACK_EDGE + 2];
static Sprite sprites[MAX_SPRITES];
static int count, base, grade, bank, kick;
enum { TREE, SIGN, ARCH, PICKABLE, RIVAL, OVERHEAD, CROSSING, SHADOW, BEACON, CHECKPOINT };
typedef struct {
    Ink sky, grass, sun, bush, bitumen, road, cloud, stripe, kerb, sea, rail;
} Palette;
static const Palette colors[6] = {
    {0x7edf, 0x6dca, 0x8e6d, 0x3c4d, 0x52ee, 0x5b2f, 0xbebe, 0xf77c, 0xf266, 0x1cbf, 0xfef4},
    {0xfe30, 0xbd04, 0xd606, 0x8365, 0x622c, 0x72ac, 0xfe30, 0xff13, 0xf204, 0xd3eb, 0xff3a},
    {0xa716, 0x248d, 0x4d0e, 0x13af, 0x4b0e, 0x534f, 0xa716, 0xd734, 0xfaa4, 0x3c96, 0xe6f7},
    {0x422f, 0x2992, 0x31d4, 0x28d1, 0x18eb, 0x2110, 0x51d6, 0x7e5f, 0xe23a, 0x2272, 0x7edc},
    {0xcefe, 0xc6ff, 0xe75e, 0x9d7b, 0x638f, 0x7413, 0xd73f, 0xffff, 0x329b, 0x5499, 0xd6ff},
    {0xfc92, 0xcba5, 0xf488, 0x8ae8, 0x5a69, 0x6aeb, 0xfd97, 0xff39, 0xf1e2, 0xfc92, 0xff8f}};
static inline Scan projection(float z) {
    float p = limit(z + BACK_EDGE, 0, FAR + BACK_EDGE);
    int i = (int)p;
    float f = p - i;
    Scan a = curve[i], b = curve[i + 1];
    a.x += nearest(f * (b.x - a.x));
    a.w += nearest(f * (b.w - a.w));
    a.y += nearest(f * (b.y - a.y));
    return a;
}
static void lay_track(void) {
    int phase = r.id * 191 + 340 * r.region;
    int roll = wave((int)(r.z * 1.75f) + phase);
    bool still = save.flags & REDUCE;
    float speed = limit((r.speed - 14) / 54, 0, 1);
    float fov = still ? .38f : limit(speed * .77f + r.surge * .42f, 0, 1.14f);
    // The rear axle, road and traffic share one projection. Widen the lens
    // under power, then damp the return instead of snapping the car size.
    float depth = 8.8f + .35f * fov;
    float focal = 328 - 52 * fov;
    float lean = still ? 0 : r.banking;
    kick = !still && r.hit > 12 ? (r.frames & 2 ? 3 : -3) : 0;
    grade = 151 - nearest(fov * 21) + roll * (r.region == 0 ? 3 : 8) / 1024 + kick;
    int axle = 348 + roll * 4 / 1024 - nearest(10 * fov);
    bool cab = cockpit();
    if (cab) {
        int jump = r.air ? 76 * 4 * r.air * (r.max_air - r.air) / (r.max_air * r.max_air) : 0;
        depth = 6.05f + .24f * fov;
        focal = 320.f - 49 * fov;
        grade += 18 + jump / 5;
        axle = 360 + jump - nearest(8 * fov);
    }
    float lateral = cab ? .91f * r.x + .16f * r.cam : r.cam;
    float slope = 0, x = 0;
    float rise = (axle - grade) * depth;
    for (int i = -BACK_EDGE; i <= FAR + 1; i++) {
        int s = section_at(r.z + i);
        Section road = r.arc[s];
        float k = curvature(r.z + i);
        if (i > 0) {
            slope += k * .0099f;
            x += slope;
        }
        float scale = focal / (depth + i);
        const int change[] = {3, 13, 17, 7, 16, 19};
        int hill =
            (wave((int)(r.z * 2) + i * 2 + phase) - wave((int)(r.z * 2) + phase)) * change[r.region] / 1024;
        Scan line = {
            240 + nearest((x - lateral * 6.4f - lean * .072f * i - (cab ? r.yaw * .009f * i : 0)) * scale) +
                kick,
            grade + nearest(rise / (depth + i)) + hill, nearest(6.4f * scale), nearest(k * 100), road.type};
        if (i > -BACK_EDGE) line.y = min(line.y, curve[i - 1 + BACK_EDGE].y);
        curve[i + BACK_EDGE] = line;
    }
    base = curve[BACK_EDGE + FAR].y;
    bank = curve[BACK_EDGE].y;
}
int player_center(void) {
    if (cockpit()) return 240;
    return curve[BACK_EDGE].x + nearest(r.x * curve[BACK_EDGE].w);
}
int player_height(void) {
    int air = r.air ? 68 * 4 * r.air * (r.max_air - r.air) / (r.max_air * r.max_air) : 0;
    return cockpit() ? 306 : bank - curve[BACK_EDGE].w * 11 / 128 - air;
}

static void sea(int x, int y, int n, Ink color, int t) {
    if (n <= 0) return;
    int v0 = y - base, d = r.region;
    unsigned a = noise((unsigned)(7 * y + t / 7));
    int shimmer = (a & 15) / 5;
    if (d == 5) {
        Ink b = tone(0xedae, 0xfe78, clamp(v0 / 4 + shimmer, 0, 32));
        span(x, y, n, b);
        FOR (i, 3) {
            int u = (wave(9 * y + i * 87 + t / 2) + 1100) * n / 2130;
            span(x + u, y, min(n - u, 32), tone(b, PAPER, i * 5 + 3));
        }
        return;
    }
    Ink deep = d == 0 ? 0x0274 : d == 3 ? 0x1009 : d == 2 ? 0x1b72 : colors[d].bush;
    if (!d) color = 0x271e;
    Ink water = tone(deep, color, clamp(v0 / 5 + shimmer + 3, 0, 31));
    span(x, y, n, water);
    int j = 0;
    while (j < n) {
        unsigned h = noise((unsigned)(y * 931 + j * 337 + t / 10));
        int len = 3 + (int)(h % 31);
        int u = min(n - j, len);
        Ink pat = water;
        if (d == 3) {
            int streak = wave((x + j) * 28 + nearest(r.heading) * 4 + wave(y * 12 + t * 6) / 72);
            if (streak > 490 || streak < -680) pat = tone(water, streak > 0 ? PINK : 0x56ff, (h % 10) + 4);
        } else if (h % 7 == 0)
            pat = tone(water, 0x87fe, 7);
        span(x + j, y, u, pat);
        if (h % 21 == 1) span(x + j, y, min(u, 11), tone(pat, WHITE, 20));
        j += len;
    }
    if (v0 < 94 && n > 10 && a % 5 == 1) {
        int k = x + (int)((a >> 9) % (n - 10));
        span(k, y, 5 + (int)(a % 6), PAPER);
    }
}
static void verge(int x, int y, int n, int w, unsigned hash, Ink grass, Ink dark) {
    if (n < 2) return;
    int q = max(1, w / 30);
    // Small clusters anchored to the road in perspective. Avoid unbroken
    // horizontal strips of grass in open views.
    FOR (i, 4) {
        hash = noise(hash + 0x92au);
        int j = hash % (unsigned)n;
        int length = q * (int)(hash % 5) + 2;
        span(x + j, y, min(n - j, length), tone(grass, i == 0 ? WHITE : dark, 3 + (hash & 3)));
    }
}
static void ground(int y, Scan a, int m, int fade) {
    int x = a.x, w = a.w, l = x - w, b = x + w, q = max(1, w / 28), d = r.region;
    const Palette *p = colors + d;
    bool lit = (m / 50) & 1;
    unsigned h = noise((unsigned)m * 7u);
    bool bridge = a.terrain == BRIDGE;
    bool tunnel = a.terrain == TUNNEL;
    Ink grass = tone(p->grass, p->sun, lit ? 8 : 19);
    grass = tone(grass, p->bush, clamp(9 - (y - base) / 7, 0, 9));
    if (tunnel) grass = d == 3 ? 0x1891 : 0x3a0e;
    if (fade) grass = tone(grass, p->cloud, fade);
    if (l > 0) span(0, y, l, grass);
    if (b < 480) span(b, y, 480 - b, grass);
    bool water_left = bridge || (d == 0 && (a.terrain == COAST || a.terrain == OPEN));
    bool water_right = bridge || (d == 5 && a.terrain == COAST);
    if (water_left) sea(0, y, clamp(l - 2 * q, 0, 480), p->sea, r.frames);
    if (water_right) {
        int j = clamp(b + q * 2, 0, 480);
        sea(j, y, 480 - j, p->sea, r.frames);
    }
    if (!tunnel && !bridge) {
        if (!water_left) verge(0, y, clamp(l, 0, 480), w, h, grass, p->bush);
        if (!water_right) verge(max(0, b), y, clamp(480 - b, 0, 480), w, h ^ 185006u, grass, p->bush);
        int yoke = 2 * q + (int)(h % 17);
        if (!water_left) span(l - yoke - q * 2, y, q * 2, tone(grass, p->bush, 10));
        if (!water_right) span(b + yoke, y, q * 2, tone(grass, p->bush, 10));
    }
    Ink road = lit ? p->road : tone(p->road, p->bitumen, 24);
    if (tunnel) road = tone(road, BLACK, (m / 26) & 1 ? 13 : 9);
    if (fade) road = tone(road, p->cloud, fade);
    span(l, y, w * 2, road);
    // A pair of burnished bands plus sparse aggregate make the grade legible.
    if (w > 34) {
        Ink c = tone(road, BLACK, d == 3 ? 9 : 3);
        span(x - w * 5 / 6, y, w / 3, c);
        span(x + w / 2, y, w / 3, c);
        if (w > 68) {
            span(x - w / 7, y, w * 2 / 7, c);
            int u = (int)(h % 40) - 19;
            span(x + u * w / 21, y, 1 + w / 100, tone(c, WHITE, 2));
        }
        if (d == 3 || d == 4) {
            int k = d == 3 ? 8 : 3;
            for (int s = -1; s <= 1; s += 2) {
                int edge = x + s * (17 + (int)((h >> 4) % 3)) * w / 24;
                span(edge - q * 2, y, q * 4, tone(road, s < 0 ? PINK : 0x47ff, k + (h % 5)));
                if (!(h & 3)) span(edge - q, y, q * 2, tone(road, WHITE, 9));
            }
        }
    }
    // Project broken tyre grooves, asphalt cuts and edge paint by world
    // distance. Their spacing, including under braking, is independent of FPS.
    if (w > 44) {
        int a0 = mag(m + 120) % 196;
        if (a0 <= 3) span(l, y, w * 2, tone(road, BLACK, 7));
        int rib = max(1, w / 92);
        for (int side = -1; side <= 1; side += 2) {
            int edge = x + side * w * 86 / 100;
            if (m % 73 < 53) span(edge - rib, y, 2 * rib, tone(road, BLACK, 7));
            if (m % 29 < 19) span(x + side * w * 39 / 100 - rib, y, rib, tone(road, WHITE, 3));
            int shoulder = x + side * w * 95 / 100;
            span(shoulder - rib, y, 2 * rib, (m / 7) & 1 ? tone(road, WHITE, 8) : tone(road, BLACK, 7));
        }
        if ((m + 400) % 637 < 41 && a.terrain == OPEN) {
            span(l, y, w * 2, tone(road, BLACK, 6));
        }
    }
    Ink paint = tone(p->stripe, p->cloud, fade);
    int sw = max(1, w / 47);
    if ((m / 39) & 1) {
        span(x - w / 3 - sw / 2, y, sw, paint);
        span(x + w / 3 - sw / 2, y, sw, paint);
    }
    if (a.terrain == FORK) {
        span(x - w / 6, y, w / 3, tone(road, BLACK, 15));
        span(x - w / 6, y, sw, SUN);
        span(x + w / 6 - sw, y, sw, SUN);
        if ((m / 19) & 1) span(x - w / 9, y, w * 2 / 9, tone(road, SUN, 14));
    }
    if ((m < 5 && m > -17) || (m >= r.end * 10 - 31 && m < r.end * 10)) {
        int cell = max(2, w / 12), parity = (m + 2000) / 6;
        for (int i = -12; i < 12; i++) span(x + i * cell, y, cell, (i + parity) & 1 ? WHITE : INK);
    }
    Ink curb = (m / 31) & 1 ? p->kerb : paint;
    for (int side = -1; side <= 1; side += 2) {
        int j = x + side * w;
        span(j - q * 2, y, q * 4, curb);
        span(j - q * 2, y, q / 2 + 1, tone(curb, BLACK, 7));
        span(j + q * 2, y, sw, tone(curb, BLACK, 15));
        span(j - side * q * 3 - sw / 2, y, sw, paint);
    }
}

static void pavement(void) {
    const Palette *p = colors + r.region;
    int skyline = base;
    horizon(160 + (int)r.heading, min(0, skyline - 174), max(178, skyline + 4));
    int z = -BACK_EDGE;
    for (int y = 479; y >= skyline; y--) {
        while (z < FAR && curve[z + BACK_EDGE + 1].y > y) z++;
        Scan a = curve[z + BACK_EDGE], b = curve[z + BACK_EDGE + 1];
        int n = max(1, a.y - b.y), t = a.y - y;
        a.x += (b.x - a.x) * t / n;
        a.w += (b.w - a.w) * t / n;
        int m = (int)(r.z * 10) + z * 10 + 10 * t / n;
        rows[y] = a;
        int fog = clamp((z - 54) / 7, 0, r.region == 2 ? 23 : 13);
        ground(y, a, m, fog);
    }
    // Rails are projected as strips rising above the verge. At bridges
    // and on the coast, horizontal gaps still reveal the sea below.
    for (int y = skyline + 1; y < 480; y++) {
        Scan a = rows[y];
        int h = max(1, a.w / 9);
        if (a.terrain == TUNNEL) continue;
        for (int side = -1; side <= 1; side += 2) {
            int x = a.x + side * a.w * 116 / 100;
            if (x < -40 || x > 520) continue;
            int q = max(1, h / 3), top = y - h;
            if (a.terrain == BRIDGE || a.terrain == COAST) {
                span(x - q, top, q * 2 + 1, tone(p->rail, INK, 6));
                span(x - q, y - h * 3 / 4, q * 2 + 1, tone(p->rail, INK, 17));
            }
        }
    }
}

static void queue(int kind, int id, int side, float z) {
    if (z < -3.2f || z > FAR || count >= MAX_SPRITES) return;
    int i = count++;
    while (i > 0 && sprites[i - 1].z < z) {
        sprites[i] = sprites[i - 1];
        --i;
    }
    sprites[i] = (Sprite){kind, id, side, z};
}
static void stage_objects(void) {
    count = 0;
    FOR (i, r.count)
        if (r.arc[i].type == TUNNEL && r.arc[i].end >= r.z - 4)
            queue(OVERHEAD, i, 0, high(-3, r.arc[i].begin - r.z));
    int start = (int)r.z / 9;
    for (int i = start; i <= start + 25; i++) {
        float z = i * 9 - r.z;
        if (z < -1) continue;
        Scan a = projection(z);
        if (a.terrain == TUNNEL) continue;
        if (z > 145 && i % 2) continue;
        for (int side = -1; side <= 1; side += 2) {
            if (a.terrain == COAST || a.terrain == BRIDGE || i % 2 == 0) queue(BEACON, i, side, z);
            bool outside = side * a.k < -29;
            if (outside && i % 2 == 0) {
                queue(SIGN, side < 0 ? 1 : -1, side, z);
                continue;
            }
            if (a.terrain == BRIDGE) {
                if (i % 3 == 0) queue(TREE, 8, side, z);
                continue;
            }
            if ((side == 1 || r.region != 0) && !(side == 1 && r.region == 5 && a.terrain == COAST)) {
                int distant = (i * 17 + side * 7 + r.region * 19 + r.id + 81) % 11;
                int pick = r.region == 3      ? (distant % 3 == 1 ? 6 : 4)
                           : r.region == 2    ? distant % 2
                           : distant % 4 == 0 ? 4
                                              : distant % 2;
                if ((i & 1) == 0 || z < 65) queue(CROSSING, pick, side, z + .75f);
            }
            if (side == -1 && r.region == 0) {
                if (i % 7 == 4)
                    queue(TREE, 7, side, z);
                else if (i % 34 == 7)
                    queue(TREE, 6, side, z);

                continue;
            }
            if (side == 1 && r.region == 5 && a.terrain == COAST) {
                if (i % 9 == 6) queue(TREE, 7, side, z);
                continue;
            }
            static const uint8_t objects[] = {0, 2, 4, 0, 10, 8, 3, 1, 4, 8, 9, 1, 2,  0, 5, 0,
                                              8, 2, 4, 3, 6,  0, 1, 8, 2, 4, 0, 5, 10, 9, 1, 11};
            int pick = (i + (side == 1 ? 0 : 17) + r.id * 3 + 32) % 32;
            int id = objects[pick];
            if ((i % 23) == 4 && r.region > 0 && r.region < 5) id = 7;
            if ((i % 4) == 0 && r.region == 3) id = 8;
            queue(TREE, id, side, z);
        }
    }
    if (r.z < 30) queue(ARCH, 0, 0, 22 - r.z);
    queue(ARCH, 1, 0, r.end - r.z);
    FOR (k, r.segments - 1) queue(CHECKPOINT, k, 0, r.stage_end[k] - r.z);
    FOR (i, r.n)
        if (r.item[i].used != 1 && r.item[i].z - r.z < 142) queue(PICKABLE, i, 0, r.item[i].z - r.z);
    float gap, pos;
    int pose, lift;
    if (visible_shadow(&gap, &pos, &pose, &lift)) queue(SHADOW, 0, 0, gap);
    if (r.task == VS) queue(RIVAL, r.rival, 0, r.foe_z - r.z);
}
static void arch(Scan a, int id) {
    int x = a.x, w = a.w * 114 / 100, y = a.y, h = w * 83 / 100, t = max(2, w / 20);
    if (w < 13) return;
    Ink c = id ? RED : NAVY;
    FOR (i, 2) {
        int j = x + (i ? 1 : -1) * w;
        box(j - t, y - h, 2 * t, h, INK);
        box(j - t + 1, y - h, t, h, c);
        for (int k = 1; k < 5; k++) box(j - t, y - h * k / 6, 2 * t, t / 2, WHITE);
    }
    if (y - h >= -2) {
        checkers(x - w - t, y - h - t * 4, 2 * (w + t), t * 5, t, INK, WHITE);
        plate(x - w / 2, y - h - t * 4, w, t * 5, t, c);
        if (w >= 56)
            center(x, y - h - t * 2 - (w >= 87 ? 9 : 7), w >= 87 ? M : S, WHITE, id ? "FINISH" : "START");
    }
}
#include "tunnel.h"
static void roadside(Sprite s, Scan a) {
    int side = s.side, w = a.w, x = a.x, y = a.y;
    int h = max(2, w / 9);
    switch (s.type) {
        case CHECKPOINT: {
            int ht = w * 105 / 100, bar = max(3, w / 4), y0 = y - ht, post = max(2, w / 20);
            int left = x - w - post, right0 = x + w;
            for (int i = 0; i < 2; i++) {
                int px = i ? right0 : left;
                box(px - 1, y0 - bar, post + 2, ht + bar, INK);
                box(px, y0, post, ht, MINT);
                for (int t = 1; t < 5; t++) box(px, y0 + t * ht / 6, post, post, INK);
            }
            box(left, y0 - bar - 1, 2 * (w + post), bar + 3, BLACK);
            box(left, y0 - bar, 2 * (w + post), bar, NAVY);
            int light = x + nearest(chrono_lane(s.id) * w);
            int q = max(2, w * 27 / 100);
            box(light - q, y0 - bar, q * 2, bar, PETROL);
            int c = bar / 2;
            for (int j = -1; j <= 1; j++) {
                int a0 = light + j * max(3, q / 2);
                line(a0 - c / 2, y0 - c - c / 3, a0, y0 - c + c / 3, max(1, bar / 10), MINT);
                line(a0 + c / 2, y0 - c - c / 3, a0, y0 - c + c / 3, max(1, bar / 10), MINT);
            }
            if (w >= 64) center(x - nearest(chrono_lane(s.id) * w), y0 - c - 8, S, WHITE, "CHECK");
            if (s.z > 0) {
                for (int i = 0; i < 5; i++) {
                    Scan stripe = projection(s.z + i * 1.2f);
                    int k = stripe.x + nearest(chrono_lane(s.id) * stripe.w);
                    int m = stripe.w * 28 / 100;
                    int thickness = 1 + stripe.w / 28;
                    box(k - m, stripe.y - thickness, m * 2, thickness, i % 2 ? PETROL : MINT);
                }
            }
            return;
        }
        case ARCH:
            arch(a, s.id);
            return;
        case BEACON:
            x += side * w * 116 / 100;
            box(x - h / 6, y - h, max(2, h / 3), h, INK);
            box(x - h / 6, y - h, max(1, h / 4), h * 3 / 4, WHITE);
            box(x - h / 6, y - h - 1, max(2, h / 3), max(1, h / 4), r.region == 3 ? PINK : RED);
            return;
        case OVERHEAD:
            tunnel(s.id);
            return;
        case SIGN: {
            x += side * w * 124 / 100;
            int q = max(2, w / 7);
            box(x - 1, y - 2 * q, 2, 2 * q, INK);
            box(x - q - 1, y - 3 * q - 1, q * 2 + 2, 2 * q + 2, WHITE);
            box(x - q, y - 3 * q, q * 2, 2 * q, INK);
            arrow(x, y - 2 * q, s.id, q * 2 / 3, max(1, q / 3), SUN);
            return;
        }
        case CROSSING: {
            int tall = r.region == 3 ? 260 : r.region == 2 ? 236 : 175;
            int ht = w * (tall + (s.id * 23) % 38) / 100;
            int col = x + side * w * (r.region == 3 ? 330 : 294) / 100;
            if (col + ht / 2 < 0 || col - ht / 2 >= 480) return;
            oval(col, y + 1, ht / 3, ht / 17, colors[r.region].bush);
            object(s.id, col, y + 1, ht, side < 0);
            return;
        }
        case TREE:
            break;
        default:
            return;
    }
    static const int scale[] = {137, 124, 40, 55, 167, 110, 213, 120, 102, 73, 66, 138};
    int id = s.id;
    int ht = scale[id] * w / 100;
    int gap = (id == 4 || id == 5 || id == 11 || id == 6) ? 180 : id == 7 ? 198 : 147;
    if (r.region == 0 && side < 0 && id == 7) {
        gap = 248;
        ht = ht * 3 / 4;
    }
    int col = x + side * w * gap / 100;
    if (col + ht / 2 < 0 || col - ht / 2 > 480) return;
    bool fly = (id == 7 && r.region >= 4);
    if (!fly) {
        bool water = r.region == 0 && side < 0;
        if (water && id == 6) {
            oval(col, y - 1, ht / 4, ht / 15, 0x432b);
            object(3, col, y + ht / 45, ht / 2, false);
        } else if (water) {
            oval(col, y, ht / 3, ht / 18, 0x055e);
            span(col - ht / 3, y + 1, ht * 2 / 3, 0xa7df);
        } else {
            oval(col - side * ht / 15, y, max(2, ht / 3), max(1, ht / 16), colors[r.region].bush);
            if (id == 8 && r.region == 3) {
                for (int j = 6; j > 0; j--)
                    oval(col, y, ht * j / 12, ht * j / 46, tone(0x29d0, PINK, 16 - 2 * j));
            }
        }
    } else
        y -= w + wave(r.t + s.id) * w / 7000;
    object(id, col, y + 1, ht, side == 1);
}

// Ground markings project along the same metre axis as the road.
static void pad(float z, float x, Ink color, int width, bool ramp) {
    Scan a = projection(z + 7), b = projection(z - 2);
    int ht = max(2, b.y - a.y), w = b.w * width / 100;
    int cx = a.x + nearest(a.w * x), ex = b.x + nearest(b.w * x);
    for (int y = a.y; y <= b.y; y++) {
        int j = y - a.y, extent = a.w * width / 100;
        int q = extent + (w - extent) * j / ht;
        int u = cx + (ex - cx) * j / ht;
        int lift = ramp ? a.w * 12 / 100 * (ht - j) / ht : 0;
        Ink c = (((j * 30) / ht) % 10) < 3 ? WHITE : color;
        span(u - q, y - lift, q * 2 + 1, c);
        span(u - q, y - lift, max(1, q / 7), INK);
        span(u + q - max(1, q / 7), y - lift, max(1, q / 7), INK);
        if (lift > 0) span(u - q, y - lift - 1, q * 2 + 1, c);
    }
}
static void token(Sprite s, Scan a) {
    Prop *p = r.item + s.id;
    int g = a.w, x = a.x + nearest(p->x * g), y = a.y, w = max(3, g / 7);
    if (x < -g || x > 480 + g) return;
    int time = r.t + r.frames / 2 + p->id * 13;
    int bob = wave(time * 9) * w / 5000;
    switch (p->kind) {
        case VAN: {
            int size = g * 94 / 100;
            oval(x, y, g / 4, g / 17, INK);
            if (absf(p->x - r.x) < .4f && s.z < 48 && r.draft > .1f) {
                for (int k = -1; k <= 1; k += 2) {
                    int tail = x + k * g / 5, end = player_center() + k * 41,
                        dist = max(3, player_height() - y);
                    FOR (j, 5) {
                        int t = (r.t * 2 + j * 20) % 100;
                        int a0 = tail + (end - tail) * t / 100, b0 = y + dist * t / 100;
                        int a1 = tail + (end - tail) * (t + 7) / 100, b1 = y + dist * (t + 7) / 100;
                        line(a0, b0, a1, b1, 2, j % 2 ? WHITE : MINT);
                    }
                }
            }
            traffic(p->skin, x, y - size / 11, size, (p->id % 3) + 1);
            if (p->blinker && s.z < 103) {
                int u = x + p->blinker * size / 7, h = max(2, size / 46);
                int hint = y - max(19, size * 3 / 10);
                if ((r.t / 10) & 1) circle(u, y - size / 48, h, SUN);
                int q = max(5, size / 15);
                box(x - q * 2, hint - q - 2, q * 4, 2 * q + 5, INK);
                arrow(x - p->blinker * q / 2, hint, p->blinker, q, max(2, q / 3), SUN);
                arrow(x + p->blinker * q / 2, hint, p->blinker, q, max(2, q / 3), SUN);
            }
            break;
        }
        case ENVELOPE: {
            w = max(7, (int)(g * .135f));
            int lift = w * 19 / 10;
            oval(x, y, w, w / 4, INK);
            int top = y - lift + bob;
            if (s.z < 56) circle(x, top, w * 5 / 4 + 2, INK);
            circle(x, top, w * 5 / 4, BLUE);
            mail(x, top, w * 3 / 4, WHITE, INK);
            box(x + w / 4, top - w / 3, max(2, w / 4), max(2, w / 4), RED);
            if (time % 60 < 27) sparkle(x + w, top - w, w / 3 + 1, LEMON);
            break;
        }
        case COIN: {
            w = max(4, g / 10);
            int dx = w / 4 + w * mag(wave(time * 14)) / 1390;
            int cy = y - w * 2 + bob;
            oval(x, y, w, w / 4, INK);
            oval(x, cy, dx + 1, w + 1, 0x9124);
            oval(x, cy, dx, w, SUN);
            oval(x, cy, dx * 2 / 3, w * 3 / 4, 0xe441);
            span(x - dx / 3, cy - w / 2, dx, WHITE);
            if (dx > 4) star(x, cy, w / 2, LEMON);
            break;
        }
        case JET:
        case RAMP: {
            int shape = p->kind == RAMP;
            Ink c = shape ? 0xfc00 : MINT;
            pad(p->z - r.z, p->x, c, 25, shape);
            int radius = max(4, g / 9);
            int cy = y - max(10, w * 2) + bob;
            oval(x, cy, radius + 1, radius + 1, INK);
            oval(x, cy, radius, radius, c);
            if (shape) {
                line(x - radius * 2 / 3, cy + radius / 4, x, cy - radius / 2, max(1, radius / 3), WHITE);
                line(x + radius * 2 / 3, cy + radius / 4, x, cy - radius / 2, max(1, radius / 3), WHITE);
            } else
                shock(x, cy, radius * 2 / 3, INK);
            break;
        }
        case GATE:
        case CLOCKBOX: {
            int half = max(8, g * 38 / 100);
            Ink c = p->kind == GATE ? BLUE : PETROL;
            int top = y - max(19, g * 63 / 100);
            pad(p->z - r.z, p->x, c, 36, false);
            for (int k = -1; k <= 1; k += 2) {
                int j = x + half * k, t = max(2, g / 23);
                box(j - t / 2, top, t, y - top, INK);
                box(j - t / 2, top, t / 2, y - top, MINT);
                int off = k < 0 ? j : j - half / 3;
                box(off, top, half / 3, half / 2, WHITE);
                box(off, top, half / 3, half / 3, c);
                arrow(off + half / 6, top + half / 6, -k, half / 10, max(1, t / 3), WHITE);
            }
            box(x - half, top, 2 * half, max(3, g / 14), c);
            if (p->kind == CLOCKBOX) {
                circle(x, top, g / 8, MINT);
                line(x, top, x, top - g / 12, 2, NAVY);
                line(x, top, x + g / 16, top, 2, NAVY);
            } else
                mail(x, top, max(3, g / 9), WHITE, INK);
            break;
        }
        case BLOCK: {
            int half = g / 4, ht = max(6, g / 5), t = max(2, g / 22);
            oval(x, y, half, ht / 4, INK);
            for (int i = -1; i <= 1; i += 2) box(x + i * half * 3 / 4 - t / 2, y - ht, t, ht, INK);
            box(x - half - 1, y - ht - 1, 2 * half + 2, ht * 3 / 4 + 2, INK);
            FOR (j, ht * 3 / 4) {
                span(x - half, y - ht + j, 2 * half, RED);
                FOR (k, 3)
                    span(x - half + k * half * 2 / 3 + (ht - j) / 3, y - ht + j, max(1, half / 3), PAPER);
            }
            if ((r.frames / 8) & 1) circle(x, y - ht - 2, max(2, t / 2), SUN);
            break;
        }
        case HAZARD: {
            int half = g * 29 / 100, t = max(3, g / 13), r0 = r.region;
            if (r0 == 0 || r0 == 4 || r0 == 3) {
                Ink c = r0 == 4 ? 0xbf9f : r0 == 3 ? 0x525f : 0x3c5b;
                oval(x, y, half, t, c);
                oval(x + half / 2, y - t, half / 2, t / 2, c);
                span(x - half / 2, y - t / 2, half, WHITE);
                span(x, y + t / 2, half * 2 / 3, MINT);
            } else if (r0 == 1) {
                oval(x, y, half, t, INK);
                FOR (i, 3) {
                    int xx = x + (i - 1) * t * 2, yy = y - t - (i % 2) * t;
                    circle(xx, yy, t, SUN);
                    circle(xx, yy + 1, t * 4 / 5, 0xfc00);
                    box(xx, yy - t, t, t / 3 + 1, 0x3ec5);
                }
            } else if (r0 == 2) {
                box(x - half, y - t * 2, half * 2, 2 * t, 0x8244);
                circle(x + half, y - t, t, 0xd56e);
                circle(x + half, y - t, t / 2, 0x8aa8);
            } else {
                FOR (j, 3) {
                    int xx = x - half + ((r.t * 3 + j * 5) % max(1, half));
                    span(xx, y - t * (1 + j), half, WHITE);
                    arrow(xx + half, y - t * (1 + j), 1, t / 2, 2, MINT);
                }
            }
            int u = y - t * 4 - 5;
            int q = max(4, t);
            circle(x, u, q + 1, INK);
            circle(x, u, q, RED);
            box(x - q / 6, u - q * 2 / 3, max(1, q / 3), q, WHITE);
            box(x - q / 6, u + q / 2, max(1, q / 3), max(1, q / 4), WHITE);
            break;
        }
        default:
            break;
    }
}
static void rival_car(Scan a, float gap) {
    int size = a.w * 94 / 100, x = a.x + nearest(r.foe_x * a.w), y = a.y;
    oval(x, y, a.w / 4, a.w / 16, INK);
    if (r.foe_fx) {
        FOR (k, 2)
            line(x + (k ? 1 : -1) * size / 9, y - size / 11, x + (k ? 1 : -1) * size / 9,
                 y + size / 6 + (r.frames % 2) * 4, max(2, size / 22), SUN);
    }
    opponent(x, y - size / 10, nearest(r.foe_yaw), size);
    if (gap > 2 && gap < 100) {
        int d = y - size * 3 / 8 - 8;
        plate(x - 20, d - 20, 40, 21, 4, INK);
        center(x, d - 18, S, hue[r.rival], names[r.rival]);
        FOR (i, 6) span(x - 6 + i, d + i, 12 - 2 * i, hue[r.rival]);
    }
}
void sparks(int x, int y, Ink color, int amount, int kind) {
    FOR (i, amount) {
        Particle *p = r.fx + (r.next_fx++ % FX_LIMIT);
        uint32_t h = noise(r.t * 1223u + r.next_fx * 83u + 31u);
        *p = (Particle){.kind = kind,
                        .life = 13 + (int)((h >> 8) % 13),
                        .x = x,
                        .y = y,
                        .c = color,
                        .size = 2 + (int)(h % 5),
                        .vx = ((int)(h % 201) - 100) * .047f,
                        .vy = -1 - (int)((h >> 9) % 9) * .41f};
        if (kind == 0) {
            p->vy = 1 + (int)(h % 4);
            p->vx *= .54f;
        }
        if (kind == 2) {
            p->size = 4 + (h % 6);
            p->vx = p->vx * .49f - r.yaw * .24f;
            p->vy = 1.8f;
        }
    }
}
static void draw_particles(bool front) {
    FOR (i, FX_LIMIT) {
        Particle p = r.fx[i];
        if (p.age >= p.life || front != (p.kind == 1)) continue;
        int x = (int)p.x, y = (int)p.y, rad = p.size * (p.life - p.age) / p.life;
        if (p.kind == 2) {
            int s = rad + p.age / 2;
            if (p.c != CLOUD) circle(x, y, s, p.c);
            circle(x + 2, y, s * 3 / 4, WHITE);
        } else if (p.kind == 1)
            sparkle(x, y, rad, p.c);
        else
            line(x, y, x + nearest(p.vx * 3), y + nearest(p.vy * 2), rad / 2 + 1, p.c);
    }
}
#include "chase.h"
#include "cockpit.h"

static void climate(void) {
    int d = r.region;
    int t = r.frames;
    if (save.flags & REDUCE) return;
    int n = r.arc[r.bend].type == TUNNEL ? 0 : d == 3 ? 72 : d == 4 ? 65 : d == 0 ? 0 : 15;
    FOR (i, n) {
        uint32_t h = noise(i * 3571u);
        int y = ((int)(h % 481) + t * (d == 3 ? 14 : 1 + i % 4)) % 480;
        int x = ((int)(h % 867) + wave(t * 3 + 61 * i) / 27 + 560 + t * (d == 3 ? -3 : 1)) % 560;
        if (x < 0) x += 560;
        if (d == 3)
            line(x, y, x - 2, y + 7, 1, 0x853e);
        else if (d == 4)
            box(x, y, i % 3 + 1, i % 3 + 1, WHITE);
        else if (d == 1 || d == 5)
            line(x, y, x - 3, y + 1, 2, i & 1 ? SUN : 0xfc43);
        else if (d == 2)
            sparkle(x, y, 2, LEMON);
    }
    airflow();
}
void race_render(void) {
    lay_track();
    pavement();
    stage_objects();
    bool drawn = cockpit();
    FOR (i, count) {
        Sprite s = sprites[i];
        if (!drawn && s.z < -.4f && !r.air && !(r.skill && r.car == 4)) {
            our_car();
            drawn = true;
        }
        Scan a = projection(s.z);
        if (s.type == RIVAL)
            rival_car(a, s.z);
        else if (s.type == SHADOW) {
            float gap, pos;
            int pose, lift;
            if (visible_shadow(&gap, &pos, &pose, &lift)) {
                int x = a.x + nearest(pos * a.w), size = a.w * 94 / 100;
                int y = a.y - size / 10 - lift * size / 223;
                shadow_pose(x, y, pose, size, clamp((int)(gap + 10), 9, 24));
                if (gap > 4) {
                    int j = y - size * 29 / 100;
                    span(x - size / 5, j, size * 2 / 5, INK);
                    span(x - size / 5, j + 1, size * 2 / 5, MINT);
                }
            }
        } else if (s.type == PICKABLE)
            token(s, a);
        else
            roadside(s, a);
    }
    if (!drawn) our_car();
    climate();
    if (cockpit()) {
        draw_particles(true);
        cockpit_panel();
    }
    hud();
}
