/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster_imports.h>
#include <aster_gfx_engine.h>
#include <aster/launch.h>
#include "pinyin.h"

enum {
    NONE, FIRST = 1, SHIFT = 27, ERASE, NUMBERS, LANGUAGE, SPACE, DONE, CANCEL, CHOICE,
    LAST = CHOICE + 5
};
enum { ENGLISH, PINYIN, NUMBER, SYMBOL };
typedef struct { int x, y, w, h; } Box;
static aster_handle_t surface = ASTER_HANDLE_INVALID;
static aster_ge_t ge;
static aster_gfx_cmd_t commands[256];
static uint8_t arena[1536];

static struct {
    char text[ASTER_LAUNCH_BYTES], spelling[13];
    uint32_t used, limit, composing, mode;
    const char *choices[4], *message;
    int dirty, pressed, held, shifted, returning;
    uint32_t slot;
} input;

static const char *letters[] = {
    "qwertyuiopasdfghjklzxcvbnm", "qwertyuiopasdfghjklzxcvbnm",
    "1234567890-/:;()$&@.,?!'\"#", "[]{}<>^*+=_\\|~" "\x60" "%$&@.,?!'\"#"
};
static const char *punctuation[2][6] = {
    {",", ".", "?", "!", "@", "/"},
    {"，", "。", "？", "！", "、", "："}
};

/* Labels and hit targets share the same layout. No text is retained outside
 * this launch or passed to any file, log, network or user-provided app ID. */
static Box box(int key)
{
    if (!input.limit)
        return key == CANCEL ? (Box){140, 300, 200, 60} : (Box){0};
    if (key >= FIRST && key <= 10)
        return (Box){5 + (key - 1) * 47, 212, 47, 60};
    if (key >= 11 && key <= 19)
        return (Box){29 + (key - 11) * 47, 276, 47, 60};
    if (key >= 20 && key <= 26)
        return (Box){76 + (key - 20) * 47, 340, 47, 60};
    switch (key) {
    case SHIFT:    return (Box){5, 340, 71, 60};
    case ERASE:    return (Box){405, 340, 70, 60};
    case NUMBERS:  return (Box){5, 404, 77, 60};
    case LANGUAGE: return (Box){82, 404, 81, 60};
    case SPACE:    return (Box){163, 404, 198, 60};
    case DONE:     return (Box){361, 404, 114, 60};
    case CANCEL:   return (Box){6, 5, 80, 54};
    default:
        if (input.composing) {
            int index = key - CHOICE;
            return index >= 0 && index < 4 && input.choices[index]
                ? (Box){8 + index * 116, 150, 116, 54} : (Box){0};
        }
        return (Box){6 + (key - CHOICE) * 78, 150, 78, 54};
    }
}

static int hit(int x, int y)
{
    for (int i = FIRST; i <= LAST; i++) {
        Box b = box(i);
        if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h)
            return i;
    }
    return NONE;
}

static char character(int key)
{
    char c = letters[input.mode][key - FIRST];
    return input.mode == ENGLISH && input.shifted ? c - 'a' + 'A' : c;
}

static void candidates(void)
{
    memset(input.choices, 0, sizeof(input.choices));
    if (!input.composing)
        return;
    for (unsigned i = 0; i < sizeof(phrases) / sizeof(phrases[0]); i++) {
        if (!strcmp(phrases[i].spelling, input.spelling)) {
            memcpy(input.choices, phrases[i].words, sizeof(input.choices));
            break;
        }
    }
}

static int append(const char *word)
{
    uint32_t n = (uint32_t)strlen(word);
    if (n > input.limit - input.used) {
        input.message = "剩余字节不足";
        return 0;
    }
    memcpy(input.text + input.used, word, n + 1);
    input.used += n;
    input.spelling[0] = 0;
    input.composing = 0;
    return 1;
}

static int settle(void)
{
    return !input.composing || append(input.choices[0] ? input.choices[0] : input.spelling);
}

static uint32_t previous(uint32_t end)
{
    if (end)
        end--;
    while (end && ((uint8_t)input.text[end] & 0xc0) == 0x80)
        end--;
    return end;
}

static void finish(int cancel)
{
    if (!input.limit) {
        aster_app_exit(0);
        return;
    }
    if (!cancel && (!settle() || !input.used))
        return;
    /* The runtime owns the return address, token and single-use reply. */
    int rc = cancel ? aster_ime_commit(NULL, 0) : aster_ime_commit(input.text, input.used);
    if (!rc)
        input.returning = 1;
    else if (cancel)
        aster_app_exit(0);
    else
        input.message = "无法返回应用";
}

static void press(int key)
{
    input.message = NULL;
    input.dirty = 1;
    if (key == CANCEL || key == DONE) {
        finish(key == CANCEL);
    } else if (key == ERASE) {
        if (input.composing) {
            input.spelling[--input.composing] = 0;
            candidates();
        } else if (input.used) {
            input.used = previous(input.used);
            input.text[input.used] = 0;
        }
    } else if (key == SPACE) {
        if (input.composing)
            settle();
        else
            append(" ");
    } else if (key == LANGUAGE || key == NUMBERS) {
        if (!settle())
            return;
        if (key == LANGUAGE)
            input.mode = input.mode == PINYIN ? ENGLISH : PINYIN;
        else
            input.mode = input.mode < NUMBER ? NUMBER : ENGLISH;
        input.shifted = 0;
    } else if (key == SHIFT) {
        if (input.mode == PINYIN) {
            if (input.composing)
                append(input.spelling);
        } else if (input.mode < NUMBER) {
            input.shifted ^= 1;
        } else {
            input.mode = input.mode == NUMBER ? SYMBOL : NUMBER;
        }
    } else if (key >= CHOICE) {
        int index = key - CHOICE;
        append(input.composing ? input.choices[index] : punctuation[input.mode == PINYIN][index]);
    } else if (key >= FIRST && key < SHIFT) {
        char ch[2] = {character(key), 0};
        if (input.mode == PINYIN) {
            if (input.composing + 1 >= sizeof(input.spelling)) {
                input.message = "请先选词";
                return;
            }
            input.spelling[input.composing++] = ch[0];
            input.spelling[input.composing] = 0;
            candidates();
        } else if (append(ch)) {
            input.shifted = 0;
        }
    }
}

#define C ASTER_RGB565
static const uint16_t bg = C(13, 22, 37), ink = C(235, 243, 251), muted = C(151, 173, 195),
                      accent = C(89, 226, 189), panel = C(25, 39, 58), keycap = C(42, 60, 83),
                      held = C(75, 106, 134), warn = C(255, 178, 110);

static int width(const char *s, int px)
{
    int w = aster_gfx_text_w(px, s, (uint32_t)strlen(s));
    return w > 0 ? w : 0;
}

static void text(int x, int cy, int px, uint16_t color, const char *s)
{
    aster_ge_text(&ge, x, cy - aster_text_line_h(px) / 2 + aster_text_asc(px), px, color,
                  ASTER_GFX_NOBG, s);
}

static void center(int x, int y, int px, uint16_t color, const char *s)
{
    text(x - width(s, px) / 2, y, px, color, s);
}

static void stroke(int x, int y, int dx, int dy, uint16_t color)
{
    for (int n = 0; n < 2; n++)
        aster_ge_line_aa(&ge, x + (dy ? n : 0), y + (dy ? 0 : n),
                        x + dx + (dy ? n : 0), y + dy + (dy ? 0 : n), color);
}

static void icon(int x, int y, int scale)
{
    aster_ge_rect_r(&ge, x, y, 32 * scale, 22 * scale, accent, 5 * scale, 0);
    for (int row = 0; row < 2; row++)
        for (int i = 0; i < 5; i++)
            aster_ge_rect(&ge, x + (4 + 5 * i) * scale, y + (4 + 5 * row) * scale,
                          4 * scale, 3 * scale, bg);
    aster_ge_rect_r(&ge, x + 8 * scale, y + 15 * scale, 16 * scale, 3 * scale, bg, scale, 0);
}

static void editor(void)
{
    char count[24];
    aster_snprintf(count, sizeof(count), "%u / %u B", input.used, input.limit);
    text(458 - width(count, 16), 32, 16, input.used == input.limit ? warn : muted, count);
    if (input.message) {
        center(230, 32, 20, warn, input.message);
    } else {
        icon(157, 21, 1);
        text(200, 32, 20, ink, "Aster 键盘");
    }
    aster_ge_rect_r(&ge, 14, 65, 452, 78, panel, 16, 0);
    int x = 31, w = width(input.spelling, 24);
    uint32_t from = input.used;
    /* Scroll from the last complete UTF-8 character, keeping the caret visible. */
    while (from) {
        uint32_t start = previous(from);
        int advance = aster_gfx_text_w(24, input.text + start, from - start);
        if (advance <= 0 || w + advance > 396)
            break;
        w += advance;
        from = start;
    }
    if (from) {
        text(x, 102, 20, muted, "…");
        x += 21;
    }
    if (input.used) {
        text(x, 102, 24, ink, input.text + from);
        x += width(input.text + from, 24);
    }
    if (input.composing) {
        text(x, 102, 24, accent, input.spelling);
        x += width(input.spelling, 24);
    } else if (!input.used) {
        text(x + 11, 102, 20, muted, input.mode == PINYIN ? "输入拼音，轻触选词" : "输入文字");
    }
    aster_ge_rect(&ge, x + 2, 89, 3, 29, accent);
    aster_ge_rect_r(&ge, 31, 132, 418, 3, keycap, 1, 0);
    if (input.used)
        aster_ge_rect_r(&ge, 31, 132, (418 * input.used + input.limit - 1) / input.limit,
                        3, input.used == input.limit ? warn : accent, 1, 0);
    if (input.composing && !input.choices[0])
        center(240, 176, 16, muted, "暂无候选 · 按空格保留拼音");
}

static void draw_key(int key)
{
    Box b = box(key);
    if (!b.w)
        return;
    int x = b.x + b.w / 2, y = b.y + b.h / 2;
    int down = key == input.pressed;
    if (key == CANCEL) {
        if (!input.limit || down)
            aster_ge_rect_r(&ge, b.x, b.y, b.w, b.h, down ? held : keycap, 14, 0);
        center(x, y, 20, accent, input.limit ? "取消" : "关闭");
        return;
    }
    if (key >= CHOICE) {
        int i = key - CHOICE;
        int first = input.composing && !i;
        if (down || first)
            aster_ge_rect_r(&ge, b.x + 3, b.y + 3, b.w - 6, b.h - 6, down ? held : panel, 10, 0);
        if (!input.composing && i)
            aster_ge_rect(&ge, b.x, y - 8, 1, 16, keycap);
        const char *label = input.composing ? input.choices[i] : punctuation[input.mode == PINYIN][i];
        center(x, y, input.composing ? 20 : 24, first ? accent : ink, label);
        return;
    }
    int active = (key == SHIFT && input.shifted) || (key == DONE && (input.used || input.composing));
    uint16_t color = active ? bg : ink;
    uint16_t fill = active ? accent : (key < SHIFT || key == SPACE ? keycap : panel);
    if (down)
        fill = active ? C(53, 185, 153) : held;
    if (key == DONE && !active)
        color = muted;
    aster_ge_rect_r(&ge, b.x + 2, b.y + 1, b.w - 4, b.h - 2, fill, 10, 0);
    if (key < SHIFT) {
        char ch[2] = {character(key), 0};
        center(x, y - 1, 24, color, ch);
    } else if (key == ERASE) {
        stroke(x - 15, y, 8, -10, color);
        stroke(x - 15, y, 8, 10, color);
        stroke(x - 7, y - 10, 20, 0, color);
        stroke(x - 7, y + 10, 20, 0, color);
        stroke(x + 13, y - 10, 0, 21, color);
        stroke(x - 3, y - 5, 10, 10, color);
        stroke(x - 3, y + 5, 10, -10, color);
    } else if (key == SHIFT && input.mode == ENGLISH) {
        stroke(x, y - 11, -11, 11, color);
        stroke(x, y - 11, 11, 11, color);
        stroke(x, y - 11, 0, 22, color);
    } else {
        const char *label = "";
        switch (key) {
        case SHIFT: label = input.mode == PINYIN ? "原文" : input.mode == NUMBER ? "#+=" : "123"; break;
        case NUMBERS: label = input.mode < NUMBER ? "123" : "ABC"; break;
        case LANGUAGE: label = input.mode == PINYIN ? "英" : "中"; color = accent; break;
        case SPACE: label = input.composing ? "选词" : input.mode == PINYIN ? "空格 · 拼音" : "空格"; break;
        case DONE: label = "完成"; break;
        }
        center(x, y, 20, color, label);
    }
}

static int render(void)
{
    aster_ge_clear(&ge, bg);
    if (input.limit) {
        editor();
    } else {
        icon(192, 102, 3);
        center(240, 211, 28, ink, "Aster 键盘");
        center(240, 254, 18, muted, "请从支持输入法的应用发起输入");
    }
    for (int i = FIRST; i <= LAST; i++)
        draw_key(i);
    return aster_ge_present(&ge);
}

static void release(void)
{
    memset(&input, 0, sizeof(input));
    memset(arena, 0, sizeof(arena));
    if (surface != ASTER_HANDLE_INVALID) {
        aster_surface_destroy(surface);
        surface = ASTER_HANDLE_INVALID;
    }
}

ASTER_APP_EXPORT int aster_app_init(void)
{
    aster_display_info_t info = {.size = sizeof(info), .version = 1};
    if (aster_display_get_info(0, &info, sizeof(info)) < 0) return ASTER_ENOTSUP;
    uint32_t flags = info.app_width == 480 && info.app_height == 480
                         ? 0 : ASTER_SURFACE_F_SCALE_FIT;
    aster_surface_desc_t desc = {.size = sizeof(desc), .version = 1, .width = 480,
                                 .height = 480, .format = ASTER_PIXEL_RGB565, .flags = flags};
    int rc = aster_surface_create(&desc, sizeof(desc), &surface);
    if (rc < 0)
        return rc;
    aster_ge_init(&ge, surface, 480, 480, commands, 256, arena, sizeof(arena));
    aster_launch_t request = {0};
    if (!aster_launch_read(&request, sizeof(request)) && request.kind == ASTER_LAUNCH_IME_REQUEST &&
        !request.length && request.sender[0] && request.limit && request.limit < ASTER_LAUNCH_BYTES)
        input.limit = request.limit;
    input.dirty = 1;
    return ASTER_OK;
}

ASTER_APP_EXPORT void aster_app_event(const aster_event_t *event)
{
    if (!event || surface == ASTER_HANDLE_INVALID || input.returning)
        return;
    if (event->type == ASTER_EVENT_TOUCH) {
        uint32_t action = event->u.touch.action;
        int key = hit(event->u.touch.x, event->u.touch.y);
        if (action == ASTER_TOUCH_DOWN && !input.held) {
            input.held = 1;
            input.slot = event->u.touch.slot;
            input.pressed = key;
        } else if (input.held && event->u.touch.slot == input.slot) {
            if (key != input.pressed)
                input.pressed = NONE;
            if (action == ASTER_TOUCH_UP) {
                input.held = 0;
                if (input.pressed)
                    press(input.pressed);
                input.pressed = NONE;
            }
        }
        input.dirty = 1;
    } else if (event->type == ASTER_EVENT_KEY && event->u.key.pressed && event->u.key.code == 1) {
        press(CANCEL);
    } else if (event->type == ASTER_EVENT_FRAME && (input.dirty || aster_gfx_fonts_pending())) {
        input.dirty = 0;
        int rc = render();
        if (rc < 0)
            aster_app_exit(rc);
    }
}

ASTER_APP_EXPORT void aster_app_pause(void) { input.pressed = input.held = 0; }
ASTER_APP_EXPORT void aster_app_resume(void) { input.dirty = 1; }
ASTER_APP_EXPORT void aster_app_stop(void) { release(); }
ASTER_APP_EXPORT void aster_app_destroy(void) { release(); }
