/* ChromaNightwalk - desktop host backend.
 *
 * Headless: renders into a memory framebuffer, drives the game core with a
 * fixed timestep, injects touch input from a replay file and writes PPM
 * snapshots. Used for fast iteration; the device build uses platform_aster.c.
 *
 * Usage:
 *   chroma [--frames N] [--replay FILE] [--snapshot PREFIX] [--assets DIR]
 *          [--illus DIR] [--save DIR] [--quiet]
 *          [--scene NAME] [--district N] [--seed S] [--snap-every N]
 *
 * Periodic snapshots are taken after frames N, 2N, ... and numbered from 000.
 * They share the numbering with replay captures if both are enabled.
 *
 * Replay format: one step per line, "time_ms action x y [slot]" with action in
 * down | move | up | tap | capture (slot defaults to 0). Lines starting with #
 * are comments.
 */
#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "illus.h"
#include "platform.h"
#include "scenes.h"

#define HOST_W CN_SCREEN_W
#define HOST_H CN_SCREEN_H

static uint16_t g_framebuffer[HOST_W * HOST_H];
static uint32_t g_now_ms;
static char g_assets_dir[256] = "res";
static char g_illus_dir[256] = "build/host/illus";
static char g_save_dir[256] = "build/host";
static bool g_quiet;
static uint32_t g_present_count;
static int g_debug_scene = -1;
static int g_debug_district = -1;
static uint32_t g_debug_seed;

uint16_t *cn_pl_framebuffer(int *w, int *h, int *pitch_bytes)
{
    if (w)
        *w = HOST_W;
    if (h)
        *h = HOST_H;
    if (pitch_bytes)
        *pitch_bytes = HOST_W * 2;
    return g_framebuffer;
}

void cn_pl_present(void)
{
    ++g_present_count;
}

uint32_t cn_pl_now_ms(void)
{
#ifdef CN_VERIFY_CAPTURE
    return cn_now;
#else
    return g_now_ms;
#endif
}

int cn_pl_debug_scene(void)
{
    return g_debug_scene;
}

int cn_pl_debug_district(void)
{
    return g_debug_district;
}

uint32_t cn_pl_debug_seed(void)
{
    return g_debug_seed;
}

static void host_path(char *out, size_t cap, const char *dir, const char *rel)
{
    snprintf(out, cap, "%s/%s", dir, rel);
}

int32_t cn_pl_asset_size(const char *relative)
{
    char path[512];
    host_path(path, sizeof(path), g_assets_dir, relative);
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fclose(f);
    return (int32_t)size;
}

int32_t cn_pl_asset_read(const char *relative, size_t offset, void *dst, size_t capacity)
{
    char path[512];
    host_path(path, sizeof(path), g_assets_dir, relative);
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    if (offset && fseek(f, (long)offset, SEEK_SET) != 0) {
        fclose(f);
        return -1;
    }
    size_t got = fread(dst, 1, capacity, f);
    fclose(f);
    return (int32_t)got;
}

bool cn_pl_image_decode(const char *relative, uint16_t *dst, int cap_w, int cap_h,
                        int *out_w, int *out_h)
{
    if (!relative || !dst || !out_w || !out_h)
        return false;

    const char *name = strrchr(relative, '/');
    name = name ? name + 1 : relative;
    const char *ext = strrchr(name, '.');
    if (!ext || ext == name || strcmp(ext, ".png") != 0)
        return false;

    /* Sidecars carry no dimensions. Each illustration class has a fixed size. */
    int width = CN_SCREEN_W;
    int height = CN_SCREEN_H;
    if (strncmp(name, "portrait_", sizeof("portrait_") - 1) == 0) {
        width = CN_ILLUS_PORTRAIT_W;
        height = CN_ILLUS_PORTRAIT_H;
    } else if (strncmp(name, "cg_", sizeof("cg_") - 1) == 0) {
        height = CN_ILLUS_CG_H;
    }
    if (width > cap_w || height > cap_h)
        return false;

    char path[512];
    if (ext - name >= (ptrdiff_t)sizeof(path))
        return false;
    int length = snprintf(path, sizeof(path), "%s/%.*s.rgb565", g_illus_dir,
                          (int)(ext - name), name);
    if (length < 0 || (size_t)length >= sizeof(path))
        return false;

    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    size_t pixels = (size_t)width * (size_t)height;
    bool ok = fread(dst, sizeof(*dst), pixels, f) == pixels && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (!ok)
        return false;

    const uint8_t *bytes = (const uint8_t *)dst;
    for (size_t i = 0; i < pixels; ++i)
        dst[i] = (uint16_t)(bytes[i * 2] | (bytes[i * 2 + 1] << 8));
    *out_w = width;
    *out_h = height;
    return true;
}

#ifdef CN_VERIFY_CAPTURE
static FILE *g_capture_file;

bool cn_pl_capture_open(void)
{
    char path[512];
    host_path(path, sizeof(path), g_save_dir, "verify.ppm");
    g_capture_file = fopen(path, "wb");
    return g_capture_file != NULL;
}

bool cn_pl_capture_write(const void *src, size_t size)
{
    return fwrite(src, 1, size, g_capture_file) == size;
}

bool cn_pl_capture_close(void)
{
    int status = fclose(g_capture_file);
    g_capture_file = NULL;
    return status == 0;
}
#endif

size_t cn_pl_slot_read(int slot, void *dst, size_t capacity)
{
#ifdef CN_VERIFY_CAPTURE
    /* Do not share persisted state with ordinary host or device runs. */
    (void)slot;
    (void)dst;
    (void)capacity;
    return 0;
#else
    char path[512];
    char name[64];
    snprintf(name, sizeof(name), "save_%c.bin", slot == 0 ? 'a' : 'b');
    host_path(path, sizeof(path), g_save_dir, name);
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    size_t got = fread(dst, 1, capacity, f);
    fclose(f);
    return got;
#endif
}

bool cn_pl_slot_write(int slot, const void *src, size_t size)
{
#ifdef CN_VERIFY_CAPTURE
    (void)slot;
    (void)src;
    (void)size;
    return true;
#else
    char path[512];
    char name[64];
    snprintf(name, sizeof(name), "save_%c.bin", slot == 0 ? 'a' : 'b');
    host_path(path, sizeof(path), g_save_dir, name);
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    size_t put = fwrite(src, 1, size, f);
    fclose(f);
    return put == size;
#endif
}

void cn_pl_sfx(int cue)
{
    if (!g_quiet)
        printf("[sfx] %d\n", cue);
}

void cn_pl_music(int track)
{
    if (!g_quiet)
        printf("[music] %d\n", track);
}

void cn_pl_log_raw(const char *message)
{
#ifdef CN_VERIFY_CAPTURE
    if (strncmp(message, "CAP ", 4) == 0) {
        puts(message);
        return;
    }
    if (!g_quiet)
        printf("[%6u] %s\n", cn_pl_now_ms(), message);
#else
    if (!g_quiet)
        printf("[%6u] %s\n", g_now_ms, message);
#endif
}

void cn_pl_exit(int code)
{
    if (!g_quiet)
        printf("[exit] %d\n", code);
    exit(code);
}

/* --- replay --------------------------------------------------------------- */

typedef enum {
    R_DOWN,
    R_MOVE,
    R_UP,
    R_TAP,
    R_CAPTURE,
} ReplayAction;

typedef struct {
    uint32_t time;
    int x, y;
    int slot;
    ReplayAction action;
} ReplayStep;

#define MAX_STEPS 1024

static ReplayStep g_steps[MAX_STEPS];
static int g_step_count;

static bool parse_replay(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "cannot open replay %s\n", path);
        return false;
    }
    char line[256];
    while (fgets(line, sizeof(line), f) && g_step_count < MAX_STEPS) {
        if (line[0] == '#' || line[0] == '\n')
            continue;
        unsigned time = 0;
        int x = 0, y = 0;
        int slot = 0;
        char action[32] = { 0 };
        int fields = sscanf(line, "%u %31s %d %d %d", &time, action, &x, &y, &slot);
        if (fields < 2)
            continue;
        ReplayAction a;
        if (strcmp(action, "down") == 0)
            a = R_DOWN;
        else if (strcmp(action, "move") == 0)
            a = R_MOVE;
        else if (strcmp(action, "up") == 0)
            a = R_UP;
        else if (strcmp(action, "tap") == 0)
            a = R_TAP;
        else if (strcmp(action, "capture") == 0)
            a = R_CAPTURE;
        else {
            fprintf(stderr, "unknown replay action '%s'\n", action);
            fclose(f);
            return false;
        }
        g_steps[g_step_count++] = (ReplayStep){ time, x, y, slot, a };
    }
    fclose(f);
    return true;
}

static void write_ppm(const char *prefix, int index)
{
    char path[512];
    if (index >= 0)
        snprintf(path, sizeof(path), "%s_%03d.ppm", prefix, index);
    else
        snprintf(path, sizeof(path), "%s.ppm", prefix);
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "cannot write %s\n", path);
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", HOST_W, HOST_H);
    static uint8_t row[HOST_W * 3];
    for (int y = 0; y < HOST_H; ++y) {
        const uint16_t *src = g_framebuffer + (size_t)y * HOST_W;
        for (int x = 0; x < HOST_W; ++x) {
            unsigned r = src[x] >> 11;
            unsigned g = (src[x] >> 5) & 63u;
            unsigned b = src[x] & 31u;
            row[3 * x] = (uint8_t)((r << 3) | (r >> 2));
            row[3 * x + 1] = (uint8_t)((g << 2) | (g >> 4));
            row[3 * x + 2] = (uint8_t)((b << 3) | (b >> 2));
        }
        fwrite(row, 1, sizeof(row), f);
    }
    fclose(f);
    if (!g_quiet)
        printf("[snapshot] %s\n", path);
}

static int parse_scene(const char *name)
{
    static const char *const names[CN_SC_COUNT] = {
        [CN_SC_TITLE] = "title",
        [CN_SC_HUB] = "hub",
        [CN_SC_LOADOUT] = "loadout",
        [CN_SC_UPGRADE] = "upgrade",
        [CN_SC_CODEX] = "codex",
        [CN_SC_STORY] = "story",
        [CN_SC_RUN] = "run",
        [CN_SC_RESULT] = "result",
        [CN_SC_ENDING] = "ending",
    };
    for (int i = 0; i < CN_SC_COUNT; ++i) {
        if (names[i] && strcmp(name, names[i]) == 0)
            return i;
    }
    return -1;
}

static bool parse_u32(const char *arg, int base, uint32_t *out)
{
    if (arg[0] < '0' || arg[0] > '9')
        return false;

    char *end;
    errno = 0;
    unsigned long value = strtoul(arg, &end, base);
    if (errno == ERANGE || *end != '\0' || value > UINT32_MAX)
        return false;

    *out = (uint32_t)value;
    return true;
}

int main(int argc, char **argv)
{
    int frames = 120;
    const char *replay = NULL;
    const char *snapshot = NULL;
    uint32_t snap_every = 0;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc)
            frames = atoi(argv[++i]);
        else if (strcmp(argv[i], "--replay") == 0 && i + 1 < argc)
            replay = argv[++i];
        else if (strcmp(argv[i], "--snapshot") == 0 && i + 1 < argc)
            snapshot = argv[++i];
        else if (strcmp(argv[i], "--assets") == 0 && i + 1 < argc)
            snprintf(g_assets_dir, sizeof(g_assets_dir), "%s", argv[++i]);
        else if (strcmp(argv[i], "--illus") == 0 && i + 1 < argc)
            snprintf(g_illus_dir, sizeof(g_illus_dir), "%s", argv[++i]);
        else if (strcmp(argv[i], "--save") == 0 && i + 1 < argc)
            snprintf(g_save_dir, sizeof(g_save_dir), "%s", argv[++i]);
        else if (strcmp(argv[i], "--quiet") == 0)
            g_quiet = true;
        else if (strcmp(argv[i], "--scene") == 0 && i + 1 < argc) {
            const char *name = argv[++i];
            g_debug_scene = parse_scene(name);
            if (g_debug_scene < 0) {
                fprintf(stderr, "unknown scene '%s'\n", name);
                return 2;
            }
            if (g_debug_scene == CN_SC_RESULT) {
                fprintf(stderr, "scene 'result' requires a completed run; use a run replay\n");
                return 2;
            }
        } else if (strcmp(argv[i], "--district") == 0 && i + 1 < argc) {
            uint32_t district;
            if (!parse_u32(argv[++i], 10, &district) || district < 1 || district > CN_DISTRICT_COUNT) {
                fprintf(stderr, "--district must be in 1..%d\n", CN_DISTRICT_COUNT);
                return 2;
            }
            g_debug_district = (int)district;
        } else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            const char *arg = argv[++i];
            int base = arg[0] == '0' && (arg[1] == 'x' || arg[1] == 'X') ? 16 : 10;
            if (!parse_u32(arg, base, &g_debug_seed)) {
                fprintf(stderr, "--seed must be a 32-bit unsigned integer (decimal or 0x hex)\n");
                return 2;
            }
        } else if (strcmp(argv[i], "--snap-every") == 0 && i + 1 < argc) {
            if (!parse_u32(argv[++i], 10, &snap_every)) {
                fprintf(stderr, "--snap-every must be a nonnegative 32-bit integer\n");
                return 2;
            }
        } else {
            fprintf(stderr, "unknown argument %s\n", argv[i]);
            return 2;
        }
    }

    if (snap_every && !snapshot) {
        fprintf(stderr, "--snap-every requires --snapshot PREFIX\n");
        return 2;
    }

    if (replay && !parse_replay(replay))
        return 2;

    if (cn_app_init() != 0) {
        fprintf(stderr, "app init failed\n");
        return 1;
    }

    int next_step = 0;
    int captures = 0;
    const uint32_t step_ms = 33;
    for (int frame = 0; frame < frames; ++frame) {
        g_now_ms = (uint32_t)frame * step_ms;
        while (next_step < g_step_count && g_steps[next_step].time <= g_now_ms) {
            const ReplayStep *s = &g_steps[next_step++];
            switch (s->action) {
            case R_DOWN:
                cn_app_touch(CN_TOUCH_DOWN, s->slot, s->x, s->y, g_now_ms);
                break;
            case R_MOVE:
                cn_app_touch(CN_TOUCH_MOVE, s->slot, s->x, s->y, g_now_ms);
                break;
            case R_UP:
                cn_app_touch(CN_TOUCH_UP, s->slot, s->x, s->y, g_now_ms);
                break;
            case R_TAP:
                cn_app_touch(CN_TOUCH_DOWN, s->slot, s->x, s->y, g_now_ms);
                cn_app_touch(CN_TOUCH_UP, s->slot, s->x, s->y, g_now_ms + 1);
                break;
            case R_CAPTURE:
                if (snapshot)
                    write_ppm(snapshot, captures);
                ++captures;
                break;
            }
        }
        cn_app_frame(g_now_ms);
        if (snap_every && (uint32_t)(frame + 1) % snap_every == 0)
            write_ppm(snapshot, captures++);
    }

    if (snapshot && !snap_every && captures == 0)
        write_ppm(snapshot, -1);

    if (!g_quiet)
        printf("[done] frames=%d presents=%u\n", frames, g_present_count);
    return 0;
}
