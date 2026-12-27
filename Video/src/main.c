/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster_imports.h>
#include <aster_gfx_engine.h>
#include <aster_video.h>
#include <aster/launch.h>

enum { SIDE = 480, ROWS = 5, PATH_CAP = ASTER_LAUNCH_PATH };
enum { LIST, PLAY, PAUSE, END, ERROR };
enum {
    BG = ASTER_RGB565(13, 20, 27),
    PANEL = ASTER_RGB565(25, 36, 46),
    LINE = ASTER_RGB565(42, 56, 68),
    TEXT = ASTER_RGB565(244, 248, 250),
    HINT = ASTER_RGB565(161, 181, 195),
    MINT = ASTER_RGB565(99, 230, 190),
    AMBER = ASTER_RGB565(255, 191, 102),
};

static aster_handle_t surface, cursor;
static aster_ge_t ge;
static aster_gfx_cmd_t ring[80];
static uint8_t arena[1536];
static char dir[PATH_CAP] = "/sd", path[PATH_CAP];
static struct { char name[PATH_CAP]; int folder; } rows[ROWS];
static unsigned page, skip, count;
static int more, mode, error, was_playing;
static uint32_t seconds;
static aster_video_frame_t frame;

/* Keep the UI and the SDK's formatter inside the guest. */
size_t strlen(const char *s)
{
    const char *end = s;
    while (*end) ++end;
    return (size_t)(end - s);
}

static int suffix(const char *s)
{
    size_t n = strlen(s);
    if (n < 5 || memcmp(s + n - 3, "264", 3)) return 0;
    if (s[n - 4] == '.') return 4;
    return n >= 6 && s[n - 5] == '.' && (s[n - 4] == 'h' || s[n - 4] == 'H') ? 5 : 0;
}

static const char *base(const char *s)
{
    const char *name = s;
    for (; *s; s++) if (*s == '/') name = s + 1;
    return name;
}

static void label(int x, int y, int px, uint16_t color, const char *s)
{
    aster_ge_text(&ge, x, y, px, color, ASTER_GFX_NOBG, s);
}

static void name_label(int x, int y, int limit, const char *s)
{
    char text[PATH_CAP + 4];
    size_t n = strlen(s);
    if (aster_gfx_text_w(20, s, n) <= limit) {
        label(x, y, 20, TEXT, s);
        return;
    }
    /* Trim only at UTF-8 boundaries and leave room for the ellipsis. */
    while (n && aster_gfx_text_w(20, s, n) > limit - 24) {
        do { n--; } while (n && (s[n] & 0xc0) == 0x80);
    }
    memcpy(text, s, n);
    memcpy(text + n, "...", 4);
    label(x, y, 20, TEXT, text);
}

static void pill(int x, int y, int w, const char *name, int enabled)
{
    aster_ge_rect_r(&ge, x, y, w, 44, PANEL, 14, 0);
    int width = aster_gfx_text_w(18, name, strlen(name));
    label(x + (w - width) / 2, y + 29, 18, enabled ? MINT : HINT, name);
}

static void draw_list(void)
{
    char buf[32];
    aster_ge_clear(&ge, BG);
    aster_ge_tri(&ge, 26, 24, 26, 46, 45, 35, MINT);
    label(58, 45, 28, TEXT, "视频");
    label(129, 43, 16, HINT, "H.264");
    pill(366, 14, 94, dir[3] ? "上一级" : "退出", 1);
    name_label(24, 87, 430, dir);
    if (!count) {
        label(24, 205, 24, TEXT, error ? "目录读取失败" : cursor ? "正在读取" : "没有可播放的文件");
        label(24, 245, 18, HINT, "支持 .h264 和 .264  格式");
        label(24, 276, 16, HINT, "Baseline  /  Annex B  /  480 x 320");
    }
    for (unsigned i = 0; i < count; ++i) {
        int y = 103 + 60 * i;
        aster_ge_rect_r(&ge, 20, y, 440, 54, PANEL, 12, 0);
        if (rows[i].folder) {
            aster_ge_rect_r(&ge, 36, y + 17, 12, 7, AMBER, 2, 0);
            aster_ge_rect_r(&ge, 36, y + 20, 24, 16, AMBER, 3, 0);
        } else {
            aster_ge_tri(&ge, 42, y + 17, 42, y + 37, 58, y + 27, MINT);
        }
        name_label(78, y + 34, 360, rows[i].name);
    }
    pill(20, 416, 104, "上一页", page != 0);
    aster_snprintf(buf, sizeof(buf), "第 %u 页", page + 1);
    label(144, 444, 16, HINT, buf);
    pill(238, 416, 104, "刷新", 1);
    pill(356, 416, 104, "下一页", more);
    aster_ge_present(&ge);
}

static void close_dir(void)
{
    if (cursor) aster_fs_closedir(cursor);
    cursor = 0;
}

static void browse(unsigned index)
{
    close_dir();
    aster_video_stop();
    mode = LIST;
    page = index;
    skip = index * ROWS;
    count = more = 0;
    error = aster_fs_opendir(dir, strlen(dir), &cursor);
    draw_list();
}

/* Limit directory work on every frame, including directories with a
 * large number of unrelated files. A sixth match enables the next page. */
static void scan_page(void)
{
    char name[ASTER_LAUNCH_BYTES];
    for (int work = 0; cursor && work < 16; ++work) {
        uint32_t folder;
        int n = aster_fs_dir_next(cursor, name, sizeof(name), &folder);
        if (n <= 0 || n >= (int)sizeof(name)) {
            if (n < 0) error = n;
            close_dir();
            break;
        }
        name[n] = 0;
        if (name[0] == '.' || (!folder && !suffix(name)) || strlen(dir) + 1 + n >= PATH_CAP)
            continue;
        if (skip) { skip--; continue; }
        if (count == ROWS) {
            more = 1;
            close_dir();
            break;
        }
        rows[count].folder = folder;
        memcpy(rows[count++].name, name, n + 1);
    }
    if (!cursor) draw_list();
}

static void fail(int rc);

static int present_bar(void)
{
    int rc = aster_ge_present(&ge);
    if (rc < 0) fail(rc);
    return rc;
}

static int controls(void)
{
    char buf[64];
    aster_ge_rect(&ge, 0, 400, SIDE, 80, BG);
    aster_ge_rect(&ge, 20, 405, 440, 1, LINE);
    aster_ge_ellipse(&ge, 48, 443, 24, 24, MINT, 0);
    if (mode == PLAY) {
        aster_ge_rect(&ge, 40, 433, 5, 20, BG);
        aster_ge_rect(&ge, 51, 433, 5, 20, BG);
    } else {
        aster_ge_tri(&ge, 43, 432, 43, 454, 59, 443, BG);
    }
    label(89, 450, 20, TEXT, mode == PLAY ? "暂停" : mode == PAUSE ? "继续" : "重播");
    aster_snprintf(buf, sizeof(buf), "%u:%s%u", seconds / 60, seconds % 60 < 10 ? "0" : "", seconds % 60);
    label(174, 450, 20, MINT, buf);
    if (frame.width) {
        aster_snprintf(buf, sizeof(buf), "%u x %u", frame.width, frame.height);
        label(262, 449, 16, HINT, buf);
    }
    pill(370, 421, 90, "停止", 1);
    return present_bar();
}

static void header(void)
{
    aster_ge_rect(&ge, 0, 0, SIDE, 80, BG);
    name_label(24, 49, 344, base(path));
    label(375, 48, 16, MINT, aster_video_has_audio() ? "PCM" : "静音");
}

/* Direct video flushes do not update the normal surface's backing pixels.
 * Joining the bars in one damage rectangle would replace the picture. */
static void refresh_bars(void)
{
    header();
    if (present_bar() >= 0) controls();
}

static void draw_error(void)
{
    aster_ge_clear(&ge, BG);
    name_label(24, 49, 420, base(path));
    label(25, 188, 28, TEXT, "无法播放");
    const char *why = error == ASTER_ENOTSUP ? "需要单切片 Baseline 裸流" :
                      error == ASTER_ECORRUPT ? "数据不完整或格式错误" :
                      error == ASTER_EMSGSIZE ? "媒体数据超过大小限制" :
                      error == ASTER_EBUSY ? "音频设备正在使用" : "无法读取媒体";
    label(25, 227, 20, AMBER, why);
    label(25, 266, 16, HINT, "Annex B  /  480 x 320  /  1-30 fps");
    pill(20, 413, 106, "返回", 1);
    aster_ge_present(&ge);
}

static void fail(int rc)
{
    aster_video_stop();
    mode = ERROR;
    error = rc;
    draw_error();
    aster_errfmt("video failed code=%d", rc);
}

static void play(void)
{
    close_dir();
    char pcm[PATH_CAP];
    size_t n = strlen(path), ext = suffix(path);
    if (!ext || n - ext + 5 > sizeof(pcm)) { fail(ASTER_EINVAL); return; }
    memcpy(pcm, path, n - ext);
    memcpy(pcm + n - ext, ".pcm", 5);
    aster_stat_t st = {.size = sizeof(st), .version = 1};
    int with_sound = aster_fs_stat(pcm, strlen(pcm), &st, sizeof(st)) == 0 &&
                 !(st.mode & ASTER_STAT_DIR) && st.filesize;
    int rc = aster_video_open(path, n, with_sound ? pcm : NULL, with_sound ? strlen(pcm) : 0, 15);
    if (rc < 0) { fail(rc); return; }
    mode = PLAY;
    seconds = 0;
    frame = (aster_video_frame_t){0};
    /* Only the initial clear may span both bars and the video area. */
    aster_ge_clear(&ge, ASTER_BLACK);
    header();
    controls();
}

static void tick(void)
{
    int previous = aster_video_has_audio();
    int rc = aster_video_tick(aster_time_now_ms(), &frame);
    if (rc < 0) { fail(rc); return; }
    if (previous != aster_video_has_audio()) {
        header();
        if (present_bar() < 0) return;
    }
    if (rc == ASTER_VIDEO_WAIT) return;
    if (rc == ASTER_VIDEO_END) {
        mode = END;
        seconds = (frame.pts_ms + frame.duration_ms) / 1000;
        if (controls() < 0) return;
        aster_printf("video ended frames=%u", frame.index + 1);
        return;
    }
    rc = aster_surface_flush(surface, frame.pixels, (SIDE - frame.width) / 2, (SIDE - frame.height) / 2,
                             frame.width, frame.height, frame.width);
    if (rc < 0) { fail(rc); return; }
    if (!frame.index || seconds != frame.pts_ms / 1000) {
        seconds = frame.pts_ms / 1000;
        controls();
    }
}

static void toggle(void)
{
    int rc = mode == PLAY ? aster_video_pause(aster_time_now_ms()) :
                            aster_video_resume(aster_time_now_ms());
    if (rc < 0) { fail(rc); return; }
    mode = mode == PLAY ? PAUSE : PLAY;
    refresh_bars();
}

enum { NONE, LIBRARY, REPLAY, TOGGLE, BACK, PREVIOUS, REFRESH, NEXT, ROW };
static int pressed, pressed_mode;

static int hit(int x, int y)
{
    if (x < 0 || x >= SIDE || y < 0 || y >= SIDE) return NONE;
    if (mode == ERROR || (mode != LIST && x >= 355 && y >= 400)) return LIBRARY;
    if (mode == END) return REPLAY;
    if (mode == PLAY || mode == PAUSE) return TOGGLE;
    if (y < 68 && x > 345) return BACK;
    if (y >= 410) {
        if (x < 130 && page) return PREVIOUS;
        if (x >= 230 && x < 350) return REFRESH;
        if (x >= 350 && more) return NEXT;
    } else if (!cursor && y >= 103 && (unsigned)(y - 103) / 60 < count) {
        return ROW + (y - 103) / 60;
    }
    return NONE;
}

static void activate(int button)
{
    switch (button) {
    case LIBRARY: browse(page); break;
    case REPLAY: play(); break;
    case TOGGLE: toggle(); break;
    case BACK:
        if (!dir[3]) { aster_app_exit(0); return; }
        dir[base(dir) - dir - 1] = 0;
        browse(0);
        break;
    case PREVIOUS: browse(page - 1); break;
    case REFRESH: browse(0); break;
    case NEXT: browse(page + 1); break;
    default:
        if (button < ROW || (unsigned)(button - ROW) >= count) return;
        unsigned i = button - ROW;
        aster_snprintf(path, sizeof(path), "%s/%s", dir, rows[i].name);
        if (rows[i].folder) {
            memcpy(dir, path, strlen(path) + 1);
            browse(0);
        } else play();
    }
}

int aster_app_init(void)
{
    aster_display_info_t info = {.size = sizeof(info), .version = 1};
    uint32_t flags = ASTER_SURFACE_F_SCALE_FIT;
    if (!aster_display_get_info(0, &info, sizeof(info)) &&
        info.app_width == SIDE && info.app_height == SIDE) flags = 0;
    const aster_surface_desc_t desc = {sizeof(desc), 1, SIDE, SIDE, ASTER_PIXEL_RGB565, flags};
    int rc = aster_surface_create(&desc, sizeof(desc), &surface);
    if (rc < 0) return rc;
    aster_ge_init(&ge, surface, SIDE, SIDE, ring, sizeof(ring) / sizeof(ring[0]), arena, sizeof(arena));
    aster_app_set_framerate(30);
    return ASTER_OK;
}

void aster_app_start(void)
{
    aster_launch_t launch = {0};
    if (aster_launch_read(&launch, sizeof(launch)) == 0 && launch.kind == ASTER_LAUNCH_FILE) {
        size_t n = launch.length;
        if (n > 4 && n < sizeof(launch.path) &&
            !launch.path[n] && strlen(launch.path) == n &&
            !memcmp(launch.path, "/sd/", 4) && suffix(launch.path)) {
            memcpy(path, launch.path, n + 1);
            size_t folder = base(path) - path - 1;
            memcpy(dir, path, folder);
            dir[folder] = 0;
            play();
            return;
        }
    }
    browse(0);
}

void aster_app_event(const aster_event_t *event)
{
    if (event->type == ASTER_EVENT_FRAME) {
        if (aster_gfx_fonts_pending() > 0) {
            if (mode == LIST) draw_list();
            else if (mode == ERROR) draw_error();
            else refresh_bars();
        }
        if (mode == PLAY) tick();
        else if (mode == LIST && cursor) scan_page();
    } else if (event->type == ASTER_EVENT_TOUCH && event->u.touch.slot == 0) {
        int button = hit(event->u.touch.x, event->u.touch.y);
        if (event->u.touch.action == ASTER_TOUCH_DOWN) {
            pressed = button;
            pressed_mode = mode;
        } else if (mode != pressed_mode || button != pressed) {
            pressed = NONE;
        } else if (event->u.touch.action == ASTER_TOUCH_UP && pressed) {
            pressed = NONE;
            activate(button);
        }
    }
}

void aster_app_pause(void)
{
    pressed = NONE;
    was_playing = mode == PLAY;
    if (was_playing) toggle();
}

void aster_app_resume(void)
{
    if (was_playing && mode == PAUSE) toggle();
    was_playing = 0;
}

void aster_app_stop(void)
{
    close_dir();
    aster_video_stop();
}

void aster_app_destroy(void)
{
    aster_app_stop();
    if (surface) aster_surface_destroy(surface);
    surface = 0;
}
