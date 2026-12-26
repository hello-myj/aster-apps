/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "view.h"
#include <aster_gfx_engine.h>

#define RGB ASTER_RGB565
#define DARK RGB(17, 34, 45)
#define PAPER RGB(241, 249, 247)
#define DIM RGB(163, 190, 196)
#define MINT RGB(141, 232, 202)
#define AMBER RGB(255, 200, 128)
#define PANEL RGB(30, 55, 65)

static aster_handle_t surface;
static aster_ge_t ge;
static aster_gfx_cmd_t commands[96];
static uint8_t arena[2048];

int view_init(void)
{
    aster_surface_desc_t d = {sizeof(d), 1, 0, 0, ASTER_PIXEL_RGB565, ASTER_SURFACE_F_PANEL_CANVAS};
    aster_surface_buffer_t b = {.size = sizeof(b), .version = 1};
    int rc = aster_surface_create(&d, sizeof(d), &surface);
    if (rc) return rc;
    rc = aster_surface_acquire(surface, &b, sizeof(b));
    if (rc || b.width != 480 || b.height != 480) {
        view_close();
        return rc ? rc : ASTER_ENOTSUP;
    }
    aster_ge_init(&ge, surface, b.width, b.height, commands, 96, arena, sizeof(arena));
    return 0;
}

void view_close(void)
{
    if (surface) (void)aster_surface_destroy(surface);
    surface = 0;
}

int view_hit(unsigned x, unsigned y)
{
    if (y < 380 || y >= 452) return 0;
    return x >= 28 && x < 310 ? 1 : x >= 324 && x < 452 ? 2 : 0;
}

static void text(int x, int y, int size, unsigned color, const char *s)
{
    aster_ge_text(&ge, x, y, size, color, ASTER_GFX_NOBG, s);
}

static void centered(int x, int y, int width, int size, unsigned color, const char *s)
{
    char label[CAPTION + 4];
    int n = aster_text_elide(size, s, strlen(s), width, label, sizeof(label));
    if (n <= 0) return;
    int w = aster_gfx_text_w(size, label, n);
    if (w < 0) return;
    text(x - w / 2, y, size, color, label);
}

static void wave(int cx, int cy, int unit, unsigned color, unsigned phase)
{
    static const int shape[8] = {3, 7, 5, 3, 4, 6, 4, 2};
    for (int i = 0; i < 4; ++i) {
        int h = unit * shape[(phase + i) % 8];
        aster_ge_rect_r(&ge, cx + (i * 4 - 7) * unit, cy - h, unit * 2, 2 * h, color, unit, 0);
    }
}

static void caption(const char *s)
{
    uint32_t len = strlen(s), n;
    char line[CAPTION];
    for (int i = 0; i < 2 && len; ++i) {
        uint32_t step = aster_text_line(24, s, len, 370, &n);
        if (!step) return;
        memcpy(line, s, n);
        line[n] = 0;
        text(52, 242 + i * 35, 24, PAPER, line);
        s += step;
        len -= step;
    }
    if (len) {
        if (aster_text_elide(24, s, len, 370, line, sizeof(line)) > 0)
            text(52, 312, 24, PAPER, line);
    }
}

int view_draw(const Screen *s)
{
    static const char *title[] = {
        "等待配置", "准备连接", "正在连接", "正在握手", "可以说话了", "准备录音",
        "正在听", "正在发送", "等待回答", "小智在说", "播放尾音", "正在取消"
    };
    Phase p = s->phase;
    int active = p >= READY;
    int recording = p == RECORDING;
    int sound = recording || p == PLAYING;
    uint16_t color = s->error || recording ? AMBER : MINT;
    char detail[80];
    const char *head = s->error ? "连接已停止" : title[p];
    const char *button = "取消";
    const char *aux = active ? "断开" : "退出";
    const char *hint = "点按取消可结束本次连接";
    if (p == SETUP) {
        head = s->check ? "自检未通过" : s->error ? "检查配置" : title[p];
        button = "重新自检";
        hint = "不联网，不打开麦克风";
    } else if (p == IDLE) {
        button = s->error ? "重新连接" : "连接服务";
        hint = "连接时发送配置的身份信息";
    } else if (p == READY) {
        button = "开始说话";
        hint = "点按后录音并发送，最长 30 秒";
    } else if (recording) {
        button = "结束说话";
        aster_snprintf(detail, sizeof(detail), "录音中   %02u / 30 秒", (s->now - s->entered) / 1000);
        hint = detail;
    } else if (p == PLAYING || p == DRAINING) {
        button = "停止播放";
        hint = "麦克风已关闭";
    }
    if (active && p != READY) aux = "退出";
    aster_ge_clear(&ge, DARK);
    aster_ge_rect_r(&ge, 28, 25, 48, 40, MINT, 15, 0);
    aster_ge_tri(&ge, 36, 60, 36, 72, 50, 61, MINT);
    wave(52, 45, 2, DARK, 0);
    text(90, 57, 28, PAPER, "小智 AI");
    aster_ge_ellipse(&ge, 366, 46, 5, 5, active ? color : DIM, 0);
    centered(414, 53, 82, 18, active ? color : DIM,
             active ? "已连接" : p == CONNECTING || p == HELLO ? "连接中" : "离线");
    aster_ge_rect(&ge, 28, 88, 424, 1, PANEL);

    if (p == SETUP || p == IDLE) {
        wave(240, 143, 5, color, 0);
        centered(240, 221, 416, 32, PAPER, head);
        centered(240, 266, 424, 20, color, s->notice);
        if (p == SETUP) centered(240, 304, 424, 18, PAPER, CONFIG_PATH);
        else if (aster_gfx_text_w(18, s->host, strlen(s->host)) <= 424)
            centered(240, 304, 424, 18, PAPER, s->host);
        else {
            /* Keep the hostname suffix visible even for long service names. */
            uint32_t len = strlen(s->host), n;
            uint32_t step = aster_text_line(14, s->host, len, 424, &n);
            char line[sizeof(s->host)];
            memcpy(line, s->host, n);
            line[n] = 0;
            centered(240, 297, 424, 14, PAPER, line);
            centered(240, 319, 424, 14, PAPER, s->host + step);
        }
    } else {
        centered(240, 153, 320, 32, PAPER, head);
        if (sound) wave(405, 140, 3, color, (s->now / 200) % 8);
        aster_ge_rect_r(&ge, 28, 183, 424, 148, PANEL, 22, 0);
        if (s->heard[0] || s->reply[0]) {
            text(52, 211, 16, MINT, s->reply[0] ? "小智" : "你");
            caption(s->reply[0] ? s->reply : s->heard);
        } else {
            centered(240, 248, 384, 20, PAPER, recording ? "靠近麦克风说话" : s->host);
            centered(240, 284, 384, 18, DIM, recording ? "说完后再点一次下方按钮" : "小智语音服务");
        }
    }
    centered(240, 361, 424, 18, DIM, hint);
    aster_ge_rect_r(&ge, 28, 380, 282, 72, s->pressed == 1 ? PAPER : color, 25, 0);
    centered(169, 426, 250, 24, DARK, button);
    aster_ge_rect_r(&ge, 324, 380, 128, 72, s->pressed == 2 ? DIM : PANEL, 25, 0);
    centered(388, 424, 110, 20, s->pressed == 2 ? DARK : PAPER, aux);
    return aster_ge_present(&ge);
}
