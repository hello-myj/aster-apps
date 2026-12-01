/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "scene.h"
#include <aster_imports.h>
#include <aster_gfx_engine.h>

enum {
    HUD_COMPACT = 72, HUD_WIDE = 94,
    MIN_ANIMATION_WIDTH = 176, MIN_ANIMATION_SCENE_HEIGHT = 96,
    BENCH_WARMUP = 8, BENCH_DURATION_MS = 3000,
    BENCH_MAX_FRAMES = 1200, BENCH_BATCH_MS = 28, BENCH_BATCH_LIMIT = 6,
};
enum { CONTROL_NONE, CONTROL_LOAD, CONTROL_MODE, CONTROL_RESOLUTION, CONTROL_RETEST };
static const unsigned loads[] = {4, 6, 8};
static const unsigned animation_extents[] = {360, 320, 240};
typedef struct { unsigned width, height, extent; } CanvasSize;

static struct {
    aster_handle_t surface;
    unsigned screen_width, screen_height, width, height, hud_height;
    CanvasSize animation_sizes[1 + sizeof(animation_extents) / sizeof(animation_extents[0])];
    unsigned animation_count, animation_index, load;
    unsigned warmup, bench_frames, bench_ms, bench_paths;
    uint32_t scene_start, window_start;
    unsigned scene_frames, scene_ms, scene_fps10, scene_draw10;
    uint32_t touch_slot;
    int touch_control;
    bool software_only, scene_active, window_started;
} app = {.load = 1};

static const uint16_t ink = ASTER_RGB565(227, 239, 250);
static const uint16_t accent = ASTER_RGB565(94, 222, 244);
static const uint16_t muted = ASTER_RGB565(151, 174, 197);
static const uint16_t panel = ASTER_RGB565(17, 27, 43);

static const char *path_name(unsigned paths)
{
    if (paths == RASTER_SOFTWARE)
        return "CPU";
    if (paths & RASTER_SOFTWARE)
        return "MIXED";
    if (paths & RASTER_BATCH)
        return "DUAL";
    return (paths & RASTER_SINGLE) ? "NATIVE" : "WAIT";
}

static void label(aster_gfx_t *hud, unsigned x, unsigned y, const char *value,
                  uint16_t color, unsigned scale)
{
    if (scale == 1) {
        aster_gfx_text(hud, x, y, value, color, 0, 0);
        return;
    }
    enum { GLYPH_WIDTH = 126, GLYPH_HEIGHT = 7 };
    uint16_t glyphs[GLYPH_WIDTH * GLYPH_HEIGHT] = {0};
    aster_gfx_t glyph_canvas;
    aster_gfx_init(&glyph_canvas, glyphs, GLYPH_WIDTH, GLYPH_HEIGHT, GLYPH_WIDTH * sizeof(uint16_t));
    unsigned width = aster_gfx_text(&glyph_canvas, 0, 0, value, color, 0, 0);
    if (width > GLYPH_WIDTH)
        width = GLYPH_WIDTH;
    for (unsigned row = 0; row < GLYPH_HEIGHT; row++) {
        for (unsigned col = 0; col < width; col++) {
            if (glyphs[row * GLYPH_WIDTH + col])
                aster_gfx_fill_rect(hud, x + col * scale, y + row * scale, scale, scale, color);
        }
    }
}

static unsigned fps_tenths(unsigned frames, uint32_t duration)
{
    return duration ? (frames * 10000u + duration / 2) / duration : 0;
}

static void format_rate(char *text, int size, unsigned tenths)
{
    if (tenths)
        aster_snprintf(text, size, "%u.%u", tenths / 10, tenths % 10);
    else
        aster_snprintf(text, size, "--.-");
}

static void draw_hud(uint16_t *pixels, SceneStats stats)
{
    aster_gfx_t hud;
    char text[32];
    aster_gfx_init(&hud, pixels, app.width, app.hud_height, app.width * sizeof(uint16_t));
    aster_gfx_clear(&hud, panel);
    aster_gfx_hline(&hud, 0, app.width - 1, 0, ASTER_RGB565(46, 83, 104));

    const bool wide = app.hud_height == HUD_WIDE;
    const unsigned gutter = wide ? 14 : 8;
    const unsigned scale = wide ? 2 : 1;
    const unsigned info_x = app.width / 2 + gutter;
    label(&hud, gutter, 5, app.scene_active ? "SCENE FPS" : "BENCH FPS", muted, scale);
    label(&hud, gutter + 64 * scale, 5, path_name(stats.paths), muted, scale);
    aster_snprintf(text, sizeof(text), "%ux%u", app.width, app.height - app.hud_height);
    label(&hud, app.width - gutter - (unsigned)strlen(text) * 6 * scale, 5, text, muted, scale);

    const unsigned benchmark_fps = fps_tenths(app.bench_frames, app.bench_ms);
    format_rate(text, sizeof(text), app.scene_active ? app.scene_fps10 : benchmark_fps);
    label(&hud, gutter, wide ? 23 : 15, text, accent, wide ? 4 : 3);

    aster_snprintf(text, sizeof(text), "FACES %u/%u", stats.submitted_faces, stats.mesh_faces);
    label(&hud, info_x, wide ? 24 : 16, text, ink, scale);
    aster_snprintf(text, sizeof(text), "VERTICES %u", stats.vertices);
    label(&hud, info_x, wide ? 41 : 27, text, muted, scale);
    const unsigned draw10 = app.scene_active ? app.scene_draw10 :
        app.bench_frames ? app.bench_ms * 10 / app.bench_frames : 0;
    if (draw10) {
        aster_snprintf(text, sizeof(text), "DRAW %u.%u MS", draw10 / 10, draw10 % 10);
        label(&hud, info_x, wide ? 58 : 38, text, muted, scale);
    }

    if (app.scene_active) {
        if (benchmark_fps)
            aster_snprintf(text, sizeof(text), "BENCH %u.%u", benchmark_fps / 10, benchmark_fps % 10);
        else
            aster_snprintf(text, sizeof(text), "BENCH --.-");
    } else if (app.warmup < BENCH_WARMUP) {
        aster_snprintf(text, sizeof(text), "WARMING UP");
    } else {
        unsigned progress = app.bench_ms * 100 / BENCH_DURATION_MS;
        if (progress > 100)
            progress = 100;
        aster_snprintf(text, sizeof(text), "RUNNING %u%%", progress);
    }
    label(&hud, gutter, wide ? 56 : 38, text, muted, scale);

    const unsigned button_y = app.hud_height - 24;
    const unsigned col = app.width / CONTROL_RETEST;
    for (unsigned i = 0; i < CONTROL_RETEST; i++) {
        const unsigned span = i + 1 == CONTROL_RETEST ? app.width - i * col : col;
        const uint16_t fill = i + 1 == CONTROL_RESOLUTION
            ? ASTER_RGB565(20, 61, 73) : ASTER_RGB565(29, 49, 71);
        aster_gfx_fill_rect(&hud, i * col + 4, button_y, span - 8, 20, fill);
        switch (i + 1) {
        case CONTROL_LOAD: {
            const unsigned side = loads[app.load];
            aster_snprintf(text, sizeof(text), "%ux%u", side, side);
            break;
        }
        case CONTROL_MODE:
            aster_snprintf(text, sizeof(text), "%s",
                           app.software_only || !scene_has_accel() ? "CPU" : "AUTO");
            break;
        case CONTROL_RESOLUTION:
            if (app.animation_index == 0)
                aster_snprintf(text, sizeof(text), "NATIVE");
            else
                aster_snprintf(text, sizeof(text), "RES%u", app.animation_sizes[app.animation_index].extent);
            break;
        default:
            aster_snprintf(text, sizeof(text), "RETEST");
            break;
        }
        const unsigned text_width = (unsigned)strlen(text) * 6 * scale;
        label(&hud, i * col + (span - text_width) / 2, button_y + (20 - 7 * scale) / 2,
              text, ink, scale);
    }
}

static unsigned hud_height(unsigned width, unsigned height)
{
    return width >= 400 && height >= HUD_WIDE + MIN_VIEW_HEIGHT ? HUD_WIDE : HUD_COMPACT;
}

static unsigned gcd(unsigned a, unsigned b)
{
    while (b) {
        const unsigned remainder = a % b;
        a = b;
        b = remainder;
    }
    return a;
}

static void prepare_animation_sizes(void)
{
    const unsigned extent = app.screen_width > app.screen_height ? app.screen_width : app.screen_height;
    app.animation_sizes[0] = (CanvasSize){app.screen_width, app.screen_height, extent};
    app.animation_count = 1;
    app.animation_index = 0;

    // Keep the reduced aspect ratio exact, so SCALE_FIT covers the panel.
    const unsigned units = gcd(app.screen_width, app.screen_height);
    const unsigned width_unit = app.screen_width / units;
    const unsigned height_unit = app.screen_height / units;
    const unsigned extent_unit = extent / units;
    for (unsigned i = 0; i < sizeof(animation_extents) / sizeof(animation_extents[0]); i++) {
        const unsigned target = animation_extents[i];
        const unsigned steps = (target + extent_unit / 2) / extent_unit;
        if (!steps || steps >= units)
            continue;
        const CanvasSize size = {width_unit * steps, height_unit * steps, extent_unit * steps};
        if (size.width < MIN_ANIMATION_WIDTH ||
            size.height < hud_height(size.width, size.height) + MIN_ANIMATION_SCENE_HEIGHT ||
            size.extent == app.animation_sizes[app.animation_count - 1].extent)
            continue;
        if (target == 320)
            app.animation_index = app.animation_count;
        app.animation_sizes[app.animation_count++] = size;
    }
}

static int select_canvas(bool animation)
{
    const CanvasSize size = app.animation_sizes[animation ? app.animation_index : 0];
    const unsigned width = size.width, height = size.height;
    if (app.surface != ASTER_HANDLE_INVALID) {
        if (width == app.width && height == app.height)
            return ASTER_OK;
        const int rc = aster_surface_destroy(app.surface);
        if (rc < 0)
            return rc;
        app.surface = ASTER_HANDLE_INVALID;
    }

    const bool scaled = width != app.screen_width || height != app.screen_height;
    const aster_surface_desc_t desc = {
        .size = sizeof(desc), .version = 1, .width = width, .height = height,
        .format = ASTER_PIXEL_RGB565, .flags = scaled ? ASTER_SURFACE_F_SCALE_FIT : 0,
    };
    const int rc = aster_surface_create(&desc, sizeof(desc), &app.surface);
    if (rc < 0) {
        if (scaled) {
            app.animation_index = 0;
            return select_canvas(false);
        }
        return rc;
    }
    app.width = width;
    app.height = height;
    app.hud_height = hud_height(width, height);
    scene_set_view(width, height - app.hud_height);
    return ASTER_OK;
}

static void reset_test(void)
{
    const int rc = select_canvas(false);
    if (rc < 0) {
        aster_app_exit(rc);
        return;
    }
    app.warmup = app.bench_frames = app.bench_ms = app.bench_paths = 0;
    app.scene_frames = app.scene_ms = app.scene_fps10 = app.scene_draw10 = 0;
    app.scene_active = app.window_started = false;
    scene_set_view(app.width, app.height - app.hud_height);
}

static int acquire_frame(uint16_t **pixels)
{
    aster_surface_buffer_t buffer = {.size = sizeof(buffer), .version = 1};
    const int rc = aster_surface_acquire(app.surface, &buffer, sizeof(buffer));
    if (rc < 0)
        return rc;
    if (!buffer.ptr || buffer.format != ASTER_PIXEL_RGB565 || buffer.width != app.width ||
        buffer.height != app.height || buffer.pitch != app.width * sizeof(uint16_t))
        return ASTER_ENOTSUP;
    *pixels = buffer.ptr;
    return ASTER_OK;
}

static uint32_t hash_scene(const uint16_t *pixels, unsigned count)
{
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < count; i++)
        hash = (hash ^ pixels[i]) * 16777619u;
    return hash;
}

static void check_native_output(uint16_t *pixels)
{
    if (!scene_has_accel())
        return;
    // Compare fixed poses before starting the benchmark clock.
    for (unsigned sample = 0; sample < 2; sample++) {
        const unsigned time = 513 + sample * 731;
        const bool workshop = sample == 1;
        const CanvasSize size = app.animation_sizes[workshop ? app.animation_index : 0];
        const unsigned width = size.width;
        const unsigned height = size.height - hud_height(size.width, size.height);
        scene_set_view(width, height);
        const SceneStats stats = scene_render(pixels, loads[app.load], time, false, workshop);
        if (!(stats.paths & (RASTER_BATCH | RASTER_SINGLE)))
            return;
        const uint32_t native_hash = hash_scene(pixels, width * height);
        scene_render(pixels, loads[app.load], time, true, workshop);
        const uint32_t software_hash = hash_scene(pixels, width * height);
        aster_printf("GFX_BENCH CHECK sample=%u native=%x software=%x paths=%u\n",
                     sample, native_hash, software_hash, stats.paths);
        if (native_hash != software_hash)
            return;
    }
}

static int control_at(uint32_t x, uint32_t y)
{
    if (y < app.hud_height - 28 || y >= app.hud_height || x >= app.width)
        return CONTROL_NONE;
    const unsigned column = x / (app.width / CONTROL_RETEST);
    const int control = column >= CONTROL_RETEST ? CONTROL_RETEST : (int)column + 1;
    if (control == CONTROL_MODE && !scene_has_accel())
        return CONTROL_NONE;
    if (control == CONTROL_RESOLUTION && app.animation_count < 2)
        return CONTROL_NONE;
    return control;
}

static void next_animation_size(void)
{
    app.animation_index = (app.animation_index + 1) % app.animation_count;
    if (!app.scene_active)
        return;
    const int rc = select_canvas(true);
    if (rc < 0) {
        aster_app_exit(rc);
        return;
    }
    app.window_started = false;
    app.scene_fps10 = app.scene_draw10 = 0;
    aster_printf("GFX_SCENE RESOLUTION canvas=%ux%u view=%ux%u panel=%ux%u\n",
                 app.width, app.height, app.width, app.height - app.hud_height,
                 app.screen_width, app.screen_height);
}

static void touch(const aster_event_t *event)
{
    const unsigned action = event->u.touch.action;
    const unsigned slot = event->u.touch.slot;
    const int control = control_at(event->u.touch.x, event->u.touch.y);
    if (action == ASTER_TOUCH_DOWN && app.touch_control == CONTROL_NONE) {
        app.touch_slot = slot;
        app.touch_control = control;
    } else if (slot == app.touch_slot && app.touch_control != CONTROL_NONE) {
        if (action == ASTER_TOUCH_UP && control == app.touch_control) {
            if (control == CONTROL_RESOLUTION) {
                next_animation_size();
            } else {
                if (control == CONTROL_LOAD)
                    app.load = (app.load + 1) % (sizeof(loads) / sizeof(loads[0]));
                else if (control == CONTROL_MODE)
                    app.software_only = !app.software_only;
                reset_test();
            }
        }
        if (action == ASTER_TOUCH_UP || (action == ASTER_TOUCH_MOVE && control != app.touch_control))
            app.touch_control = CONTROL_NONE;
    }
}

ASTER_APP_EXPORT int aster_app_init(void)
{
    aster_display_info_t display = {.size = sizeof(display), .version = 1};
    int rc = aster_display_get_info(0, &display, sizeof(display));
    if (rc < 0)
        return rc;
    app.screen_width = display.app_width ? display.app_width : display.width;
    app.screen_height = display.app_height ? display.app_height : display.height;
    const unsigned initial_hud = hud_height(app.screen_width, app.screen_height);
    if (app.screen_width < MIN_VIEW_WIDTH || app.screen_height < initial_hud + MIN_VIEW_HEIGHT ||
        app.screen_width > MAX_VIEW_EXTENT || app.screen_height > MAX_VIEW_EXTENT)
        return ASTER_ENOTSUP;

    prepare_animation_sizes();
    rc = select_canvas(false);
    if (rc < 0)
        return rc;
    uint16_t *pixels;
    rc = acquire_frame(&pixels);
    if (rc < 0) {
        aster_surface_destroy(app.surface);
        app.surface = ASTER_HANDLE_INVALID;
        return rc;
    }
    scene_init(app.width, app.height - app.hud_height);
    check_native_output(pixels + app.width * app.hud_height);
    reset_test();
    aster_printf("GFX_BENCH START size=%ux%u hud=%u\n", app.width, app.height - app.hud_height,
                 app.hud_height);
    return aster_app_set_framerate(60);
}

ASTER_APP_EXPORT void aster_app_resume(void)
{
    app.touch_control = CONTROL_NONE;
    app.window_started = false;
    app.scene_fps10 = app.scene_draw10 = 0;
}

static SceneStats benchmark_batch(uint16_t *pixels, unsigned side)
{
    SceneStats last;
    unsigned completed = 0;
    const bool warm = app.warmup < BENCH_WARMUP;
    const uint32_t start = aster_time_now_ms();
    uint32_t elapsed;
    do {
        const unsigned index = app.warmup + app.bench_frames + completed;
        last = scene_render(pixels, side, index * 17u, app.software_only, false);
        completed++;
        elapsed = aster_time_now_ms() - start;
        if (warm) {
            if (app.warmup + completed >= BENCH_WARMUP)
                break;
        } else {
            app.bench_paths |= last.paths;
            if (app.bench_ms + elapsed >= BENCH_DURATION_MS ||
                app.bench_frames + completed >= BENCH_MAX_FRAMES)
                break;
        }
    } while (elapsed < BENCH_BATCH_MS && completed < BENCH_BATCH_LIMIT);

    if (warm) {
        app.warmup += completed;
    } else {
        app.bench_ms += elapsed;
        app.bench_frames += completed;
    }
    return last;
}

static void begin_scene(uint32_t now, SceneStats stats)
{
    app.scene_active = true;
    app.scene_start = now;
    app.window_started = false;
    aster_printf("GFX_BENCH RESULT fps10=%u frames=%u render_ms=%u vertices=%u faces=%u size=%ux%u path=%s\n",
                 fps_tenths(app.bench_frames, app.bench_ms), app.bench_frames, app.bench_ms,
                 stats.vertices, stats.mesh_faces,
                 app.width, app.height - app.hud_height, path_name(app.bench_paths));
    const int rc = select_canvas(true);
    if (rc < 0) {
        aster_app_exit(rc);
        return;
    }
    const unsigned output_height = app.screen_height -
        app.hud_height * app.screen_height / app.height;
    aster_printf("GFX_SCENE START workshop render=%ux%u output=%ux%u\n",
                 app.width, app.height - app.hud_height, app.screen_width, output_height);
}

static void measure_scene(uint32_t now, uint32_t render_ms, SceneStats stats)
{
    if (!app.window_started) {
        app.window_start = now;
        app.scene_frames = app.scene_ms = 0;
        app.window_started = true;
        return;
    }
    app.scene_frames++;
    app.scene_ms += render_ms;
    const uint32_t elapsed = now - app.window_start;
    if (elapsed >= 1000) {
        app.scene_fps10 = fps_tenths(app.scene_frames, elapsed);
        app.scene_draw10 = (app.scene_ms * 10 + app.scene_frames / 2) / app.scene_frames;
        aster_printf("GFX_SCENE fps10=%u render10_ms=%u vertices=%u faces=%u/%u path=%s\n",
                     app.scene_fps10, app.scene_draw10, stats.vertices, stats.submitted_faces,
                     stats.mesh_faces, path_name(stats.paths));
        app.window_start = now;
        app.scene_frames = app.scene_ms = 0;
    }
}

ASTER_APP_EXPORT void aster_app_event(const aster_event_t *event)
{
    if (event->type == ASTER_EVENT_TOUCH) {
        touch(event);
        return;
    }
    if (event->type != ASTER_EVENT_FRAME)
        return;

    uint16_t *pixels;
    if (acquire_frame(&pixels) < 0)
        return;
    uint16_t *scene = pixels + app.width * app.hud_height;
    const unsigned side = loads[app.load];
    const uint32_t start = aster_time_now_ms();
    const SceneStats stats = app.scene_active
        ? scene_render(scene, side, start - app.scene_start, app.software_only, true)
        : benchmark_batch(scene, side);
    const uint32_t render_ms = aster_time_now_ms() - start;
    draw_hud(pixels, stats);
    if (aster_surface_present(app.surface) < 0)
        return;

    const uint32_t now = aster_time_now_ms();
    if (app.scene_active) {
        measure_scene(now, render_ms, stats);
    } else if (app.bench_ms >= BENCH_DURATION_MS || app.bench_frames >= BENCH_MAX_FRAMES) {
        begin_scene(now, stats);
    }
}

ASTER_APP_EXPORT void aster_app_destroy(void)
{
    if (app.surface != ASTER_HANDLE_INVALID)
        aster_surface_destroy(app.surface);
    app.surface = ASTER_HANDLE_INVALID;
}
