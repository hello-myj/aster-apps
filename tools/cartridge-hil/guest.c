/* SPDX-License-Identifier: GPL-3.0-or-later
 * Private test harness. The normal app processes key events, advances the
 * emulator, paints its surface and owns all resources through destruction. */
#include <aster_imports.h>
#include "reference.h"

static unsigned started, frames, presents, core_ms, present_ms, checks, check_ms;
static unsigned play_ms;
static int status, running, draining, finished;

static int count_present(int rc, unsigned start)
{
    if (running) {
        present_ms += aster_time_now_ms() - start;
        if (rc >= 0) ++presents;
    }
    if (rc < 0) status = rc;
    return rc;
}

static int timed_flush(aster_handle_t s, const void *src, unsigned x, unsigned y,
                       unsigned w, unsigned h, unsigned pitch)
{
    unsigned start = aster_time_now_ms();
    return count_present(aster_surface_flush(s, src, x, y, w, h, pitch), start);
}

#include "shell.h"
static const unsigned codes[] = {44, 45, 57, 28, 103, 108, 105, 106};

/* Zero-based frames, as in NES/tests/cartridge.c. */
static unsigned held(unsigned f)
{
    if (f >= 120 && f < 130) return NES_START;
    if (f >= 210 && f < 290) return NES_UP;
    if (f >= 290 && f < 330) return NES_RIGHT;
    if (f >= 330 && f < 425) return NES_UP | (f % 18 < 6 ? NES_A : 0);
    if (f >= 450 && f < 530) return NES_B;
    if (f >= 540 && f < 548) return NES_SELECT;
    return 0;
}

static int timed_frame(nes_t *n, uint8_t buttons)
{
    unsigned start = aster_time_now_ms();
    int rc = nes_frame(n, buttons);
    core_ms += aster_time_now_ms() - start;
    if (rc) status = rc;
    else ++frames;
    return rc;
}

static int timed_paint(aster_handle_t s, const shell_t *ui, const nes_t *n)
{
    unsigned start = aster_time_now_ms();
    return count_present(nes_paint(s, ui, n), start);
}
#define nes_frame timed_frame
#define nes_paint timed_paint

/* Interpose only on this translation unit. Preserve real pause/stop/destroy. */
#define aster_app_init guest_init
#define aster_app_event guest_event
#define aster_app_exit(rc) do { if (!status) status = (rc); } while (0)
#define aster_surface_flush timed_flush
#include "main.c"
#undef aster_surface_flush
#undef aster_app_exit
#undef aster_app_event
#undef aster_app_init

static void report(const char *kind, unsigned wall)
{
    aster_printf("hil nes %s frames=%u core_ms=%u present_ms=%u wall_ms=%u "
                 "presents=%u checks=%u check_ms=%u rc=%d\n",
                 kind, frames, core_ms, present_ms, wall, presents, checks, check_ms, status);
}

ASTER_APP_EXPORT int aster_app_init(void)
{
    status = guest_init();
    if (!status) {
        const char asset[] = "/assets/cart.nes";
        open_path(asset, sizeof asset - 1);
        if (ui.page != LOADING) status = ASTER_EIO;
    }
    if (status) report("error", 0);
    return status;
}

static void replay(const aster_event_t *event)
{
    unsigned mask = held(frames % 600);
    unsigned changed = mask ^ keys;
    if (!changed) return;
    aster_event_t key_event = {.size = sizeof key_event, .version = 1, .type = ASTER_EVENT_KEY,
                               .timestamp_ms = event->timestamp_ms};
    for (unsigned i = 0; i < sizeof codes / sizeof codes[0]; ++i) {
        if (!(changed & (1u << i))) continue;
        key_event.u.key.code = codes[i];
        key_event.u.key.pressed = (mask >> i) & 1;
        guest_event(&key_event);
    }
    if (keys != mask) status = ASTER_EABI;
}

static void verify_frame(void)
{
#ifdef HIL_SOAK_INTERVAL
    /* Ordered, one-based checkpoints from the uninterrupted baseline run. */
    if (checks >= sizeof hourly / sizeof hourly[0] || frames < hourly[checks].frame) return;
    unsigned start = aster_time_now_ms();
    unsigned hash = nes_hash(&nes);
    if (frames != hourly[checks].frame || hash != hourly[checks].hash ||
        nes.cycles != hourly[checks].cycles) status = ASTER_ECORRUPT;
    check_ms += aster_time_now_ms() - start;
    ++checks;
#else
    if (frames > 600) return;
    /* No serial output during quiet playback. Check the last comparable
     * frame only; independent verify builds check the full input trace. */
    int checkpoint = frames == 600 || frames == HIL_FRAMES ||
                     (!HIL_QUIET && (frames == 120 || frames == 301 || frames == 512));
    if (!HIL_VERIFY && !checkpoint) return;
    unsigned start = aster_time_now_ms();
    unsigned hash = nes_hash(&nes);
    check_ms += aster_time_now_ms() - start;
    ++checks;
    if (hash != expected[frames - 1]) status = ASTER_ECORRUPT;
    if ((checkpoint && !HIL_QUIET) || status)
        aster_printf("hil nes check frames=%u hash=%08x expected=%08x rc=%d\n",
                     frames, hash, expected[frames - 1], status);
#endif
}

/* The final write can be short or busy just like a mid-game write. Keep
 * retrying on later callbacks without running the core or repainting. */
static int drain_audio(void)
{
    if (!stream) return ASTER_EIO;
    if (pending) return ASTER_EAGAIN;
    if (!draining) {
        int rc = aster_pcm_finish(stream);
        if (rc) return rc;
        draining = 1;
    }
    aster_pcm_status_t pcm;
    int rc = aster_pcm_status(stream, &pcm);
    if (rc) return rc;
    if (pcm.last_error) return pcm.last_error;
    if (pcm.state != ASTER_PCM_DRAINED) return ASTER_EAGAIN;
    return pcm.accepted_frames == frames * NES_SAMPLES &&
           pcm.consumed_frames == pcm.accepted_frames && !pcm.queued_frames ? 0 : ASTER_EIO;
}

static void complete(void)
{
    if (!status) {
        status = drain_audio();
        if (status == ASTER_EAGAIN) {
            if (aster_time_now_ms() - started - play_ms < 2000) {
                status = 0;
                return;
            }
            status = ASTER_ETIMEDOUT;
        }
    }
    finished = 1;
    report(status ? "error" : "done", play_ms);
    aster_app_exit(status);
}

#ifdef HIL_SOAK_INTERVAL
#define REPORT_MODE "soak"
#define REPORT_INTERVAL HIL_SOAK_INTERVAL
#else
#define REPORT_MODE (HIL_VERIFY ? "verify" : HIL_QUIET ? "quiet" : "timing")
#define REPORT_INTERVAL 60
#endif

ASTER_APP_EXPORT void aster_app_event(const aster_event_t *event)
{
    if (event->type != ASTER_EVENT_FRAME || finished) return;
    if (frames == HIL_FRAMES) {
        if (pending) sound_write();
        complete();
        return;
    }
    if (ui.page == LOADING) {
        guest_event(event);
        if (ui.page == FAULT && !status) status = ASTER_ECORRUPT;
        if (!status) return;
    }
    if (!running && !status) {
        unsigned pcm = stream != 0;
        aster_printf("hil nes start mode=%s target=%u pcm=%u\n",
                     REPORT_MODE, HIL_FRAMES, pcm);
        running = 1;
        started = aster_time_now_ms();
    }
    unsigned before = frames;
    if (!status) replay(event);
    if (!status) guest_event(event);
    unsigned wall = running ? aster_time_now_ms() - started : 0;
    if (!status && before == frames) return; /* PCM backpressure, same input next tick. */
    if (!status) verify_frame();
    if (status || frames == HIL_FRAMES) {
        play_ms = wall;
        complete();
    } else if (!HIL_QUIET && !(frames % REPORT_INTERVAL)) report("sample", wall);
}
