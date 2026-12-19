/* SPDX-License-Identifier: GPL-3.0-or-later */

#include <stdbool.h>

#include <aster_gfx_engine.h>
#include <aster_imports.h>

#include "controls.h"
#include "zh_ui.h"

#ifndef FREEDOOM_REGION_FLUSH
#define FREEDOOM_REGION_FLUSH 0
#endif

extern void doomgeneric_Begin(int argc, char **argv);
extern int doomgeneric_BootPhase(void);
extern int doomgeneric_BootStep(void);
extern void doomgeneric_Tick(void);
extern void freedoom_sfx_stop_all(void);
extern void freedoom_music_suspend(bool suspended);
extern void freedoom_music_shutdown(void);
extern int freedoom_control_context(void);
extern uint32_t *DG_ScreenBuffer;
extern int gamestate, gameepisode, gamemap, gametic, menuactive, precache;
extern uint32_t omf_heap_used(void);

enum {
    WIDTH = 320, GAME_HEIGHT = 200, PAGE_HEIGHT = 320,
    SURFACE_WIDTH = FREEDOOM_REGION_FLUSH ? WIDTH * 3 / 2 : WIDTH,
    SURFACE_HEIGHT = FREEDOOM_REGION_FLUSH ? PAGE_HEIGHT * 3 / 2 : PAGE_HEIGHT,
    SURFACE_GAME_HEIGHT = FREEDOOM_REGION_FLUSH ? GAME_HEIGHT * 3 / 2 : GAME_HEIGHT,
};

static const uint16_t background = ASTER_RGB565(16, 22, 27);
static const uint16_t ink = ASTER_RGB565(236, 243, 232);

static aster_handle_t surface = ASTER_HANDLE_INVALID;
static uint16_t *canvas;
static bool booting, loaded, pending_frame;
static int last_boot_phase;
static uint32_t clock_origin, clock_floor, paused_at;
static uint32_t sample_start, sample_frames, sample_work, sample_present;
static uint32_t conversion_ms, sample_conversion, sample_controls;
static int sample_gametic, sample_episode, sample_map;

#if FREEDOOM_REGION_FLUSH
static uint16_t control_pixels[WIDTH * (PAGE_HEIGHT - GAME_HEIGHT)];

static void expand_group(uint32_t *out, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    // Exact nearest-neighbor 3:2 expansion used by Aster's SCALE_FIT.
    out[0] = a | (a << 16);
    out[1] = b | (c << 16);
    out[2] = c | (d << 16);
}

static void expand_row(uint16_t *out, const void *input, const uint16_t *palette)
{
    uint32_t *words = (uint32_t *)out;
    if (palette) {
        const uint8_t *pixels = input;
        for (unsigned x = 0; x < WIDTH; x += 4, words += 3) {
            expand_group(words, palette[pixels[x]], palette[pixels[x + 1]],
                         palette[pixels[x + 2]], palette[pixels[x + 3]]);
        }
    } else {
        const uint16_t *pixels = input;
        for (unsigned x = 0; x < WIDTH; x += 4, words += 3)
            expand_group(words, pixels[x], pixels[x + 1], pixels[x + 2], pixels[x + 3]);
    }
}

static void expand_section(uint16_t *out, const void *pixels, unsigned rows, const uint16_t *palette)
{
    const unsigned source_pitch = WIDTH * (palette ? 1 : sizeof(uint16_t));
    const uint8_t *in = pixels;
    for (unsigned y = 0; y < rows; y += 2) {
        expand_row(out, in, palette);
        memcpy(out + SURFACE_WIDTH, out, SURFACE_WIDTH * sizeof(*out));
        expand_row(out + 2 * SURFACE_WIDTH, in + source_pitch, palette);
        out += 3 * SURFACE_WIDTH;
        in += 2 * source_pitch;
    }
}
#endif

void DG_Init(void) {}

void DG_SetWindowTitle(const char *title)
{
    (void)title;
}

uint32_t DG_GetTicksMs(void)
{
    const uint32_t wall_time = aster_time_now_ms() - clock_origin;
    return (int32_t)(wall_time - clock_floor) >= 0 ? wall_time : clock_floor;
}

void DG_SleepMs(uint32_t ms)
{
    // Aster owns the actual frame wait. Advance Doom's short internal wait
    // without spinning inside an Aster frame callback.
    clock_floor = DG_GetTicksMs() + ms;
}

void DG_DrawFrame(void)
{
    if (canvas && DG_ScreenBuffer) {
        const uint32_t started = aster_time_now_ms();
#if FREEDOOM_REGION_FLUSH
        expand_section(canvas, DG_ScreenBuffer, GAME_HEIGHT, NULL);
#else
        memcpy(canvas, DG_ScreenBuffer, WIDTH * GAME_HEIGHT * sizeof(*canvas));
#endif
        pending_frame = true;
        conversion_ms += aster_time_now_ms() - started;
    }
}

void DG_DrawIndexedFrame(const uint8_t *indices, const uint16_t *palette)
{
    if (!canvas)
        return;
    const uint32_t started = aster_time_now_ms();
#if FREEDOOM_REGION_FLUSH
    expand_section(canvas, indices, GAME_HEIGHT, palette);
#else
    for (unsigned i = 0; i < WIDTH * GAME_HEIGHT; ++i)
        canvas[i] = palette[indices[i]];
#endif
    pending_frame = true;
    conversion_ms += aster_time_now_ms() - started;
}

static void forward_touch(const aster_event_t *event)
{
    int x = event->u.touch.x < SURFACE_WIDTH ? event->u.touch.x : SURFACE_WIDTH - 1;
    int y = event->u.touch.y < SURFACE_HEIGHT ? event->u.touch.y : SURFACE_HEIGHT - 1;
#if FREEDOOM_REGION_FLUSH
    x = x * 2 / 3;
    y = y * 2 / 3;
#endif
    freedoom_controls_touch(event->u.touch.slot, x, y, event->u.touch.action);
}

static int begin_game(void)
{
    // Keep the arguments alive for the DoomGeneric instance.
    static char *args[] = {
        "freedoom", "-iwad", "/data/freedoom1.wad", "-config", "/data/default.cfg",
        "-gfxmode", "rgb565", "-mb", "8", NULL,
    };
    aster_stat_t stat = {.size = sizeof(stat), .version = 1};
    const char private_path[] = "/data/freedoom1.wad";
    const char shared_path[] = "/sd/freedoom1.wad";
    static char installed_path[] = "/assets/freedoom1.wad";
    args[2] = "/data/freedoom1.wad";
    int rc = aster_fs_stat(private_path, sizeof(private_path) - 1, &stat, sizeof(stat));
    if (rc == ASTER_ENOENT)
        rc = aster_fs_stat(shared_path, sizeof(shared_path) - 1, &stat, sizeof(stat));
    /* Keep local overrides. The Store installs the IWAD with this app's assets. */
    if (rc == ASTER_ENOENT) {
        args[2] = installed_path;
        rc = aster_fs_stat(installed_path, sizeof(installed_path) - 1, &stat, sizeof(stat));
    }
    if (rc < 0 || (stat.mode & ASTER_STAT_DIR) || stat.filesize < 12) {
        aster_errfmt("FREEDOOM_WAD unavailable rc=%d\n", rc);
        return rc < 0 ? rc : ASTER_ECORRUPT;
    }
    aster_printf("FREEDOOM_BOOT wad_bytes=%u mode=%s\n", (uint32_t)stat.filesize,
                 FREEDOOM_REGION_FLUSH ? "region" : "palette");
    clock_origin = aster_time_now_ms();
    precache = 0;
    doomgeneric_Begin(sizeof(args) / sizeof(args[0]) - 1, args);
    booting = true;

    aster_gfx_t view;
    aster_gfx_init(&view, canvas, SURFACE_WIDTH, SURFACE_GAME_HEIGHT, SURFACE_WIDTH * sizeof(*canvas));
    aster_gfx_clear(&view, background);
    const char loading[] = "正在载入";
    freedoom_zh_draw_rgb(&view, (SURFACE_WIDTH - freedoom_zh_width(loading)) / 2,
                         (SURFACE_GAME_HEIGHT - FREEDOOM_ZH_HEIGHT) / 2, loading, ink);
    return ASTER_OK;
}

static void boot_step(void)
{
    const int phase = doomgeneric_BootPhase();
    if (phase != last_boot_phase) {
        aster_printf("FREEDOOM_INIT phase=%d\n", phase);
        last_boot_phase = phase;
    }
    loaded = doomgeneric_BootStep() != 0;
    if (loaded)
        aster_printf("FREEDOOM_TITLE_READY state=%d heap_used=%u\n", gamestate, omf_heap_used());
}

static void track_frame(uint32_t before, uint32_t render_end, uint32_t end, uint32_t controls_ms)
{
    if (gamestate != 0) {
        sample_episode = sample_map = 0;
        sample_frames = 0;
        return;
    }
    if (freedoom_control_context() != 1) {
        sample_frames = 0;
        return;
    }
    if (sample_episode != gameepisode || sample_map != gamemap) {
        sample_episode = gameepisode;
        sample_map = gamemap;
        sample_frames = 0;
        aster_printf("FREEDOOM_LEVEL_READY E%dM%d heap_used=%u\n", gameepisode, gamemap, omf_heap_used());
    }
    if (!sample_frames) {
        sample_start = before;
        sample_gametic = gametic;
        sample_work = sample_present = 0;
        sample_conversion = sample_controls = 0;
    }
    ++sample_frames;
    sample_work += render_end - before;
    sample_present += end - render_end;
    sample_conversion += conversion_ms;
    sample_controls += controls_ms;
    if (end - sample_start >= 2000) {
        aster_printf("FREEDOOM_PERF frames=%u elapsed=%u draw_ms=%u present_ms=%u tics=%d heap=%u conv_ms=%u ctrl_ms=%u\n",
                     sample_frames, end - sample_start, sample_work, sample_present,
                     gametic - sample_gametic, omf_heap_used(), sample_conversion, sample_controls);
        sample_frames = 0;
    }
}

ASTER_APP_EXPORT int aster_app_init(void)
{
    const aster_surface_desc_t desc = {
        .size = sizeof(desc), .version = 1, .width = SURFACE_WIDTH, .height = SURFACE_HEIGHT,
        .format = ASTER_PIXEL_RGB565,
        .flags = FREEDOOM_REGION_FLUSH ? 0 : ASTER_SURFACE_F_SCALE_FIT,
    };
    const int rc = aster_surface_create(&desc, sizeof(desc), &surface);
    return rc < 0 ? rc : aster_app_set_framerate(35);
}

ASTER_APP_EXPORT void aster_app_event(const aster_event_t *event)
{
    if (event->type == ASTER_EVENT_TOUCH) {
        forward_touch(event);
        return;
    }
    if (event->type != ASTER_EVENT_FRAME)
        return;

    const uint32_t before = aster_time_now_ms();
    aster_surface_buffer_t buffer = {.size = sizeof(buffer), .version = 1};
    int rc = aster_surface_acquire(surface, &buffer, sizeof(buffer));
    if (rc >= 0 && (!buffer.ptr || buffer.width != SURFACE_WIDTH || buffer.height != SURFACE_HEIGHT ||
                    buffer.pitch != SURFACE_WIDTH * sizeof(*canvas) || buffer.format != ASTER_PIXEL_RGB565))
        rc = ASTER_ENOTSUP;
    if (rc < 0) {
        aster_app_exit(rc);
        return;
    }
    canvas = buffer.ptr;
    pending_frame = false;
    conversion_ms = 0;
    const bool loading_view = !booting;
    freedoom_controls_update(loaded);
    if (loaded)
        doomgeneric_Tick();
    else if (booting)
        boot_step();
    else
        rc = begin_game();

    const uint32_t render_end = aster_time_now_ms();
    uint32_t controls_ms = 0;
    if (rc >= 0) {
#if FREEDOOM_REGION_FLUSH
        if (freedoom_controls_dirty()) {
            uint16_t *const bottom = canvas + SURFACE_WIDTH * SURFACE_GAME_HEIGHT;
            freedoom_controls_draw(control_pixels);
            expand_section(bottom, control_pixels, PAGE_HEIGHT - GAME_HEIGHT, NULL);
            controls_ms = aster_time_now_ms() - render_end;
            rc = aster_surface_flush(surface, bottom, 0, SURFACE_GAME_HEIGHT, SURFACE_WIDTH,
                                     SURFACE_HEIGHT - SURFACE_GAME_HEIGHT, SURFACE_WIDTH);
        }
        if (rc >= 0 && (pending_frame || loading_view))
            rc = aster_surface_flush(surface, canvas, 0, 0, SURFACE_WIDTH, SURFACE_GAME_HEIGHT, SURFACE_WIDTH);
#else
        const bool controls_dirty = freedoom_controls_dirty();
        if (controls_dirty)
            freedoom_controls_draw(canvas + WIDTH * GAME_HEIGHT);
        if (pending_frame || loading_view || controls_dirty) {
            controls_ms = aster_time_now_ms() - render_end;
            rc = aster_surface_present(surface);
        }
#endif
    }
    if (rc >= 0 && pending_frame)
        track_frame(before, render_end, aster_time_now_ms(), controls_ms);
    canvas = NULL;
    if (rc < 0)
        aster_app_exit(rc);
}

ASTER_APP_EXPORT void aster_app_pause(void)
{
    freedoom_controls_reset();
    paused_at = aster_time_now_ms();
    sample_frames = 0;
    freedoom_sfx_stop_all();
    freedoom_music_suspend(true);
}

ASTER_APP_EXPORT void aster_app_resume(void)
{
    if (booting)
        clock_origin += aster_time_now_ms() - paused_at;
    freedoom_music_suspend(false);
}

ASTER_APP_EXPORT void aster_app_destroy(void)
{
    freedoom_sfx_stop_all();
    freedoom_music_shutdown();
    if (surface != ASTER_HANDLE_INVALID) {
        aster_surface_destroy(surface);
        surface = ASTER_HANDLE_INVALID;
    }
}
