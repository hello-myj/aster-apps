// Positions in anchors.h are the projected axle, light and tailpipe pairs
// on each 128 x 112 car. Keep every contact effect on its part at all yaws.
static int pose_of_car(void) {
    return clamp(nearest(r.yaw), -8, 8);
}
static int car_width(void) {
    return (curve[BACK_EDGE].w * 94) / 100 + max(0, r.air / 5);
}
static int anchor(int n, int pose, int extent) {
    int d = rear_anchor[r.car][pose + 8][n];
    return (d * extent + sign(d) * 64) / 128;
}
void burnout_particles(void) {
    if (cockpit()) return;
    int x = player_center(), y = player_height();
    int pose = pose_of_car(), w = car_width();
    Ink tint = r.charge >= 50 && r.streak <= 7 ? SUN : r.charge >= 24 ? MINT : CLOUD;
    FOR (i, 2) {
        int u = x + anchor(i * 2, pose, w), h = y + anchor(1 + i * 2, pose, w);
        sparks(u, h, tint, 1, 2);
        if (r.charge >= 24 && !(save.flags & REDUCE)) sparks(u, h, tint, 1, 0);
    }
}
static void flame(int x, int y, int angle, int power, int side, Ink c) {
    int spread = power > 50 ? 9 : 6;
    for (int j = 0; j < power; j++) {
        int t = 1 + (power - j) * spread / power;
        int u = x + side * j / 15 - j * angle / 12 + wave(j * 20 + r.frames * 33) / 400;
        span(u - t, y + j, t * 2 + 1, r.skill ? tone(c, RED, 17) : BLUE);
        span(u - t * 3 / 4, y + j, t * 3 / 2 + 1, c);
        if (j * 4 < power * 3) span(u - t / 3, y + j, t * 2 / 3 + 1, WHITE);
    }
}
static void our_car(void) {
    int x = player_center(), y = player_height(), pose = pose_of_car(), w = car_width();
    int contact = bank + w / 32;
    Ink tint = r.skill ? hue[r.car] : r.spool > .4f ? LEMON : MINT;
    int wide = w * (27 + mag(pose) * 2) / 128;
    // A low contact shadow follows the chassis, with a smaller, separate
    // ground shadow during a jump. Drift marks start at the wheels.
    int lift = bank - curve[BACK_EDGE].w * 11 / 128 - y;
    oval(x, contact + 2, max(20, wide - lift / 4), max(6, w / 17 - lift / 10), 0x2128);
    if (!r.air) {
        int axis = (anchor(0, pose, w) + anchor(2, pose, w)) / 2;
        int height = (anchor(1, pose, w) + anchor(3, pose, w)) / 2;
        oval(x + axis, y + height - 2, w / 6, w / 27, BLACK);
        oval(x - axis / 2, contact - 3, max(wide - 5, w / 6), w / 24, 0x1084);
    }
    FOR (i, 2) {
        int side = i ? 1 : -1;
        int tx = x + anchor(i * 2, pose, w), ty = y + anchor(1 + i * 2, pose, w);
        int lamp = x + anchor(i * 2 + 4, pose, w), ly = y + anchor(i * 2 + 5, pose, w);
        if (!r.air) {
            oval(tx, ty - 1, max(5, w / 27), 3, BLACK);
            if (r.drift > .15f || r.brake || r.hit) {
                int dx = nearest((tx - 240) * .63f - r.vx * 49) - pose * 3;
                line(tx, ty, tx + dx, ty + 143, 7, 0x20e8);
                line(tx + 1, ty, tx + dx + 1, ty + 143, 2, 0x1085);
            }
            if (r.region == 3 || r.region == 4 || r.brake) {
                int length = r.brake ? 51 : 30;
                FOR (j, length) {
                    int c = lamp + wave(j * 63 + r.frames * 66) / 320 + j * (lamp - 240) / 192;
                    int half = 4 + mag(wave(j * 382 + r.frames * 29)) / 159;
                    span(c - half, ty + 1 + j, half * 2,
                         tone(RED, colors[r.region].road, 12 + j * 19 / length));
                }
            }
        }
        if (r.boost || r.draft > .3f || r.throttle) {
            int len = r.boost ? 48 + nearest(r.surge * 30) : r.throttle ? 21 : 14;
            int ex = x + anchor(8 + i * 2, pose, w), ey = y + anchor(9 + i * 2, pose, w);
            if (!i || ex != x + anchor(8, pose, w))
                flame(ex, ey, pose, len + wave(r.frames * 178) / 139, side, tint);
        }
        if (r.brake || r.overheat || r.hit) {
            circle(lamp, ly, 6, RED);
            circle(lamp, ly, 3, SUN);
        }
    }
    if (r.shield || r.guard) {
        FOR (i, 108) {
            int u = (r.frames * 4 + i * 10) & 1023;
            int a = x + wave(u) * (wide + 19) / 1024, b = y + wave(u + 256) * 42 / 1024;
            if ((i / 9) % 2) box(a, b, 3, 3, tint);
        }
    }
    draw_particles(false);
    vehicle(x, y, pose, w, r.paint);
    if ((r.brake || r.hit) && !r.air)
        FOR (i, 2) {
            int u = x + anchor(4 + 2 * i, pose, w), b = y + anchor(5 + 2 * i, pose, w);
            box(u - 5, b - 2, 11, 5, RED);
            box(u - 4, b - 1, 9, 2, LEMON);
        }
    draw_particles(true);
}

static void airflow(void) {
    // Streaks follow rays from the vanishing point and lengthen as they
    // cross the edge of the lens. Reserve the central sight line for hazards.
    if (r.ready || r.speed < 29) return;
    float drive = limit((r.speed - 30) / 45.f, 0, 1);
    int lines = nearest(17 * drive + 28 * r.surge) +
                (r.boost      ? 15
                 : r.throttle ? 7
                              : 0) +
                (r.whip ? 10 : 0);
    int origin = 240 + nearest(r.curve * 38 - r.cam * 11);
    FOR (i, lines) {
        uint32_t h = noise(i * 871u + 191u);
        int side = (h & 1) ? 1 : -1;
        if (r.whip && i < 10) side = r.pass_side;
        int radius = (int)(h % 141) + 100;
        int u = (int)(r.z * (2.5f + ((h >> 8) % 41) * .038f)) % radius;
        int along = (int)((h >> 16) % 256) - 69;
        int dist = 125 + u * 197 / radius;
        if (side < 0 && origin > 270) dist += 13;
        int tail = nearest((r.surge * 28 + drive * 18 + (r.whip ? 24 : 4)) * (.35f + u * .9f / radius));
        int x = origin + side * dist, y = grade + dist * along / 179;
        if (x < 0 || x >= 480 || y < 52 || y > 394 || mag(x - player_center()) < 82) continue;
        Ink c = (r.hit > 10) ? CORAL : (r.whip && i < 10) ? LEMON : r.boost && (h % 3 == 0) ? MINT : WHITE;
        int a = (r.boost || r.whip) ? 27 : r.throttle ? 21 : 12;
        FOR (j, tail) {
            int px = x + j * side, py = y + j * along / 179;
            if ((unsigned)px >= 480 || (unsigned)py >= 396) continue;
            Ink *p = pixel(px, py);
            *p = tone(*p, c, a * (tail - j) / tail);
            if (r.surge > .58f && py > 0) put(px, py - 1, *p);
        }
    }
    if (r.surge > .50f) {
        int q = clamp(nearest((1 - r.surge) * 260), 0, 128);
        FOR (i, 96) {
            int u = wave(i * 11), v0 = wave(i * 11 + 256);
            int x = player_center() + (76 + q * 2) * u / 1024;
            int y = player_height() + (36 + q) * v0 / 1024;
            if (y < 156 || y > 394 || (i % 9 == 0)) continue;
            line(x, y, x + u / 56, y + v0 / 120, 1 + (i % 4 == 0),
                 i & 1     ? WHITE
                 : r.skill ? hue[r.car]
                           : MINT);
        }
    }
}
