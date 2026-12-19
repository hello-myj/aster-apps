/* ChromaNightwalk - software renderer on a RGB565 framebuffer. */
#ifndef CN_GFX_H
#define CN_GFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

extern uint16_t *cn_fb;      /* current framebuffer, RGB565 */
extern int cn_fb_w;
extern int cn_fb_h;
extern int cn_fb_pitch;      /* pixels per row */

#define CN_TRANSPARENT 0x0000u

static inline uint16_t cn_rgb565(int r, int g, int b)
{
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

/* Frame lifecycle: begin acquires the framebuffer, present publishes it. */
void cn_gfx_begin(void);
void cn_gfx_present(void);

void cn_gfx_clear(uint16_t color);
void cn_gfx_rect(int x, int y, int w, int h, uint16_t color);
void cn_gfx_frame(int x, int y, int w, int h, uint16_t color);
void cn_gfx_hline(int x0, int x1, int y, uint16_t color);
void cn_gfx_vline(int x, int y0, int y1, uint16_t color);
void cn_gfx_line(int x0, int y0, int x1, int y1, uint16_t color);
void cn_gfx_disc(int cx, int cy, int r, uint16_t color);
void cn_gfx_ring(int cx, int cy, int r, uint16_t color);
void cn_gfx_tri(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color);

/* Sprite blits. Source pixels equal to CN_TRANSPARENT are skipped. */
void cn_gfx_blit(const uint16_t *src, int sw, int sh, int dx, int dy);
void cn_gfx_blit_part(const uint16_t *src, int sw, int sx, int sy, int w, int h,
                      int dx, int dy);
/* Opaque copy with cn_gfx_darken's amount folded into the same pass; the
 * full-screen backdrop path uses it to avoid three sweeps over PSRAM. */
void cn_gfx_blit_dim(const uint16_t *src, int sw, int sh, int dx, int dy, int amount);
void cn_gfx_blit_scaled(const uint16_t *src, int sw, int sh, int dx, int dy, int scale);
void cn_gfx_blit_scaled_part(const uint16_t *src, int sw, int sx, int sy, int w, int h,
                             int dx, int dy, int scale);
/* Mirrored horizontally (used for left-facing sprites). */
void cn_gfx_blit_flip(const uint16_t *src, int sw, int sh, int dx, int dy);
/* Silhouette: every opaque pixel is drawn in one colour (hit flashes, shadows). */
void cn_gfx_blit_tint(const uint16_t *src, int sw, int sh, int dx, int dy, uint16_t color);
void cn_gfx_blit_flip_tint(const uint16_t *src, int sw, int sh, int dx, int dy, uint16_t color);

/* Additive glow: adds the colour to the destination (clamped per channel). */
void cn_gfx_add_rect(int x, int y, int w, int h, uint16_t color);
void cn_gfx_add_disc(int cx, int cy, int r, uint16_t color);
/* Multiply the region toward black; amount 0..31 (31 = black). */
void cn_gfx_darken(int x, int y, int w, int h, int amount);
/* Same scale applied to a standalone pixel run (illustration caches). */
void cn_gfx_dim_pixels(uint16_t *pixels, size_t count, int amount);
/* Apply a positive dim amount while copying a standalone pixel run. */
void cn_gfx_dim_copy_pixels(uint16_t *dst, const uint16_t *src, size_t count, int amount);

/* Visibility window. While one is set, every draw call dims itself when its
 * shape sits outside the window and backdrop copies fold the same bands into
 * the copy, so no full-screen darken sweep is needed. */
void cn_gfx_set_fog(int cx, int cy, int r, int amount);
void cn_gfx_clear_fog(void);
void cn_gfx_copy_fog(uint16_t *dst, int dpitch, const uint16_t *src, int w, int h);
/* Both sources are packed like src above. A missing/stale dim cache uses bright only. */
void cn_gfx_copy_fog_cached(uint16_t *dst, int dpitch, const uint16_t *bright,
                            const uint16_t *dim, int dim_amount, int w, int h);

#if CN_PROFILE_PIXELS
/* Verification only: 1 counts and times; 2 times without hot-loop counters.
 * WORLD enables call-site labels for the shared combat render functions. */
typedef enum {
    CN_P_OTHER, CN_P_STATIC, CN_P_ENTITIES, CN_P_BULLETS, CN_P_SHIELDS,
    CN_P_HAZARDS, CN_P_PICKUPS, CN_P_FX, CN_P_HUD, CN_P_PANELS, CN_P_FLASH,
    CN_P_FLOOR_SCAN, CN_P_FOG_SETUP, CN_P_WORLD,
} CnPixelBucket;
CnPixelBucket cn_profile_bucket(CnPixelBucket bucket);
void cn_profile_draw_site(const char *function, bool ring);
void cn_profile_draw_done(void);
void cn_profile_report(void);
#define CN_PROFILE_BUCKET(bucket) cn_profile_bucket(CN_P_##bucket)
#define CN_PROFILE_DRAW_DONE() cn_profile_draw_done()
#if CN_PROFILE_PIXELS == 1
void cn_profile_no_store(uint64_t n);
#endif

#ifndef CN_GFX_IMPLEMENTATION
#define CN_PROFILE_DRAW(fn, ...) (cn_profile_draw_site(__func__, false), (fn)(__VA_ARGS__))
#define cn_gfx_rect(...) CN_PROFILE_DRAW(cn_gfx_rect, __VA_ARGS__)
#define cn_gfx_hline(...) CN_PROFILE_DRAW(cn_gfx_hline, __VA_ARGS__)
#define cn_gfx_vline(...) CN_PROFILE_DRAW(cn_gfx_vline, __VA_ARGS__)
#define cn_gfx_line(...) CN_PROFILE_DRAW(cn_gfx_line, __VA_ARGS__)
#define cn_gfx_disc(...) CN_PROFILE_DRAW(cn_gfx_disc, __VA_ARGS__)
#define cn_gfx_ring(...) (cn_profile_draw_site(__func__, true), (cn_gfx_ring)(__VA_ARGS__))
#define cn_gfx_blit(...) CN_PROFILE_DRAW(cn_gfx_blit, __VA_ARGS__)
#define cn_gfx_blit_flip(...) CN_PROFILE_DRAW(cn_gfx_blit_flip, __VA_ARGS__)
#define cn_gfx_blit_tint(...) CN_PROFILE_DRAW(cn_gfx_blit_tint, __VA_ARGS__)
#define cn_gfx_blit_flip_tint(...) CN_PROFILE_DRAW(cn_gfx_blit_flip_tint, __VA_ARGS__)
#define cn_gfx_add_rect(...) CN_PROFILE_DRAW(cn_gfx_add_rect, __VA_ARGS__)
#define cn_gfx_add_disc(...) CN_PROFILE_DRAW(cn_gfx_add_disc, __VA_ARGS__)
#endif
#else
#define CN_PROFILE_BUCKET(bucket) ((void)0)
#define CN_PROFILE_DRAW_DONE() ((void)0)
#endif

#endif
