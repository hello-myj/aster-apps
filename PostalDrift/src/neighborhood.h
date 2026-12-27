// Street furniture, coastlines and weather for the overhead districts.
// All placements use block coordinates, so buildings never pop between
// frames and changes of weather don't affect a delivery's destination.
static int sky_mode(void) {
    if (!u.weather) return u.d == 3 ? 2 : u.d == 4 ? 3 : 0;
    return u.weather;
}
static Ink lawn(void) {
    return sky_mode() == 3 ? 0xd73e : green[u.d];
}
static void fence(int x, int y, int width, Ink base0) {
    Ink bright = tone(base0, PAPER, 15);
    box(x, y - 6, width, 5, base0);
    box(x, y - 6, width, 1, bright);
    for (int i = 1; i < width; i += 18) {
        box(x + i, y - 10, 4, 13, NIGHT);
        box(x + i, y - 10, 3, 11, base0);
        box(x + i, y - 11, 3, 2, bright);
    }
}
static void ripples(int left, int top, int right, int bottom) {
    // The water plane extends beyond the streets. Sample it in world
    // coordinates while the slower glints drift independently.
    int d = u.d, t = v.time / 75;
    bool wet = d == 0 || d == 3;
    Ink tint = wet ? d == 0 ? 0x0379 : 0x11ac : deep[d];
    FOR (y, 480) {
        int x0 = left, x1 = right;
        if (y < top || y > bottom) x0 = x1 = 480;
        if (x0 <= 0 && x1 >= 480) continue;
        int iy = y - ty(0) + 1000;
        unsigned h = noise(iy * 631u);
        int z = wave(iy * 5 + t) / 155 + 9;
        Ink c = tone(tint, d == 0 ? 0x36ff : d == 3 ? 0x4196 : lawn(), clamp(z + (h & 3), 0, 31));
        span(0, y, 480, c);
        if (wet) {
            for (int i = 0; i < 6; i++) {
                unsigned p = noise(h + i * 31497u + t / 9);
                int col = (int)((p >> 4) % 632) + tx(0) / 4 - 29;
                if (col > 480 || col < -33) continue;
                int k = wave(iy * 9 + i * 251 + t * 5) / 64;
                int n = 3 + (int)(p % 37);
                Ink shine = d == 3 ? (p & 1 ? PINK : MINT) : 0xbfff;
                span(col + k, y, n, tone(c, shine, 3 + (p % 11)));
                if (p % 23 == 1) span(col + k + 2, y, 7, shine);
            }
        } else {
            FOR (i, 6) {
                int x = (int)(noise(h + i * 837u) % 720) - 40 + tx(0) / 7;
                span(x, y, 3 + (int)((h >> 4) % 13), tone(c, lawn(), 9));
            }
        }
    }
    if (wet) {
        for (int i = -1; i <= 4; i++) {
            int x = tx(114 + i * TILE), y = ty(i * TILE + 91);
            if (d == 0) {
                if (x > -60 && x < 555) {
                    int k = ty(EDGE + 149);
                    if (k < 525 && (i % 3 != 1)) {
                        k += (i % 3) * 36;
                        oval(x, k, 41, 8, 0x040e);
                        object(7, x, k + wave(i * 332 + v.time) / 256, 116, i & 1);
                        span(x - 42, k + 7, 84, PAPER);
                        span(x - 31, k + 11, 61, 0x975e);
                    }
                    k = ty(-120);
                    if (k > -20) {
                        object(3, x, k, 124, false);
                        object(i % 2 ? 6 : 0, x, k - 9, 145, i & 1);
                    }
                }
                for (int s = 0; s < 2; s++) {
                    int j = s ? right + 134 : left - 113;
                    if (j < -90 || j > 570 || y < -30 || y > 620) continue;
                    object(i % 2 == 1 ? 7 : 3, j, y, 135, !s);
                    if (i % 2 != 1) object(0, j, y - 15, 132, i & 1);
                }
            } else {
                int k = ty(EDGE + 235);
                if (x > -130 && x < 610) {
                    if (k < 730) object(i % 2 ? 6 : 4, x, k, 217, false);
                    if (top > 40) object(i % 3 ? 4 : 7, x, top - 57, 182, true);
                }
            }
        }
    } else {
        int ref = nearest(u.x), pos = nearest(u.y);
        for (int row = pos / 97 - 4; row <= pos / 97 + 5; row++)
            for (int i = ref / 96 - 4; i <= ref / 96 + 4; i++) {
                unsigned h = noise((unsigned)(i + 30 * row + 901));
                int xx = i * 96 + (int)(h % 49) - 12, yy = row * 97 + (int)((h >> 15) % 30);
                if (xx > -68 && yy > -60 && xx < EDGE + 75 && yy < EDGE + 80) continue;
                int x = tx(xx), y = ty(yy);
                if (x < -75 || x > 555 || y < 0 || y > 655) continue;
                int asset = (int)(h % 4);
                int ht = (asset < 2 ? 95 : 52) + (int)((h >> 5) % 63);
                oval(x, y, ht / 3, ht / 13, tone(deep[d], INK, 14));
                object(asset, x, y, ht, (h & 64) != 0);
            }
    }
    box(left - 9, top - 9, right - left + 18, bottom - top + 24, INK);
    box(left - 8, top - 8, right - left + 16, bottom - top + 17, 0xbd77);
    if (wet) {
        for (int s = 0; s < 2; s++) {
            int y = s ? bottom + 9 : top - 8;
            for (int i = 0; i < 11; i++) span(left, y + i, right - left, tone(NAVY, 0x414b, i * 2));
            if (s) span(left, y + 11, right - left, CLOUD);
        }
    }
}
static void pavement_tiles(int x, int y, int seed) {
    bool ice = sky_mode() == 3;
    Ink paving = u.d == 3 ? 0x536f : 0xcdf8;
    Ink trim = ice ? 0x9d3a : u.d == 3 ? 0x198e : 0xb50e;
    FOR (j, 115) {
        int t = j < 8 ? 8 - j : j > 106 ? j - 106 : 0;
        int q = 2 * t / 3;
        span(x - 74 + q, y - 56 + j, 148 - 2 * q, INK);
        if (j > 0 && j < 111) span(x - 73 + q, y - 56 + j, 146 - 2 * q, paving);
    }
    for (int j = -63; j < 73; j += 12) {
        box(x + j, y - 54, 1, 8, trim);
        box(x + j, y + 46, 1, 8, trim);
    }
    for (int i = -46; i < 53; i += 12) {
        span(x - 72, y + i, 9, trim);
        span(x + 63, y + i, 9, trim);
    }
    box(x - 64, y - 46, 128, 92, trim);
    Ink g = lawn();
    box(x - 62, y - 44, 124, 88, g);
    FOR (j, 54) {
        unsigned k = noise((uint32_t)(j * 58 + seed * 31));
        int a = x + (int)(k % 111) - 55, b = y + (int)((k >> 8) % 83) - 41;
        Ink c = (k & 1) ? tone(g, WHITE, 6) : tone(g, deep[u.d], 7);
        span(a, b, 3 + (int)(k % 5), c);
        if (!(k & 3)) span(a + 1, b - 1, 2, c);
    }
}
static void bench(int x, int y) {
    oval(x + 3, y + 2, 16, 4, 0x31ae);
    box(x - 11, y - 7, 3, 9, INK);
    box(x + 9, y - 7, 3, 9, INK);
    FOR (i, 3) {
        int j = y - 13 + i * 4;
        box(x - 14, j, 29, 4, 0x91a5);
        box(x - 14, j, 29, 2, 0xf5ca);
    }
}
static void citizen(int x, int y, int seed) {
    Ink shirts[] = {RED, SUN, BLUE, MINT, WHITE, PINK};
    int f = (v.time / 238 + seed) & 1, k = (seed >> 1) & 1;
    oval(x, y, 7, 2, 0x294b);
    box(x - 4, y - 5 + f, 3, 5, INK);
    box(x + 1, y - 4 - f, 3, 5, INK);
    box(x - 5, y - 13, 10, 9, NIGHT);
    box(x - 4, y - 12, 8, 7, shirts[seed % 6]);
    box(x - 6, y - 10, 2, 5, 0xee72);
    box(x + 4, y - 9, 2, 5, 0xee72);
    circle(x, y - 17 + f, 6, INK);
    box(x - 4, y - 19 + f, 9, 7, 0xfe73);
    box(x - 5, y - 22 + f, 11, 5, k ? 0x9924 : INK);
    box(x - 4, y - 23 + f, 9, 2, k ? 0xd280 : GREY);
    box(x - 2, y - 17 + f, 1, 2, INK);
    box(x + 2, y - 17 + f, 1, 2, INK);
}
// Keep the world plane separate from raised objects. Sorted anchors are
// projected points on the ground, not the tops of trees or the player's
// roof. Equal depths keep their order so ties never flicker.
enum { RAIL = 12, SEAT, PERSON, PARKED, PLAYER };
typedef struct {
    int16_t x, y;
    uint16_t size, detail;
    uint8_t kind;
} StreetItem;
// Per block: one fence, at most three props, a bench, flowers, a
// pedestrian. Also two outer rails and one player.
static StreetItem street[16 * 7 + 3];
static int street_count;

static void place(int kind, int x, int y, int size, int detail) {
    if (street_count == COUNT(street)) return;
    int k = street_count++;
    while (k && street[k - 1].y > y) {
        street[k] = street[k - 1];
        --k;
    }
    street[k] = (StreetItem){x, y, size, detail, kind};
}

static void block(int i) {
    int k = i % 4, j = i / 4, x = tx(k * TILE + 114), y = ty(j * TILE + 114);
    if (x < -110 || x > 590 || y < -115 || y > 681) return;
    int id = u.building[i], d = u.d;
    int h = id == 6 ? 168 : id == 5 ? 121 : id == 11 ? 144 : id == 4 ? 148 : 110;
    pavement_tiles(x, y, i);
    if (id > 3) {
        box(x - 17, y + 30, 34, 26, 0xd635);
        box(x - 17, y + 40, 34, 3, 0xb4cc);
    }
    place(RAIL, x - 59, y - 36, 115, d == 3 ? 0x4bbc : 0xb449);
    bool open = id < 4;
    bool right = ((i + d) & 1) != 0;
    int f = right ? -1 : 1;
    if (open) {
        // Gardens, a parking strip, shaded picnic spots, and a few stalls
        // break up the otherwise identical rectangular city blocks.
        if ((i + 2 * d) % 3 == 0) {
            box(x - 51, y - 36, 100, 69, tone(asphalt[d], INK, 4));
            for (int p = -1; p <= 1; p++) {
                box(x + 37 * p - 2, y - 34, 3, 61, CLOUD);
                span(x + 37 * p - 1, y + 22, 12, CLOUD);
            }
            oval(x - 18, y + 10, 17, 9, INK);
            place(PARKED, x - 18, y + 8, (i + 3) % 7, i % 3);
            oval(x + 19, y + 5, 17, 9, INK);
            place(PARKED, x + 19, y + 3, (i + 6) % 7, 1);
            place(8, x - 50, y + 30, 85, true);
        } else {
            Ink patch = tone(lawn(), INK, 11);
            oval(x - 24 * f, y + 11, 32, 9, patch);
            oval(x + 39 * f, y + 18, 21, 7, patch);
            place(1, x + 35 * f, y - 4, 97, true);
            place(id, x - 24 * f, y + 16, h, !right);
            if (d == 0 && i % 3 == 1)
                place(10, x + 25 * f, y + 32, 74, false);
            else if ((i + d) % 3 == 1)
                place(9, x + 28 * f, y + 21, 72, true);
            else
                place(3, x + 27 * f, y + 25, 56, !right);
            place(SEAT, x - 35 * f, y + 39, 0, 0);
        }
        place(2, x + 47 * f, y + 44, 42, true);
    } else {
        oval(x, y + 25, 59, 16, tone(lawn(), INK, 15));
        if (i == u.stop || i % 3 == 1) place(1, x + 40 * f, y + 7, 98, false);
        place(id, x, y + 27, h, right);
        place(2, x + 46 * f, y + 38, 41, false);
        place(i % 2 == 0 ? 8 : 10, x - 51 * f, y + 43, i % 2 ? 60 : 86, false);
    }
    if (i % 3 != 1) {
        int px = wave(v.time / 6 + i * 129) * 42 / 1024;
        place(PERSON, x + px, y + 52, 0, i + 2 * d);
    }
}

static void road_lights(void) {
    if (sky_mode() != 2) return;
    // Illuminate only the pavement. Neither the lamps nor the vehicle beams
    // should shine through a roof or light the tops of foreground trees.
    FOR (i, street_count) {
        StreetItem p = street[i];
        if (p.kind != 8) continue;
        for (int j = -12; j < 13; j++) {
            int n = 34 - j * j / 5;
            shade(p.x - n, p.y + j, 2 * n, 1, 0xf60e, (13 - mag(j)) / 2);
        }
    }
    int a = nearest(u.angle * 16), s = wave(a), c = wave(a + 256);
    for (int n = 28; n < 146; n += 2) {
        int beam = 9 + (n - 23) / 5;
        FOR (i, 2) {
            int px = 240 + (n * s + (i ? 13 : -13) * c) / 1024;
            int py = 234 + (int)((-n * c + (i ? 13 : -13) * s) * .78f / 1024);
            int y0 = py - beam / 5;
            if (mag(s) < 499)
                shade(px - beam, y0, 2 * beam, 2, 0xff17, 1 + (146 - n) / 15);
            else
                shade(px - 1, py - beam * 3 / 4, 2, beam * 3 / 2, 0xff17, 1 + (146 - n) / 15);
        }
    }
}

// Sample the actual body, not a tree's transparent bounding rectangle.
// If a large building hides most of it, show heading above the roof in
// normal play. Photo mode still shows just the unobstructed scene.
enum { PROBES = 35 };
static int body_samples(Ink *samples, bool capture) {
    int lost = 0, a = nearest(u.angle) * 16;
    int s = wave(a), c = wave(a + 256);
    FOR (i, PROBES) {
        int along = ((i % 7) - 3) * 9, side = ((i / 7) - 2) * 5;
        int x = CAR_X + (along * s + side * c) / 1024;
        int y = CAR_Y - 7 + (side * s - along * c) / 1313;
        Ink color = *pixel(x, y);
        if (capture)
            samples[i] = color;
        else if (samples[i] != color)
            lost++;
    }
    return lost;
}
static void locator(void) {
    int x = CAR_X, y = CAR_Y - 57;
    int a = nearest(u.angle) * 16, dx = wave(a) * 6 / 1024, dy = -wave(a + 256) * 6 / 1024;
    circle(x, y, 14, INK);
    FOR (j, 8) span(x - 7 + j, y + 12 + j, 15 - 2 * j, INK);
    circle(x, y, 11, SUN);
    line(x - dx, y - dy, x + dx, y + dy, 3, INK);
    FOR (j, 2) {
        int k = j ? 1 : -1;
        line(x + dx, y + dy, x - k * dy, y + k * dx, 3, INK);
    }
}
static void draw_street(void) {
    int sky = sky_mode();
    Ink samples[PROBES] = {0};
    FOR (i, street_count) {
        StreetItem p = street[i];
        switch (p.kind) {
            case RAIL:
                fence(p.x, p.y, p.size, p.detail);
                break;
            case SEAT:
                bench(p.x, p.y);
                break;
            case PERSON:
                citizen(p.x, p.y, p.detail);
                break;
            case PARKED:
                traffic(p.size, p.x, p.y - 8, 76, p.detail);
                break;
            case PLAYER:
                vehicle(p.x, p.y - 7, p.size, 96, p.detail);
                body_samples(samples, true);
                break;
            default:
                object(p.kind, p.x, p.y, p.size, p.detail);
                if (p.kind == 8 && sky == 2) {
                    int y = p.y - 3 * p.size / 4;
                    circle(p.x, y, 4, SUN);
                    sparkle(p.x, y, 8, PAPER);
                }
                break;
        }
    }
    u.obscured = body_samples(samples, false) >= (u.obscured ? 20 : 25);
    if (sky == 1) {
        shade(0, 0, 480, 480, 0xfb25, 6);
        FOR (j, 6) shade(0, 280 + j * 33, 480, 33, 0x5111, j + 1);
    } else if (sky == 2)
        shade(0, 0, 480, 480, 0x1011, u.d == 3 ? 5 : 13);
    else if (sky == 3 && u.d != 4)
        shade(0, 0, 480, 480, 0xd7bf, 7);
}
