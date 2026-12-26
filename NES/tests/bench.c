/* Fixed-frame display benchmark. Generate PCM, but do not pace on an audio sink. */
#include <aster_imports.h>
#include "../src/nes.h"

enum { FRAMES = 240 };
static nes_t nes;
static uint8_t rom[NES_DEMO_SIZE];
static aster_handle_t surface;
static uint32_t start, frame, core_ms, present_ms;

ASTER_APP_EXPORT int aster_app_init(void)
{
    nes_demo(rom);
    if (nes_load(&nes, rom, sizeof rom)) return ASTER_ECORRUPT;
    int rc = aster_app_set_framerate(60);
    if (rc < 0) return rc;
    aster_surface_desc_t desc = {
        .size = sizeof desc, .version = 1, .width = 480, .height = 480,
        .format = ASTER_PIXEL_RGB565
    };
    rc = aster_surface_create(&desc, sizeof desc, &surface);
    if (rc < 0) return rc;
    /* Start with a black border, then flush only the 256 x 240 viewport. */
    aster_gfx_cmd_t clear = { .w = {ASTER_GFX_CLEAR, 0} };
    rc = aster_gfx_exec(surface, &clear, 1, NULL, 0, 0, 0, 480, 480);
    if (rc < 0) return rc;
    aster_printf("nes start frames=%u rgb565=256x240 target_fps=60\n", FRAMES);
    start = aster_time_now_ms();
    return ASTER_OK;
}

ASTER_APP_EXPORT void aster_app_event(const aster_event_t *event)
{
    if (event->type != ASTER_EVENT_FRAME || frame >= FRAMES) return;
    uint32_t begin = aster_time_now_ms();
    int rc = nes_frame(&nes, 0);
    uint32_t ready = aster_time_now_ms();
    if (!rc) rc = aster_surface_flush(surface, nes.pixels, 112, 120, 256, 240, 256);
    if (rc < 0) {
        aster_errfmt("nes FAIL frame=%u pc=%04x rc=%d\n", frame, nes.pc, rc);
        aster_app_exit(ASTER_EIO);
        return;
    }
    uint32_t end = aster_time_now_ms();
    core_ms += ready - begin;
    present_ms += end - ready;
    ++frame;
    if (frame % 60) return;
    uint32_t elapsed = end - start;
    uint32_t fps = elapsed ? (frame * 100000 + elapsed / 2) / elapsed : 0;
    uint32_t hash = frame == FRAMES ? nes_hash(&nes) : 0;
    int pass = hash == 0xe708183bu;
    aster_printf("nes %s frames=%u core_ms=%u present_ms=%u elapsed_ms=%u fps=%u.%02u hash=%08x\n",
                 frame < FRAMES ? "batch" : pass ? "PASS" : "FAIL", frame,
                 core_ms, present_ms, elapsed, fps / 100, fps % 100, hash);
    if (frame == FRAMES) aster_app_exit(pass ? ASTER_OK : ASTER_ECORRUPT);
}

ASTER_APP_EXPORT void aster_app_destroy(void)
{
    if (surface) aster_surface_destroy(surface);
    surface = 0;
}
