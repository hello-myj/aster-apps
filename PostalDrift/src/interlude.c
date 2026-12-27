#include "game.h"

// All layers are projected individually. The hills, roadside posts and
// foreground rail move at different rates; the vehicle is a rotated voxel
// frame. The pictures are never deformed to fake driving motion.
static void flyby(int d, int t, int phase) {
    const Ink far[] = {0x02d7, 0xe5a8, 0x242b, 0x11cd, 0x9d7b, 0xec2e};
    const Ink close[] = {0x2f3d, 0x95a6, 0x4532, 0xa31c, 0xef9f, 0xff38};
    const Ink street[] = {0x52ce, 0x7a8d, 0x42ac, 0x192e, 0x8495, 0x72ac};
    const char *const clock[] = {"07:07", "17:36", "18:40", "00:07", "04:56", "05:44"};
    bool quiet = save.flags & REDUCE;
    int shift = phase * 83 + d * 47;
    int middle = t * 90 / 1000 + shift;
    int mid = 152 + wave(shift + t / 12) * 127 / 1024;
    horizon(mid, 0, 183);
    for (int y = 178; y < 210; y++) {
        int k = y - 178;
        span(0, y, 480, tone(far[d], close[d], k));
        FOR (i, 4) {
            int a = (int)(noise((uint32_t)(i * 53 + k)) % 611);
            span(562 - (a + middle / 3) % 612, y, 9 + ((k + i * 11) % 26), tone(close[d], WHITE, k % 16));
        }
    }
    if (d == 4) {
        line(0, 69, 479, 19, 2, INK);
        for (int j = 0; j < 3; j++) {
            int x = 565 - (t / 20 + 177 * j) % 530;
            object(7, x, 127 - x * 50 / 480, 66, false);
        }
    } else if (d == 0 || d == 5) {
        int x = 535 - (t / 47 + shift) % 665;
        object(7, x, d == 0 ? 190 + wave(t) / 428 : 130 + wave(t / 3) / 102, 88, false);
        if (d == 0)
            FOR (i, 3) {
                int g = 96 + 41 * i + wave(t / 7 + i * 21) / 21,
                    y = 56 + 6 * i + wave(t / 2 + i * 113) / 130;
                int h = wave(t * 2 + i * 110) / 200;
                line(g - 9, y - h, g, y, 2, WHITE);
                line(g + 9, y - h, g, y, 2, WHITE);
            }
    } else {
        FOR (i, 4) {
            int x = 620 - (middle / 2 + 169 * i) % 676;
            int id = i == 1 ? 6 : i == 2 ? 4 : d == 3 ? 6 : 0;
            object(id, x, 206, 75 + 23 * (i % 3), i % 2);
        }
    }
    if (phase == 2) {
        object(d == 0 ? 6 : d == 1 ? 5 : d == 2 ? 6 : d == 3 ? 7 : d == 4 ? 4 : 6, 365, 207, 188, false);
        object(1, 91, 209, 128, false);
    }
    box(0, 206, 480, 14, INK);
    box(0, 210, 480, 4, d == 3 ? MINT : PAPER);
    FOR (i, 10) {
        int x = 536 - (middle * 2 + i * 64) % 640;
        box(x, 194, 6, 22, NAVY);
        box(x, 194, 3, 22, WHITE);
        box(x, 194, 5, 4, RED);
    }
    span(0, 199, 480, WHITE);
    box(0, 220, 480, 106, street[d]);
    for (int j = 220; j < 310; j++) {
        int y = j - 220;
        int x = 518 - (t * (2 + y / 43) / 6 + y * 31) % 587;
        span(x, j, 15 + y / 2, tone(street[d], INK, 6));
    }
    box(0, 225, 480, 3, PAPER);
    FOR (i, 5) plate(550 - (t * 13 / 25 + 156 * i + shift) % 780, 269, 93, 6, 9, SUN);
    for (int j = 0; j < 3; j++) {
        int x = 670 - (middle * 2 + j * 300) % 900;
        if (phase != 2)
            object(j == 1   ? 8
                   : d == 0 ? 0
                   : d == 4 ? 1
                            : 2,
                   x, 217,
                   j == 1   ? 128
                   : j == 2 ? 124
                            : 82,
                   j == 2);
    }
    int x = 224 + wave(t / 4 + shift) * 37 / 1024;
    int pose = 16 + wave(t / 5 + shift) / 370;
    int height = 221 + wave(t * 2) / 900;
    oval(x, 261, 114, 16, BLACK);
    if (d == 3) {
        for (int i = 0; i < 15; i++) {
            span(x - 86 + wave(137 * i + t) / 55, 263 + i, 156 - i * 6, tone(MINT, NIGHT, i + 14));
        }
        for (int j = 0; j < 40; j++) span(x + 92 + j * 3, 240 - j / 4, 75, 0xffb4);
    }
    FOR (i, 8) {
        int xx = x - 127 - (t / 4 + 27 * i) % 110;
        span(xx, 246 + i * 3, 12 + (i * 29) % 32, i & 1 ? CLOUD : MINT);
    }
    vehicle(x, height, pose, 271, save.paint[save.car]);
    FOR (i, 10) {
        int u = 537 - (t * 7 / 10 + i * 81) % 810;
        box(u, 283, 11, 49, INK);
        box(u, 283, 7, 49, 0x9cf5);
        box(u + 2, 284, 5, 6, d == 3 ? PINK : RED);
    }
    box(0, 293, 480, 9, NAVY);
    box(0, 293, 480, 4, CLOUD);
    if (!quiet) {
        FOR (i, d == 4 || d == 3 ? 65 : 13) {
            unsigned k = noise(i + 83u);
            int xx = 528 - (t / (d == 3 ? 6 : 9) + (int)(k % 560)) % 560;
            int yy = ((int)(k % 269) + t / (d == 3 ? 2 : 11)) % 306;
            if (d == 3)
                line(xx, yy, xx - 5, yy + 10, 1, 0x85ff);
            else if (d == 4)
                box(xx, yy, 2, 2, WHITE);
            else if (d == 1 || d == 5)
                line(xx, yy, xx + 4, yy + 1, 2, i & 1 ? CORAL : SUN);
            else if (d == 2)
                sparkle(xx, yy, 2, LEMON);
        }
    }
    plate(12, 48, 181, 31, 5, INK);
    text(26, 55, S, WHITE, clock[d]);
    text(81, 55, S, hue[d + 1], bylines[d]);
}

static void face_off(int d, int elapsed) {
    int gap = max(0, 355 - elapsed);
    int dx = gap * gap / 295;
    strip(0, 318);
    for (int j = 0; j < 2; j++) {
        int id = j ? d + 1 : 0;
        int x = j ? 89 + dx : -dx;
        int y = j ? 176 : 45;
        int sign = j ? -1 : 1;
        int u = j ? -14 + dx : 349 - dx;
        box(x, y, 392, 103, hue[id]);
        cut_in(id, x, y + 2, 392);
        plate(u, y, 150, 102, 24, INK);
        plate(u, y + 87, 150, 5, 4, hue[id]);
        text(u + 34, y + 20, L, WHITE, names[id]);
        text(u + 34, y + 53, S, hue[id], car_names[id]);
        for (int i = 0; i < 9; i++) {
            int px = sign * ((elapsed / 2 + i * 56) % 552 - 48);
            span(j ? 480 - px : px, y + i % 2 * 93 + i / 2, 28, hue[id]);
        }
    }
    plate(190, 135, 107, 58, 24, BLACK);
    plate(186, 131, 107, 58, 24, SUN);
    center(241, 147, L, INK, "V S");
    checkers(0, 284, 480, 12, 6, NAVY, INK);
}
static void seal(int d, int t) {
    horizon(142, 0, 310);
    shade(0, 0, 480, 310, INK, 14);
    int n = clamp(t + 120, 0, 430);
    int x = 235 + (430 - n) * (430 - n) / 770;
    box(x - 132, 65, 266, 203, NIGHT);
    paper(x - 136, 58, 266, 202);
    postage(d, x - 106, 84, 148);
    box(x + 61, 91, 1, 137, 0xb639);
    text(x + 74, 109, M, INK, "回");
    text(x + 74, 134, M, INK, "信");
    text(x + 74, 159, M, INK, "单");
    char s[12];
    format(s, "%02d", d + 1);
    center(x + 84, 195, M, RED, s);
    if (t > 360)
        FOR (i, 7) {
            int a = wave(t + i * 337);
            if (a > 0)
                sparkle(x + wave(i * 151) * 148 / 1024, 161 + wave(256 + i * 151) * 96 / 1024, a / 76,
                        LEMON);
        }
}
void illustration(int id, bool last) {
    int d = v.chapter;
    int t = save.flags & REDUCE ? 730 : v.age;
    if (!last && (v.step == 3 || v.step == 4 || v.step == 8 || v.step == 10)) {
        world_load(d);
        car_load(save.car, 0);
        flyby(d, t, v.step == 8 ? 2 : v.step == 10 ? 3 : 1);
    } else if (!last && v.step == 13)
        face_off(d, t);
    else if (!last && (v.step == 6 || v.step == 17)) {
        world_load(d);
        seal(d, t);
    } else {
        print_at(id, 0, 0, 480, 320);
        if (last && !(save.flags & REDUCE))
            FOR (j, 16) {
                unsigned h = noise(259 * j + 621);
                int y = (v.time / 12 + (int)(h % 480)) % 480;
                int x = (int)(h % 480) + wave(27 * j + v.time / 4) / 55;
                if (y > 312 || y < 5 || (x > 80 && x < 387)) continue;
                if (v.secret)
                    line(x, y, x + 5, y + 2, 3, hue[j % 7]);
                else
                    sparkle(x, y, 2 + mag(wave(v.time + 107 * j)) / 182, LEMON);
            }
    }
}
