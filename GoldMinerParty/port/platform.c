#include <aster_imports.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include "game.h"
#include "state.h"
#include "lan.h"
#include "audio_meta.h"
static unsigned W = 320, H = 240, GAME_H = 240;
static float SCALE = 1.f, resourceScale = 1.f;
static int game_left, game_top;
static int clip_top, clip_bottom;

static int mapx(float x, int unused)
{
    (void)unused;
    return (int)floorf(game_left + x * SCALE);
}

static int mapy(float y, int unused)
{
    (void)unused;
    return (int)floorf(game_top + y * SCALE);
}

#define RECORDS 256
#ifndef GOLDMINER_CACHE_BYTES
#define GOLDMINER_CACHE_BYTES 786432u
#endif
#define CACHE_LIMIT GOLDMINER_CACHE_BYTES

typedef struct {
    char name[64];
    uint32_t offset, size;
    uint16_t w, h;
    uint32_t kind;
} Record;

typedef struct {
    uint8_t *data;
    uint32_t age;
} Cache;

_Static_assert(sizeof(Record) == 80, "Asset index");
static Record rec[RECORDS];
static Cache cache[RECORDS];
static uint16_t asset_index[RECORDS * 2];
static unsigned count, cacheBytes, serial;
static aster_handle_t pack, surface;
static uint16_t *fb;
static unsigned pitch;
static int stopped;
static uint32_t lastMs, clockMs, frames, perfStart, workMs;
static int tap_active, tap_cancel, tap_x, tap_y;
static uint32_t tap_slot;
static uint32_t readBytes, readMs, cacheMisses, drawMs, logicMs, presentMs, samples;
extern uint32_t omf_heap_used(void), omf_heap_peak(void);

static int read_at(uint32_t off, void *dst, uint32_t n)
{
    uint32_t start = aster_time_now_ms();
    if (aster_fs_seek(pack, off, ASTER_FS_SEEK_SET) < 0)
        return 0;
    uint8_t *p = dst;
    while (n) {
        int r = aster_fs_read(pack, p, n > 16384 ? 16384 : n);
        if (r <= 0)
            return 0;
        p += r;
        n -= r;
        readBytes += r;
    }
    readMs += aster_time_now_ms() - start;
    return 1;
}

/* Up to 36 ores can share a sprite. Resolve names once through a small
 * open-addressed table instead of scanning every pack entry for each ore. */
static unsigned asset_slot(const char *name)
{
    unsigned key = 5381u;
    for (const unsigned char *s = (const unsigned char *)name; *s; ++s)
        key = key * 33u + *s;
    unsigned mask = RECORDS * 2u - 1u;
    unsigned slot = key & mask;
    while (asset_index[slot] && strcmp(rec[asset_index[slot] - 1].name, name))
        slot = (slot + 1) & mask;
    return slot;
}

static int find(const char *s)
{
    return (int)asset_index[asset_slot(s)] - 1;
}

int omf_renderer_drop_cache(void)
{
    int oldest = -1;
    for (unsigned i = 0; i < count; i++)
        if (cache[i].data && (oldest < 0 || cache[i].age < cache[oldest].age))
            oldest = i;
    if (oldest < 0)
        return 0;
    uint8_t *p = cache[oldest].data;
    cache[oldest].data = NULL;
    cacheBytes -= rec[oldest].size;
    free(p);
    return 1;
}

/* Preserve detail at native resolution. Suppress RGB565 quantization noise
 * before boosting a channel, and limit the boost to 1/8 of its range. */
static int detail(int center, int sum, int max, int gain, int edge)
{
    int d = 4 * center - sum;
    int diff = abs(d) - (max + 1) / 16;
    int delta = diff > 0 ? (diff * gain + 8) >> 4 : 0;
    if (delta > (max + 1) / 8) delta = (max + 1) / 8;
    int out = center + (d > 0 ? delta : -delta) - ((center * edge + 512) >> 10);
    return out < 0 ? 0 : out > max ? max : out;
}

/* The unused bits separate the three channels even after four additions. */
static unsigned split_channels(unsigned color)
{
    return (color | (color << 16)) & 0x07e0f81fu;
}

static unsigned sample_texel(const uint8_t *p, int step, int center, int *minimum)
{
    if (step == 3 && p[2] < *minimum) *minimum = p[2];
    /* Transparent texels have arbitrary RGB and must not tint the outline. */
    return split_channels(step == 3 && p[2] < 80 ? center : (p[0] | p[1] << 8));
}

/* One bounded pass per cache miss, no extra heap or per-frame filtering.
 * Preserve both source rows so filtering never feeds back into adjacent pixels. */
static void refine_sprite(const Record *r, uint8_t *pixels)
{
    if (strncmp(r->name, "pixel/", 6) || strstr(r->name, "_fx_sheet")) return;
    int menu = !strcmp(r->name + 6, "bg_start_menu.png/0");
    if (!menu && (r->kind != 1 || r->w > 128)) return;
    int w = r->w, h = r->h, step = r->kind == 0 ? 2 : 3, stride = w * step;
    uint8_t rows[2][480 * 2];
    if (!w || !h || stride > (int)sizeof(rows[0]) || r->size != (unsigned)(stride * h)) return;
    int gain = menu ? 3 : resourceScale > 1 ? 5 : 3;
    for (int y = 0; y < h; ++y) {
        uint8_t *dst = pixels + y * stride;
        uint8_t *line = rows[y & 1];
        memcpy(line, dst, stride);
        const uint8_t *up = y ? rows[(y - 1) & 1] : line;
        const uint8_t *down = y + 1 < h ? dst + stride : line;
        for (int i = 0; i < stride; i += step) {
            const uint8_t *p = line + i;
            int alpha = step == 3 ? p[2] : 255;
            /* Tighten partially covered edges without turning them into binary masks. */
            if (alpha && alpha < 255) {
                int dist = alpha < 128 ? alpha : 255 - alpha;
                dst[i + 2] = alpha + (alpha - 100) * dist / 240;
            }
            if (alpha < 64) continue;
            int c = p[0] | p[1] << 8, minimum = alpha;
            unsigned sum = sample_texel(i ? p - step : p, step, c, &minimum);
            sum += sample_texel(i + step < stride ? p + step : p, step, c, &minimum);
            sum += sample_texel(up + i, step, c, &minimum);
            sum += sample_texel(down + i, step, c, &minimum);
            int green = (sum >> 21) & 255;
            if (menu && abs(4 * ((c >> 5) & 63) - green) < 10) continue;
            /* A small inner shadow at the silhouette, never on the empty pixels. */
            int edge = alpha - minimum;
            int v = (detail(c >> 11, sum >> 11 & 127, 31, gain, edge) << 11) |
                    (detail(c >> 5 & 63, green, 63, gain, edge) << 5) |
                     detail(c & 31, sum & 127, 31, gain, edge);
            dst[i] = (uint8_t)v;
            dst[i + 1] = (uint8_t)(v >> 8);
        }
    }
}

static uint8_t *get(int id)
{
    if (id < 0 || (unsigned)id >= count)
        return NULL;
    if (!cache[id].data) {
        cacheMisses++;
        while (cacheBytes + rec[id].size > CACHE_LIMIT && omf_renderer_drop_cache()) {
        }
        uint8_t *p = malloc(rec[id].size);
        if (!p || !read_at(rec[id].offset, p, rec[id].size)) {
            free(p);
            return NULL;
        }
        refine_sprite(rec + id, p);
        cache[id].data = p;
        cacheBytes += rec[id].size;
    }
    cache[id].age = ++serial;
    return cache[id].data;
}

static uint16_t mix(uint16_t d, uint16_t s, unsigned a)
{
    if (a >= 255)
        return s;
    if (!a || d == s)
        return d;

    /* Separate red and blue into 16-bit lanes. For these bounded sums,
     * (x + 128 + ((x + 128) >> 8)) >> 8 is exactly round(x / 255). */
    unsigned inv = 255 - a;
    unsigned rb = ((s | (s << 5)) & 0x001f001fu) * a +
                  ((d | (d << 5)) & 0x001f001fu) * inv + 0x00800080u;
    unsigned g = (s & 0x07e0u) * a + (d & 0x07e0u) * inv + (128u << 5);
    rb += (rb >> 8) & 0x00ff00ffu;
    g += g >> 8;
    return ((rb >> 13) & 0xf800u) | ((g >> 8) & 0x07e0u) | ((rb >> 8) & 31u);
}

/* Use after clipping the span. Opaque texels do not need a framebuffer read. */
static inline void put_texel(uint16_t *dst, const uint8_t *src)
{
    unsigned a = src[2];
    if (!a) return;
    uint16_t c = src[0] | (src[1] << 8);
    *dst = a == 255 ? c : mix(*dst, c, a);
}

static void pixel(int x, int y, uint16_t c, unsigned a)
{
    if ((unsigned)x < W && y >= clip_top && y < clip_bottom)
        fb[y * pitch + x] = mix(fb[y * pitch + x], c, a);
}

int gm_pad(void)
{
    return (int)(game_top / SCALE);
}

int gm_glyph_native(const uint8_t *alpha, int x, int y, int width, uint16_t color)
{
    if (SCALE != 1.5f) return 0;
    x = mapx(x, 0);
    y = mapy(y, 0);
    int left = x < 0 ? -x : 0, right = x + width > (int)W ? (int)W - x : width;
    if (right <= left) return 1;
    int top = y < clip_top ? clip_top - y : 0;
    int bottom = y + 18 > clip_bottom ? clip_bottom - y : 18;
    for (int yy = top; yy < bottom; ++yy) {
        uint16_t *dst = fb + (y + yy) * pitch + (x + left);
        for (int xx = left; xx < right; ++xx, ++dst) {
            uint8_t pair = alpha[yy * 9 + xx / 2];
            unsigned a = xx & 1 ? pair & 15 : pair >> 4;
            if (a) *dst = a == 15 ? color : mix(*dst, color, a * 17);
        }
    }
    return 1;
}

/* Render the 12-pixel party face directly into the native RGB565 surface.
 * Integer edges keep adjacent glyph strokes joined at both 1x and 1.5x. */
void gm_glyph(const uint16_t *rows, int x, int y, int width, int zoom, uint16_t color)
{
    if (SCALE == 1 && zoom == 1 && x + game_left >= 0 && x + game_left + width <= (int)W &&
        y + game_top >= clip_top && y + game_top + 12 <= clip_bottom) {
        for (int i = 0; i < 12; ++i) {
            unsigned bits = rows[i];
            if (!bits) continue;
            uint16_t *dst = fb + (y + game_top + i) * pitch + (x + game_left);
            for (int j = 0; j < width; ++j)
                if (bits & (2048u >> j)) dst[j] = color;
        }
        return;
    }
    int xx[13];
    for (int j = 0; j <= width; ++j)
        xx[j] = mapx(x + j * zoom, 0);
    for (int i = 0; i < 12; ++i) {
        if (!rows[i]) continue;
        int first = mapy(y + i * zoom, 0), end = mapy(y + (i + 1) * zoom, 0);
        for (int j = 0; j < width; ++j) {
            if (!(rows[i] & (2048u >> j))) continue;
            for (int py = first; py < end; ++py) {
                if (py < clip_top || py >= clip_bottom) continue;
                uint16_t *dst = fb + py * pitch;
                for (int px = xx[j]; px < xx[j + 1]; ++px)
                    if ((unsigned)px < W) dst[px] = color;
            }
        }
    }
}

void gm_rect(int x, int y, int w, int h, uint16_t c, unsigned a)
{
    int f = y >= 240, x0 = mapx(x, f), x1 = mapx(x + w, f), y0 = mapy(y, f), y1 = mapy(y + h, f);
    if (x0 < 0)
        x0 = 0;
    if (y0 < clip_top)
        y0 = clip_top;
    if (x1 > (int)W)
        x1 = W;
    if (y1 > clip_bottom)
        y1 = clip_bottom;
    if (x1 <= x0 || y1 <= y0 || !a)
        return;
    if (a >= 255) {
        uint32_t pair = c | ((uint32_t)c << 16);
        /* Seed wide blocks once, then use the VM's bulk copy. When a band
         * spans the pitch, each copy can double the number of filled rows. */
        int seed_end = x1 - x0 >= 64 ? y0 + 1 : y1;
        for (int yy = y0; yy < seed_end; yy++) {
            uint16_t *row = fb + yy * pitch;
            int xx = x0;
            if ((uintptr_t)(row + xx) & 3)
                row[xx++] = c;
            for (; xx + 1 < x1; xx += 2)
                *(uint32_t *)(row + xx) = pair;
            if (xx < x1)
                row[xx] = c;
        }
        if (seed_end < y1) {
            uint16_t *src = fb + y0 * pitch + x0;
            unsigned width = x1 - x0;
            for (int yy = seed_end; yy < y1;) {
                int rows = width == pitch ? yy - y0 : 1;
                if (rows > y1 - yy) rows = y1 - yy;
                memcpy(fb + yy * pitch + x0, src, rows * width * sizeof(*src));
                yy += rows;
            }
        }
        return;
    }
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *row = fb + yy * pitch;
        for (int xx = x0; xx < x1; xx++)
            row[xx] = mix(row[xx], c, a);
    }
}

void gm_line(int x, int y, int x2, int y2, uint16_t c, unsigned a)
{
    int f = y >= 240;
    x = mapx(x, f);
    x2 = mapx(x2, f);
    y = mapy(y, f);
    y2 = mapy(y2, f);
    int dx = abs(x2 - x), sx = x < x2 ? 1 : -1, dy = -abs(y2 - y), sy = y < y2 ? 1 : -1,
        e = dx + dy;
    for (unsigned n = 0; n < 2048; n++) {
        pixel(x, y, c, a);
        if (x == x2 && y == y2)
            break;
        int z = 2 * e;
        if (z >= dy) {
            e += dy;
            x += sx;
        }
        if (z <= dx) {
            e += dx;
            y += sy;
        }
    }
}

static int meta(const char *name)
{
    char s[80];
    snprintf(s, sizeof(s), "image/%s", name);
    return find(s);
}

int gm_width(const char *name)
{
    int i = meta(name);
    return i >= 0 ? rec[i].w : 0;
}

int gm_height(const char *name)
{
    int i = meta(name);
    return i >= 0 ? rec[i].h : 0;
}

static inline uint16_t over_texel(const uint8_t *data, unsigned w, unsigned h,
                                  unsigned u, unsigned v, uint16_t bg, int raid)
{
    if (u >= w || v >= h) return bg;
    const uint8_t *p = data + 3 * (v * w + u);
    if (!p[2]) return bg;
    uint16_t color = p[0] | (p[1] << 8);
    if (raid) {
        /* Colour the metal before applying coverage. The original paired
         * jaws keep their highlights and the transparent gap stays clear. */
        unsigned light = (color >> 5) & 63;
        unsigned red = light < 12 ? 19 + light : 31;
        unsigned shine = light > 28 ? light - 28 : 0;
        color = (red << 11) | ((shine + 2) << 5) | (2 + shine / 3);
    }
    return mix(bg, color, p[2]);
}

/* Narrow reconstruction filter for the two thin jaws as the hook rotates.
 * Resolve the coverage against the current background, so clear texels don't
 * contribute a black fringe. Opaque sprite centres stay sharp. */
static uint16_t claw_sample(const uint8_t *data, unsigned w, unsigned h, float x, float y,
                            uint16_t bg, int raid)
{
    int u = floorf(x - .5f), v = floorf(y - .5f);
    if (u < -1 || v < -1 || u >= (int)w || v >= (int)h) return bg;
    int a = (int)((x - u - .5f) * 384) - 64;
    int b = (int)((y - v - .5f) * 384) - 64;
    /* At full weight select the next texel directly, keeping the same filter. */
    if (a >= 255) { ++u; a = 0; }
    if (b >= 255) { ++v; b = 0; }
    uint16_t top = over_texel(data, w, h, u, v, bg, raid);
    if (a > 0) top = mix(top, over_texel(data, w, h, u + 1, v, bg, raid), a);
    if (b <= 0) return top;
    uint16_t bottom = over_texel(data, w, h, u, v + 1, bg, raid);
    if (a > 0) bottom = mix(bottom, over_texel(data, w, h, u + 1, v + 1, bg, raid), a);
    return mix(top, bottom, b);
}

static void draw_sprite(const char *name, int frame, float x, float y, float angle,
                        float sx, float sy, float ox, float oy, int raid)
{
    char key[80];
    snprintf(key, sizeof(key), "pixel/%s/%d", name, frame);
    int id = find(key);
    if (id < 0) {
        aster_printf("Missing sprite %s", key);
        return;
    }
    x = game_left + x * SCALE;
    y = game_top + y * SCALE;
    ox *= resourceScale;
    oy *= resourceScale;
    sx *= SCALE / resourceScale;
    sy *= SCALE / resourceScale;
    uint8_t *data = get(id);
    if (!data)
        return;
    unsigned w = rec[id].w, h = rec[id].h, step = rec[id].kind == 0 ? 2 : 3;
    if (!raid && angle == 0 && sx == 1 && sy == 1) {
        int dx = floorf(x - ox), dy = floorf(y - oy), left = dx < 0 ? -dx : 0, right = w;
        int top = dy < clip_top ? clip_top - dy : 0, bottom = h;
        if (dx + right > (int)W)
            right = (int)W - dx;
        if (dy + bottom > clip_bottom)
            bottom = clip_bottom - dy;
        if (right <= left || bottom <= top)
            return;
        unsigned span = right - left;
        const uint8_t *src = data + (top * w + left) * step;
        uint16_t *dst = fb + (dy + top) * pitch + (dx + left);
        /* Full-width backgrounds are already native RGB565 in the pack. */
        if (step == 2 && span == w && span == pitch) {
            memcpy(dst, src, (bottom - top) * span * sizeof(*dst));
            return;
        }
        for (int row = 0; row < bottom - top; ++row) {
            uint16_t *out = dst + row * pitch;
            const uint8_t *in = src + row * w * step;
            if (step == 2)
                memcpy(out, in, span * sizeof(*out));
            else
                for (unsigned i = 0; i < span; ++i) put_texel(out + i, in + 3 * i);
        }
        return;
    }
    if (!raid && angle == 0 && sx > 0 && sy > 0) {
        int dx = floorf(x - ox * sx), dy = floorf(y - oy * sy);
        int x0 = fmaxf(0, dx), x1 = fminf(W, ceilf(dx + w * sx));
        int y0 = fmaxf(clip_top, dy), y1 = fminf(clip_bottom, ceilf(dy + h * sy));
        if (x1 <= x0 || y1 <= y0)
            return;
        unsigned columns[480];
        for (int xx = x0; xx < x1; xx++) {
            unsigned u = (xx - dx) / sx;
            columns[xx] = u < w ? u : w - 1;
        }
        unsigned previous = ~0u;
        for (int yy = y0; yy < y1; yy++) {
            unsigned v = (yy - dy) / sy;
            if (v >= h)
                v = h - 1;
            if (step == 2) {
                uint16_t *dst = fb + yy * pitch;
                const uint16_t *src = (const uint16_t *)data + v * w;
                if (v == previous)
                    memcpy(dst + x0, dst - pitch + x0, (x1 - x0) * 2);
                else
                    for (int xx = x0; xx < x1; xx++)
                        dst[xx] = src[columns[xx]];
            } else {
                const uint8_t *src = data + v * w * 3;
                uint16_t *dst = fb + yy * pitch;
                for (int xx = x0; xx < x1; xx++)
                    put_texel(dst + xx, src + columns[xx] * 3);
            }
            previous = v;
        }
        return;
    }
    if (sx == 0 || sy == 0)
        return;
    float cs = cosf(angle), sn = sinf(angle), minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
    for (int cy = 0; cy < 2; cy++)
        for (int cx = 0; cx < 2; cx++) {
            float px = ((cx ? w : 0) - ox) * sx, py = ((cy ? h : 0) - oy) * sy,
                  xx = x + cs * px - sn * py, yy = y + sn * px + cs * py;
            minx = fminf(minx, xx);
            maxx = fmaxf(maxx, xx);
            miny = fminf(miny, yy);
            maxy = fmaxf(maxy, yy);
        }
    int x0 = fmaxf(0, floorf(minx)), x1 = fminf(W, ceilf(maxx)), y0 = fmaxf(clip_top, floorf(miny)),
        y1 = fminf(clip_bottom, ceilf(maxy));
    int claw = step == 3 && !strcmp(name, "hook_sheet.png");
    float ux = cs / sx, uy = sn / sx, vx = -sn / sy, vy = cs / sy;
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++) {
            float dx = xx + .5f - x, dy = yy + .5f - y;
            float uf = ux * dx + uy * dy + ox, vf = vx * dx + vy * dy + oy;
            if (claw) {
                uint16_t *d = fb + yy * pitch + xx;
                *d = claw_sample(data, w, h, uf, vf, *d, raid);
                continue;
            }
            int u = floorf(uf), v = floorf(vf);
            if ((unsigned)u >= w || (unsigned)v >= h)
                continue;
            const uint8_t *p = data + (v * w + u) * step;
            uint16_t *dst = fb + yy * pitch + xx;
            if (step == 2) *dst = p[0] | (p[1] << 8);
            else put_texel(dst, p);
        }
}

void gm_blit(const char *name, int frame, float x, float y, float angle, float sx, float sy,
             float ox, float oy)
{
    draw_sprite(name, frame, x, y, angle, sx, sy, ox, oy, 0);
}

void gm_raid_claw(float x, float y, float angle)
{
    draw_sprite("hook_sheet.png", 0, x, y, angle, 1.24f, 1.f, 6.5f, 0, 1);
}

typedef struct {
    int16_t x, y, w, h;
    uint16_t advance, reserved;
    uint32_t offset;
} Glyph;

_Static_assert(sizeof(Glyph) == 16, "Glyph table");

void gm_text(int font, const char *s, float x, float y, uint16_t color)
{
    char name[20];
    snprintf(name, sizeof(name), "font/%d", font);
    int id = find(name);
    uint8_t *p = get(id);
    if (!p)
        return;
    int footer = y >= 240;
    x = mapx(x, footer);
    y = mapy(y, footer);
    unsigned line = p[0] | (p[1] << 8);
    const Glyph *glyph = (const Glyph *)(p + 4);
    const uint8_t *bits = p + 4 + 95 * sizeof(Glyph);
    float origin = x;
    float fontscale = SCALE / resourceScale;
    for (const unsigned char *ch = (const unsigned char *)s; *ch; ch++) {
        if (*ch == '\n') {
            x = origin;
            y += line * fontscale;
            continue;
        }
        if (*ch < 32 || *ch > 126)
            continue;
        const Glyph *g = &glyph[*ch - 32];
        int gh = ceilf(g->h * fontscale), gw = ceilf(g->w * fontscale);
        int dx = floorf(x + g->x * fontscale), dy = floorf(y + g->y * fontscale);
        unsigned columns[128];
        if (gw > 128)
            continue;
        for (int xx = 0; xx < gw; xx++) {
            unsigned u = xx / fontscale;
            columns[xx] = u < (unsigned)g->w ? u : g->w - 1;
        }
        for (int yy = 0; yy < gh; yy++) {
            unsigned v = yy / fontscale;
            if (v >= (unsigned)g->h)
                v = g->h - 1;
            const uint8_t *row = bits + g->offset + v * g->w;
            for (int xx = 0; xx < gw; xx++) {
                unsigned a = row[columns[xx]];
                if (a)
                    pixel(dx + xx, dy + yy, color, a);
            }
        }
        x += g->advance / 64.f * fontscale;
    }
}

static const char *soundName[] = {
    "money.wav",      "hook_reset.wav",   "grab_start.wav", "grab_back.wav", "explosive.wav",
    "high_value.wav", "normal_value.wav", "low_value.wav",  "goal.mp3",      "made_goal.mp3"};
static int handles[10], bg = -1;
static uint32_t until[10], used[10], audioSerial;

int gm_audio_playing(int id)
{
    if (id < 0 || id >= 10)
        return 0;
    if (id >= 8 && clockMs >= until[id] + 100)
        return 0;
    if (id >= 8 && bg == id) {
        aster_audio_state_t s = {.size = sizeof(s), .version = 2};
        if (aster_audio_get_state(&s, sizeof(s)) >= 0)
            return s.state != ASTER_AUDIO_IDLE;
    }
    return clockMs < until[id];
}

static void prepare_effect(int id)
{
    char path[100];
    snprintf(path, sizeof(path), "/assets/assets/audio/%s", soundName[id]);
    if (handles[id] <= 0) {
        int live = 0;
        for (int i = 0; i < 8; i++)
            if (handles[i] > 0)
                live++;
        if (live >= 4) {
            int v = -1;
            for (int i = 0; i < 8; i++)
                if (handles[i] > 0 &&
                    (v < 0 || (until[i] <= clockMs && until[v] > clockMs) ||
                     ((until[i] <= clockMs) == (until[v] <= clockMs) && used[i] < used[v])))
                    v = i;
            if (v >= 0) {
                aster_audio_effect_unload(handles[v]);
                handles[v] = 0;
                until[v] = 0;
            }
        }
        handles[id] = aster_audio_effect_load(path, strlen(path));
    }
    used[id] = ++audioSerial;
}

void party_effects_prepare(void)
{
    prepare_effect(A_MONEY);
    prepare_effect(A_START);
    prepare_effect(A_BACK);
    prepare_effect(A_EXPLODE);
}

void gm_audio_play(int id)
{
    if (id < 0 || id >= 10 || gm_audio_playing(id))
        return;
    if (id >= 8) {
        char path[100];
        snprintf(path, sizeof(path), "/assets/assets/audio/%s", soundName[id]);
        int rc = aster_audio_start_file(path, strlen(path));
        until[id] = clockMs + (rc >= 0 ? sound_ms[id] : 0);
        bg = id;
        return;
    }
    prepare_effect(id);
    if (handles[id] > 0) {
        aster_audio_effect_play(handles[id]);
        until[id] = clockMs + sound_ms[id];
    } else
        aster_printf("GoldMiner effect error %d id=%d", handles[id], id);
}

void gm_audio_stop(int id)
{
    if (id < 0 || id >= 10)
        return;
    if (id >= 8 && bg == id) {
        aster_audio_stop();
        bg = -1;
    }
    if (handles[id] > 0)
        aster_audio_effect_stop(handles[id], 0);
    until[id] = 0;
}

void gm_audio_pause(int pause)
{
    if (pause)
        aster_audio_pause();
    else
        aster_audio_resume();
}

void gm_save(int score, int level)
{
    uint32_t data[] = {0x314d5347, score, level};
    aster_handle_t f;
    const char path[] = "/data/savedata.bin";
    if (aster_fs_open(path, sizeof(path) - 1,
                      ASTER_FS_O_WRONLY | ASTER_FS_O_CREAT | ASTER_FS_O_TRUNC, &f) >= 0) {
        int rc = aster_fs_write(f, data, sizeof(data));
        aster_fs_close(f);
        if (rc != sizeof(data))
            aster_printf("GoldMiner save failed=%d", rc);
    }
}

void gm_load(int *score, int *level)
{
    uint32_t data[3];
    aster_handle_t f;
    const char path[] = "/data/savedata.bin";
    if (aster_fs_open(path, sizeof(path) - 1, ASTER_FS_O_RDONLY, &f) >= 0) {
        int n = aster_fs_read(f, data, sizeof(data));
        aster_fs_close(f);
        if (n == sizeof(data) && data[0] == 0x314d5347 && data[1] < 1000000000u &&
            data[2] < 1000000u) {
            *score = data[1];
            *level = data[2];
        }
    }
}

static void controls(void)
{
    gm_rect(266, 2, 52, 24, 0x0841, 72);
    gm_line(266, 2, 317, 2, 0xffff, 110);
    gm_line(266, 25, 317, 25, 0xffff, 110);
    gm_text(1, "MENU", 272, 6, 0xffff);
}

static void release(void)
{
    if (stopped)
        return;
    stopped = 1;
    party_stop();
    aster_audio_stop();
    for (int i = 0; i < 8; i++)
        if (handles[i] > 0) {
            aster_audio_effect_unload(handles[i]);
            handles[i] = 0;
        }
    while (omf_renderer_drop_cache()) {
    }
    if (pack) {
        aster_fs_close(pack);
        pack = 0;
    }
    if (surface) {
        aster_surface_destroy(surface);
        surface = 0;
    }
}

ASTER_APP_EXPORT int aster_app_init(void)
{
    aster_display_info_t info = {.size = sizeof(info), .version = 1};
    int rc = aster_display_get_info(0, &info, sizeof(info));
    if (rc < 0)
        return rc;
    unsigned width = info.app_width, height = info.app_height;
    if (width < height) {
        unsigned swap = width;
        width = height;
        height = swap;
    }
    aster_surface_desc_t d = {.size = sizeof(d),
                              .version = 1,
                              .width = width,
                              .height = height,
                              .format = ASTER_PIXEL_RGB565};
    rc = aster_surface_create(&d, sizeof(d), &surface);
    if (rc < 0)
        return rc;
    aster_surface_buffer_t screen = {.size = sizeof(screen), .version = 1};
    if (aster_surface_acquire(surface, &screen, sizeof(screen)) < 0 || screen.width > 480 ||
        screen.height > 480 || screen.width < 320 || screen.height < 240) {
        release();
        return ASTER_ENOTSUP;
    }
    W = screen.width;
    H = screen.height;
    SCALE = fminf(W / 320.f, H / 240.f);
    unsigned view_h = (unsigned)(240 * SCALE);
    game_top = (H - view_h) / 2;
    GAME_H = game_top + view_h;
    game_left = (W - (unsigned)(320 * SCALE)) / 2;
    const char file[] = "/assets/assets/game.gma";
    if (aster_fs_open(file, sizeof(file) - 1, ASTER_FS_O_RDONLY, &pack) < 0) {
        release();
        return ASTER_ENOENT;
    }
    uint32_t head[4] = {0};
    if (!read_at(0, head, 8) || (head[0] != 0x31414d47 && head[0] != 0x32414d47) ||
        head[1] > RECORDS) {
        release();
        return ASTER_ECORRUPT;
    }
    unsigned index = 8;
    resourceScale = 1.2f;
    if (head[0] == 0x32414d47) {
        if (!read_at(8, head + 2, 8) || head[2] < 32768 || head[2] > 131072 || head[3]) {
            release();
            return ASTER_ECORRUPT;
        }
        resourceScale = head[2] / 65536.f;
        index = 16;
    }
    count = head[1];
    if (!read_at(index, rec, count * sizeof(Record))) {
        release();
        return ASTER_EIO;
    }
    memset(asset_index, 0, sizeof(asset_index));
    for (unsigned i = 0; i < count; ++i) {
        if (rec[i].name[sizeof(rec[i].name) - 1]) {
            release();
            return ASTER_ECORRUPT;
        }
        asset_index[asset_slot(rec[i].name)] = (uint16_t)(i + 1);
    }
    gm_init();
    party_open();
    lastMs = perfStart = aster_time_now_ms();
    aster_app_set_framerate(30);
    aster_printf("GoldMiner native C init assets=%u heap=%u", count, omf_heap_used());
    return ASTER_OK;
}

ASTER_APP_EXPORT void aster_app_event(const aster_event_t *e)
{
    if (!e || stopped)
        return;
    if (e->type == ASTER_EVENT_FRAME) {
        uint32_t now = aster_time_now_ms(), dt = now - lastMs;
        lastMs = now;
        lan_drain(now);
        if (dt > 250)
            dt = 250;
        if (!gm_paused)
            clockMs += dt;
        if (party_active())
            party_update();
        else
            gm_update(dt / 1000.f);
        uint32_t updated = aster_time_now_ms();
        logicMs += updated - now;
        aster_surface_buffer_t b = {.size = sizeof(b), .version = 1};
        if (aster_surface_acquire(surface, &b, sizeof(b)) < 0 || !b.ptr)
            return;
        fb = b.ptr;
        pitch = b.pitch / 2;
        clip_top = party_active() ? 0 : game_top;
        clip_bottom = party_active() ? (int)H : (int)GAME_H;
        /* Every party page paints an opaque 320x240 scene and, on the P4,
         * two full-width margins. Avoid clearing the same PSRAM twice. */
        if (!party_active() || !((W == 480 && H == 480) || (W == 320 && H == 240)))
            for (unsigned y = 0; y < H; y++)
                memset(fb + y * pitch, 0, W * 2);
        if (party_active())
            party_draw();
        else {
            gm_render();
            controls();
        }
        uint32_t drawn = aster_time_now_ms();
        drawMs += drawn - updated;
        aster_surface_present(surface);
        uint32_t shown = aster_time_now_ms();
        presentMs += shown - drawn;
        workMs += shown - now;
        frames++;
        samples++;
        if (frames == 30 || samples == 120) {
            uint32_t elapsed = aster_time_now_ms() - perfStart;
            aster_printf(
                "GoldMiner PERF frames=%u elapsed_ms=%u work_ms=%u heap=%u peak=%u cache=%u state=%s",
                samples, elapsed, workMs, omf_heap_used(), omf_heap_peak(), cacheBytes,
                party_active() ? "PARTY" : gm_state_name());
            aster_printf(
                "GoldMiner PHASE logic=%u draw=%u present=%u read_ms=%u read_bytes=%u misses=%u",
                logicMs, drawMs, presentMs, readMs, readBytes, cacheMisses);
            perfStart = aster_time_now_ms();
            workMs = logicMs = drawMs = presentMs = readMs = readBytes = cacheMisses = samples = 0;
        }
    } else if (e->type == ASTER_EVENT_TOUCH) {
        int x = e->u.touch.x, y = e->u.touch.y, action = e->u.touch.action;
        if (action == ASTER_TOUCH_DOWN) {
            /* Immediate independent presses so a second miner needn't wait for
             * a finger-up. Other pages retain the original swipe rejection. */
            if (party_active() && x >= game_left && x < game_left + (int)(320 * SCALE) &&
                y >= game_top && y < (int)H &&
                party_press((x - game_left) / SCALE, (y - game_top) / SCALE))
                return;
            if (tap_active)
                tap_cancel = 1;
            else {
                tap_active = 1;
                tap_cancel = 0;
                tap_slot = e->u.touch.slot;
                tap_x = x;
                tap_y = y;
            }
        }
        if (tap_active && e->u.touch.slot == tap_slot) {
            int dx = x - tap_x, dy = y - tap_y;
            if (dx * dx + dy * dy > 196)
                tap_cancel = 1;
            if (action == ASTER_TOUCH_UP) {
                if (!tap_cancel && x >= game_left && x < game_left + (int)(320 * SCALE) &&
                    y >= game_top && y < (int)GAME_H) {
                    int gx = (x - game_left) / SCALE, gy = (y - game_top) / SCALE;
                    if (party_active())
                        party_touch(gx, gy);
                    else
                        gm_touch(gx, gy);
                }
                tap_active = 0;
            }
        }
    } else if (e->type == ASTER_EVENT_KEY && e->u.key.pressed) {
        unsigned c = e->u.key.code;
        if (party_active())
            party_key(c);
        else if (c == 50 && gm_state == S_MENU && !gm_paused)
            party_open();
        else if (c == 1 || c == 25)
            gm_key("pause");
        else if (c == 28)
            gm_key("return");
        else if (c == 57)
            gm_key("space");
        else if (c == 103 || c == 17)
            gm_key("up");
        else if (c == 108 || c == 31)
            gm_key("down");
        else if (c == 105 || c == 30)
            gm_key("left");
        else if (c == 106 || c == 32)
            gm_key("right");
        else if (c == 44 || c == 36)
            gm_key("return");
        else if (c == 45 || c == 37 || c == 22 || c == 23)
            gm_key("up");
    }
    if (gm_exit)
        aster_app_exit(0);
}

ASTER_APP_EXPORT void aster_app_pause(void)
{
    tap_active = 0;
    gm_audio_pause(1);
}

ASTER_APP_EXPORT void aster_app_resume(void)
{
    lastMs = aster_time_now_ms();
    party_resume();
    gm_audio_pause(gm_paused);
}

ASTER_APP_EXPORT void aster_app_stop(void)
{
    release();
}

ASTER_APP_EXPORT void aster_app_destroy(void)
{
    release();
}

void party_raid_effect(int won)
{
    const aster_audio_effect_play_desc_t cue = {
        .size = sizeof(cue), .version = 1, .pitch_q16 = won ? 88000u : 49000u,
        .gain_q16 = 60000u
    };
    if (handles[A_BACK] > 0 &&
        aster_audio_effect_play_ex(handles[A_BACK], &cue, sizeof(cue)) == ASTER_OK) {
        used[A_BACK] = ++audioSerial;
        until[A_BACK] = clockMs + (sound_ms[A_BACK] * 65536u + cue.pitch_q16 - 1) / cue.pitch_q16;
        return;
    }
    gm_audio_play(A_BACK);
}
