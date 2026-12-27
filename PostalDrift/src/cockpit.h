// Alternate windshield view. The wheel and gauges are drawn as rigid parts;
// the projected road uses a forward, lower camera on the steering column.
static void dial(int x, int y, int value, int danger, Ink light) {
    circle(x, y, 25, 0x6b94);
    circle(x, y, 23, INK);
    circle(x, y, 20, 0x0827);
    FOR (i, 16) {
        int theta = -352 + i * 45, dx = wave(theta), dy = -wave(theta + 256);
        Ink c = i >= danger ? CORAL : light;
        line(x + dx * 16 / 1024, y + dy * 16 / 1024, x + dx * 19 / 1024, y + dy * 19 / 1024, i % 3 ? 1 : 2,
             c);
    }
    int needle = -352 + clamp(value, 0, 1000) * 675 / 1000;
    line(x, y, x + wave(needle) * 16 / 1024, y - wave(needle + 256) * 16 / 1024, 2, RED);
    circle(x, y, 3, WHITE);
}
static void driving_glove(int x, int y, int side) {
    // Dark leather cuff, palm and three curled fingers in the courier livery.
    line(x + side * 35, y + 63, x, y + 7, 31, 0x1807);
    line(x + side * 35, y + 64, x, y + 9, 25, 0xb104);
    line(x + side * 42, y + 56, x + side * 9, y + 20, 11, 0xf208);
    circle(x, y, 18, BLACK);
    circle(x, y, 16, 0xb104);
    FOR (k, 3) {
        int tx = x - side * (2 + k * 2), ty = y - 14 + k * 8;
        line(tx + side * 8, ty, tx - side * 7, ty + 4, 9, 0x4804);
        line(tx + side * 7, ty, tx - side * 6, ty + 3, 6, RED);
        line(tx + side * 5, ty - 2, tx - side * 5, ty + 1, 2, CORAL);
    }
    int u = x - 10 * side;
    circle(u, y + 10, 9, 0x4006);
    circle(u, y + 9, 7, RED);
    line(u, y + 7, u - side * 4, y + 3, 5, 0xfdd2);
    line(x + 7 * side, y + 20, x - 10 * side, y + 24, 7, INK);
    line(x + 6 * side, y + 20, x - 8 * side, y + 23, 2, 0xd699);
}
static void cockpit_panel(void) {
    int steering = nearest(r.yaw * 8 + r.vx * 16);
    int bob = (save.flags & REDUCE) ? 0 : kick + wave(r.t * 81) / 910;
    int h = 331 + bob;
    Ink accent = hue[r.car];
    FOR (side, 2) {
        int s = side ? 1 : -1, edge = side ? 479 : 0;
        // The A pillars frame the lower corners without masking approaching turns.
        for (int j = 0; j < 153; j++) {
            int w = 1 + j * j / 344;
            span(s < 0 ? 0 : 480 - w, h - 151 + j, w, BLACK);
            span(s < 0 ? w - 5 : 480 - w + 1, h - 151 + j, 4, 0x4350);
        }
        int t = edge - s * 36;
        line(t, h - 5, t - s * 34, h - 29, 8, 0x1907);
        FOR (j, 28) {
            int w = 46 - mag(12 - j) / 2;
            int p = t - w / 2 - s * j / 4;
            span(p, h - 47 + j, w, INK);
            if (j > 1 && j < 25) {
                span(p + 3, h - 47 + j, w - 6, j < 13 ? colors[r.region].sky : colors[r.region].bitumen);
                if (j > 12) span(t - s * (j - 12) * 2, h - 47 + j, 2, WHITE);
            }
            if (j < 3) span(p + 1, h - 47 + j, w - 2, accent);
        }
        if (r.task == VS && r.foe_z < r.z && (r.foe_x >= r.x) == side) {
            int q = clamp(22 - nearest((r.z - r.foe_z) * .3f), 5, 22);
            box(t - q / 2, h - 37, q, q / 2 + 2, hue[r.rival]);
            span(t - q / 2, h - 35, q, LEMON);
        }
    }
    for (int i = 0; i < 480; i++) {
        int k = mag(240 - i), height = h + 1 - k * k / 4050;
        int canopy = height - (k > 195 ? 10 : 4);
        box(i, canopy, 1, height - canopy + 1, tone(accent, BLACK, 11));
        put(i, canopy, WHITE);
        int dash = height + 8 - k / 52;
        box(i, height, 1, dash - height + 1, 0x420e);
        box(i, dash, 1, 480 - dash, 0x10a7);
        put(i, height, 0x8532);
        put(i, dash + 6, 0x524e);
    }
    // Reflect the road lights on the hood and cover the leading edge with
    // a layered instrument binnacle.
    FOR (i, 2) {
        int x = i ? 345 : 135;
        plate(x - 15, h - 3, 30, 4, 4, WHITE);
        int a = i ? 407 : 73;
        box(a - 33, h + 14, 66, 35, NIGHT);
        box(a - 31, h + 16, 62, 29, BLACK);
        FOR (j, 4) box(a - 30, h + 18 + 6 * j, 60, 2, 0x42b1);
        box(a - 4, h + 23, 8, 8, MUTE);
    }
    oval(240, h + 46, 131, 54, 0x324f);
    oval(240, h + 49, 130, 54, BLACK);
    int cx = 240 + steering / 16, cy = h + 70;
    dial(208, h + 25, nearest(r.speed * 12), 13, MINT);
    dial(272, h + 25, r.heat, 12, SUN);
    plate(135, h + 33, 23, 9, 3, RED);
    plate(317, h + 33, 23, 9, 3, RED);
    // Horizontal bands of a perspective-compressed, rotating steering wheel.
    for (int i = -77; i <= 77; i++) {
        int y = cy + i * 79 / 100;
        int a = (int)__builtin_sqrtf((float)max(0, 78 * 78 - i * i));
        int b = (int)__builtin_sqrtf((float)max(0, 62 * 62 - i * i));
        for (int side = -1; side <= 1; side += 2) {
            int x = side < 0 ? cx - a : cx + b;
            span(x, y, a - b + 2, BLACK);
            span(x + 2, y, a - b - 2, 0x190a);
            if (a > b + 8) span(x + 3, y, 3, 0x414e);
        }
    }
    int yaw = clamp(steering, -90, 90);
    int dx = wave(yaw), dy = wave(yaw + 256);
    line(cx + dx * 63 / 1024, cy - dy * 50 / 1024, cx + dx * 77 / 1024, cy - dy * 60 / 1024, 5, SUN);
    FOR (k, 2) {
        int side = k ? 1 : -1;
        int x = cx + side * dy * 62 / 1024 + dx * 30 / 1024;
        int y = cy + (side * dx * 46 - dy * 27) / 1024;
        line(cx, cy, x, y, 14, INK);
        line(cx, cy, x, y, 7, GREY);
        driving_glove(x, y, side);
    }
    circle(cx, cy, 24, 0x4a70);
    circle(cx, cy, 21, INK);
    mail(cx, cy - 6, 12, PAPER, accent);
    if (r.region == 3 && !(save.flags & REDUCE) && r.arc[r.bend].type != TUNNEL) {
        int a = (wave(r.t * 8) + 1024) * 176 / 2048;
        FOR (j, 2) {
            int x = 183 + j * 177, u = x - wave(a) * 119 / 1024, y = h - wave(a + 256) * 125 / 1024;
            line(x, h, u, y, 2, 0x296d);
            line(u, y, u - 55 * wave(a) / 1024, y - 55 * wave(a + 256) / 1024, 4, INK);
        }
    }
}
