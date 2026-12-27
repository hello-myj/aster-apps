// The screen uses one car bank and one region at a time. The title, story
// and album share one print. All road scenery and traffic stay off the SD bus.
#include "draw.h"
#include "unpack.h"
typedef struct {
    Ink pal[4][256];
    uint8_t pixel[64][128 * 112];
} Motor;
typedef struct {
    Ink pal[256];
    uint8_t pixel[17][128 * 112];
} Rival;
typedef struct {
    Ink pal[4][256];
    uint8_t pixel[128 * 112];
} Auto;
typedef struct {
    Ink pal[256];
    uint8_t pixel[352 * 88];
} Band;
typedef struct {
    Ink pal[256];
    uint8_t pixel[192 * 192];
} Ticket;
typedef struct {
    Ink pal[256];
    uint8_t pixel[160 * 160];
} Face;
static struct {
    Ink pal[256];
    uint8_t pixel[12][128 * 160];
} scene;
static struct {
    Ink pal[256];
    uint8_t pixel[800 * 200];
} sky;
static struct {
    Ink pal[256];
    uint8_t pixel[480 * 480];
} sheet;
static Face faces[8];
static struct {
    Band band[8];
    Ticket mark[6];
} accents;
static Motor motor;
static Rival rival, ghost;
static int ghost_id = -1;
static Auto cars[7];
static int print_id = -1, region = -1, car_id = -1, rival_id = -1;
bool art_error;

static bool unpack(const char *file, int id, void *p, int size) {
    if (unpack_asset(file, id, p, size)) return true;
    art_error = true;
    aster_errfmt("Bad art page %s / %d", file, id);
    memset(p, 0, size);
    return false;
}
extern bool load_font(void);
bool art_init(void) {
    return load_font() && read_file(PATH("accents.bin"), 0, &accents, sizeof accents) &&
           read_file(PATH("faces.bin"), 0, faces, sizeof faces) &&
           unpack(PATH("fleet.bin"), 21, cars, sizeof cars);
}
bool car_load(int id, int bank) {
    int page = bank * CARS + id;
    if (car_id == page) return true;
    car_id = -1;
    if (!unpack(PATH("fleet.bin"), page, &motor, sizeof motor)) return false;
    car_id = page;
    return true;
}
bool rival_load(int id) {
    if (rival_id == id) return true;
    rival_id = -1;
    if (!unpack(PATH("fleet.bin"), id + 14, &rival, sizeof rival)) return false;
    rival_id = id;
    return true;
}
bool world_load(int d) {
    if (region == d) return true;
    region = -1;
    if (!unpack(PATH("world.bin"), d, &scene, sizeof scene) ||
        !unpack(PATH("sky.bin"), d, &sky, sizeof sky))
        return false;
    region = d;
    return true;
}
static void blit(const Ink *pal, const uint8_t *src, int sw, int sh, int x, int y, int w, int h, bool flip,
                 bool key) {
    int x0 = max(0, -x), x1 = min(w, 480 - x), y0 = max(0, -y), y1 = min(h, 480 - y);
    if (x0 >= x1 || y0 >= y1) return;
    int kx = (sw << 16) / w, ky = (sh << 16) / h;
    int u0 = x0 * kx + kx / 2;
    if (flip) {
        u0 = (sw << 16) - 1 - u0;
        kx = -kx;
    }
    int v = y0 * ky + ky / 2;
    for (int j = y0; j < y1; j++, v += ky) {
        const uint8_t *row = src + (v >> 16) * sw;
        Ink *dst = pixel(x + x0, y + j);
        if (w == sw && !flip && !key) {
            for (int i = x0; i < x1; i++) *dst++ = pal[row[i]];
        } else if (key) {
            int u = u0;
            for (int i = x0; i < x1; i++, dst++, u += kx) {
                int c = row[u >> 16];
                if (c) *dst = pal[c];
            }
        } else {
            int u = u0;
            for (int i = x0; i < x1; i++, u += kx) *dst++ = pal[row[u >> 16]];
        }
    }
}
void print_at(int id, int x, int y, int w, int h) {
    int height = id && id != PIC_ALBUM ? 320 : 480;
    if (print_id != id) {
        print_id = -1;
        if (!unpack(PATH("story.bin"), id, &sheet, 512 + height * 480)) return;
        print_id = id;
    }
    blit(sheet.pal, sheet.pixel, 480, height, x, y, w, h, false, false);
}
void portrait(int who, int x, int y, int w) {
    const Face *f = &faces[who & 7];
    blit(f->pal, f->pixel, 160, 160, x, y, w, w, false, false);
}
void cut_in(int id, int x, int y, int w) {
    const Band *p = accents.band + (id & 7);
    blit(p->pal, p->pixel, 352, 88, x, y, w, w / 4, false, false);
}
void postage(int d, int x, int y, int n) {
    const Ticket *p = accents.mark + d;
    int tooth = max(1, n / 45), margin = tooth * 2;
    box(x - margin, y - margin, n + 2 * margin, n + 2 * margin, WHITE);
    for (int k = tooth; k < n; k += tooth * 4) {
        circle(x - margin, y + k, tooth, INK);
        circle(x + n + margin - 1, y + k, tooth, INK);
        circle(x + k, y - margin, tooth, INK);
        circle(x + k, y + n + margin - 1, tooth, INK);
    }
    blit(p->pal, p->pixel, 192, 192, x, y, n, n, false, false);
}
void horizon(int x, int y, int height) {
    // 320 pixels of lateral room let the distant peaks slip around turns.
    int k = clamp(x, 0, 320);
    for (int j = max(0, -y); j < min(height, 480 - y); j++) {
        Ink *p = pixel(0, y + j);
        const uint8_t *src = sky.pixel + 800 * (j * 200 / height) + k;
        FOR (i, 480) p[i] = sky.pal[src[i]];
    }
}
void object(int id, int x, int y, int h, bool flip) {
    int w = h * 4 / 5;
    blit(scene.pal, scene.pixel[id], 128, 160, x - w / 2, y - h, w, h, flip, true);
}
static void body(const Ink *pal, const uint8_t *p, int x, int y, int a) {
    blit(pal, p, 128, 112, x - a / 2, y - a * 7 / 16, a, a * 7 / 8, false, true);
}
void vehicle(int x, int y, int pose, int size, int paint) {
    body(motor.pal[paint & 3], motor.pixel[pose & 63], x, y, size);
}
void opponent(int x, int y, int pose, int size) {
    body(rival.pal, rival.pixel[clamp(pose, -8, 8) + 8], x, y, size);
}
void traffic(int id, int x, int y, int size, int paint) {
    body(cars[id].pal[paint & 3], cars[id].pixel, x, y, size);
}

bool shadow_load(int id) {
    if (ghost_id == id) return true;
    ghost_id = -1;
    if (!unpack(PATH("fleet.bin"), 14 + id, &ghost, sizeof ghost)) return false;
    FOR (i, 256) ghost.pal[i] = tone(ghost.pal[i], MINT, 18);
    ghost_id = id;
    return true;
}
void shadow_pose(int x, int y, int pose, int w, int opacity) {
    if (ghost_id < 0 || w < 4) return;
    int h = w * 7 / 8;
    x -= w / 2;
    y -= h / 2;
    const uint8_t *src = ghost.pixel[clamp(pose, -8, 8) + 8];
    for (int j = max(0, -y); j < min(h, 480 - y); j++) {
        const uint8_t *row = src + (j * 112 / h) * 128;
        for (int i = max(0, -x); i < min(w, 480 - x); i++) {
            int c = row[i * 128 / w];
            if (!c) continue;
            Ink *p = pixel(x + i, y + j);
            *p = tone(*p, ghost.pal[c], opacity);
        }
    }
}
