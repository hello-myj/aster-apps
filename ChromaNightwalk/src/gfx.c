#if CN_PROFILE_PIXELS
#define CN_GFX_IMPLEMENTATION
#endif
#include "gfx.h"

#include <string.h>

#include "game.h"
#include "platform.h"

uint16_t *cn_fb;
int cn_fb_w;
int cn_fb_h;
int cn_fb_pitch;

#if CN_PROFILE_PIXELS
#include "run.h"
#include "scenes.h"

typedef enum {
    CN_PT_CLEAR, CN_PT_RECT, CN_PT_FRAME, CN_PT_HLINE, CN_PT_VLINE, CN_PT_LINE,
    CN_PT_DISC, CN_PT_RING, CN_PT_TRI, CN_PT_BLIT_PART, CN_PT_BLIT_FLIP,
    CN_PT_BLIT_SCALED_PART, CN_PT_BLIT_TINT, CN_PT_BLIT_FLIP_TINT,
    CN_PT_BLIT_DIM, CN_PT_COPY_FOG, CN_PT_ADD_RECT, CN_PT_ADD_DISC, CN_PT_DARKEN,
    CN_PT_COUNT,
} CnPixelPrimitive;

#if CN_PROFILE_PIXELS == 1
static const char *const k_pixel_primitive[CN_PT_COUNT] = {
    "clear", "rect", "frame", "hline", "vline", "line", "disc", "ring", "tri",
    "blit_part", "blit_flip", "blit_scaled_part", "blit_tint", "blit_flip_tint",
    "blit_dim", "copy_fog", "add_rect", "add_disc", "darken",
};
#endif
static const char *const k_pixel_bucket[CN_P_WORLD] = {
    "other", "static", "entities", "bullets", "shields", "hazards", "pickups",
    "fx", "hud", "panels", "flash", "floor_scan", "fog_setup",
};

typedef struct {
    uint64_t writes, calls, fog, reads;
} CnPixelCount;

typedef struct {
    int scene, district, state, room, layer;
    unsigned last_ms, frames;
    uint64_t ms[CN_P_WORLD];
#if CN_PROFILE_PIXELS == 1
    uint64_t bucket[CN_P_WORLD], calls[CN_P_WORLD], no_store[CN_P_WORLD];
    CnPixelCount primitive[CN_PT_COUNT];
#endif
} CnPixelPeriod;

/* Keep a separate sample for each scene/room/state seen in a 60-frame window,
 * so a short empty room or map overlay cannot skew the combat averages. */
enum { PIXEL_CADENCE = 60 };
static CnPixelPeriod g_pixel_period[PIXEL_CADENCE];
static unsigned g_pixel_period_count, g_pixel_frames;
static CnPixelPeriod *g_pixel_active;
#if CN_PROFILE_PIXELS == 1
static CnPixelCount *g_pixel_current;
#endif
static CnPixelBucket g_pixel_scope, g_pixel_bucket;
static const char *g_pixel_last_site;
static bool g_pixel_last_ring, g_pixel_timing;
static uint32_t g_pixel_ms;

static void pixel_elapsed(void)
{
    uint32_t now = cn_pl_now_ms();
    g_pixel_active->ms[g_pixel_bucket] += (uint32_t)(now - g_pixel_ms);
    g_pixel_ms = now;
}

static void pixel_set_bucket(CnPixelBucket bucket)
{
    if (bucket == g_pixel_bucket)
        return;
    if (g_pixel_timing)
        pixel_elapsed();
    g_pixel_bucket = bucket;
}

CnPixelBucket cn_profile_bucket(CnPixelBucket bucket)
{
    CnPixelBucket previous = g_pixel_scope;
    g_pixel_scope = bucket;
    g_pixel_last_site = NULL;
    pixel_set_bucket(bucket == CN_P_WORLD ? CN_P_OTHER : bucket);
    return previous;
}

void cn_profile_draw_done(void)
{
    if (g_pixel_timing) {
        pixel_elapsed();
        g_pixel_timing = false;
    }
}

void cn_profile_draw_site(const char *function, bool ring)
{
    if (g_pixel_scope != CN_P_WORLD ||
        (function == g_pixel_last_site && ring == g_pixel_last_ring))
        return;
    g_pixel_last_site = function;
    g_pixel_last_ring = ring;
    /* Label combat primitives without duplicating the shared draw passes. */
    CnPixelBucket bucket = CN_P_OTHER;
    if (strcmp(function, "draw_shield") == 0 ||
        (ring && strcmp(function, "cn_player_draw") == 0))
        bucket = CN_P_SHIELDS;
    else if (strcmp(function, "draw_pick") == 0)
        bucket = CN_P_PICKUPS;
    else if (strcmp(function, "draw_zone") == 0 || strcmp(function, "draw_train") == 0 ||
             strcmp(function, "draw_laser") == 0)
        bucket = CN_P_HAZARDS;
    else if (strcmp(function, "draw_shot") == 0 || strcmp(function, "draw_wave") == 0)
        bucket = CN_P_BULLETS;
    else if (strcmp(function, "cn_combat_draw_over") == 0 || strcmp(function, "draw_glyph") == 0 ||
             strcmp(function, "draw_enemy") == 0)
        bucket = CN_P_FX;
    else if (strcmp(function, "cn_art_draw_sprite") == 0 || strcmp(function, "cn_art_draw_prop") == 0 ||
             strcmp(function, "cn_player_draw") == 0 || strcmp(function, "draw_health") == 0)
        bucket = CN_P_ENTITIES;
    pixel_set_bucket(bucket);
}

static void pixel_begin(void)
{
    int scene = cn_scene_current();
    int district = cn_run_district();
    int state = scene == CN_SC_RUN ? cn_run.state : -1;
    int room = scene == CN_SC_RUN ? cn_run_room_type() : -1;
    int layer = scene == CN_SC_RUN ? cn_run.layer : -1;
    CnPixelPeriod *p = g_pixel_period;
    for (; p != g_pixel_period + g_pixel_period_count; ++p) {
        if (p->scene == scene && p->district == district && p->state == state &&
            p->room == room && p->layer == layer)
            break;
    }
    if (p == g_pixel_period + g_pixel_period_count) {
        ++g_pixel_period_count;
        *p = (CnPixelPeriod){.scene = scene, .district = district, .state = state,
                             .room = room, .layer = layer};
    }
    p->last_ms = cn_now;
    ++p->frames;
    g_pixel_active = p;
    cn_profile_bucket(CN_P_OTHER);
    g_pixel_ms = cn_pl_now_ms();
    g_pixel_timing = true;
}

#if CN_PROFILE_PIXELS == 1
static CnPixelCount *pixel_call(CnPixelPrimitive primitive)
{
    g_pixel_current = g_pixel_active ? &g_pixel_active->primitive[primitive] : NULL;
    if (g_pixel_current) {
        ++g_pixel_current->calls;
        ++g_pixel_active->calls[g_pixel_bucket];
    }
    return g_pixel_current;
}

void cn_profile_no_store(uint64_t n)
{
    if (g_pixel_active)
        g_pixel_active->no_store[g_pixel_bucket] += n;
}
#endif

static unsigned pixel_avg(uint64_t sum, unsigned n)
{
    return (unsigned)((sum + n / 2u) / n);
}

void cn_profile_report(void)
{
    if (g_pixel_period_count == 0 || g_pixel_frames % PIXEL_CADENCE != 0)
        return;
    for (unsigned i = 0; i < g_pixel_period_count; ++i) {
        const CnPixelPeriod *p = &g_pixel_period[i];
        unsigned n = p->frames;
        uint64_t total_ms = 0;
        char scope[72];
        cn_format(scope, (int)sizeof(scope), "s=%d d=%d st=%d r=%d l=%d n=%u t=%u",
                  p->scene, p->district, p->state, p->room, p->layer, n, p->last_ms);
        for (int b = 0; b < CN_P_WORLD; ++b) {
            unsigned us = pixel_avg(p->ms[b] * 1000u, n);
            total_ms += p->ms[b];
#if CN_PROFILE_PIXELS == 1
            cn_pl_log("prof f=%u b=%s us=%u calls=%u nostore=%u px=%u %s",
                      g_pixel_frames, k_pixel_bucket[b], us, pixel_avg(p->calls[b], n),
                      pixel_avg(p->no_store[b], n), pixel_avg(p->bucket[b], n), scope);
#else
            cn_pl_log("prof f=%u b=%s us=%u %s", g_pixel_frames, k_pixel_bucket[b], us, scope);
#endif
        }
#if CN_PROFILE_PIXELS == 1
        for (int j = 0; j < CN_PT_COUNT; ++j) {
            const CnPixelCount *c = &p->primitive[j];
            if (c->calls)
                cn_pl_log("profprim f=%u p=%s px=%u calls=%u fog=%u reads=%u %s",
                          g_pixel_frames, k_pixel_primitive[j], pixel_avg(c->writes, n),
                          pixel_avg(c->calls, n), pixel_avg(c->fog, n),
                          pixel_avg(c->reads, n), scope);
        }
#endif
        cn_pl_log("prof f=%u b=total us=%u %s", g_pixel_frames, pixel_avg(total_ms * 1000u, n), scope);
    }
    g_pixel_period_count = 0;
}

static void pixel_present(void)
{
    g_pixel_active = NULL;
#if CN_PROFILE_PIXELS == 1
    g_pixel_current = NULL;
#endif
    ++g_pixel_frames;
#ifndef CN_VERIFY_AUTOPLAY
    cn_profile_report();
#endif
}
#endif

#if CN_PROFILE_PIXELS == 1
#define PIX_CALL(primitive) CnPixelCount *const pixels = pixel_call(CN_PT_##primitive)
#define PIX_ADD(n) do { if (pixels) { uint64_t count_ = (n); pixels->writes += count_; \
                                    g_pixel_active->bucket[g_pixel_bucket] += count_; } } while (0)
#define PIX_READ(n) do { if (pixels) pixels->reads += (n); } while (0)
#define PIX_MISS(n) cn_profile_no_store(n)
#else
#define PIX_CALL(primitive) ((void)0)
#define PIX_ADD(n) ((void)0)
#define PIX_READ(n) ((void)0)
#define PIX_MISS(n) ((void)0)
#endif

/* 31 * 2115 = 65536 + 29. For x <= 63 * 31 the reciprocal's error is
 * less than 1/31, so truncation never crosses the next quotient. */
static inline unsigned dim_div31(unsigned x)
{
    return (x * 2115u) >> 16;
}

static inline uint16_t dim_apply(uint16_t p, unsigned keep)
{
    return (uint16_t)((dim_div31((p >> 11) * keep) << 11) |
                      (dim_div31(((p >> 5) & 63u) * keep) << 5) |
                      dim_div31((p & 31u) * keep));
}

/* Keep fixed-size copies inline even in a freestanding build. Copying via a
 * word value is alignment- and alias-safe, including the in-place case. */
#if defined(__GNUC__) || defined(__clang__)
#define CN_DIM_INLINE __attribute__((always_inline))
#define CN_DIM_MEMCPY __builtin_memcpy
#else
#define CN_DIM_INLINE
#define CN_DIM_MEMCPY memcpy
#endif
static inline CN_DIM_INLINE void dim_copy_pair(uint16_t *dst, const uint16_t *src, unsigned keep)
{
    uint32_t word;
    CN_DIM_MEMCPY(&word, src, sizeof(word));
    word = (uint32_t)dim_apply((uint16_t)word, keep) |
           ((uint32_t)dim_apply((uint16_t)(word >> 16), keep) << 16);
    CN_DIM_MEMCPY(dst, &word, sizeof(word));
}

static inline CN_DIM_INLINE void dim_copy_pairs(uint16_t *dst, const uint16_t *src,
                                               size_t n, unsigned keep)
{
    for (; n >= 4; n -= 4, src += 4, dst += 4) {
        dim_copy_pair(dst, src, keep);
        dim_copy_pair(dst + 2, src + 2, keep);
    }
    if (n >= 2) {
        dim_copy_pair(dst, src, keep);
        dst += 2;
        src += 2;
        n -= 2;
    }
    if (n)
        *dst = dim_apply(*src, keep);
}
#undef CN_DIM_MEMCPY
#undef CN_DIM_INLINE

static void dim_copy_span(uint16_t *dst, const uint16_t *src, size_t n, unsigned keep)
{
    /* With one-pixel forward overlap the second load must see the first store. */
    if (n < 2 || dst == src + 1) {
        for (size_t i = 0; i < n; ++i)
            dst[i] = dim_apply(src[i], keep);
        return;
    }
#if defined(__GNUC__) || defined(__clang__)
    uintptr_t s = (uintptr_t)src, d = (uintptr_t)dst;
    if (((s ^ d) & 3u) == 0 && (s & 1u) == 0) {
        if (s & 2u) {
            *dst++ = dim_apply(*src++, keep);
            --n;
        }
        dim_copy_pairs(__builtin_assume_aligned(dst, 4), __builtin_assume_aligned(src, 4), n, keep);
        return;
    }
#endif
    dim_copy_pairs(dst, src, n, keep);
}

/* ---- Fog ----------------------------------------------------------------
 * Darkening a finished frame costs a full read+write sweep over PSRAM: the
 * district-4 window leaves about 75% of the screen outside it, which measured
 * 25 ms per frame on the device. The backdrop copy, untinted sprite blits
 * and additive rectangles use the same per-row fog bands. The remaining
 * primitives and tinted blits approximate fog by sampling the shape's centre. */
static int g_fog_amount;
static int g_fog_cx, g_fog_cy, g_fog_r;

void cn_gfx_set_fog(int cx, int cy, int r, int amount)
{
    if (amount <= 0) {
        g_fog_amount = 0;
        return;
    }
    g_fog_cx = cx;
    g_fog_cy = cy;
    g_fog_r = r < 0 ? 0 : r;
    g_fog_amount = amount > 31 ? 31 : amount;
}

void cn_gfx_clear_fog(void)
{
    g_fog_amount = 0;
}

static inline uint16_t fog_dim(uint16_t p)
{
    return dim_apply(p, 31u - (unsigned)g_fog_amount);
}

static inline unsigned sprite_brightness(uint16_t p)
{
    /* Approximate luminance, accounting for RGB565's extra green bit. */
    return 3u * (p >> 11) + 6u * ((p >> 5) & 63u) + (p & 31u);
}

static inline uint16_t fog_dim_sprite(uint16_t p)
{
    uint16_t dimmed = fog_dim(p);
    return sprite_brightness(dimmed) < sprite_brightness(CN_C_INK) ? CN_C_INK : dimmed;
}

/* Darkened x-ranges of one row, as [a, b) pairs. At most two per row. */
static int fog_row_spans(int y, int w, int spans[2][2])
{
#if CN_PROFILE_PIXELS == 1
    if (g_pixel_current)
        ++g_pixel_current->fog;
#endif
    if (g_fog_amount <= 0)
        return 0;
    int left = g_fog_cx - g_fog_r;
    int right = g_fog_cx + g_fog_r + 1;
    int top = g_fog_cy - g_fog_r;
    int bottom = g_fog_cy + g_fog_r + 1;
    if (y < top || y >= bottom) {
        spans[0][0] = 0;
        spans[0][1] = w;
        return 1;
    }

    /* Two mirrored steps at each end of the window's bounding box. */
    const int depths[2] = {3 * g_fog_r / 10, 7 * g_fog_r / 10};
    const int trims[2] = {45 * g_fog_r / 100, 14 * g_fog_r / 100};
    int trim = 0;
    int from = 0;
    PIX_MISS(2);
    for (int i = 0; i < 2; ++i) {
        int to = depths[i];
        if ((y >= top + from && y < top + to) || (y >= bottom - to && y < bottom - from))
            trim = trims[i];
        from = to;
    }

    int n = 0;
    int a = left + trim;
    if (a > 0) {
        spans[n][0] = 0;
        spans[n][1] = a < w ? a : w;
        ++n;
    }
    int b = right - trim;
    if (b < w) {
        spans[n][0] = b > 0 ? b : 0;
        spans[n][1] = w;
        ++n;
    }
    return n;
}

static inline bool fog_in_spans(int x, int n, int spans[2][2])
{
    return (n > 0 && x >= spans[0][0] && x < spans[0][1]) ||
           (n > 1 && x >= spans[1][0] && x < spans[1][1]);
}

static bool fog_dark_at(int x, int y)
{
    int spans[2][2];
    int n = fog_row_spans(y, CN_SCREEN_W, spans);
    return fog_in_spans(x, n, spans);
}

static inline bool fog_dark_center(int x, int y)
{
    return g_fog_amount > 0 && fog_dark_at(x, y);
}

static inline uint16_t fog_color(uint16_t color, int x, int y)
{
    return fog_dark_center(x, y) ? fog_dim(color) : color;
}

/* Copy a backdrop with the fog bands folded in: one sweep instead of a copy
 * followed by a darken. */
void cn_gfx_copy_fog(uint16_t *dst, int dpitch, const uint16_t *src, int w, int h)
{
    PIX_CALL(COPY_FOG);
    if (!dst || !src || w <= 0 || h <= 0)
        return;
    PIX_ADD((uint64_t)w * (unsigned)h);
    PIX_READ((uint64_t)w * (unsigned)h);
    if (g_fog_amount <= 0) {
        for (int y = 0; y < h; ++y)
            memcpy(dst + (size_t)y * dpitch, src + (size_t)y * w,
                   (size_t)w * sizeof(*dst));
        return;
    }
    for (int y = 0; y < h; ++y) {
        uint16_t *d = dst + (size_t)y * dpitch;
        const uint16_t *s = src + (size_t)y * w;
        int spans[2][2];
        int n = fog_row_spans(y, w, spans);
        int x = 0;
        for (int i = 0; i < n; ++i) {
            int a = spans[i][0], b = spans[i][1];
            if (a > x)
                memcpy(d + x, s + x, (size_t)(a - x) * sizeof(*d));
            dim_copy_span(d + a, s + a, (size_t)(b - a), 31u - (unsigned)g_fog_amount);
            if (b > x)
                x = b;
        }
        if (x < w)
            memcpy(d + x, s + x, (size_t)(w - x) * sizeof(*d));
    }
}

void cn_gfx_copy_fog_cached(uint16_t *dst, int dpitch, const uint16_t *bright,
                            const uint16_t *dim, int dim_amount, int w, int h)
{
    PIX_CALL(COPY_FOG);
    if (!dst || !bright || w <= 0 || h <= 0)
        return;
    PIX_ADD((uint64_t)w * (unsigned)h);
    PIX_READ((uint64_t)w * (unsigned)h);
    if (g_fog_amount <= 0 || !dim || dim_amount != g_fog_amount) {
        for (int y = 0; y < h; ++y)
            memcpy(dst + (size_t)y * dpitch, bright + (size_t)y * w,
                   (size_t)w * sizeof(*dst));
        return;
    }
    for (int y = 0; y < h; ++y) {
        uint16_t *d = dst + (size_t)y * dpitch;
        const uint16_t *s = bright + (size_t)y * w;
        const uint16_t *dark = dim + (size_t)y * w;
        int spans[2][2];
        int n = fog_row_spans(y, w, spans);
        int x = 0;
        for (int i = 0; i < n; ++i) {
            int a = spans[i][0], b = spans[i][1];
            if (a > x)
                memcpy(d + x, s + x, (size_t)(a - x) * sizeof(*d));
            memcpy(d + a, dark + a, (size_t)(b - a) * sizeof(*d));
            if (b > x)
                x = b;
        }
        if (x < w)
            memcpy(d + x, s + x, (size_t)(w - x) * sizeof(*d));
    }
}

void cn_gfx_begin(void)
{
    int w = 0, h = 0, pitch_bytes = 0;
    uint16_t *fb = cn_pl_framebuffer(&w, &h, &pitch_bytes);
    cn_fb = fb;
    cn_fb_w = w;
    cn_fb_h = h;
    cn_fb_pitch = pitch_bytes / 2;
#if CN_PROFILE_PIXELS
    pixel_begin();
#endif
}

void cn_gfx_present(void)
{
    CN_PROFILE_DRAW_DONE();
    cn_pl_present();
#if CN_PROFILE_PIXELS
    pixel_present();
#endif
}

void cn_gfx_clear(uint16_t color)
{
    PIX_CALL(CLEAR);
    if (!cn_fb)
        return;
    PIX_ADD((uint64_t)cn_fb_w * (unsigned)cn_fb_h);
    for (int y = 0; y < cn_fb_h; ++y) {
        uint16_t *row = cn_fb + (size_t)y * cn_fb_pitch;
        for (int x = 0; x < cn_fb_w; ++x)
            row[x] = color;
    }
}

void cn_gfx_rect(int x, int y, int w, int h, uint16_t color)
{
    PIX_CALL(RECT);
    if (!cn_fb || w <= 0 || h <= 0)
        return;
    color = fog_color(color, x + w / 2, y + h / 2);
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w;
    int y1 = y + h;
    if (x1 > cn_fb_w)
        x1 = cn_fb_w;
    if (y1 > cn_fb_h)
        y1 = cn_fb_h;
    if (x0 >= x1 || y0 >= y1)
        return;
    PIX_ADD((uint64_t)(x1 - x0) * (unsigned)(y1 - y0));
    for (int yy = y0; yy < y1; ++yy) {
        uint16_t *row = cn_fb + (size_t)yy * cn_fb_pitch + x0;
        int n = x1 - x0;
        for (int i = 0; i < n; ++i)
            row[i] = color;
    }
}

void cn_gfx_hline(int x0, int x1, int y, uint16_t color)
{
    PIX_CALL(HLINE);
    if (!cn_fb || y < 0 || y >= cn_fb_h)
        return;
    if (x0 > x1) {
        int t = x0;
        x0 = x1;
        x1 = t;
    }
    color = fog_color(color, (x0 + x1) / 2, y);
    if (x0 < 0)
        x0 = 0;
    if (x1 >= cn_fb_w)
        x1 = cn_fb_w - 1;
    PIX_ADD(x0 <= x1 ? x1 - x0 + 1 : 0);
    uint16_t *row = cn_fb + (size_t)y * cn_fb_pitch;
    for (int x = x0; x <= x1; ++x)
        row[x] = color;
}

void cn_gfx_vline(int x, int y0, int y1, uint16_t color)
{
    PIX_CALL(VLINE);
    if (!cn_fb || x < 0 || x >= cn_fb_w)
        return;
    if (y0 > y1) {
        int t = y0;
        y0 = y1;
        y1 = t;
    }
    color = fog_color(color, x, (y0 + y1) / 2);
    if (y0 < 0)
        y0 = 0;
    if (y1 >= cn_fb_h)
        y1 = cn_fb_h - 1;
    PIX_ADD(y0 <= y1 ? y1 - y0 + 1 : 0);
    for (int y = y0; y <= y1; ++y)
        cn_fb[(size_t)y * cn_fb_pitch + x] = color;
}

void cn_gfx_frame(int x, int y, int w, int h, uint16_t color)
{
#if CN_PROFILE_PIXELS == 1
    /* The four line calls own the stores (including repeated corners). */
    pixel_call(CN_PT_FRAME);
#endif
    if (w <= 0 || h <= 0)
        return;
    cn_gfx_hline(x, x + w - 1, y, color);
    cn_gfx_hline(x, x + w - 1, y + h - 1, color);
    cn_gfx_vline(x, y, y + h - 1, color);
    cn_gfx_vline(x + w - 1, y, y + h - 1, color);
}

void cn_gfx_line(int x0, int y0, int x1, int y1, uint16_t color)
{
    PIX_CALL(LINE);
    if (!cn_fb)
        return;
    color = fog_color(color, (x0 + x1) / 2, (y0 + y1) / 2);
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (;;) {
        if (x0 >= 0 && x0 < cn_fb_w && y0 >= 0 && y0 < cn_fb_h) {
            PIX_ADD(1);
            cn_fb[(size_t)y0 * cn_fb_pitch + x0] = color;
        } else {
            PIX_MISS(1);
        }
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = err * 2;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void cn_gfx_disc(int cx, int cy, int r, uint16_t color)
{
    PIX_CALL(DISC);
    if (!cn_fb || r <= 0)
        return;
    color = fog_color(color, cx, cy);
    int r2 = r * r;
    int y0 = cy - r < 0 ? 0 : cy - r;
    int y1 = cy + r >= cn_fb_h ? cn_fb_h - 1 : cy + r;
    for (int y = y0; y <= y1; ++y) {
        int dy = y - cy;
        int span = 0;
        while ((span + 1) * (span + 1) + dy * dy <= r2)
            ++span;
        PIX_MISS(span);
        int xa = cx - span < 0 ? 0 : cx - span;
        int xb = cx + span >= cn_fb_w ? cn_fb_w - 1 : cx + span;
        PIX_ADD(xa <= xb ? xb - xa + 1 : 0);
        uint16_t *row = cn_fb + (size_t)y * cn_fb_pitch;
        for (int x = xa; x <= xb; ++x)
            row[x] = color;
    }
}

void cn_gfx_ring(int cx, int cy, int r, uint16_t color)
{
    PIX_CALL(RING);
    if (!cn_fb || r <= 0)
        return;
    color = fog_color(color, cx, cy);
    int outer = r * r, inner = (r - 1) * (r - 1);
    if (inner < 0)
        inner = 0;
    int y0 = cy - r < 0 ? 0 : cy - r;
    int y1 = cy + r >= cn_fb_h ? cn_fb_h - 1 : cy + r;
    for (int y = y0; y <= y1; ++y) {
        int dy = y - cy;
        int span = 0;
        while ((span + 1) * (span + 1) + dy * dy <= outer)
            ++span;
        PIX_MISS(span);
        int xa = cx - span < 0 ? 0 : cx - span;
        int xb = cx + span >= cn_fb_w ? cn_fb_w - 1 : cx + span;
        uint16_t *row = cn_fb + (size_t)y * cn_fb_pitch;
        for (int x = xa; x <= xb; ++x) {
            int dx = x - cx;
            if (dx * dx + dy * dy >= inner) {
                PIX_ADD(1);
                row[x] = color;
            } else {
                PIX_MISS(1);
            }
        }
    }
}

void cn_gfx_tri(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color)
{
    PIX_CALL(TRI);
    if (!cn_fb)
        return;
    color = fog_color(color, (x0 + x1 + x2) / 3, (y0 + y1 + y2) / 3);
    int min_y = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
    int max_y = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
    if (min_y < 0)
        min_y = 0;
    if (max_y >= cn_fb_h)
        max_y = cn_fb_h - 1;
    for (int y = min_y; y <= max_y; ++y) {
        int xa = 1 << 30, xb = -(1 << 30);
        int xs[3] = {x0, x1, x2};
        int ys[3] = {y0, y1, y2};
        PIX_MISS(3);
        for (int i = 0; i < 3; ++i) {
            int j = (i + 1) % 3;
            if ((ys[i] <= y && ys[j] > y) || (ys[j] <= y && ys[i] > y)) {
                int xi = xs[i] + (int)((int64_t)(y - ys[i]) * (xs[j] - xs[i]) /
                                       (ys[j] - ys[i]));
                if (xi < xa)
                    xa = xi;
                if (xi > xb)
                    xb = xi;
            }
        }
        if (xa > xb)
            continue;
        if (xa < 0)
            xa = 0;
        if (xb >= cn_fb_w)
            xb = cn_fb_w - 1;
        PIX_ADD(xa <= xb ? xb - xa + 1 : 0);
        uint16_t *row = cn_fb + (size_t)y * cn_fb_pitch;
        for (int x = xa; x <= xb; ++x)
            row[x] = color;
    }
}

void cn_gfx_blit_part(const uint16_t *src, int sw, int sx, int sy, int w, int h,
                      int dx, int dy)
{
    PIX_CALL(BLIT_PART);
    if (!cn_fb || !src || w <= 0 || h <= 0)
        return;
    int x0 = dx < 0 ? 0 : dx;
    int y0 = dy < 0 ? 0 : dy;
    int x1 = dx + w;
    int y1 = dy + h;
    if (x1 > cn_fb_w)
        x1 = cn_fb_w;
    if (y1 > cn_fb_h)
        y1 = cn_fb_h;
    if (x0 >= x1 || y0 >= y1)
        return;
    for (int y = y0; y < y1; ++y) {
        int spans[2][2];
        int n = fog_row_spans(y, CN_SCREEN_W, spans);
        const uint16_t *srow = src + (size_t)(sy + (y - dy)) * sw + sx + (x0 - dx);
        uint16_t *drow = cn_fb + (size_t)y * cn_fb_pitch + x0;
        PIX_READ(x1 - x0);
        for (int i = 0; i < x1 - x0; ++i) {
            uint16_t p = srow[i];
            if (p != CN_TRANSPARENT) {
                PIX_ADD(1);
                drow[i] = fog_in_spans(x0 + i, n, spans) ? fog_dim_sprite(p) : p;
            } else {
                PIX_MISS(1);
            }
        }
    }
}


void cn_gfx_blit(const uint16_t *src, int sw, int sh, int dx, int dy)
{
    cn_gfx_blit_part(src, sw, 0, 0, sw, sh, dx, dy);
}

/* Opaque copy with an optional darken folded into the same pass. Device frames
 * are bounded by PSRAM traffic (about 33 MB/s measured by the SDK), so a
 * full-screen backdrop costs one read plus one write here instead of the
 * clear + blit + darken sweep it replaces. amount matches cn_gfx_darken. */
void cn_gfx_blit_dim(const uint16_t *src, int sw, int sh, int dx, int dy, int amount)
{
    PIX_CALL(BLIT_DIM);
    if (!cn_fb || !src || sw <= 0 || sh <= 0)
        return;
    int x0 = dx < 0 ? 0 : dx;
    int y0 = dy < 0 ? 0 : dy;
    int x1 = dx + sw;
    int y1 = dy + sh;
    if (x1 > cn_fb_w)
        x1 = cn_fb_w;
    if (y1 > cn_fb_h)
        y1 = cn_fb_h;
    if (x0 >= x1 || y0 >= y1)
        return;

    PIX_ADD((uint64_t)(x1 - x0) * (unsigned)(y1 - y0));
    PIX_READ((uint64_t)(x1 - x0) * (unsigned)(y1 - y0));
    if (amount <= 0) {
        for (int y = y0; y < y1; ++y) {
            const uint16_t *srow = src + (size_t)(y - dy) * sw + (x0 - dx);
            memcpy(cn_fb + (size_t)y * cn_fb_pitch + x0, srow,
                   (size_t)(x1 - x0) * sizeof(*src));
        }
        return;
    }

    unsigned keep = 31u - (unsigned)(amount > 31 ? 31 : amount);
    for (int y = y0; y < y1; ++y) {
        const uint16_t *srow = src + (size_t)(y - dy) * sw + (x0 - dx);
        uint16_t *drow = cn_fb + (size_t)y * cn_fb_pitch + x0;
        dim_copy_span(drow, srow, (size_t)(x1 - x0), keep);
    }
}

void cn_gfx_blit_flip(const uint16_t *src, int sw, int sh, int dx, int dy)
{
    PIX_CALL(BLIT_FLIP);
    if (!cn_fb || !src)
        return;
    for (int y = 0; y < sh; ++y) {
        int ty = dy + y;
        if (ty < 0 || ty >= cn_fb_h) {
            PIX_MISS(1);
            continue;
        }
        int spans[2][2];
        int n = fog_row_spans(ty, CN_SCREEN_W, spans);
        const uint16_t *srow = src + (size_t)y * sw;
        uint16_t *drow = cn_fb + (size_t)ty * cn_fb_pitch;
        for (int x = 0; x < sw; ++x) {
            int tx = dx + (sw - 1 - x);
            if (tx < 0 || tx >= cn_fb_w) {
                PIX_MISS(1);
                continue;
            }
            PIX_READ(1);
            uint16_t p = srow[x];
            if (p != CN_TRANSPARENT) {
                PIX_ADD(1);
                drow[tx] = fog_in_spans(tx, n, spans) ? fog_dim_sprite(p) : p;
            } else {
                PIX_MISS(1);
            }
        }
    }
}

void cn_gfx_blit_scaled_part(const uint16_t *src, int sw, int sx, int sy, int w, int h,
                             int dx, int dy, int scale)
{
    PIX_CALL(BLIT_SCALED_PART);
    if (!cn_fb || !src || scale <= 0 || w <= 0 || h <= 0)
        return;
    int dw = w * scale, dh = h * scale;
    int x0 = dx < 0 ? 0 : dx;
    int y0 = dy < 0 ? 0 : dy;
    int x1 = dx + dw;
    int y1 = dy + dh;
    if (x1 > cn_fb_w)
        x1 = cn_fb_w;
    if (y1 > cn_fb_h)
        y1 = cn_fb_h;
    if (x0 >= x1 || y0 >= y1)
        return;
    for (int y = y0; y < y1; ++y) {
        int spans[2][2];
        int n = fog_row_spans(y, CN_SCREEN_W, spans);
        const uint16_t *srow = src + (size_t)(sy + (y - dy) / scale) * sw + sx;
        uint16_t *drow = cn_fb + (size_t)y * cn_fb_pitch;
        PIX_READ(x1 - x0);
        for (int x = x0; x < x1; ++x) {
            uint16_t p = srow[(x - dx) / scale];
            if (p != CN_TRANSPARENT) {
                PIX_ADD(1);
                drow[x] = fog_in_spans(x, n, spans) ? fog_dim_sprite(p) : p;
            } else {
                PIX_MISS(1);
            }
        }
    }
}

void cn_gfx_blit_scaled(const uint16_t *src, int sw, int sh, int dx, int dy, int scale)
{
    cn_gfx_blit_scaled_part(src, sw, 0, 0, sw, sh, dx, dy, scale);
}

void cn_gfx_blit_tint(const uint16_t *src, int sw, int sh, int dx, int dy, uint16_t color)
{
    PIX_CALL(BLIT_TINT);
    if (!cn_fb || !src)
        return;
    color = fog_color(color, dx + sw / 2, dy + sh / 2);
    for (int y = 0; y < sh; ++y) {
        int ty = dy + y;
        if (ty < 0 || ty >= cn_fb_h) {
            PIX_MISS(1);
            continue;
        }
        const uint16_t *srow = src + (size_t)y * sw;
        uint16_t *drow = cn_fb + (size_t)ty * cn_fb_pitch;
        for (int x = 0; x < sw; ++x) {
            int tx = dx + x;
            if (tx < 0 || tx >= cn_fb_w) {
                PIX_MISS(1);
                continue;
            }
            PIX_READ(1);
            if (srow[x] != CN_TRANSPARENT) {
                PIX_ADD(1);
                drow[tx] = color;
            } else {
                PIX_MISS(1);
            }
        }
    }
}

void cn_gfx_blit_flip_tint(const uint16_t *src, int sw, int sh, int dx, int dy, uint16_t color)
{
    PIX_CALL(BLIT_FLIP_TINT);
    if (!cn_fb || !src)
        return;
    color = fog_color(color, dx + sw / 2, dy + sh / 2);
    for (int y = 0; y < sh; ++y) {
        int ty = dy + y;
        if (ty < 0 || ty >= cn_fb_h) {
            PIX_MISS(1);
            continue;
        }
        const uint16_t *srow = src + (size_t)y * sw;
        uint16_t *drow = cn_fb + (size_t)ty * cn_fb_pitch;
        for (int x = 0; x < sw; ++x) {
            int tx = dx + (sw - 1 - x);
            if (tx < 0 || tx >= cn_fb_w) {
                PIX_MISS(1);
                continue;
            }
            PIX_READ(1);
            if (srow[x] != CN_TRANSPARENT) {
                PIX_ADD(1);
                drow[tx] = color;
            } else {
                PIX_MISS(1);
            }
        }
    }
}

static inline uint16_t add565(uint16_t dst, uint16_t src)
{
    unsigned r = (dst >> 11) + (src >> 11);
    unsigned g = ((dst >> 5) & 63u) + ((src >> 5) & 63u);
    unsigned b = (dst & 31u) + (src & 31u);
    if (r > 31)
        r = 31;
    if (g > 63)
        g = 63;
    if (b > 31)
        b = 31;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

void cn_gfx_add_rect(int x, int y, int w, int h, uint16_t color)
{
    PIX_CALL(ADD_RECT);
    if (!cn_fb || w <= 0 || h <= 0)
        return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w;
    int y1 = y + h;
    if (x1 > cn_fb_w)
        x1 = cn_fb_w;
    if (y1 > cn_fb_h)
        y1 = cn_fb_h;
    if (x0 >= x1 || y0 >= y1)
        return;
    PIX_ADD((uint64_t)(x1 - x0) * (unsigned)(y1 - y0));
    PIX_READ((uint64_t)(x1 - x0) * (unsigned)(y1 - y0));
    uint16_t dim_color = g_fog_amount > 0 ? fog_dim(color) : color;
    for (int yy = y0; yy < y1; ++yy) {
        int spans[2][2];
        int n = fog_row_spans(yy, CN_SCREEN_W, spans);
        uint16_t *row = cn_fb + (size_t)yy * cn_fb_pitch;
        for (int xx = x0; xx < x1; ++xx) {
            uint16_t c = fog_in_spans(xx, n, spans) ? dim_color : color;
            row[xx] = add565(row[xx], c);
        }
    }
}

void cn_gfx_add_disc(int cx, int cy, int r, uint16_t color)
{
    PIX_CALL(ADD_DISC);
    if (!cn_fb || r <= 0)
        return;
    color = fog_color(color, cx, cy);
    int r2 = r * r;
    int y0 = cy - r < 0 ? 0 : cy - r;
    int y1 = cy + r >= cn_fb_h ? cn_fb_h - 1 : cy + r;
    for (int y = y0; y <= y1; ++y) {
        int dy = y - cy;
        int span = 0;
        while ((span + 1) * (span + 1) + dy * dy <= r2)
            ++span;
        PIX_MISS(span);
        int xa = cx - span < 0 ? 0 : cx - span;
        int xb = cx + span >= cn_fb_w ? cn_fb_w - 1 : cx + span;
        uint16_t *row = cn_fb + (size_t)y * cn_fb_pitch;
        for (int x = xa; x <= xb; ++x) {
            int dx = x - cx;
            int d2 = dx * dx + dy * dy;
            /* falloff: full strength in the core, fading to nothing at the rim */
            int k = r2 - d2;
            int steps = k / (r2 / 4 + 1);
            if (steps > 3)
                steps = 3;
            if (steps <= 0) {
                PIX_MISS(1);
                continue;
            }
            uint16_t c = color;
            if (steps == 1)
                c = (uint16_t)(((color >> 11) / 3 << 11) | (((color >> 5) & 63u) / 3 << 5) |
                               ((color & 31u) / 3));
            else if (steps == 2)
                c = (uint16_t)(((color >> 11) * 2 / 3 << 11) |
                               (((color >> 5) & 63u) * 2 / 3 << 5) | ((color & 31u) * 2 / 3));
            PIX_ADD(1);
            PIX_READ(1);
            row[x] = add565(row[x], c);
        }
    }
}

void cn_gfx_dim_copy_pixels(uint16_t *dst, const uint16_t *src, size_t count, int amount)
{
    if (!dst || !src || count == 0 || amount <= 0)
        return;
    dim_copy_span(dst, src, count, 31u - (unsigned)(amount > 31 ? 31 : amount));
}

void cn_gfx_dim_pixels(uint16_t *pixels, size_t count, int amount)
{
    cn_gfx_dim_copy_pixels(pixels, pixels, count, amount);
}

void cn_gfx_darken(int x, int y, int w, int h, int amount)
{
    PIX_CALL(DARKEN);
    if (!cn_fb || w <= 0 || h <= 0 || amount <= 0)
        return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w;
    int y1 = y + h;
    if (x1 > cn_fb_w)
        x1 = cn_fb_w;
    if (y1 > cn_fb_h)
        y1 = cn_fb_h;
    if (x0 >= x1 || y0 >= y1)
        return;
    PIX_ADD((uint64_t)(x1 - x0) * (unsigned)(y1 - y0));
    PIX_READ((uint64_t)(x1 - x0) * (unsigned)(y1 - y0));
    for (int yy = y0; yy < y1; ++yy)
        cn_gfx_dim_pixels(cn_fb + (size_t)yy * cn_fb_pitch + x0, (size_t)(x1 - x0), amount);
}
