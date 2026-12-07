/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "book.h"
#include "scroll.h"

#include <aster_gfx_engine.h>

#define RGB(hex) ASTER_RGB565(((hex) >> 16) & 255, ((hex) >> 8) & 255, (hex) & 255)
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define MARKS 16
#define PAGE_LINES 32
#define SYSTEM_EDGE 28
#define WIDTH_CACHE 1024
#define CATALOG_HEIGHT 300
#define READER_TITLE_WIDTH 130

typedef struct {
    uint32_t bytes, offset, mark_count, marks[MARKS];
} Progress;

typedef struct {
    char path[BOOK_PATH_BYTES], name[120];
    uint32_t key;
    Progress progress;
} Entry;

typedef struct { uint32_t version, font, wide, theme, recent; } Preferences;
typedef struct { char text[BOOK_TEXT_BYTES]; int indent; } Line;
typedef struct { uint32_t start, end; unsigned count; Line lines[PAGE_LINES]; } Page;
typedef struct { uint16_t paper, ink, muted, line, panel, accent, on_accent; } Palette;
typedef struct { uint32_t key; int16_t width; } GlyphWidth;
typedef struct { size_t key; char text[BOOK_TEXT_BYTES]; } Caption;
typedef struct {
    Scroll *scroll;
    size_t count;
    int top, bottom, row, right;
} List;

static const Palette themes[] = {
    {RGB(0xf2e7cf), RGB(0x302b24), RGB(0x645849), RGB(0xd3c5a9), RGB(0xf8eed9), RGB(0x485539), RGB(0xfff9eb)},
    {RGB(0xf7f7f1), RGB(0x282d27), RGB(0x586353), RGB(0xd5dbcf), RGB(0xfffef8), RGB(0x485539), RGB(0xfff9eb)},
    {RGB(0x151916), RGB(0xdde1d4), RGB(0xb0b8a8), RGB(0x3c4840), RGB(0x222b25), RGB(0xbbc998), RGB(0x1d2519)},
};
static const char novels_path[] = "/sd/books";
static const char prefs_key[] = "reader.preferences";
static const unsigned default_faces[] = {20, 24, 28};
static const unsigned small_faces[] = {16, 18, 20};
static const uint16_t shelf_bg = RGB(0x111916), shelf_card = RGB(0x25332a),
    shelf_main = RGB(0xedf0e9), shelf_muted = RGB(0xa6b3a9), shelf_line = RGB(0x34413b),
    shelf_button = RGB(0xd4dfac), shelf_on_button = RGB(0x213325), shelf_book = RGB(0x8da8a2);

enum Overlay { NONE, TOOLS, CONTENTS, STYLES, IMPORT };
enum MotionKind { STILL, PANEL_IN, PANEL_OUT };
enum TouchMode { TOUCH_TAP, TOUCH_READER, TOUCH_LIST, TOUCH_THUMB };
enum PageCue { NO_CUE, PREVIOUS_PAGE, NEXT_PAGE, FIRST_PAGE, LAST_PAGE };
enum { MOTION_SCALE = 1024 };

typedef struct {
    enum MotionKind kind;
    enum Overlay panel;
    uint64_t started;
    unsigned duration;
} Motion;

static enum Overlay overlay;
static Motion motion;
static uint64_t now_ms;
static Preferences prefs = {1, 1, 0, 0, 0};
static Entry *library;
static size_t library_count, library_capacity, recent, selected;
static size_t import_count;
static int import_status, show_marks, reading, browsing, dirty = 1;
static int width, height, margin;
static int touch_slot = -1, down_x, down_y, last_y, dragged, thumb_grab;
static enum TouchMode touch_mode;
static int frame_rate = 30, progress_pending;
static uint64_t progress_due, cue_until;
static enum PageCue page_cue;
static Scroll library_scroll, contents_scroll;
static uint32_t trail[72], trail_count;
static uint32_t prior_limit;
static Book book = {.file = ASTER_HANDLE_INVALID};
static Page page, ahead, previous;
static GlyphWidth glyphs[WIDTH_CACHE];
static Caption captions[32];
static aster_handle_t directory = ASTER_HANDLE_INVALID, surface = ASTER_HANDLE_INVALID;
static aster_ge_t graphics;
static aster_gfx_cmd_t commands[192];
static uint8_t arena[8192];

static int sx(int unit) { return width * unit / 460; }
static int sy(int unit) { return height * unit / 460; }
static int magnitude(int value) { return value < 0 ? -value : value; }

static int list_bottom(void)
{
    return height - (sy(33) > SYSTEM_EDGE ? sy(33) : SYSTEM_EDGE + 1);
}

static List catalog_list(void)
{
    size_t count = show_marks ? library[selected].progress.mark_count : book.chapter_count;
    return (List){&contents_scroll, count, height - sy(CATALOG_HEIGHT) + sy(92), list_bottom(), sy(43),
                  width - margin - sx(15)};
}

static List books_list(void)
{
    int hit_width = sx(48) > 34 ? sx(48) : 34;
    return (List){&library_scroll, library_count, sy(78), list_bottom(), sy(54), width - hit_width};
}

static List active_list(void)
{
    if (reading && overlay == CONTENTS && motion.kind == STILL)
        return catalog_list();
    if (!reading && browsing && overlay == NONE)
        return books_list();
    return (List){0};
}

static int list_limit(List list)
{
    int limit = (int)list.count * list.row - (list.bottom - list.top);
    return limit > 0 ? limit : 0;
}

static int thumb_height(List list)
{
    int span = list.bottom - list.top;
    int size = span * span / (span + list_limit(list));
    return size > sy(24) ? size : sy(24);
}

static int thumb_top(List list)
{
    int limit = list_limit(list);
    return list.top + (limit ? (int)((int64_t)scroll_position(list.scroll) *
                       (list.bottom - list.top - thumb_height(list)) / limit) : 0);
}

static void move_thumb(List list, int y)
{
    int track = list.bottom - list.top - thumb_height(list);
    int position = track > 0 ? (int)((int64_t)(y - thumb_grab - list.top) * list_limit(list) / track) : 0;
    scroll_to(list.scroll, position, list_limit(list));
    dirty = 1;
}

static void pace(void)
{
    List list = active_list();
    int moving = list.scroll && ((touch_slot >= 0 && (touch_mode == TOUCH_LIST || touch_mode == TOUCH_THUMB)) ||
                                 list.scroll->velocity);
    int target = motion.kind != STILL || moving || reading ? 60 : 30;
    if (target != frame_rate) {
        aster_app_set_framerate(target);
        frame_rate = target;
    }
}

static void start_motion(enum MotionKind kind, enum Overlay panel, unsigned duration)
{
    motion = (Motion){kind, panel, now_ms, duration};
    dirty = 1;
    pace();
}

static void finish_motion(void)
{
    if (motion.kind != STILL) {
        motion.kind = STILL;
        dirty = 1;
        pace();
    }
}

static int motion_remaining(void)
{
    uint64_t elapsed = now_ms - motion.started;
    if (elapsed >= motion.duration)
        return 0;
    int t = (int)((motion.duration - elapsed) * MOTION_SCALE / motion.duration);
    return t * t / MOTION_SCALE;
}

static void show_panel(enum Overlay next)
{
    enum Overlay previous = overlay;
    if (previous == next)
        return;
    overlay = next;
    if (next == NONE)
        start_motion(PANEL_OUT, previous, 150);
    else
        start_motion(PANEL_IN, next, 190);
}

static int panel_height(enum Overlay panel)
{
    switch (panel) {
    case TOOLS: return sy(54);
    case STYLES: return sy(201);
    case CONTENTS: return sy(CATALOG_HEIGHT);
    case IMPORT: return sy(181);
    default: return 0;
    }
}

static int panel_shift(enum Overlay panel)
{
    if (motion.panel != panel)
        return 0;
    if (motion.kind == PANEL_OUT)
        return panel_height(panel) * (MOTION_SCALE - motion_remaining()) / MOTION_SCALE;
    if (motion.kind == PANEL_IN)
        return panel_height(panel) * motion_remaining() / MOTION_SCALE;
    return 0;
}

static int font(int size)
{
    return width >= 350 ? size : size >= 24 ? 20 : size >= 20 ? 18 : 14;
}

static unsigned body_font(void)
{
    return (width >= 350 ? default_faces : small_faces)[prefs.font];
}

static void rect(int x, int y, int w, int h, uint16_t color)
{
    if (w > 0 && h > 0)
        aster_ge_rect(&graphics, x, y, w, h, color);
}

static void rounded(int x, int y, int w, int h, uint16_t color)
{
    aster_ge_rect_r(&graphics, x, y, w, h, color, sx(9), 0);
}

static void text(int x, int y, unsigned px, uint16_t color, const char *label)
{
    aster_ge_text(&graphics, x, y + aster_text_asc(px), px, color, ASTER_GFX_NOBG, label);
}

static void fit(int x, int y, int w, unsigned px, uint16_t color, const char *label)
{
    char buf[160];
    aster_text_elide(px, label, strlen(label), w, buf, sizeof(buf));
    text(x, y, px, color, buf);
}

static void center(int x, int y, int w, int h, unsigned px, uint16_t color, const char *label)
{
    int advance = aster_gfx_text_w(px, label, strlen(label));
    text(x + (w - advance) / 2, y + (h - (int)aster_text_line_h(px)) / 2, px, color, label);
}

static void right(int edge, int y, unsigned px, uint16_t color, const char *label)
{
    int advance = aster_gfx_text_w(px, label, strlen(label));
    text(edge - advance, y, px, color, label);
}

static uint32_t hash(const char *s)
{
    uint32_t h = 2166136261u;
    while (*s) h = (h ^ (uint8_t)*s++) * 16777619u;
    return h;
}

static void progress_key(char key[24], const Entry *entry)
{
    aster_snprintf(key, 24, "book.%08x", entry->key);
}

static void save_preferences(void)
{
    aster_kv_set(prefs_key, sizeof(prefs_key) - 1, &prefs, sizeof(prefs));
}

static void mark_progress(void)
{
    library[selected].progress.offset = page.start;
    progress_pending = 1;
    progress_due = now_ms + 500;
}

static void save_progress(void)
{
    if (!progress_pending)
        return;
    const Entry *entry = &library[selected];
    char key[24];
    progress_key(key, entry);
    if (aster_kv_set(key, strlen(key), &entry->progress, sizeof(entry->progress)) >= 0)
        progress_pending = 0;
    else
        progress_due = now_ms + 1500;
}

static int add_book(const char *path, const char *name)
{
    if (library_count == library_capacity) {
        size_t capacity = library_capacity ? library_capacity * 2 : 12;
        Entry *entries = realloc(library, capacity * sizeof(*entries));
        if (!entries)
            return 0;
        library = entries;
        library_capacity = capacity;
    }
    Entry value = {.key = hash(path)};
    Entry *entry = &value;
    aster_snprintf(entry->name, sizeof(entry->name), "%s", name);
    aster_snprintf(entry->path, sizeof(entry->path), "%s", path);
    aster_stat_t stat = {.size = sizeof(stat), .version = 1};
    if (aster_fs_stat(path, strlen(path), &stat, sizeof(stat)) < 0 || !stat.filesize || stat.filesize > INT32_MAX)
        return 0;
    char key[24];
    progress_key(key, entry);
    int n = aster_kv_get(key, strlen(key), &entry->progress, sizeof(entry->progress));
    if (n != sizeof(entry->progress) || entry->progress.bytes != stat.filesize ||
        entry->progress.mark_count > MARKS || entry->progress.offset >= stat.filesize)
        entry->progress = (Progress){.bytes = (uint32_t)stat.filesize};
    size_t at = library_count;
    while (at && strcmp(library[at - 1].name, name) > 0)
        at--;
    if (at < library_count) {
        if (reading && at <= selected)
            selected++;
        if (at <= recent && library[recent].key == prefs.recent)
            recent++;
        memmove(library + at + 1, library + at, (library_count - at) * sizeof(*library));
    }
    library[at] = value;
    if (prefs.recent == entry->key)
        recent = at;
    library_count++;
    return 1;
}

static void close_directory(void)
{
    if (directory != ASTER_HANDLE_INVALID) {
        aster_fs_closedir(directory);
        directory = ASTER_HANDLE_INVALID;
    }
}

static void start_scan(void)
{
    close_directory();
    library_count = recent = import_count = 0;
    scroll_to(&library_scroll, 0, 0);
    import_status = 0;
    if (aster_fs_opendir(novels_path, sizeof(novels_path) - 1, &directory) < 0) {
        directory = ASTER_HANDLE_INVALID;
        import_status = 1;
    }
    dirty = 1;
}

static void scan_step(void)
{
    for (int i = 0; i < 8 && directory != ASTER_HANDLE_INVALID; i++) {
        char name[BOOK_PATH_BYTES];
        uint32_t is_dir;
        int length = aster_fs_dir_next(directory, name, sizeof(name) - 1, &is_dir);
        if (length <= 0) {
            close_directory();
            import_status = length == 0 ? 2 : 3;
            if (length == 0)
                aster_printf("reader: %u TXT books on SD", (unsigned)import_count);
            dirty = 1;
            return;
        }
        if (is_dir || length < 5 || length >= (int)(sizeof(name) - sizeof(novels_path)))
            continue;
        const char *ext = name + length - 4;
        if (ext[0] != '.' || (ext[1] | 32) != 't' || (ext[2] | 32) != 'x' || (ext[3] | 32) != 't')
            continue;
        name[length] = '\0';
        char path[BOOK_PATH_BYTES];
        aster_snprintf(path, sizeof(path), "%s/%s", novels_path, name);
        name[length - 4] = '\0';
        if (add_book(path, name)) {
            import_count++;
            dirty = 1;
        }
    }
}

static unsigned progress(uint32_t raw, uint32_t total)
{
    return total ? (unsigned)((uint64_t)raw * 100 / total) : 0;
}

static int line_height(void)
{
    unsigned px = body_font();
    return (int)aster_text_line_h(px) + (prefs.wide ? 9 : 3);
}

static int glyph_width(unsigned px, uint32_t cp, const char *utf8, uint32_t length)
{
    uint32_t key = (cp << 6) | px;
    GlyphWidth *cached = &glyphs[(key * 2654435761u) >> 22];
    if (cached->key == key)
        return cached->width;
    int advance = aster_gfx_text_w(px, utf8, length);
    if (advance > 0)
        *cached = (GlyphWidth){key, (int16_t)advance};
    return advance;
}

/* Same wrap rules as aster_text_line, with measured advances reused across
 * pages so the common Han characters don't cross the ABI for every glyph. */
static uint32_t wrap_line(unsigned px, const char *text, uint32_t length, int available,
                          uint32_t *drawn)
{
    uint32_t offset = 0, boundary = 0, kind = ASTER_TB_NONE;
    int used = 0, no_end = 0;
    while (offset < length && text[offset] != '\n') {
        uint32_t count = aster_utf8_len(text + offset);
        uint32_t cp = aster_utf8_cp(text + offset, count);
        if (offset && !no_end) {
            uint32_t candidate = aster_text_brk(cp);
            if (candidate != ASTER_TB_NONE) {
                boundary = offset;
                kind = candidate;
            }
        }
        int advance = glyph_width(px, cp, text + offset, count);
        if (advance < 0)
            break;
        if (offset && used + advance > available) {
            *drawn = boundary ? boundary : offset;
            return kind == ASTER_TB_SPACE ? aster_text_skip_sp(text, boundary, length) : *drawn;
        }
        used += advance;
        no_end = aster_text_no_end(cp);
        offset += count;
    }
    *drawn = offset;
    return offset < length && text[offset] == '\n' ? offset + 1 : offset;
}

static void layout(Page *out, uint32_t from, uint32_t limit)
{
    out->start = out->end = from;
    out->count = 0;
    unsigned px = body_font();
    unsigned max_lines = (height - sy(55) - sy(44)) / line_height();
    char str[BOOK_TEXT_BYTES];
    uint32_t origin[BOOK_TEXT_BYTES];
    uint32_t at = from;
    uint32_t len = 0, cursor = 0;
    while (at < limit && out->count < max_lines && out->count < PAGE_LINES) {
        if (cursor == len || (len - cursor < BOOK_TEXT_BYTES / 2 &&
                              str[len - 1] != '\n' && origin[len] < limit)) {
            len = book_fragment(&book, at, limit, str, origin);
            cursor = 0;
        }
        if (cursor == len)
            break;
        const char *line = str + cursor;
        int paragraph = book_is_paragraph_start(&book, at);
        if (paragraph && book_is_chapter(line)) {
            if (out->count)
                break;
            at = origin[len];
            cursor = len;
            continue;
        }
        if (!out->count && line[0] == '\n') {
            at = origin[++cursor];
            continue;
        }
        Line *row = &out->lines[out->count];
        row->indent = paragraph && line[0] != '\n' && line[0] != ' ' && strncmp(line, "　", 3) ? (int)px * 2 : 0;
        uint32_t drawn = 0;
        uint32_t skip = wrap_line(px, line, len - cursor, width - 2 * margin - row->indent, &drawn);
        if (!skip)
            break;
        memcpy(row->text, line, drawn);
        row->text[drawn] = '\0';
        cursor += skip;
        at = origin[cursor];
        out->count++;
    }
    out->end = at;
}

static void rebuild(void)
{
    layout(&page, page.start, prior_limit ? prior_limit : book.size);
    ahead.start = previous.start = UINT32_MAX;
}

static void jump(uint32_t to)
{
    prior_limit = trail_count = 0;
    page = (Page){.start = to};
    ahead.start = previous.start = UINT32_MAX;
    page_cue = NO_CUE;
    overlay = NONE;
    finish_motion();
    mark_progress();
    dirty = 1;
}

static void open_book(size_t index)
{
    if (book_open(&book, library[index].path) < 0) {
        import_status = 4;
        show_panel(IMPORT);
        dirty = 1;
        return;
    }
    recent = selected = index;
    memset(captions, 0, sizeof(captions));
    aster_printf("reader: opened %u-byte %s text", book.size, book.gbk ? "GBK" : "UTF-8");
    prefs.recent = library[index].key;
    save_preferences();
    reading = 1;
    pace();
    uint32_t offset = library[index].progress.offset;
    jump(offset < book.first || offset >= book.size ? book.first : offset);
}

static void turn(int direction)
{
    if (!page.count || overlay == STYLES || overlay == CONTENTS)
        return;
    int at_edge = direction > 0 ? page.end <= page.start || page.end >= book.size : page.start <= book.first;
    page_cue = direction > 0 ? (at_edge ? LAST_PAGE : NEXT_PAGE) : (at_edge ? FIRST_PAGE : PREVIOUS_PAGE);
    cue_until = now_ms + 950;
    overlay = NONE;
    finish_motion();
    dirty = 1;
    if (at_edge)
        return;
    if (direction > 0) {
        previous = page;
        if (trail_count == COUNT(trail)) {
            memmove(trail, trail + 1, (COUNT(trail) - 1) * sizeof(*trail));
            --trail_count;
        }
        trail[trail_count++] = page.start;
        uint32_t next = page.end;
        prior_limit = 0;
        if (ahead.start == next)
            page = ahead;
        else
            layout(&page, next, book.size);
        ahead.start = UINT32_MAX;
    } else {
        uint32_t end = page.start;
        uint32_t start;
        if (trail_count)
            start = trail[--trail_count];
        else {
            start = book_previous_anchor(&book, end);
            for (uint32_t next = start; next < end;) {
                layout(&ahead, next, end);
                if (ahead.end <= next || ahead.end >= end)
                    break;
                if (ahead.count)
                    start = ahead.end;
                next = ahead.end;
            }
        }
        ahead = page;
        prior_limit = end;
        if (previous.start == start && previous.end == end)
            page = previous;
        else
            layout(&page, start, end);
        previous.start = UINT32_MAX;
    }
    mark_progress();
}

static int marked(void)
{
    Progress *p = &library[selected].progress;
    for (uint32_t i = 0; i < p->mark_count; i++)
        if (p->marks[i] == page.start)
            return (int)i;
    return -1;
}

static void toggle_mark(void)
{
    Progress *p = &library[selected].progress;
    int index = marked();
    if (index >= 0) {
        memmove(p->marks + index, p->marks + index + 1, (p->mark_count - index - 1) * sizeof(*p->marks));
        p->mark_count--;
    } else if (p->mark_count < MARKS)
        p->marks[p->mark_count++] = page.start;
    mark_progress();
}

static void leave_book(void)
{
    if (reading)
        save_progress();
    book_close(&book);
    book_release_encoding();
    reading = 0;
    page_cue = NO_CUE;
    progress_pending = 0;
    overlay = NONE;
    finish_motion();
    pace();
    dirty = 1;
}

static void draw_book_row(size_t index, int y, int edge)
{
    const Entry *entry = &library[index];
    int px = font(20), title_x = margin + sx(38);
    rounded(margin, y + sy(9), sx(23), sy(33), shelf_book);
    fit(title_x, y + sy(4), edge - title_x, px, shelf_main, entry->name);
    text(title_x, y + sy(31), font(14), shelf_muted, "SD 卡 · TXT");
    unsigned amount = progress(entry->progress.offset, entry->progress.bytes);
    char label[32];
    aster_snprintf(label, sizeof(label), "读到 %u%%", amount);
    right(edge, y + sy(31), font(14), shelf_muted, entry->progress.offset ? label : "未读");
    rect(margin, y + sy(53), edge - margin, 1, shelf_line);
}

static void draw_scrollbar(List list, uint16_t track, uint16_t thumb, int show_empty)
{
    int limit = list_limit(list);
    if (!limit && !show_empty)
        return;
    int x = width - margin / 2 - sx(2);
    rect(x, list.top, sx(5), list.bottom - list.top, track);
    if (limit)
        rounded(x - sx(2), thumb_top(list), sx(9), thumb_height(list), thumb);
}

static void draw_library(void)
{
    List list = books_list();
    int offset = scroll_position(list.scroll);
    aster_ge_clear(&graphics, shelf_bg);
    for (size_t i = (size_t)(offset / list.row); i < library_count; i++) {
        int y = list.top + (int)i * list.row - offset;
        if (y >= list.bottom)
            break;
        draw_book_row(i, y, list.right);
    }
    rect(0, 0, width, list.top, shelf_bg);
    rect(0, list.bottom, width, height - list.bottom, shelf_bg);
    center(0, sy(8), sx(102), sy(46), font(16), shelf_main, "‹ 书架");
    center(sx(100), sy(8), width - sx(200), sy(46), font(24), shelf_main, "全部书籍");
    center(width - sx(97), sy(8), sx(91), sy(46), font(16), shelf_main, "+ 导入");
    const char *subtitle = library_count ? (list_limit(list) ? "按书名排列 · 上下滑浏览" : "按书名排列") :
                                           "SD 卡 books 目录里还没有小说";
    text(margin, sy(51), font(14), shelf_muted, subtitle);
    char count[24];
    if (touch_slot >= 0 && touch_mode == TOUCH_THUMB)
        aster_snprintf(count, sizeof(count), "%u / %u", (unsigned)(offset / list.row + 1), (unsigned)library_count);
    else
        aster_snprintf(count, sizeof(count), "%u 本", (unsigned)library_count);
    right(width - margin, sy(51), font(14), shelf_muted, count);
    rect(margin, list.top - 1, width - 2 * margin, 1, shelf_line);
    draw_scrollbar(list, shelf_line, shelf_button, 1);
}

static void draw_shelf(void)
{
    aster_ge_clear(&graphics, shelf_bg);
    text(margin, sy(15), font(28), shelf_main, "书架");
    int button_w = sx(80);
    rounded(width - margin - button_w, sy(13), button_w, sy(44), shelf_line);
    rounded(width - margin - button_w + 1, sy(13) + 1, button_w - 2, sy(44) - 2, shelf_bg);
    center(width - margin - button_w, sy(13), button_w, sy(44), font(16), shelf_main, "+ 导入");
    if (!library_count) {
        text(margin, sy(88), font(20), shelf_muted, "将 TXT 小说放入 SD 卡 books 目录");
        return;
    }
    const Entry *entry = &library[recent];
    rounded(margin, sy(72), width - 2 * margin, sy(171), shelf_card);
    int cover_x = margin + sx(16), cover_w = sx(115), cover_y = sy(88), cover_h = sy(138);
    rounded(cover_x, cover_y, cover_w, cover_h, shelf_book);
    rect(cover_x + sx(3), cover_y + sy(5), sx(3), cover_h - sy(10), RGB(0x748e7e));
    aster_ge_tri(&graphics, cover_x + sx(6), cover_y + cover_h - sy(6),
                 cover_x + cover_w - sx(31), cover_y + cover_h - sy(63),
                 cover_x + cover_w - sx(6), cover_y + cover_h - sy(6), RGB(0x547568));
    aster_ge_tri(&graphics, cover_x + sx(7), cover_y + cover_h - sy(6),
                 cover_x + sx(38), cover_y + cover_h - sy(34),
                 cover_x + sx(78), cover_y + cover_h - sy(6), RGB(0x36574c));
    char part[16] = {0};
    size_t length = strlen(entry->name), split = 0;
    for (int i = 0; i < 2 && split < length; i++)
        split += aster_utf8_len(entry->name + split);
    if (split > length) split = length;
    memcpy(part, entry->name, split);
    text(cover_x + sx(15), cover_y + sy(17), font(24), RGB(0x223b35), part);
    fit(cover_x + sx(15), cover_y + sy(45), cover_w - sx(21), font(24), RGB(0x223b35), entry->name + split);
    int x = cover_x + cover_w + sx(17), w = width - margin - sx(16) - x;
    unsigned percentage = progress(entry->progress.offset, entry->progress.bytes);
    char label[32];
    aster_snprintf(label, sizeof(label), "%u%%", percentage);
    int has_recent = prefs.recent == entry->key;
    text(x, sy(88), font(16), shelf_muted, has_recent ? "最近阅读" : "本地小说");
    fit(x, sy(110), w, font(24), shelf_main, entry->name);
    const char *state = entry->progress.offset ? "上次阅读位置" : "从开头阅读";
    fit(x, sy(142), w - sx(42), font(14), shelf_muted, state);
    right(x + w, sy(142), font(14), shelf_muted, label);
    rect(x, sy(168), w, 2, shelf_line);
    rect(x, sy(168), w * (int)percentage / 100, 2, shelf_button);
    rounded(x, sy(181), w, sy(44), shelf_button);
    center(x, sy(181), w, sy(44), font(16), shelf_on_button, has_recent ? "继续阅读" : "打开阅读");
    rounded(margin, sy(254), width - 2 * margin, sy(44), shelf_card);
    text(margin + sx(11), sy(262), font(20), shelf_main, "全部书籍");
    aster_snprintf(label, sizeof(label), "%u 本", (unsigned)library_count);
    right(width - margin - sx(34), sy(267), font(14), shelf_muted, label);
    right(width - margin - sx(11), sy(264), font(18), shelf_button, ">");
    for (size_t i = 0; i < library_count && i < 2; i++)
        draw_book_row(i, sy(306 + (int)i * 54), width - margin);
}

static int panel_top(enum Overlay panel)
{
    return height - panel_height(panel) + panel_shift(panel);
}

static void draw_styles(const Palette *p)
{
    int top = panel_top(STYLES), row_h = sy(48), choice_x = sx(138), gap = sx(6);
    rect(0, top, width, height - top, p->panel);
    rect(0, top, width, 1, p->line);
    text(margin, top + sy(13), font(20), p->ink, "阅读排版");
    right(width - margin, top + sy(14), font(16), p->muted, "收起");
    const char *labels[] = {"字号", "行距", "主题"};
    const char *spacing[] = {"默认", "宽松"};
    const char *colors[] = {"纸色", "日间", "夜间"};
    const unsigned *faces = width >= 350 ? default_faces : small_faces;
    for (int row = 0; row < 3; row++) {
        int y = top + sy(54) + row * row_h;
        text(margin, y + sy(12), font(16), p->ink, labels[row]);
        int total = row == 1 ? 2 : 3;
        int button_w = (width - margin - choice_x - (total - 1) * gap) / total;
        for (int item = 0; item < total; item++) {
            int x = choice_x + item * (button_w + gap), h = row_h - sy(5);
            unsigned active = row == 0 ? prefs.font : row == 1 ? prefs.wide : prefs.theme;
            char size[12];
            aster_snprintf(size, sizeof(size), "%u", faces[item]);
            rounded(x, y, button_w, h, item == (int)active ? p->accent : p->line);
            if (item != (int)active)
                rounded(x + 1, y + 1, button_w - 2, h - 2, p->panel);
            center(x, y, button_w, h, font(16), item == (int)active ? p->on_accent : p->ink,
                   row == 0 ? size : row == 1 ? spacing[item] : colors[item]);
        }
    }
}

static const char *caption(size_t index)
{
    Caption *entry = &captions[index % COUNT(captions)];
    if (entry->key != index + 1) {
        book_chapter_title(&book, index, entry->text);
        entry->key = index + 1;
    }
    return entry->text;
}

static void draw_chapter_label(int x, int y, int available, int row, uint16_t ink, const char *title)
{
    unsigned px = font(16);
    uint32_t length = strlen(title), shown;
    if (row < 2 * aster_text_line_h(px)) {
        fit(x, y + (row - aster_text_line_h(px)) / 2, available, px, ink, title);
        return;
    }
    if (aster_gfx_text_w(px, title, length) <= available) {
        text(x, y + (row - aster_text_line_h(px)) / 2, px, ink, title);
        return;
    }
    uint32_t next = wrap_line(px, title, length, available, &shown);
    char first[BOOK_TEXT_BYTES];
    memcpy(first, title, shown);
    first[shown] = '\0';
    text(x, y + sy(3), px, ink, first);
    fit(x, y + row / 2, available, px, ink, title + next);
}

static void draw_contents(const Palette *p)
{
    int top = panel_top(CONTENTS);
    List list = catalog_list();
    int shift = panel_shift(CONTENTS);
    list.top += shift;
    list.bottom += shift;
    const Progress *pos = &library[selected].progress;
    int offset = scroll_position(list.scroll), cell = list.right - margin;
    size_t current = book.chapter_count && book.chapters[0] <= page.start ?
                     book_chapter_at(&book, page.start) : SIZE_MAX;
    rect(0, top, width, height - top, p->panel);
    for (size_t i = (size_t)(offset / list.row); i < list.count; i++) {
        int y = list.top + (int)i * list.row - offset;
        if (y >= list.bottom || y >= height)
            break;
        size_t index = show_marks && book.chapter_count && book.chapters[0] <= pos->marks[i] ?
                       book_chapter_at(&book, pos->marks[i]) : show_marks ? SIZE_MAX : i;
        int active = show_marks ? pos->marks[i] == page.start : index == current;
        if (active)
            rounded(margin, y + sy(2), cell - sx(6), list.row - sy(4), p->accent);
        const char *label = index == SIZE_MAX ? "正文" : caption(index);
        draw_chapter_label(margin + sx(9), y, cell - sx(show_marks ? 66 : 18), list.row,
                           active ? p->on_accent : p->ink, label);
        if (show_marks) {
            char amount[20];
            aster_snprintf(amount, sizeof(amount), "%u%%", progress(pos->marks[i], book.size));
            right(list.right - sx(15), y + sy(12), font(14), active ? p->on_accent : p->muted, amount);
        }
        if (!active)
            rect(margin + sx(6), y + list.row - 1, cell - sx(12), 1, p->line);
    }
    rect(0, top, width, list.top - top, p->panel);
    rect(0, list.bottom, width, height - list.bottom, p->panel);
    rect(0, top, width, 1, p->line);
    text(margin, top + sy(12), font(20), p->ink, "目录");
    right(width - margin, top + sy(15), font(16), p->ink, "收起");
    char count[24];
    aster_snprintf(count, sizeof(count), "%u 项", (unsigned)list.count);
    right(width - margin - sx(72), top + sy(16), font(14), p->muted, count);
    int tab_w = (width - 2 * margin - sx(8)) / 2;
    for (int i = 0; i < 2; i++) {
        int x = margin + i * (tab_w + sx(8));
        rounded(x, top + sy(49), tab_w, sy(35), i == show_marks ? p->accent : p->line);
        center(x, top + sy(49), tab_w, sy(35), font(16), i == show_marks ? p->on_accent : p->ink,
               i ? "书签" : "章节");
    }
    if (!list.count) {
        const char *message = show_marks ? "这本书还没有书签" : book.scan_done ? "这本书没有章节标题" : "正在建立章节索引";
        text(margin, list.top + sy(13), font(16), p->muted, message);
    }
    if (!show_marks && !book.scan_done)
        text(margin, list.bottom + sy(5), font(14), p->muted, "正在建立章节索引…");
    draw_scrollbar(list, p->line, p->accent, 0);
}

static enum Overlay drawn_panel(void)
{
    return motion.kind == PANEL_OUT ? motion.panel : overlay;
}

static void draw_reader(void)
{
    const Palette *p = &themes[prefs.theme];
    enum Overlay panel = drawn_panel();
    aster_ge_clear(&graphics, p->paper);
    int title_inset = font(14) + 3;
    text(margin, sy(13), font(14), p->ink, "‹");
    fit(margin + title_inset, sy(13), sx(READER_TITLE_WIDTH) - title_inset,
        font(14), p->ink, library[selected].name);
    char title[112];
    const char *chapter = book.chapter_count && book.chapters[0] <= page.start ?
                          caption(book_chapter_at(&book, page.start)) : "正文";
    aster_text_elide(font(14), chapter, strlen(chapter), width - 2 * margin - sx(READER_TITLE_WIDTH + 12),
                    title, sizeof(title));
    right(width - margin, sy(13), font(14), p->muted, title);
    rect(margin, sy(45), width - 2 * margin, 1, p->line);
    unsigned px = body_font();
    int step = line_height();
    int body_bottom = panel == CONTENTS ? panel_top(panel) : height;
    for (unsigned i = 0; i < page.count; i++) {
        int y = sy(55) + (int)i * step;
        if (y >= body_bottom)
            break;
        text(margin + page.lines[i].indent, y, px, p->ink, page.lines[i].text);
    }
    rect(margin, height - sy(42), width - 2 * margin, 1, p->line);
    if (page_cue != NO_CUE) {
        const char *labels[] = {"", "上一页", "下一页", "已到开头", "已到末尾"};
        int w = sx(94) > 66 ? sx(94) : 66;
        int h = aster_text_line_h(font(14)) + 4;
        int y = height - (sy(42) + h) / 2;
        rounded(margin, y, w, h, p->accent);
        center(margin, y, w, h, font(14), p->on_accent, labels[page_cue]);
    } else
        text(margin, height - sy(29), font(14), p->muted, marked() >= 0 ? "已加书签" : "上下滑翻页");
    center(0, height - sy(42), width, sy(42), font(20), p->muted, "···");
    char pct[24];
    aster_snprintf(pct, sizeof(pct), "%u%%", progress(page.end >= book.size ? book.size : page.start, book.size));
    right(width - margin, height - sy(29), font(14), p->muted, pct);
    if (panel_top(panel) >= height)
        return;
    if (panel == TOOLS) {
        const char *items[] = {"‹ 书架", "目录", marked() >= 0 ? "已加书签" : "加书签", "排版"};
        int y = panel_top(TOOLS);
        rect(0, y, width, height - y, p->panel);
        rect(0, y, width, 1, p->line);
        for (int i = 0; i < 4; i++)
            center(width * i / 4, y, width / 4, sy(54), font(16), p->ink, items[i]);
    } else if (panel == STYLES)
        draw_styles(p);
    else if (panel == CONTENTS)
        draw_contents(p);
}

static void draw_import(void)
{
    int top = panel_top(IMPORT);
    if (top >= height)
        return;
    rounded(0, top, width, panel_height(IMPORT), shelf_card);
    text(margin, top + sy(14), font(20), shelf_main, "从 SD 卡导入");
    right(width - margin, top + sy(15), font(16), shelf_muted, "收起");
    text(margin, top + sy(56), font(16), shelf_main, "把 TXT 小说放入 SD 卡的 books 目录。");
    rounded(margin, top + sy(90), width - 2 * margin, sy(45), shelf_button);
    center(margin, top + sy(90), width - 2 * margin, sy(45), font(16), shelf_on_button, "扫描书籍");
    char label[64];
    aster_snprintf(label, sizeof(label), "发现 %u 本本地小说", (unsigned)import_count);
    const char *message = import_status == 0 ? "正在扫描…" : import_status == 1 ? "没有找到 books 目录" :
                          import_status == 3 ? "读取 SD 卡失败" : import_status == 4 ? "小说无法打开" : label;
    text(margin, top + sy(145), font(14), shelf_muted, message);
}

static int render(void)
{
    if (reading)
        draw_reader();
    else {
        if (browsing)
            draw_library();
        else
            draw_shelf();
        if (drawn_panel() == IMPORT) draw_import();
    }
    return aster_ge_present(&graphics);
}

static void show_contents(int marks)
{
    show_panel(CONTENTS);
    show_marks = marks;
    List list = catalog_list();
    int row = marks ? 0 : (int)book_chapter_at(&book, page.start);
    scroll_to(list.scroll, row * list.row, list_limit(list));
    dirty = 1;
}

static void select_item(List list, int x, int y)
{
    if (x < margin || x >= list.right || y < list.top || y >= list.bottom)
        return;
    size_t item = (size_t)(y - list.top + scroll_position(list.scroll)) / list.row;
    if (item >= list.count)
        return;
    if (!reading)
        open_book(item);
    else if (show_marks)
        jump(library[selected].progress.marks[item]);
    else
        jump(book.chapters[item]);
}

static void tap(int x, int y)
{
    if (!reading) {
        if (overlay == IMPORT) {
            int top = panel_top(IMPORT);
            if (y < top || (y < top + sy(55) && x > width - sx(90))) show_panel(NONE);
            else if (y >= top + sy(90) && y < top + sy(135)) start_scan();
        } else if (y < sy(64) && x >= width - sx(110)) show_panel(IMPORT);
        else if (browsing) {
            if (y < sy(54) && x <= sx(104))
                browsing = 0;
            else
                select_item(books_list(), x, y);
        }
        else if (library_count && y >= sy(72) && y < sy(243)) open_book(recent);
        else if (library_count && y >= sy(254) && y < sy(298)) {
            browsing = 1;
            scroll_to(&library_scroll, 0, list_limit(books_list()));
        } else if (y >= sy(306) && y < sy(414)) {
            size_t i = (size_t)(y - sy(306)) / sy(54);
            if (i < library_count && i < 2) open_book(i);
        }
    } else if (overlay == STYLES) {
        int top = panel_top(STYLES);
        if (y < top || (y < top + sy(51) && x > width - sx(85))) show_panel(NONE);
        else if (y >= top + sy(54) && x >= sx(138) && x < width - margin) {
            int row = (y - top - sy(54)) / sy(48);
            int total = row == 1 ? 2 : 3;
            int gap = sx(6), cell = (width - margin - sx(138) - (total - 1) * gap) / total;
            unsigned item = (x - sx(138)) / (cell + gap);
            if (item < (unsigned)total && row >= 0 && row <= 2) {
                if (row == 0) prefs.font = item;
                if (row == 1) prefs.wide = item;
                if (row == 2) prefs.theme = item;
                save_preferences();
                trail_count = prior_limit = 0;
                page.count = 0;
                page.end = page.start;
            }
        }
    } else if (overlay == CONTENTS) {
        int top = panel_top(CONTENTS);
        if (y < top || (y < top + sy(46) && x >= width - sx(85)))
            show_panel(NONE);
        else if (motion.kind == STILL) {
            if (y >= top + sy(49) && y < top + sy(84)) show_contents(x >= width / 2);
            else select_item(catalog_list(), x, y);
        }
    } else if (y < sy(45) && x < margin + sx(READER_TITLE_WIDTH)) {
        browsing = 0;
        leave_book();
    } else if (overlay == TOOLS && y >= panel_top(TOOLS)) {
        switch (x * 4 / width) {
        case 0: leave_book(); break;
        case 1: show_contents(0); break;
        case 2: toggle_mark(); break;
        case 3: show_panel(STYLES); break;
        }
    } else if (y >= sy(47)) {
        if (x >= width / 3 && x < width * 2 / 3)
            show_panel(overlay == TOOLS ? NONE : TOOLS);
        else if (y < height - sy(42))
            turn(x < width / 3 ? -1 : 1);
    }
    dirty = 1;
}

static void read_swipe(int x, int y)
{
    int dx = x - down_x, dy = y - down_y;
    int horizontal = magnitude(dx), vertical = magnitude(dy);
    if (vertical >= 32 && vertical * 4 > horizontal * 5) {
        dragged = 1;
        turn(dy < 0 ? 1 : -1);
    } else if (horizontal >= 32 && horizontal * 4 > vertical * 5) {
        dragged = 1;
        turn(dx < 0 ? 1 : -1);
    }
}

static void touch(const aster_event_t *event)
{
    int x = (int)event->u.touch.x, y = (int)event->u.touch.y;
    if (x >= width) x = width - 1;
    if (y >= height) y = height - 1;
    int slot = (int)event->u.touch.slot;
    uint32_t action = event->u.touch.action;
    List list = active_list();
    if (action == ASTER_TOUCH_DOWN) {
        if (touch_slot >= 0 && touch_slot != slot)
            return;
        touch_slot = slot;
        down_x = x;
        down_y = last_y = y;
        dragged = 0;
        touch_mode = TOUCH_TAP;
        int inside = y > SYSTEM_EDGE && y < height - SYSTEM_EDGE;
        if (inside && list.scroll && y >= list.top && y < list.bottom) {
            dragged = list.scroll->velocity != 0;
            scroll_hold(list.scroll, now_ms);
            touch_mode = TOUCH_LIST;
            if (x >= list.right && list_limit(list)) {
                int top = thumb_top(list), size = thumb_height(list);
                thumb_grab = y >= top && y < top + size ? y - top : size / 2;
                touch_mode = TOUCH_THUMB;
                move_thumb(list, y);
            }
        } else if (inside && reading && (overlay == NONE || overlay == TOOLS) && y >= sy(47) &&
                   y < (overlay == TOOLS ? panel_top(TOOLS) : height - sy(42)))
            touch_mode = TOUCH_READER;
    } else if (touch_slot == slot && (action == ASTER_TOUCH_MOVE || action == ASTER_TOUCH_UP)) {
        if (touch_mode == TOUCH_LIST && list.scroll && (dragged || magnitude(y - down_y) >= 8)) {
            scroll_drag(list.scroll, last_y - y, list_limit(list), now_ms);
            dragged = dirty = 1;
            last_y = y;
        } else if (touch_mode == TOUCH_THUMB && list.scroll) {
            move_thumb(list, y);
            dragged = 1;
        } else if (touch_mode == TOUCH_READER && !dragged) {
            read_swipe(x, y);
        } else if (touch_mode == TOUCH_TAP && (magnitude(x - down_x) >= 15 || magnitude(y - down_y) >= 15)) {
            dragged = 1;
        }
        if (action != ASTER_TOUCH_UP) {
            pace();
            return;
        }
        touch_slot = -1;
        if (touch_mode == TOUCH_LIST && list.scroll)
            scroll_release(list.scroll, now_ms);
        if (!dragged && magnitude(x - down_x) < 15 && magnitude(y - down_y) < 15)
            tap(x, y);
    }
    pace();
}

ASTER_APP_EXPORT int aster_app_init(void)
{
    aster_display_info_t display = {.size = sizeof(display), .version = 1};
    int rc = aster_display_get_info(0, &display, sizeof(display));
    if (rc < 0)
        return rc;
    width = display.app_width;
    height = display.app_height;
    if (width < 240 || height < 240)
        return ASTER_ENOTSUP;
    margin = sx(24);
    aster_surface_desc_t desc = {.size = sizeof(desc), .version = 1, .width = width,
        .height = height, .format = ASTER_PIXEL_RGB565, .flags = ASTER_SURFACE_F_PANEL_CANVAS};
    rc = aster_surface_create(&desc, sizeof(desc), &surface);
    if (rc < 0)
        return rc;
    aster_ge_init(&graphics, surface, width, height, commands, COUNT(commands), arena, sizeof(arena));
    Preferences saved;
    rc = aster_kv_get(prefs_key, sizeof(prefs_key) - 1, &saved, sizeof(saved));
    if (rc == sizeof(saved) && saved.version == 1 && saved.font < 3 && saved.wide < 2 && saved.theme < 3)
        prefs = saved;
    start_scan();
    return aster_app_set_framerate(30);
}

ASTER_APP_EXPORT void aster_app_event(const aster_event_t *event)
{
    if (!event || surface == ASTER_HANDLE_INVALID)
        return;
    now_ms = event->timestamp_ms;
    if (event->type == ASTER_EVENT_TOUCH)
        touch(event);
    else if (event->type == ASTER_EVENT_KEY && event->u.key.pressed && reading) {
        if (event->u.key.code == 105) turn(-1);
        if (event->u.key.code == 106) turn(1);
    } else if (event->type == ASTER_EVENT_FRAME) {
        if (page_cue != NO_CUE && now_ms >= cue_until) {
            page_cue = NO_CUE;
            dirty = 1;
        }
        if (motion.kind != STILL) {
            if (now_ms - motion.started >= motion.duration)
                finish_motion();
            dirty = 1;
        }
        List list = active_list();
        if (list.scroll && touch_slot < 0)
            dirty |= scroll_coast(list.scroll, list_limit(list), now_ms);
        int fonts_changed = aster_gfx_fonts_pending();
        if (reading && !page.count && page.end < book.size && aster_text_ready(body_font())) {
            rebuild();
            dirty = 1;
        }
        if (dirty || fonts_changed) {
            int rc = render();
            if (rc < 0) {
                aster_errfmt("reader render: %d", rc);
                aster_app_exit(rc);
            }
            dirty = 0;
        } else if (reading && overlay != CONTENTS && page.count && page.end < book.size && ahead.start != page.end) {
            layout(&ahead, page.end, book.size);
        } else if (touch_slot < 0 && !list.scroll && reading && progress_pending && now_ms >= progress_due) {
            save_progress();
        } else if (touch_slot < 0 && (!list.scroll || !list.scroll->velocity)) {
            scan_step();
            if (reading && !book.scan_done && motion.kind == STILL) {
                size_t before = book.chapter_count;
                size_t current = before && book.chapters[0] <= page.start ? book_chapter_at(&book, page.start) : SIZE_MAX;
                book_index_step(&book);
                size_t found = book.chapter_count && book.chapters[0] <= page.start ? book_chapter_at(&book, page.start) : SIZE_MAX;
                dirty |= current != found || (overlay == CONTENTS && (before != book.chapter_count || book.scan_done));
            }
        }
        pace();
    }
}

ASTER_APP_EXPORT void aster_app_pause(void)
{
    touch_slot = -1;
    scroll_hold(&library_scroll, now_ms);
    scroll_hold(&contents_scroll, now_ms);
    if (reading)
        save_progress();
    finish_motion();
}

ASTER_APP_EXPORT void aster_app_resume(void)
{
    dirty = 1;
}

ASTER_APP_EXPORT void aster_app_stop(void)
{
    leave_book();
    close_directory();
    free(library);
    library = NULL;
    library_count = library_capacity = 0;
    if (surface != ASTER_HANDLE_INVALID) {
        aster_surface_destroy(surface);
        surface = ASTER_HANDLE_INVALID;
    }
}

ASTER_APP_EXPORT void aster_app_destroy(void)
{
    aster_app_stop();
}
