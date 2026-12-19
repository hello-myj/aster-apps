#include "verify_dump.h"

#ifdef CN_VERIFY_CAPTURE

#include "gfx.h"
#include "platform.h"

/* One-based frames as drawn. The district switch starts a new run count. */
#ifndef CN_VERIFY_CAPTURE_TITLE_FRAME
#define CN_VERIFY_CAPTURE_TITLE_FRAME 12
#endif
#ifndef CN_VERIFY_CAPTURE_BATTLE_FRAME
#define CN_VERIFY_CAPTURE_BATTLE_FRAME 110
#endif
#ifndef CN_VERIFY_CAPTURE_RESULT_FRAME
#define CN_VERIFY_CAPTURE_RESULT_FRAME 1
#endif

enum { BATTLE_DISTRICT = 4, PPM_BLOCK_PIXELS = 2048 };

static const struct {
    CnScene scene;
    uint32_t frame;
} k_captures[] = {
    { CN_SC_TITLE, CN_VERIFY_CAPTURE_TITLE_FRAME },
    { CN_SC_RUN, CN_VERIFY_CAPTURE_BATTLE_FRAME },
    { CN_SC_RESULT, CN_VERIFY_CAPTURE_RESULT_FRAME },
};

static unsigned g_capture;

void cn_verify_capture_reset(void)
{
    g_capture = 0;
}

/* Reflected IEEE CRC32, two nibbles per byte. */
static uint32_t capture_crc_byte(uint32_t crc, uint8_t byte)
{
    static const uint32_t table[16] = {
        0x00000000u, 0x1db71064u, 0x3b6e20c8u, 0x26d930acu,
        0x76dc4190u, 0x6b6b51f4u, 0x4db26158u, 0x5005713cu,
        0xedb88320u, 0xf00f9344u, 0xd6d6a3e8u, 0xcb61b38cu,
        0x9b64c2b0u, 0x86d3d2d4u, 0xa00ae278u, 0xbdbdf21cu,
    };
    crc ^= byte;
    crc = (crc >> 4) ^ table[crc & 15u];
    return (crc >> 4) ^ table[crc & 15u];
}

static void capture_frame(unsigned idx, CnScene scene, uint32_t frame)
{
    char header[40];
    int len = cn_format(header, sizeof(header), "P6\n%d %d\n255\n", cn_fb_w, cn_fb_h);
    bool opened = cn_pl_capture_open();
    bool ok = opened && cn_pl_capture_write(header, (size_t)len);
    uint32_t crc = UINT32_MAX;
    uint8_t rgb[PPM_BLOCK_PIXELS * 3];
    size_t used = 0;

    /* As in CNDUMP, visit logical pixels in row order and encode RGB565 low
     * byte first. Take a single pass while the surface is still acquired;
     * coalesce writes without allocating another full framebuffer. */
    for (int y = 0; y < cn_fb_h; ++y) {
        const uint16_t *row = cn_fb + (size_t)y * (size_t)cn_fb_pitch;
        for (int x = 0; x < cn_fb_w; ++x) {
            uint16_t px = row[x];
            crc = capture_crc_byte(crc, (uint8_t)px);
            crc = capture_crc_byte(crc, (uint8_t)(px >> 8));
            unsigned r = px >> 11, g = (px >> 5) & 63u, b = px & 31u;
            rgb[used++] = (uint8_t)((r << 3) | (r >> 2));
            rgb[used++] = (uint8_t)((g << 2) | (g >> 4));
            rgb[used++] = (uint8_t)((b << 3) | (b >> 2));
            if (used == sizeof(rgb)) {
                ok = ok && cn_pl_capture_write(rgb, used);
                used = 0;
            }
        }
    }
    if (used)
        ok = ok && cn_pl_capture_write(rgb, used);
    if (opened && !cn_pl_capture_close())
        ok = false;

    static const char hex[] = "0123456789abcdef";
    char crc_hex[9] = {0};
    crc = ~crc;
    for (unsigned i = 0; i < 8; ++i)
        crc_hex[i] = hex[(crc >> (28u - 4u * i)) & 15u];
    cn_pl_log("CAP idx=%u scene=%s f=%u w=%d h=%d crc=%s",
              idx, cn_verify_scene_name(scene), frame, cn_fb_w, cn_fb_h, crc_hex);
    if (!ok)
        cn_pl_log("verify_capture: PPM write failed idx=%u", idx);
}

void cn_verify_capture_step(CnScene scene, uint32_t scene_frame)
{
    if (g_capture >= sizeof(k_captures) / sizeof(k_captures[0]) ||
        scene != k_captures[g_capture].scene || scene_frame != k_captures[g_capture].frame)
        return;
    if (scene == CN_SC_RUN && (cn_run_district() != BATTLE_DISTRICT || cn_run.state != CN_RS_FIGHT))
        return;
    if (!cn_fb || cn_fb_w <= 0 || cn_fb_h <= 0 || cn_fb_pitch < cn_fb_w) {
        cn_pl_log("verify_capture: invalid framebuffer idx=%u", g_capture);
        return;
    }
    capture_frame(g_capture++, scene, scene_frame);
}

#elif defined(CN_VERIFY_AUTOPLAY)

#include "gfx.h"
#include "platform.h"
#include "scenes.h"
#include "util.h"

enum {
    DUMP_FIRST_MS = 600,
    DUMP_GAP_MS = 8000,
    DUMP_RATE = 6,       /* raw bytes per millisecond; see the note below */
    /* The firmware truncates an app log line at 159 characters, so a line has
     * to stay well under that: 15 characters of prefix plus 128 of base64. */
    DUMP_LINE_RAW = 96,
    DUMP_STEP_MAX = 960,
};

#ifndef CN_VERIFY_DUMP_COUNT
#define CN_VERIFY_DUMP_COUNT 5
#endif

/* Pacing is in raw bytes, but what the UART carries is the base64 text plus
 * the line prefix -- about 1.48 characters per raw byte. Six raw bytes per
 * millisecond is therefore roughly 8.9 KB/s, under the 11.5 KB/s line rate. */

static const char k_b64[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static uint32_t g_next_ms = DUMP_FIRST_MS;
static uint32_t g_last_ms;
static uint32_t g_pixel;
static uint32_t g_pixels;
static uint32_t g_sum;
static uint32_t g_line;
static int g_dump;
static int g_step = 1;
static int g_w;
static int g_h;
static bool g_active;

bool cn_verify_dump_active(void)
{
    return g_active;
}

void cn_verify_dump_reset(void)
{
    g_next_ms = DUMP_FIRST_MS;
    g_dump = 0;
    g_active = false;
}

static void emit(const uint8_t *raw, int len)
{
    char line[512];
    int n = cn_format(line, (int)sizeof(line), "CNDUMP %d %u ", g_dump, g_line++);
    int i = 0;
    while (i + 2 < len) {
        uint32_t v = ((uint32_t)raw[i] << 16) | ((uint32_t)raw[i + 1] << 8) | raw[i + 2];
        line[n++] = k_b64[(v >> 18) & 63u];
        line[n++] = k_b64[(v >> 12) & 63u];
        line[n++] = k_b64[(v >> 6) & 63u];
        line[n++] = k_b64[v & 63u];
        i += 3;
    }
    if (i < len) {
        uint32_t v = (uint32_t)raw[i] << 16;
        bool two = i + 1 < len;
        if (two)
            v |= (uint32_t)raw[i + 1] << 8;
        line[n++] = k_b64[(v >> 18) & 63u];
        line[n++] = k_b64[(v >> 12) & 63u];
        line[n++] = two ? k_b64[(v >> 6) & 63u] : '=';
        line[n++] = '=';
    }
    line[n] = '\0';
    cn_pl_log_raw(line);
}

void cn_verify_dump_step(uint32_t now_ms)
{
    if (!g_active) {
        if (g_dump >= CN_VERIFY_DUMP_COUNT || now_ms < g_next_ms || !cn_fb)
            return;
        if (cn_fb_w <= 0 || cn_fb_h <= 0)
            return;
        /* Alternate full and half resolution: half frames freeze the game for
         * about twelve seconds instead of forty-six. */
        g_step = (g_dump % 2) ? 2 : 1;
        g_w = cn_fb_w / g_step;
        g_h = cn_fb_h / g_step;
        g_pixels = (uint32_t)g_w * (uint32_t)g_h;
        g_pixel = 0;
        g_sum = 0;
        g_line = 0;
        g_last_ms = now_ms;
        g_active = true;
        cn_pl_log("CNDUMP begin id=%d w=%d h=%d step=%d bytes=%u scene=%s t=%u",
                  g_dump, g_w, g_h, g_step, g_pixels * 2u,
                  cn_verify_scene_name(cn_scene_current()), now_ms);
        return;
    }

    uint32_t budget = (now_ms - g_last_ms) * DUMP_RATE;
    g_last_ms = now_ms;
    if (budget > DUMP_STEP_MAX)
        budget = DUMP_STEP_MAX;
    if (budget < DUMP_LINE_RAW)
        budget = DUMP_LINE_RAW;

    uint8_t raw[DUMP_LINE_RAW];
    while (budget >= DUMP_LINE_RAW && g_pixel < g_pixels) {
        int n = 0;
        while (n + 1 < DUMP_LINE_RAW && g_pixel < g_pixels) {
            int x = (int)(g_pixel % (uint32_t)g_w) * g_step;
            int y = (int)(g_pixel / (uint32_t)g_w) * g_step;
            uint16_t px = cn_fb[(size_t)y * (size_t)cn_fb_pitch + (size_t)x];
            raw[n++] = (uint8_t)(px & 0xFFu);
            raw[n++] = (uint8_t)(px >> 8);
            g_sum += (uint32_t)(px & 0xFFu) + (uint32_t)(px >> 8);
            ++g_pixel;
        }
        emit(raw, n);
        budget -= (uint32_t)n;
    }

    if (g_pixel >= g_pixels) {
        cn_pl_log("CNDUMP end id=%d lines=%u sum=%u", g_dump, g_line, g_sum);
        ++g_dump;
        g_active = false;
        g_next_ms = now_ms + DUMP_GAP_MS;
    }
}

#endif
