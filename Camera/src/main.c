/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster_imports.h>
#include <aster_gfx_engine.h>

enum { WIDTH = 320, HEIGHT = 240, FPS = 10, STALL_MS = 4000 };
enum { NONE, START, STOP, CHECK, EXIT };
enum { READY, WAITING, LIVE, PAUSED, MISSING, DENIED, TOO_LARGE, BUSY, FAILED, POWER_ERROR };
enum {
    BACK = ASTER_RGB565(12, 21, 31), PANEL = ASTER_RGB565(32, 49, 65),
    TEXT = ASTER_RGB565(240, 248, 255), MUTED = ASTER_RGB565(168, 187, 202),
    MINT = ASTER_RGB565(103, 228, 193), LENS = ASTER_RGB565(54, 137, 159),
    AMBER = ASTER_RGB565(255, 195, 99),
};

static aster_handle_t surface, camera;
static aster_ge_t ge;
static aster_gfx_cmd_t ring[52];
static uint8_t arena[384];
static uint8_t *pixels;
static uint32_t width, height, last_frame, dropped;
static int state, pressed;
static bool simulated, suspended;

size_t strlen(const char *s)
{
    const char *end = s;
    while (*end) ++end;
    return (size_t)(end - s);
}

static void text(int x, int y, int px, unsigned color, const char *s)
{
    aster_ge_text(&ge, x, y, px, color, ASTER_GFX_NOBG, s);
}

static void center(int x, int y, int px, unsigned color, const char *s)
{
    text(x - aster_gfx_text_w(px, s, strlen(s)) / 2, y, px, color, s);
}

static void lens(unsigned color)
{
    for (int i = 0; i < 4; i++) {
        int x = (i & 1) ? 229 : 72;
        int y = (i & 2) ? 127 : 54;
        aster_ge_rect(&ge, x, y, 19, 2, MUTED);
        aster_ge_rect(&ge, x + ((i & 1) ? 17 : 0), y - ((i & 2) ? 14 : 0), 2, 16, MUTED);
    }
    aster_ge_rect_r(&ge, 146, 62, 28, 18, color, 6, 0);
    aster_ge_rect_r(&ge, 123, 71, 74, 46, color, 9, 0);
    aster_ge_ellipse(&ge, 160, 94, 20, 20, BACK, 0);
    aster_ge_ellipse(&ge, 160, 94, 15, 15, LENS, 0);
    aster_ge_ellipse(&ge, 160, 94, 10, 10, BACK, 0);
    aster_ge_ellipse(&ge, 155, 88, 4, 4, TEXT, 0);
    aster_ge_ellipse(&ge, 187, 80, 3, 3, BACK, 0);
}

static const char *message(void)
{
    switch (state) {
    case READY: return "仅实时预览，不保存画面";
    case WAITING: return "正在等待首帧";
    case PAUSED: return "预览已停止";
    case MISSING: return "未检测到可用的相机流";
    case DENIED: return "请开启相机权限后重试";
    case TOO_LARGE: return "仅支持 320 x 240 以内的 RGB565";
    case BUSY: return "相机正被使用，请稍后重试";
    case POWER_ERROR: return "已经停止取帧，未能确认断电";
    default: return "预览中断，请检查相机后重试";
    }
}

static int draw(void)
{
    char buf[40];
    if (state == LIVE) {
        /* The latest frame already occupies this surface. Present the frame
         * and its controls in one batch, including the directly written area. */
        aster_ge_touch(&ge, 0, 0, WIDTH, HEIGHT);
        aster_ge_rect_r(&ge, 8, 8, 104, 29, BACK, 14, 0);
        aster_ge_ellipse(&ge, 22, 22, 4, 4, MINT, 0);
        text(34, 28, 16, TEXT, simulated ? "模拟预览" : "预览中");
        aster_snprintf(buf, sizeof(buf), "丢帧 %u", dropped);
        int w = aster_gfx_text_w(14, buf, strlen(buf)) + 24;
        aster_ge_rect_r(&ge, 312 - w, 8, w, 29, BACK, 14, 0);
        text(324 - w, 28, 14, dropped ? AMBER : TEXT, buf);
    } else {
        aster_ge_clear(&ge, BACK);
        text(16, 31, 20, TEXT, simulated ? "模拟预览" : "相机预览");
        if (width && height && width <= WIDTH && height <= HEIGHT) {
            aster_snprintf(buf, sizeof(buf), "%u x %u", width, height);
            center(254, 29, 14, MUTED, buf);
        }
        bool error = state >= MISSING;
        lens(error ? AMBER : MINT);
        center(160, 162, 16, error ? AMBER : TEXT, message());
    }
    aster_ge_rect_r(&ge, 12, 186, 84, 44, PANEL, 14, 0);
    center(54, 215, 18, TEXT, "退出");
    if (camera) {
        aster_ge_rect_r(&ge, 214, 186, 94, 44, BACK, 14, 0);
        aster_ge_rect(&ge, 230, 200, 4, 16, MINT);
        aster_ge_rect(&ge, 237, 200, 4, 16, MINT);
        text(252, 215, 18, TEXT, "暂停");
    } else {
        aster_ge_rect_r(&ge, 106, 186, 202, 44, MINT, 14, 0);
        center(207, 215, 18, BACK, state == READY ? "开始预览" : state == MISSING ?
               "重新检测" : state == PAUSED ? "重新开始" : "重试");
    }
    return aster_ge_present(&ge);
}

static int error_state(int rc)
{
    switch (rc) {
    case ASTER_ENOTSUP: case ASTER_ENODEV: case ASTER_EABI: return MISSING;
    case ASTER_EPERM: return DENIED;
    case ASTER_EBUSY: return BUSY;
    case ASTER_EMSGSIZE: return TOO_LARGE;
    default: return FAILED;
    }
}

/* Discovery alone never opens the stream. */
static int probe(void)
{
    width = height = 0;
    if (aster_system_has_feature(ASTER_FEATURE_CAMERA) != 1) return MISSING;
    aster_svc_info_t info;
    if (aster_svc_query(ASTER_SVC_CAMERA_STREAM, ASTER_SVC_MAJOR, 0, &info) ||
        (info.op_mask & 0x1e) != 0x1e) return MISSING;
    int rc = aster_cam_info(&width, &height);
    if (rc) return error_state(rc);
    if (!width || !height || width > WIDTH || height > HEIGHT) return TOO_LARGE;
    return READY;
}

static void stop(int next)
{
    int rc = camera ? aster_cam_stream_close(camera) : ASTER_OK;
    camera = 0;
    pressed = NONE;
    /* A revoked session may have been reclaimed at the host's safe point. */
    state = rc && rc != ASTER_EBADF ? POWER_ERROR : next;
    if (pixels) {
        memset(pixels, 0, WIDTH * HEIGHT * 2);
        if (draw() < 0) aster_surface_present(surface);
    }
}

static void start(void)
{
    state = probe();
    if (state != READY) { draw(); return; }
    int rc = aster_cam_stream_open(FPS, &camera);
    if (rc || !camera) {
        camera = 0;
        state = error_state(rc);
        draw();
        return;
    }
    aster_cam_stream_status_t status;
    rc = aster_cam_stream_status(camera, &status);
    if (!rc) rc = status.last_error;
    if (!rc && (status.width != width || status.height != height ||
                status.frame_bytes != width * height * 2 || status.format != ASTER_PIXEL_RGB565))
        rc = ASTER_EMSGSIZE;
    if (rc) { stop(error_state(rc)); return; }
    state = WAITING;
    last_frame = aster_time_now_ms();
    if (draw() < 0) stop(FAILED);
}

/* A smaller source is displayed 1:1. Expand its packed rows from the end
 * so the destination never overwrites an unread row. */
static void center_frame(void)
{
    if (width == WIDTH && height == HEIGHT) return;
    unsigned x = (WIDTH - width) / 2, y = (HEIGHT - height) / 2;
    for (unsigned row = height; row-- > 0;) {
        uint8_t *dst = pixels + (y + row) * WIDTH * 2;
        memmove(dst + x * 2, pixels + row * width * 2, width * 2);
        memset(dst, 0, x * 2);
        memset(dst + (x + width) * 2, 0, (WIDTH - x - width) * 2);
    }
    memset(pixels, 0, y * WIDTH * 2);
    memset(pixels + (y + height) * WIDTH * 2, 0, (HEIGHT - y - height) * WIDTH * 2);
}

static void tick(void)
{
    aster_cam_frame_t frame;
    int rc = aster_cam_stream_read(camera, pixels, width * height * 2, &frame);
    uint32_t now = aster_time_now_ms();
    if (rc == ASTER_EAGAIN) {
        if (now - last_frame >= STALL_MS) stop(FAILED);
        return;
    }
    if (rc != ASTER_OK) { stop(error_state(rc)); return; }
    last_frame = now;
    dropped = frame.dropped;
    state = LIVE;
    center_frame();
    if (draw() < 0) stop(FAILED);
}

static int hit(unsigned x, unsigned y)
{
    if (x >= WIDTH || y < 181 || y >= HEIGHT) return NONE;
    if (x < 101) return EXIT;
    if (camera) return x >= 209 ? STOP : NONE;
    return state == MISSING ? CHECK : START;
}

int aster_app_init(void)
{
    aster_system_info_t system = {.size = sizeof(system), .version = 1};
    if (!aster_system_get_info(&system, sizeof(system))) {
        simulated = !memcmp(system.platform, "desktop", sizeof("desktop")) ||
                    !memcmp(system.platform, "simulator", sizeof("simulator"));
    }
    aster_display_info_t info = {.size = sizeof(info), .version = 1};
    int rc = aster_display_get_info(0, &info, sizeof(info));
    if (rc) return rc;
    uint32_t flags = info.app_width == WIDTH && info.app_height == HEIGHT ?
                     0 : ASTER_SURFACE_F_SCALE_FIT;
    const aster_surface_desc_t desc = {sizeof(desc), 1, WIDTH, HEIGHT, ASTER_PIXEL_RGB565, flags};
    rc = aster_surface_create(&desc, sizeof(desc), &surface);
    if (rc) return rc;
    aster_surface_buffer_t buf = {.size = sizeof(buf), .version = 1};
    rc = aster_surface_acquire(surface, &buf, sizeof(buf));
    if (rc || !buf.ptr || buf.pitch != WIDTH * 2 || buf.width != WIDTH ||
        buf.height != HEIGHT || buf.format != ASTER_PIXEL_RGB565) {
        aster_surface_destroy(surface);
        surface = 0;
        return rc ? rc : ASTER_EINVAL;
    }
    pixels = buf.ptr;
    aster_ge_init(&ge, surface, WIDTH, HEIGHT, ring, sizeof(ring) / sizeof(*ring), arena, sizeof(arena));
    aster_app_set_framerate(20);
    return ASTER_OK;
}

void aster_app_start(void)
{
    state = probe();
    draw();
}

void aster_app_event(const aster_event_t *event)
{
    if (suspended) return;
    if (event->type == ASTER_EVENT_FRAME) {
        if (camera) tick();
        else if (aster_gfx_fonts_pending() > 0) draw();
    } else if (event->type == ASTER_EVENT_TOUCH && !event->u.touch.slot) {
        int target = hit(event->u.touch.x, event->u.touch.y);
        if (event->u.touch.action == ASTER_TOUCH_DOWN) pressed = target;
        if (event->u.touch.action == ASTER_TOUCH_MOVE && target != pressed) pressed = NONE;
        if (event->u.touch.action != ASTER_TOUCH_UP) return;
        int action = pressed;
        pressed = NONE;
        if (action != target) return;
        if (action == START) start();
        else if (action == CHECK) { state = probe(); draw(); }
        else if (action == STOP) stop(PAUSED);
        else if (action == EXIT) {
            if (camera) {
                stop(PAUSED);
                if (state == POWER_ERROR) return;
            }
            aster_app_exit(0);
        }
    }
}

void aster_app_pause(void)
{
    suspended = true;
    pressed = NONE;
    if (camera) stop(PAUSED);
}

void aster_app_resume(void)
{
    suspended = false;
    draw();
}

void aster_app_stop(void) { aster_app_pause(); }

void aster_app_destroy(void)
{
    aster_app_stop();
    if (pixels) memset(pixels, 0, WIDTH * HEIGHT * 2);
    pixels = NULL;
    if (surface) aster_surface_destroy(surface);
    surface = 0;
}
