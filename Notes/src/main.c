/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster_imports.h>
#include <aster_gfx_engine.h>
#include "note.h"

enum { HOME, PICK, INBOX, ERASE };
enum { ROWS = 3, LINES = 7, SIDE = 480 };
enum {
    BACK = ASTER_RGB565(247, 244, 235), PAPER = ASTER_RGB565(255, 253, 246),
    INK = ASTER_RGB565(24, 46, 52), MUTED = ASTER_RGB565(79, 99, 99),
    RULE = ASTER_RGB565(229, 223, 203), GOLD = ASTER_RGB565(252, 196, 72),
    TEAL = ASTER_RGB565(18, 101, 99), RED = ASTER_RGB565(164, 54, 33)
};
static note_t note;
static int mode, dirty, pressed, pressed_mode, pos_x, pos_y;
static unsigned page, pages, first, choices;
static int more, ready;
static aster_handler_t providers[ROWS];
static const char *status;
static aster_handle_t surface;
static aster_ge_t g;
static aster_gfx_cmd_t ring[64];
static uint8_t arena[1536];

size_t strlen(const char *s)
{
    size_t n = 0;
    while (s[n]) ++n;
    return n;
}

static void text(int x, int y, int px, int color, const char *s)
{
    aster_ge_text(&g, x, y, px, color, ASTER_GFX_NOBG, s);
}

static void button(int x, int y, int w, int h, int bg, int fg, const char *s)
{
    int px = h < 48 ? 16 : 20;
    int width = aster_gfx_text_w(px, s, strlen(s));
    aster_ge_rect_r(&g, x, y, w, h, bg, 15, 0);
    text(x + (w - width) / 2, y + h / 2 + px / 3, px, fg, s);
}

static void title(const char *name)
{
    aster_ge_rect_r(&g, 24, 20, 40, 40, GOLD, 10, 0);
    for (int i = 0; i < 3; i++) aster_ge_rect_r(&g, 33, 31 + i * 7, i == 2 ? 14 : 22, 3, INK, 1, 0);
    text(78, 50, 28, INK, name);
    button(372, 18, 84, 44, RULE, INK, mode == HOME ? "退出" : "返回");
}

/* A handler ID is ASCII, at most 63 characters. Keep identity separate
 * from the sender's text and the provider's self-chosen display name. */
static void identity(int x, int y, const char *id)
{
    char prefix[34];
    size_t n = strlen(id);
    if (n > 33) {
        memcpy(prefix, id, 33);
        prefix[33] = 0;
        text(x, y, 12, MUTED, prefix);
        text(x, y + 16, 12, MUTED, id + 33);
    } else {
        text(x, y, 14, MUTED, id);
    }
}

static void paper(const char *body)
{
    char buf[NOTE_MAX + 1];
    unsigned len = strlen(body), line = 0, at = 0;
    aster_ge_rect_r(&g, 24, 118, 432, 222, PAPER, 16, 0);
    for (int i = 0; i < LINES; ++i) aster_ge_rect(&g, 44, 153 + i * 29, 392, 1, RULE);
    ready = aster_text_ready(20);
    while (ready && at < len) {
        uint32_t n;
        uint32_t advance = aster_text_line(20, body + at, len - at, 390, &n);
        if (!advance) { ready = 0; break; }
        if (line / LINES == page) {
            memcpy(buf, body + at, n);
            buf[n] = 0;
            text(44, 146 + (line % LINES) * 29, 20, INK, buf);
        }
        at += advance;
        line++;
    }
    if (!len && !note.blocked) text(44, 146, 20, MUTED, "点下方按钮，写下第一条便笺");
    pages = line ? (line + LINES - 1) / LINES : 1;
    if (page >= pages) { page = 0; dirty = 1; }
    if (pages > 1) {
        button(24, 348, 98, 44, RULE, INK, "上一页");
        button(358, 348, 98, 44, RULE, INK, "下一页");
        aster_snprintf(buf, sizeof(buf), "%u / %u", page + 1, pages);
        text(218, 376, 16, MUTED, buf);
    } else if (mode == INBOX) {
        text(27, 376, 16, TEAL, note.saved[0] ? "确认保存会替换当前便笺" : "确认后才保存到本机");
    } else if (mode == ERASE) {
        text(27, 376, 16, RED, "清空后无法恢复");
    } else if (len) {
        aster_snprintf(buf, sizeof(buf), "%u 字节", len);
        text(27, 376, 16, MUTED, buf);
    }
}

static void choose(unsigned index)
{
    mode = PICK;
    first = index;
    choices = more = 0;
    status = "";
    for (unsigned i = 0; i <= ROWS; ++i) {
        aster_handler_t h = {0};
        int rc = aster_ime_list(index + i, &h);
        if (rc == ASTER_ENOENT) break;
        if (rc || !note_valid_id(h.id)) { status = "无法列出输入法"; break; }
        if (i == ROWS) { more = 1; break; }
        h.name[sizeof(h.name) - 1] = 0;
        if (!note_valid_text(h.name, strlen(h.name))) h.name[0] = 0;
        providers[choices++] = h;
    }
}

static void draw_picker(void)
{
    title("选择输入法");
    text(26, 93, 16, MUTED, note.saved[0] ? "提交后替换便笺，取消将保留原文" : "提交文字后自动保存到本机");
    if (!choices) {
        text(28, 191, 24, INK, "还没有可用输入法");
        text(28, 230, 18, MUTED, "安装支持系统输入的应用后再试");
    }
    for (unsigned i = 0; i < choices; ++i) {
        int y = 108 + 84 * i;
        const aster_handler_t *h = providers + i;
        char name[48];
        aster_text_elide(20, h->name, strlen(h->name), 340, name, sizeof(name));
        aster_ge_rect_r(&g, 24, y, 432, 78, PAPER, 14, 0);
        text(42, y + 29, 20, INK, name[0] ? name : "输入法");
        identity(42, y + 50, h->id);
        aster_ge_tri(&g, 420, y + 31, 420, y + 47, 432, y + 39, TEAL);
    }
    text(26, 387, 16, TEAL, status[0] ? status : "不会向输入法发送已有内容");
    button(24, 406, 164, 54, RULE, INK, first ? "上一页" : "取消");
    button(202, 406, 254, 54, GOLD, INK, more ? "下一页" : "刷新列表");
}

static void draw(void)
{
    dirty = 0;
    aster_ge_clear(&g, BACK);
    if (mode == PICK) {
        draw_picker();
    } else {
        title(mode == HOME ? "便笺" : mode == INBOX ? "收到文字" : "清空便笺");
        if (mode == INBOX) {
            text(26, 90, 16, TEAL, "来自");
            identity(78, 90, note.sender);
        } else {
            text(26, 94, 16, note.blocked || mode == ERASE ? RED : TEAL,
                 mode == ERASE ? "要删除这条便笺吗？" : status[0] ? status : "仅保存在此设备");
        }
        paper(mode == INBOX ? note.preview : note.saved);
        if (!note.blocked) {
            if (mode == HOME && !note.saved[0]) {
                button(24, 406, 432, 54, GOLD, INK, "写便笺");
            } else {
                button(24, 406, 164, 54, RULE, INK, mode == HOME ? "清空" : "取消");
                const char *action = mode == HOME ? "重写" : mode == ERASE ? "确认清空" :
                    page + 1 < pages ? "继续阅读" : note.saved[0] ? "确认替换" : "确认保存";
                button(202, 406, 254, 54, mode == ERASE ? RED : GOLD, mode == ERASE ? PAPER : INK, action);
            }
        }
    }
    if (aster_ge_present(&g) < 0) { ready = 0; dirty = 1; }
}

static void home(const char *message)
{
    mode = HOME;
    page = 0;
    status = message;
    note.preview[0] = 0;
}

enum { NONE, BACK_BUTTON, PREVIOUS_PAGE, NEXT_PAGE, LEFT_BUTTON, RIGHT_BUTTON, PROVIDER };

static int hit(int x, int y)
{
    if (dirty) return NONE;
    if (y >= 18 && y < 62 && x >= 372 && x < 456) return BACK_BUTTON;
    if (note.blocked || x < 24 || x >= 456) return NONE;
    if (mode == PICK && y >= 108 && y < 360) {
        unsigned index = (y - 108) / 84;
        if (index < choices && (y - 108) % 84 < 78) return PROVIDER + (int)index;
    } else if (mode != PICK && y >= 348 && y < 392) {
        if (x < 122 && page) return PREVIOUS_PAGE;
        if (x >= 358 && page + 1 < pages) return NEXT_PAGE;
    } else if (y >= 406 && y < 460) {
        if (mode == HOME && !note.saved[0]) return RIGHT_BUTTON;
        if (x < 188) return LEFT_BUTTON;
        if (x >= 202) return RIGHT_BUTTON;
    }
    return NONE;
}

static void activate(int button)
{
    dirty = 1;
    if (button == BACK_BUTTON) {
        if (mode == HOME) aster_app_exit(0);
        else home("");
    } else if (button >= PROVIDER) {
        if (note_request(&note, providers[button - PROVIDER].id) < 0)
            home("请求失败，请重新选择");
        else dirty = 0;
    } else if (button == PREVIOUS_PAGE) page--;
    else if (button == NEXT_PAGE) page++;
    else if (button == LEFT_BUTTON) {
        if (mode == PICK && first) choose(first - ROWS);
        else if (mode == HOME) { mode = ERASE; page = 0; }
        else home("");
    } else if (button == RIGHT_BUTTON) {
        if (mode == HOME) choose(0);
        else if (mode == PICK) choose(more ? first + ROWS : 0);
        else if (mode == ERASE) home(note_erase(&note) < 0 ? "清空失败" : "已清空");
        else if (ready && page + 1 < pages) page++;
        else if (ready) home(note_accept(&note) < 0 ? "保存失败" : "已保存");
    }
}

int aster_app_init(void)
{
    aster_display_info_t info = {.size = sizeof(info), .version = 1};
    uint32_t flags = ASTER_SURFACE_F_SCALE_FIT;
    if (!aster_display_get_info(0, &info, sizeof(info)) &&
        info.app_width == SIDE && info.app_height == SIDE) flags = ASTER_SURFACE_F_PANEL_CANVAS;
    const aster_surface_desc_t desc = {sizeof(desc), 1, SIDE, SIDE, ASTER_PIXEL_RGB565, flags};
    int rc = aster_surface_create(&desc, sizeof(desc), &surface);
    if (rc < 0) return rc;
    aster_ge_init(&g, surface, SIDE, SIDE, ring, sizeof(ring) / sizeof(ring[0]), arena, sizeof(arena));
    aster_app_set_framerate(15);
    return 0;
}

void aster_app_start(void)
{
    status = note_start(&note);
    mode = note.preview[0] ? INBOX : HOME;
    draw();
}

void aster_app_event(const aster_event_t *ev)
{
    if (ev->type == ASTER_EVENT_FRAME) {
        if (aster_gfx_fonts_pending() > 0 || dirty) draw();
    } else if (ev->type == ASTER_EVENT_TOUCH && ev->u.touch.slot == 0) {
        int x = ev->u.touch.x, y = ev->u.touch.y;
        if (ev->u.touch.action == ASTER_TOUCH_DOWN) {
            pos_x = x;
            pos_y = y;
            pressed_mode = mode;
            pressed = hit(x, y);
        } else if (pressed && (mode != pressed_mode || hit(x, y) != pressed ||
                   x < pos_x - 16 || x > pos_x + 16 || y < pos_y - 16 || y > pos_y + 16)) {
            pressed = NONE;
        } else if (ev->u.touch.action == ASTER_TOUCH_UP && pressed) {
            int button = pressed;
            pressed = NONE;
            activate(button);
            if (dirty) draw();
        }
    }
}

void aster_app_pause(void) { pressed = 0; }
void aster_app_resume(void) { dirty = 1; }
void aster_app_destroy(void)
{
    if (surface) aster_surface_destroy(surface);
    surface = 0;
}
