#include "shell.h"
#include "letters.h"
#include <aster_gfx_engine.h>

#define COLOR(x) (((0x##x >> 8) & 0xf800) | ((0x##x >> 5) & 0x7e0) | ((0x##x >> 3) & 31))
enum {
    INK = COLOR(0c1224), PANEL = COLOR(1c2743), RIM = COLOR(354669),
    SHADE = COLOR(111932), SOFT = COLOR(96adc9), WHITE = COLOR(f3f7ff),
    JADE = COLOR(75f7cf), CYAN = COLOR(39bed6), CORAL = COLOR(ff7491),
    PLUM = COLOR(993f88), HONEY = COLOR(ffce88)
};
#undef COLOR

/* One acquired canvas per repaint. The playing viewport uses direct partial
 * flushes on all frames where the surrounding controls haven't changed. */
static uint16_t *canvas;
static int stride;

/* Reusing this primitive keeps the AOT from expanding one fill loop per glyph
 * and per edge of every control on the console. */
static __attribute__((noinline)) void rect(int x, int y, int w, int h, uint16_t c)
{
    for (int i = 0; i < h; ++i) {
        uint16_t *p = canvas + (y + i) * stride + x;
        for (int j = 0; j < w; ++j) p[j] = c;
    }
}

static __attribute__((noinline)) void bevel(int x, int y, int w, int h, uint16_t c)
{
    rect(x + 6, y, w - 12, h, c);
    rect(x + 3, y + 3, 3, h - 6, c);
    rect(x + w - 6, y + 3, 3, h - 6, c);
    rect(x, y + 6, 3, h - 12, c);
    rect(x + w - 3, y + 6, 3, h - 12, c);
}

static void circle(int x, int y, int r, uint16_t c)
{
    int width = r;
    for (int k = 0; k <= r; ++k) {
        while (width * width + k * k > r * r) --width;
        rect(x - width, y + k, width * 2 + 1, 1, c);
        if (k) rect(x - width, y - k, width * 2 + 1, 1, c);
    }
}

static __attribute__((noinline)) void text(int x, int y, int scale, int color, const char *s)
{
    for (; *s && x + 5 * scale <= 480; ++s, x += 6 * scale) {
        for (int i = 0; i < 7; ++i) {
            unsigned pixels = nes_glyph((unsigned char)*s, i);
            for (int j = 0; j < 5; ++j)
                if (pixels & (16 >> j)) rect(x + j * scale, y + i * scale, scale, scale, color);
        }
    }
}

static void center(int x, int y, int scale, int c, const char *label)
{
    int width = (6 * (int)strlen(label) - 1) * scale;
    text(x - width / 2, y - 7 * scale / 2, scale, c, label);
}

static void header(const char *title, const char *action)
{
    bevel(24, 22, 44, 32, JADE);
    rect(31, 36, 13, 4, INK);
    rect(36, 31, 4, 14, INK);
    rect(50, 38, 5, 5, INK);
    rect(57, 32, 5, 5, INK);
    text(82, 25, 4, WHITE, title);
    bevel(358, 15, 98, 46, PANEL);
    center(407, 38, 2, WHITE, action);
}

static void home(void)
{
    header("NES", "EXIT");
    text(176, 34, 2, SOFT, "ASTER");
    bevel(24, 80, 432, 240, RIM);
    bevel(26, 82, 428, 236, SHADE);
    for (int k = 0; k < 88; ++k) {
        int x = 36 + (k * 117 + 31) % 400, y = 90 + (k * 83 + k * k) % 206;
        if (x < 248 && y < 240) continue;
        rect(x, y, 2, 2, k % 4 ? SOFT : CYAN);
        if (k % 9 == 0) {
            rect(x - 3, y, 8, 2, WHITE);
            rect(x, y - 3, 2, 8, WHITE);
        }
    }
    /* An original three-pixel grid for the ORBIT cartridge cover. */
    for (int v = -24; v <= 24; ++v) {
        for (int u = -33; u <= 33; ++u) {
            int dist = u * u + v * v, slant = v + (u * 2) / 5;
            int ring = u * u + 14 * slant * slant, c = 0;
            if (dist < 400) {
                c = (u - 3) * (u - 3) + (v - 4) * (v - 4) > 360 ? HONEY :
                    (u + 8) * (u + 8) + (v + 5) * (v + 5) > 320 ? PLUM : CORAL;
                if ((v - u / 3 + 32) % 9 == 0 && c == CORAL) c = PLUM;
            }
            if ((slant >= 0 || dist >= 400) && ring > 675 && ring < 1080)
                c = ring > 955 ? HONEY : WHITE;
            if (c) rect(342 + 3 * u, 184 + 3 * v, 3, 3, c);
        }
    }
    text(46, 110, 2, JADE, "TEST CARTRIDGE");
    text(46, 149, 6, RIM, "ORBIT");
    text(46, 144, 6, WHITE, "ORBIT");
    text(46, 205, 2, SOFT, "PAD / PPU / PCM");
    bevel(46, 247, 198, 50, JADE);
    for (int i = 0; i < 6; ++i) rect(62 + i * 2, 262 + i * 2, 2, 22 - 4 * i, INK);
    text(86, 262, 3, INK, "RUN TEST");
    bevel(24, 336, 432, 90, PANEL);
    bevel(46, 357, 40, 48, SOFT);
    rect(52, 362, 28, 17, PANEL);
    for (int k = 0; k < 4; ++k) rect(53 + k * 7, 393, 4, 12, PANEL);
    text(108, 353, 3, WHITE, "MY ROMS");
    text(109, 389, 2, SOFT, "/SD/NES/");
    center(415, 381, 4, JADE, ">");
    center(240, 454, 2, SOFT, "INES  /  MAPPER 0  /  NROM");
}

static void side_key(int x, const char *label, int color)
{
    bevel(x, 33, 80, 53, PANEL);
    center(x + 40, 60, 2, color, label);
}

static void pad_button(int x, int y, const char *name, int color, int down)
{
    circle(x, y + 4, 36, SHADE);
    circle(x, y + (down ? 4 : 0), 34, down ? WHITE : color);
    center(x, y + (down ? 4 : 0), 4, INK, name);
}

static void viewport(const nes_t *n)
{
    for (int y = 0; y < NES_HEIGHT; ++y) {
        uint16_t *dest = canvas + (VIEW_Y + y) * stride + VIEW_X;
        const uint16_t *src = n->pixels + y * NES_WIDTH;
        for (int x = 0; x < NES_WIDTH; x += 4)
            __builtin_memcpy(dest + x, src + x, 8);
    }
}

enum { DIRECTIONS = NES_UP | NES_DOWN | NES_LEFT | NES_RIGHT };

static void controls(unsigned pad, unsigned changed)
{
    if (changed & DIRECTIONS) {
        for (int i = 0; i < 8; ++i) {
            rect(86 - i * 2, 336 + i * 2, 2 + 4 * i, 2, pad & NES_UP ? JADE : WHITE);
            rect(86 - i * 2, 440 - i * 2, 2 + 4 * i, 2, pad & NES_DOWN ? JADE : WHITE);
            rect(34 + i * 2, 388 - i * 2, 2, 2 + 4 * i, pad & NES_LEFT ? JADE : WHITE);
            rect(138 - i * 2, 388 - i * 2, 2, 2 + 4 * i, pad & NES_RIGHT ? JADE : WHITE);
        }
    }
    if (changed & NES_SELECT) {
        bevel(182, 340, 100, 43, pad & NES_SELECT ? JADE : PANEL);
        center(232, 362, 2, pad & NES_SELECT ? INK : WHITE, "SELECT");
    }
    if (changed & NES_START) {
        bevel(182, 398, 100, 43, pad & NES_START ? JADE : PANEL);
        center(232, 420, 2, pad & NES_START ? INK : WHITE, "START");
    }
    /* Pressed caps move down four pixels. Erase the previous silhouette. */
    if (changed & NES_B) {
        rect(306, 374, 73, 75, INK);
        pad_button(342, 408, "B", HONEY, pad & NES_B);
    }
    if (changed & NES_A) {
        rect(387, 332, 73, 75, INK);
        pad_button(423, 366, "A", CORAL, pad & NES_A);
    }
}

static void console(const shell_t *ui, const nes_t *n)
{
    side_key(10, "HOME", WHITE);
    side_key(390, ui->audio ? "MUTE" : "SOUND", ui->audio ? JADE : WHITE);
    bevel(101, 33, 278, 262, RIM);
    bevel(105, 37, 270, 254, 0);
    viewport(n);
    text(19, 250, 3, SOFT, "NES");
    for (int i = 0; i < 5; ++i) rect(400, 226 + 10 * i, 50, 4, RIM);
    rect(16, 308, 448, 2, RIM);
    circle(87, 389, 72, SHADE);
    bevel(63, 324, 48, 130, RIM);
    bevel(22, 365, 130, 48, RIM);
    circle(87, 389, 15, PANEL);
    controls(ui->buttons, 255);
}

uint8_t nes_pad_at(int x, int y)
{
    if (y < 312) return 0;
    if (x < 170) {
        int dx = x - 87, dy = y - 389;
        int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        if (ax * ax + ay * ay > 80 * 80 || (ax < 12 && ay < 12)) return 0;
        return (ax * 2 > ay ? (dx < 0 ? NES_LEFT : NES_RIGHT) : 0) |
               (ay * 2 > ax ? (dy < 0 ? NES_UP : NES_DOWN) : 0);
    }
    if (x < 296) return y < 390 ? NES_SELECT : NES_START;
    int dx = x - 423, dy = y - 366;
    if (dx * dx + dy * dy < 45 * 45) return NES_A;
    dx = x - 342; dy = y - 408;
    return dx * dx + dy * dy < 45 * 45 ? NES_B : 0;
}

static void library(const shell_t *ui, aster_ge_t *ge)
{
    header("MY ROMS", "BACK");
    text(26, 83, 2, JADE, "/SD/NES/");
    if (!ui->count) {
        center(240, 202, 3, WHITE, ui->message ? ui->message : "NO ROMS FOUND");
        center(240, 246, 2, SOFT, "ADD YOUR .NES FILES TO /SD/NES/");
        center(240, 278, 2, SOFT, "INES FORMAT / MAPPER 0");
        return;
    }
    char label[24];
    aster_snprintf(label, sizeof label, "%u / %u", 1 + ui->first / PER_PAGE,
                   (ui->count + PER_PAGE - 1) / PER_PAGE);
    center(407, 90, 2, SOFT, label);
    for (int i = 0; i < PER_PAGE && ui->first + i < ui->count; ++i) {
        int y = 112 + 57 * i;
        bevel(24, y, 432, 50, PANEL);
        aster_snprintf(label, sizeof label, "%02u", 1 + ui->first + i);
        text(39, y + 18, 2, JADE, label);
        const char *name = ui->names[ui->first + i];
        unsigned len = strlen(name);
        int unicode = 0;
        for (unsigned j = 0; j < len; ++j) unicode |= (unsigned char)name[j] >= 128;
        char short_name[NAME_CAP + 4];
        if (unicode && aster_text_elide(20, name, len, 330, short_name, sizeof short_name) > 0) {
            aster_ge_text(ge, 79, y + 33, 20, WHITE, PANEL, short_name);
        } else {
            aster_snprintf(short_name, sizeof short_name, "%s", name);
            if (len > 27) memcpy(short_name + 24, "...", 4);
            text(79, y + 18, 2, WHITE, short_name);
        }
        center(430, y + 25, 2, SOFT, ">");
    }
    bevel(24, 410, 204, 50, PANEL);
    bevel(252, 410, 204, 50, PANEL);
    center(126, 435, 2, ui->first ? WHITE : SOFT, "< PREV");
    center(354, 435, 2, ui->first + PER_PAGE < ui->count ? WHITE : SOFT, "NEXT >");
}

int nes_paint(aster_handle_t surface, const shell_t *ui, const nes_t *n)
{
    aster_surface_buffer_t buf = {.size = sizeof buf, .version = 1};
    int rc = aster_surface_acquire(surface, &buf, sizeof buf);
    if (rc < 0) return rc;
    if (!buf.ptr || buf.format != ASTER_PIXEL_RGB565 || buf.width != 480 ||
        buf.height != 480 || buf.pitch < 960 || buf.pitch % 2) return ASTER_EABI;
    canvas = buf.ptr;
    stride = buf.pitch / 2;
    if (ui->page == PLAY && ui->changed_buttons) {
        /* The quick panel can restore an older screen without a resume event.
         * Redraw only changed controls on the retained canvas, but send all
         * keycaps and shadows along with the current viewport in one flush. */
        enum { left = 32, right = 464, bottom = 452 };
        viewport(n);
        controls(ui->buttons, ui->changed_buttons);
        return aster_surface_flush(surface, canvas + VIEW_Y * stride + left,
                                   left, VIEW_Y, right - left, bottom - VIEW_Y, stride);
    }
    rect(0, 0, 480, 480, INK);
    if (ui->page == HOME) home();
    else if (ui->page == PLAY) console(ui, n);
    else if (ui->page == LIBRARY) {
        aster_ge_t ge;
        aster_gfx_cmd_t commands[PER_PAGE];
        uint8_t arena[PER_PAGE * (NAME_CAP + 4)];
        aster_ge_init(&ge, surface, 480, 480, commands, PER_PAGE, arena, sizeof arena);
        library(ui, &ge);
        if (ge.n || ge.err) {
            aster_ge_touch(&ge, 0, 0, 480, 480);
            return aster_ge_present(&ge);
        }
    } else {
        header("NES", "HOME");
        center(240, 192, 3, ui->page == FAULT ? CORAL : JADE,
               ui->page == FAULT ? "CANNOT PLAY" : "LOADING");
        center(240, 236, 2, WHITE, ui->message);
        if (ui->page == FAULT) {
            bevel(116, 304, 248, 58, PANEL);
            center(240, 333, 2, WHITE, "BACK TO MY ROMS");
        }
    }
    return aster_surface_present(surface);
}
