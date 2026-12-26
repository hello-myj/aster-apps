/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster_imports.h>
#include <aster_gfx_engine.h>
#include <aster/launch.h>

enum { SIDE = 480, ROWS = 5, TOP = 88, STEP = 64, CAP = ASTER_LAUNCH_BYTES, MAX_PATH = 159 };
enum { FILES, CHOOSER, NOTICE };
enum { FIRST, NEXT, PREVIOUS, RESTORE };
enum {
    PAPER = ASTER_WHITE, HEADER = ASTER_RGB565(242, 246, 255),
    INK = ASTER_RGB565(21, 37, 66), MUTED = ASTER_RGB565(81, 100, 127),
    RULE = ASTER_RGB565(223, 230, 241), BLUE = ASTER_RGB565(32, 91, 211),
    PALE = ASTER_RGB565(220, 234, 255), QUIET = ASTER_RGB565(139, 152, 168),
    GOLD = ASTER_RGB565(255, 189, 61), AMBER = ASTER_RGB565(216, 135, 16),
    GREEN = ASTER_RGB565(14, 151, 126), PURPLE = ASTER_RGB565(123, 88, 221),
};

typedef struct {
    char name[CAP];
    bool folder;
} entry_t;

static aster_handle_t surface, cursor;
static aster_ge_t ge;
static aster_gfx_cmd_t commands[144];
static uint8_t arena[2048];
static char dir[CAP] = "/sd", selected[CAP], sizes[ROWS][20];
static entry_t entries[ROWS], boundary;
/* Each level adds at least '/' and a one-byte name to the bounded path. */
static entry_t history[MAX_PATH / 2];
static unsigned depth, count, before, total, eligible, direction;
static aster_handler_t handlers[ROWS + 1];
static unsigned handle_count, handle_page;
static int view, pressed = -1;
static const char *notice, *advice;
static bool directory_error;

size_t strlen(const char *s)
{
    const char *end = s;
    while (*end) ++end;
    return (size_t)(end - s);
}

static const char *leaf(const char *s)
{
    const char *name = s;
    for (; *s; ++s) if (*s == '/') name = s + 1;
    return name;
}

static unsigned fold(unsigned c)
{
    return c >= 'A' && c <= 'Z' ? c + 'a' - 'A' : c;
}

static int compare(const entry_t *a, const entry_t *b)
{
    if (a->folder != b->folder) return a->folder ? -1 : 1;
    const uint8_t *x = (const uint8_t *)a->name, *y = (const uint8_t *)b->name;
    int tie = 0;
    for (; *x && *y; ++x, ++y) {
        if (fold(*x) != fold(*y)) return (int)fold(*x) - (int)fold(*y);
        if (!tie) tie = (int)*x - *y;
    }
    return *x == *y ? tie : (int)*x - *y;
}

static bool suffix(const char *name, const char *ext)
{
    size_t n = strlen(name), m = strlen(ext);
    if (n < m) return false;
    for (size_t i = 0; i < m; ++i)
        if (fold((uint8_t)name[n - m + i]) != (uint8_t)ext[i]) return false;
    return true;
}

static bool join(char out[CAP], const char *name)
{
    size_t prefix = strlen(dir), bytes = strlen(name);
    if (!bytes || prefix + 1 + bytes > MAX_PATH) return false;
    memcpy(out, dir, prefix);
    out[prefix] = '/';
    memcpy(out + prefix + 1, name, bytes + 1);
    return true;
}

static void label(int x, int y, int px, unsigned color, const char *s)
{
    aster_ge_text(&ge, x, y, px, color, ASTER_GFX_NOBG, s);
}

static int width(int px, const char *s)
{
    return aster_gfx_text_w(px, s, strlen(s));
}

static void center(int x, int y, int px, unsigned color, const char *s)
{
    label(x - width(px, s) / 2, y, px, color, s);
}

/* Keep the end (including the extension) and elide only whole UTF-8 glyphs. */
static void clipped(int x, int y, int px, unsigned color, int limit, const char *s)
{
    if (width(px, s) <= limit) {
        label(x, y, px, color, s);
        return;
    }
    size_t n = strlen(s), tail = n;
    for (int i = 0; tail && i < 6; ++i) {
        do --tail; while (tail && ((uint8_t)s[tail] & 0xc0) == 0x80);
    }
    int budget = limit - width(px, "...") - width(px, s + tail);
    size_t lo = 0, hi = tail;
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2, end = mid;
        while (end < tail && ((uint8_t)s[end] & 0xc0) == 0x80) ++end;
        if (aster_gfx_text_w(px, s, end) <= budget) lo = end;
        else hi = mid - 1;
    }
    char text[CAP + 4];
    memcpy(text, s, lo);
    memcpy(text + lo, "...", 3);
    memcpy(text + lo + 3, s + tail, n - tail + 1);
    label(x, y, px, color, text);
}

static void button(int x, int y, int w, const char *name, bool active)
{
    aster_ge_rect_r(&ge, x, y, w, 46, active ? BLUE : RULE, 14, 0);
    center(x + w / 2, y + 30, 18, active ? PAPER : MUTED, name);
}

static void icon(int y, const entry_t *item)
{
    if (view == CHOOSER) {
        aster_ge_rect_r(&ge, 22, y - 19, 38, 38, PALE, 10, 0);
        for (int i = 0; i < 4; i++)
            aster_ge_rect_r(&ge, 31 + 12 * (i % 2), y - 10 + 12 * (i / 2), 8, 8,
                            i == 3 ? PURPLE : BLUE, 2, 0);
    } else if (item->folder) {
        aster_ge_rect_r(&ge, 21, y - 15, 18, 9, AMBER, 3, 0);
        aster_ge_rect_r(&ge, 21, y - 11, 40, 26, AMBER, 5, 0);
        aster_ge_rect_r(&ge, 25, y - 7, 32, 10, PAPER, 3, 0);
        aster_ge_rect_r(&ge, 21, y - 4, 40, 19, GOLD, 4, 0);
    } else if (suffix(item->name, ".nes")) {
        aster_ge_rect_r(&ge, 21, y - 14, 40, 28, PURPLE, 9, 0);
        aster_ge_rect(&ge, 28, y - 2, 12, 4, PAPER);
        aster_ge_rect(&ge, 32, y - 6, 4, 12, PAPER);
        aster_ge_ellipse(&ge, 48, y + 3, 2, 2, PAPER, 0);
        aster_ge_ellipse(&ge, 54, y - 3, 2, 2, PAPER, 0);
    } else if (suffix(item->name, ".264") || suffix(item->name, ".h264")) {
        aster_ge_rect_r(&ge, 21, y - 14, 40, 28, GREEN, 7, 0);
        aster_ge_tri(&ge, 37, y - 8, 37, y + 8, 49, y, PAPER);
    } else {
        aster_ge_rect_r(&ge, 26, y - 18, 30, 36, PALE, 5, 0);
        aster_ge_rect(&ge, 32, y - 6, 18, 2, BLUE);
        aster_ge_rect(&ge, 32, y, 18, 2, BLUE);
        aster_ge_rect(&ge, 32, y + 6, 12, 2, BLUE);
    }
    for (int i = 0; i < 2; i++) {
        aster_ge_line_aa(&ge, 445 + i, y - 7, 452 + i, y, QUIET);
        aster_ge_line_aa(&ge, 445 + i, y + 7, 452 + i, y, QUIET);
    }
}

static void draw(void)
{
    bool choosing = view == CHOOSER;
    unsigned visible = choosing ? (handle_count > ROWS ? ROWS : handle_count) : count;
    char text[44];
    aster_ge_clear(&ge, PAPER);
    aster_ge_rect(&ge, 0, 0, SIDE, TOP, HEADER);
    aster_ge_rect_r(&ge, 16, 20, 72, 46, PALE, 14, 0);
    center(52, 50, 18, BLUE, depth || view != FILES ? "返回" : "退出");
    label(106, 39, 26, INK, choosing ? "打开方式" : "文件");
    clipped(106, 66, 16, MUTED, 267, view == FILES ? dir : leaf(selected));
    button(392, 20, 72, "刷新", true);
    if (view == NOTICE) {
        aster_ge_ellipse(&ge, 240, 166, 30, 30, PALE, 0);
        center(240, 178, 32, BLUE, "!");
        center(240, 249, 26, INK, notice);
        center(240, 290, 18, MUTED, advice);
        button(150, 349, 180, "返回列表", true);
    } else if (cursor || !visible || directory_error) {
        aster_ge_rect_r(&ge, 211, 158, 27, 13, AMBER, 5, 0);
        aster_ge_rect_r(&ge, 211, 165, 58, 33, AMBER, 6, 0);
        aster_ge_rect_r(&ge, 216, 170, 48, 14, PAPER, 4, 0);
        aster_ge_rect_r(&ge, 211, 175, 58, 23, GOLD, 5, 0);
        center(240, 236, 24, INK, cursor ? "正在读取" :
               directory_error ? "无法读取目录" : "此文件夹为空");
        if (directory_error) center(240, 278, 18, MUTED, "请检查 SD 卡和文件权限，然后刷新");
    } else {
        for (unsigned i = 0; i < visible; ++i) {
            int y = TOP + STEP * i + STEP / 2;
            if (pressed == (int)i) aster_ge_rect(&ge, 0, y - 32, SIDE, STEP, HEADER);
            icon(y, &entries[i]);
            if (choosing) {
                const aster_handler_t *h = &handlers[i];
                clipped(81, y - 2, 20, INK, 344, h->name[0] ? h->name : h->id);
                clipped(81, y + 20, 14, MUTED, 344, h->id);
            } else {
                int right = 421;
                if (sizes[i][0]) {
                    int left = right - width(16, sizes[i]);
                    label(left, y + 6, 16, MUTED, sizes[i]);
                    right = left - 15;
                }
                clipped(81, y + 8, 20, INK, right - 81, entries[i].name);
            }
            if (i + 1 < visible) aster_ge_rect(&ge, 81, y + 31, 379, 1, RULE);
        }
    }
    if (view != NOTICE) {
        aster_ge_rect(&ge, 0, 408, SIDE, 72, HEADER);
        unsigned page = choosing ? handle_page : before / ROWS;
        bool more = choosing ? handle_count > ROWS : before + count < total;
        bool ready = !cursor && !directory_error;
        button(16, 421, 118, "上一页", ready && page);
        button(346, 421, 118, "下一页", ready && more);
        if (choosing) aster_snprintf(text, sizeof(text), "第 %u 页", page + 1);
        else if (!ready) text[0] = 0;
        else if (total > ROWS) aster_snprintf(text, sizeof(text), "%u / %u", page + 1,
                                               1 + (total - 1) / ROWS);
        else aster_snprintf(text, sizeof(text), "%u 项", total);
        center(240, 451, 18, MUTED, text);
    }
    aster_ge_present(&ge);
}

static void close_dir(void)
{
    if (cursor) aster_fs_closedir(cursor);
    cursor = 0;
}

/* Page through arbitrarily large directories without keeping a directory
 * index in linear memory. Keep the five nearest names on the requested
 * side of the previous page boundary, regardless of FAT enumeration order. */
static void insert(const entry_t *item)
{
    total++;
    if (direction != FIRST) {
        int side = compare(item, &boundary);
        if ((direction == NEXT && side <= 0) || (direction == PREVIOUS && side >= 0) ||
            (direction == RESTORE && side < 0)) return;
    }
    eligible++;
    unsigned pos = 0;
    while (pos < count && compare(&entries[pos], item) < 0) pos++;
    if (count == ROWS) {
        if (direction == PREVIOUS) {
            if (!pos) return;
            memmove(entries, entries + 1, (pos - 1) * sizeof(*entries));
            entries[pos - 1] = *item;
            return;
        }
        if (pos == ROWS) return;
        count--;
    }
    memmove(entries + pos + 1, entries + pos, (count - pos) * sizeof(*entries));
    entries[pos] = *item;
    count++;
}

static void metadata(unsigned i)
{
    char path[CAP];
    aster_stat_t st = {.size = sizeof(st), .version = 1};
    sizes[i][0] = 0;
    if (entries[i].folder || !join(path, entries[i].name) ||
        aster_fs_stat(path, strlen(path), &st, sizeof(st))) return;
    const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    uint64_t size = st.filesize;
    unsigned scale = 0;
    while (size >= 1024 && scale < 4) {
        size /= 1024;
        scale++;
    }
    aster_snprintf(sizes[i], sizeof(sizes[i]), "%u %s", (unsigned)size, units[scale]);
}

static void browse(unsigned how);

static void scan(void)
{
    for (unsigned step = 0; cursor && step < 24; ++step) {
        entry_t item = {0};
        uint32_t folder = 0;
        int n = aster_fs_dir_next(cursor, item.name, sizeof(item.name), &folder);
        if (n <= 0 || n >= CAP) {
            close_dir();
            directory_error = n != 0;
            if (!directory_error && !count && total && direction != FIRST) {
                browse(FIRST); /* Entries vanished between two scans. */
                return;
            }
            before = direction == PREVIOUS ? eligible - count : total - eligible;
            if (!directory_error)
                for (unsigned i = 0; i < count; ++i) metadata(i);
            draw();
            return;
        }
        item.name[n] = 0;
        if ((n == 1 && item.name[0] == '.') ||
            (n == 2 && !memcmp(item.name, "..", 2))) continue;
        bool safe = true;
        for (int j = 0; j < n; ++j) {
            unsigned c = (uint8_t)item.name[j];
            if (c < 32 || c == '/' || c == '\\') safe = false;
        }
        if (!safe) continue;
        item.folder = folder != 0;
        if (!depth && item.folder && n == 5 && suffix(item.name, "aster")) continue;
        insert(&item);
    }
}

static void browse(unsigned how)
{
    close_dir();
    if (how == NEXT) boundary = entries[count - 1];
    if (how == PREVIOUS) boundary = entries[0];
    direction = how;
    count = before = total = eligible = 0;
    view = FILES;
    directory_error = aster_fs_opendir(dir, strlen(dir), &cursor) != ASTER_OK;
    if (!directory_error) scan();
    if (cursor || directory_error) draw();
}

static void show_notice(const char *title, const char *detail)
{
    view = NOTICE;
    notice = title;
    advice = detail;
    draw();
}

static void file_error(int rc)
{
    if (rc == ASTER_EPERM) show_notice("没有读取权限", "请检查应用的文件和 SD 卡权限");
    else if (rc == ASTER_ENOTSUP || rc == ASTER_EABI)
        show_notice("此设备暂不支持打开文件", "请检查系统版本和应用兼容性");
    else if (rc == ASTER_EBUSY) show_notice("系统正忙", "请稍后重试");
    else show_notice("无法打开文件", "文件或应用可能已移除，请刷新列表");
}

static bool file_present(void)
{
    aster_stat_t st = {.size = sizeof(st), .version = 1};
    int rc = aster_fs_stat(selected, strlen(selected), &st, sizeof(st));
    if (rc == ASTER_OK && !(st.mode & ASTER_STAT_DIR)) return true;
    file_error(rc);
    return false;
}

static void launch(const aster_handler_t *app)
{
    /* A removable volume may have changed while the chooser was visible. */
    if (view == CHOOSER && !file_present()) return;
    int rc = aster_file_open(selected, strlen(selected), app->id, strlen(app->id));
    if (rc != ASTER_OK) file_error(rc);
}

static void choose(unsigned page)
{
    handle_count = 0;
    handle_page = page;
    for (; handle_count <= ROWS; ++handle_count) {
        aster_handler_t *app = &handlers[handle_count];
        int rc = aster_file_handler(selected, strlen(selected), page * ROWS + handle_count, app);
        if (rc == ASTER_ENOENT || (rc == ASTER_EINVAL && !page && !handle_count)) break;
        if (rc != ASTER_OK) { file_error(rc); return; }
        app->id[sizeof(app->id) - 1] = 0;
        app->name[sizeof(app->name) - 1] = 0;
        if (!app->id[0]) { file_error(ASTER_ECORRUPT); return; }
    }
    if (!handle_count) {
        show_notice("没有可用的打开方式", "请安装支持该格式的应用");
    } else if (!page && handle_count == 1) {
        launch(&handlers[0]);
    } else {
        view = CHOOSER;
        draw();
    }
}

static void select_entry(unsigned index)
{
    const entry_t *item = &entries[index];
    if (!join(selected, item->name)) {
        memcpy(selected, item->name, sizeof(selected));
        show_notice("路径过长", "请在电脑上缩短文件名或文件夹名称");
        return;
    }
    if (item->folder) {
        history[depth++] = entries[0];
        memcpy(dir, selected, strlen(selected) + 1);
        browse(FIRST);
    } else if (file_present()) choose(0);
}

static void back(void)
{
    if (view != FILES) {
        view = FILES;
        draw();
    } else if (depth) {
        dir[leaf(dir) - dir - 1] = 0;
        boundary = history[--depth];
        browse(RESTORE);
    } else {
        close_dir();
        aster_app_exit(0);
    }
}

enum { BACK = ROWS, REFRESH, LEFT, RIGHT };

static int hit(unsigned x, unsigned y)
{
    if (x >= SIDE || y >= SIDE) return -1;
    if (y < TOP) return x < 100 ? BACK : x >= 380 ? REFRESH : -1;
    if (view == NOTICE)
        return x >= 142 && x < 338 && y >= 339 && y < 405 ? BACK : -1;
    if (cursor || directory_error) return -1;
    if (y >= 408) return x < 146 ? LEFT : x >= 334 ? RIGHT : -1;
    unsigned index = (y - TOP) / STEP;
    if (index < (view == CHOOSER ? handle_count : count)) return (int)index;
    return -1;
}

static void activate(int target)
{
    if (target == BACK) back();
    else if (target == REFRESH) browse(FIRST);
    else if (view == CHOOSER) {
        if (target == LEFT) { if (handle_page) choose(handle_page - 1); }
        else if (target == RIGHT) { if (handle_count > ROWS) choose(handle_page + 1); }
        else launch(&handlers[target]);
    } else if (target == LEFT) {
        if (before) browse(PREVIOUS);
    } else if (target == RIGHT) {
        if (before + count < total) browse(NEXT);
    } else select_entry((unsigned)target);
}

int aster_app_init(void)
{
    aster_display_info_t info = {.size = sizeof(info), .version = 1};
    uint32_t flags = ASTER_SURFACE_F_SCALE_FIT;
    if (!aster_display_get_info(0, &info, sizeof(info)) &&
        info.app_width == SIDE && info.app_height == SIDE) flags = ASTER_SURFACE_F_PANEL_CANVAS;
    const aster_surface_desc_t desc = {sizeof(desc), 1, SIDE, SIDE, ASTER_PIXEL_RGB565, flags};
    int rc = aster_surface_create(&desc, sizeof(desc), &surface);
    if (rc) return rc;
    aster_ge_init(&ge, surface, SIDE, SIDE, commands, sizeof(commands) / sizeof(*commands),
                  arena, sizeof(arena));
    aster_app_set_framerate(20);
    return ASTER_OK;
}

void aster_app_start(void) { browse(FIRST); }

void aster_app_event(const aster_event_t *event)
{
    if (event->type == ASTER_EVENT_FRAME) {
        if (cursor) scan();
        else if (aster_gfx_fonts_pending() > 0) draw();
    } else if (event->type == ASTER_EVENT_TOUCH && !event->u.touch.slot) {
        int target = hit(event->u.touch.x, event->u.touch.y);
        if (event->u.touch.action == ASTER_TOUCH_DOWN) {
            pressed = target;
            if (pressed >= 0 && pressed < ROWS) draw();
        } else if (event->u.touch.action == ASTER_TOUCH_UP) {
            int prior = pressed;
            pressed = -1;
            if (prior >= 0 && prior == target) activate(prior);
            else if (prior >= 0 && prior < ROWS) draw();
        }
    }
}

void aster_app_pause(void)
{
    pressed = -1;
    close_dir();
}

void aster_app_resume(void) { browse(FIRST); }
void aster_app_stop(void) { close_dir(); }

void aster_app_destroy(void)
{
    close_dir();
    if (surface) aster_surface_destroy(surface);
    surface = 0;
}
