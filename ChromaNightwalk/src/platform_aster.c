/* ChromaNightwalk - Aster SDK backend. */
#include <aster_imports.h>
#include <aster_gfx_engine.h>
#include <aster/img.h>

#include <string.h>

#include "app.h"
#include "platform.h"
#ifdef CN_VERIFY_CAPTURE
#include "game.h"
#endif

static aster_handle_t g_surface;
static uint16_t *g_fb;
static int g_w, g_h, g_pitch_bytes;

#ifndef CN_VERIFY_CAPTURE
static const char *const k_slot_paths[2] = {
    "/data/save_a.bin",
    "/data/save_b.bin",
};
#endif

/* --- sound cues and music -------------------------------------------------
 * The device mixes at most four loaded effects, so cues are loaded on demand
 * and the least recently used one is dropped. */
enum { CN_EFFECT_SLOTS = 4 };

typedef struct {
    int cue;                 /* -1 when free */
    uint32_t handle;
    uint32_t last_use;
} CnEffectSlot;

static CnEffectSlot g_effects[CN_EFFECT_SLOTS];
static uint32_t g_effect_clock;
static int g_music_track = -1;

static const char *const k_music_paths[] = {
    "audio/title.mp3",
    "audio/hub.mp3",
    "audio/district1.mp3",
    "audio/district2.mp3",
    "audio/district3.mp3",
    "audio/district4.mp3",
    "audio/district5.mp3",
    "audio/boss.mp3",
    "audio/ending.mp3",
};

static const char *const k_cue_paths[] = {
    "audio/sfx_select.wav",
    "audio/sfx_move.wav",
    "audio/sfx_shoot.wav",
    "audio/sfx_hit.wav",
    "audio/sfx_break.wav",
    "audio/sfx_dash.wav",
    "audio/sfx_pickup.wav",
    "audio/sfx_error.wav",
    "audio/sfx_door.wav",
    "audio/sfx_explode.wav",
    "audio/sfx_skill.wav",
    "audio/sfx_victory.wav",
    "audio/sfx_defeat.wav",
};

#define CN_CUE_COUNT ((int)(sizeof(k_cue_paths) / sizeof(k_cue_paths[0])))
#define CN_MUSIC_COUNT ((int)(sizeof(k_music_paths) / sizeof(k_music_paths[0])))

uint16_t *cn_pl_framebuffer(int *w, int *h, int *pitch_bytes)
{
    aster_surface_buffer_t buf = { .size = sizeof(buf), .version = 1 };
    if (aster_surface_acquire(g_surface, &buf, sizeof(buf)) != ASTER_OK || !buf.ptr)
        return NULL;
    g_fb = (uint16_t *)buf.ptr;
    g_w = (int)buf.width;
    g_h = (int)buf.height;
    g_pitch_bytes = (int)buf.pitch;
    if (w)
        *w = g_w;
    if (h)
        *h = g_h;
    if (pitch_bytes)
        *pitch_bytes = g_pitch_bytes;
    return g_fb;
}

void cn_pl_present(void)
{
    aster_surface_present(g_surface);
}

uint32_t cn_pl_now_ms(void)
{
#ifdef CN_VERIFY_CAPTURE
    return cn_now;
#else
    return aster_time_now_ms();
#endif
}

int cn_pl_debug_scene(void)
{
    return -1;
}

int cn_pl_debug_district(void)
{
    return -1;
}

uint32_t cn_pl_debug_seed(void)
{
    return 0;
}

static void asset_path(const char *relative, char *out, size_t cap)
{
    size_t i = 0;
    const char *prefix = "/assets/res/";
    while (*prefix && i + 1 < cap)
        out[i++] = *prefix++;
    while (*relative && i + 1 < cap)
        out[i++] = *relative++;
    out[i] = 0;
}

int32_t cn_pl_asset_size(const char *relative)
{
    char path[192];
    aster_stat_t st = { .size = sizeof(st), .version = 1 };
    asset_path(relative, path, sizeof(path));
    if (aster_fs_stat(path, (uint32_t)strlen(path), &st, sizeof(st)) != ASTER_OK)
        return -1;
    return (int32_t)st.filesize;
}

int32_t cn_pl_asset_read(const char *relative, size_t offset, void *dst, size_t capacity)
{
    char path[192];
    asset_path(relative, path, sizeof(path));
    aster_handle_t file = 0;
    if (aster_fs_open(path, (uint32_t)strlen(path), ASTER_FS_O_RDONLY, &file) != ASTER_OK)
        return -1;
    if (offset && aster_fs_seek(file, (int32_t)offset, ASTER_FS_SEEK_SET) != ASTER_OK) {
        aster_fs_close(file);
        return -1;
    }
    size_t done = 0;
    while (done < capacity) {
        int32_t got = aster_fs_read(file, (uint8_t *)dst + done, (uint32_t)(capacity - done));
        if (got <= 0)
            break;
        done += (size_t)got;
    }
    aster_fs_close(file);
    return (int32_t)done;
}

bool cn_pl_image_decode(const char *relative, uint16_t *dst, int cap_w, int cap_h,
                        int *out_w, int *out_h)
{
    if (!relative || !dst || !out_w || !out_h || cap_w <= 0 || cap_h <= 0 ||
        (uint64_t)cap_w * cap_h * 2u > UINT32_MAX)
        return false;

    char path[192];
    asset_path(relative, path, sizeof(path));
    aster_img_render_args_t args = {
        .size = sizeof(args), .version = 1,
        .dst_off = (uint32_t)(uintptr_t)dst,
        .dst_span = (uint32_t)cap_w * (uint32_t)cap_h * 2u,
        .cap_w = (uint32_t)cap_w, .cap_h = (uint32_t)cap_h,
    };
    int32_t rc = aster_img_render(path, (uint32_t)strlen(path), &args, sizeof(args));
    if (rc != ASTER_OK || !args.out_w || !args.out_h)
        return false;
    *out_w = (int)args.out_w;
    *out_h = (int)args.out_h;
    return true;
}

#ifdef CN_VERIFY_CAPTURE
static aster_handle_t g_capture_file;

bool cn_pl_capture_open(void)
{
    static const char path[] = "/sd/verify.ppm";
    return aster_fs_open(path, sizeof(path) - 1,
                         ASTER_FS_O_WRONLY | ASTER_FS_O_CREAT | ASTER_FS_O_TRUNC,
                         &g_capture_file) == ASTER_OK;
}

bool cn_pl_capture_write(const void *src, size_t size)
{
    const uint8_t *bytes = src;
    while (size) {
        int32_t wrote = aster_fs_write(g_capture_file, bytes, (uint32_t)size);
        if (wrote <= 0)
            return false;
        bytes += (size_t)wrote;
        size -= (size_t)wrote;
    }
    return true;
}

bool cn_pl_capture_close(void)
{
    return aster_fs_close(g_capture_file) == ASTER_OK;
}
#endif

size_t cn_pl_slot_read(int slot, void *dst, size_t capacity)
{
#ifdef CN_VERIFY_CAPTURE
    /* Use a fresh profile on every capture run. */
    (void)slot;
    (void)dst;
    (void)capacity;
    return 0;
#else
    if (slot < 0 || slot > 1)
        return 0;
    const char *path = k_slot_paths[slot];
    aster_handle_t file = 0;
    if (aster_fs_open(path, (uint32_t)strlen(path), ASTER_FS_O_RDONLY, &file) != ASTER_OK)
        return 0;
    size_t done = 0;
    while (done < capacity) {
        int32_t got = aster_fs_read(file, (uint8_t *)dst + done, (uint32_t)(capacity - done));
        if (got <= 0)
            break;
        done += (size_t)got;
    }
    aster_fs_close(file);
    return done;
#endif
}

bool cn_pl_slot_write(int slot, const void *src, size_t size)
{
#ifdef CN_VERIFY_CAPTURE
    (void)slot;
    (void)src;
    (void)size;
    return true; /* Keep in-memory progress without modifying real saves. */
#else
    if (slot < 0 || slot > 1)
        return false;
    const char *path = k_slot_paths[slot];
    aster_handle_t file = 0;
    if (aster_fs_open(path, (uint32_t)strlen(path),
                      ASTER_FS_O_WRONLY | ASTER_FS_O_CREAT | ASTER_FS_O_TRUNC,
                      &file) != ASTER_OK)
        return false;
    size_t done = 0;
    while (done < size) {
        int32_t put = aster_fs_write(file, (const uint8_t *)src + done, (uint32_t)(size - done));
        if (put <= 0)
            break;
        done += (size_t)put;
    }
    aster_fs_close(file);
    return done == size;
#endif
}

void cn_pl_sfx(int cue)
{
    if (cue < 0 || cue >= CN_CUE_COUNT)
        return;
    uint32_t now = ++g_effect_clock;
    int chosen = -1;
    for (int i = 0; i < CN_EFFECT_SLOTS; ++i) {
        if (g_effects[i].cue == cue) {
            chosen = i;
            break;
        }
    }
    if (chosen < 0) {
        for (int i = 0; i < CN_EFFECT_SLOTS; ++i) {
            if (g_effects[i].cue < 0) {
                chosen = i;
                break;
            }
        }
    }
    if (chosen < 0) {
        uint32_t oldest = UINT32_MAX;
        for (int i = 0; i < CN_EFFECT_SLOTS; ++i) {
            if (g_effects[i].last_use < oldest) {
                oldest = g_effects[i].last_use;
                chosen = i;
            }
        }
        if (g_effects[chosen].handle)
            aster_audio_effect_unload(g_effects[chosen].handle);
        g_effects[chosen].handle = 0;
        g_effects[chosen].cue = -1;
    }
    if (g_effects[chosen].cue != cue) {
        char path[192];
        asset_path(k_cue_paths[cue], path, sizeof(path));
        int32_t handle = aster_audio_effect_load(path, (uint32_t)strlen(path));
        if (handle <= 0)
            return;
        g_effects[chosen].handle = (uint32_t)handle;
        g_effects[chosen].cue = cue;
    }
    g_effects[chosen].last_use = now;
    aster_audio_effect_play(g_effects[chosen].handle);
}

void cn_pl_music(int track)
{
    if (track == g_music_track)
        return;
    if (track < 0 || track >= CN_MUSIC_COUNT) {
        aster_audio_stop();
        g_music_track = -1;
        return;
    }
    char path[192];
    asset_path(k_music_paths[track], path, sizeof(path));
    if (aster_audio_start_file(path, (uint32_t)strlen(path)) == ASTER_OK)
        g_music_track = track;
}

void cn_pl_log_raw(const char *message)
{
    /* The console does not terminate app log lines on its own. */
    aster_logf(ASTER_LOG_INFO, "%s\n", message);
}

void cn_pl_exit(int code)
{
    aster_app_exit(code);
}

/* --- device lifecycle ---------------------------------------------------- */

static void release_all(void)
{
    for (int i = 0; i < CN_EFFECT_SLOTS; ++i) {
        if (g_effects[i].handle)
            aster_audio_effect_unload(g_effects[i].handle);
        g_effects[i].handle = 0;
        g_effects[i].cue = -1;
    }
    if (g_surface != ASTER_HANDLE_INVALID) {
        aster_surface_destroy(g_surface);
        g_surface = ASTER_HANDLE_INVALID;
    }
}

ASTER_APP_EXPORT int aster_app_init(void)
{
    aster_display_info_t info = { .size = sizeof(info), .version = 1 };
    int32_t rc = aster_display_get_info(0, &info, sizeof(info));
    if (rc < 0)
        return rc;

    aster_surface_desc_t desc = {
        .size = sizeof(desc), .version = 1,
        .width = info.app_width, .height = info.app_height,
        .format = ASTER_PIXEL_RGB565, .flags = 0,
    };
    rc = aster_surface_create(&desc, sizeof(desc), &g_surface);
    if (rc < 0)
        return rc;

    for (int i = 0; i < CN_EFFECT_SLOTS; ++i) {
        g_effects[i].cue = -1;
        g_effects[i].handle = 0;
        g_effects[i].last_use = 0;
    }

    rc = cn_app_init();
    if (rc < 0) {
        release_all();
        return rc;
    }
    rc = aster_app_set_framerate(30);
    if (rc < 0) {
        release_all();
        return rc;
    }
    aster_printf("chromanightwalk ready %ux%u", info.app_width, info.app_height);
    return ASTER_OK;
}

ASTER_APP_EXPORT void aster_app_event(const aster_event_t *ev)
{
    if (!ev)
        return;
    switch (ev->type) {
    case ASTER_EVENT_FRAME:
#ifdef CN_VERIFY_CAPTURE
        cn_app_frame(0); /* The game owns the clock in this mode. */
#else
        cn_app_frame(aster_time_now_ms());
#endif
        break;
#ifndef CN_VERIFY_CAPTURE
    case ASTER_EVENT_TOUCH: {
        CnTouch phase;
        switch (ev->u.touch.action) {
        case ASTER_TOUCH_DOWN:
            phase = CN_TOUCH_DOWN;
            break;
        case ASTER_TOUCH_MOVE:
            phase = CN_TOUCH_MOVE;
            break;
        default:
            phase = CN_TOUCH_UP;
            break;
        }
        cn_app_touch(phase, (int)ev->u.touch.slot, (int)ev->u.touch.x, (int)ev->u.touch.y,
                     aster_time_now_ms());
        break;
    }
#endif
    case ASTER_EVENT_KEY:
        if (ev->u.key.pressed && ev->u.key.code == 1)
            cn_pl_exit(0);
        break;
    default:
        break;
    }
}

ASTER_APP_EXPORT void aster_app_pause(void) { cn_app_pause(); }
ASTER_APP_EXPORT void aster_app_resume(void) { cn_app_resume(); }
ASTER_APP_EXPORT void aster_app_stop(void) { release_all(); }
ASTER_APP_EXPORT void aster_app_destroy(void) { release_all(); }
