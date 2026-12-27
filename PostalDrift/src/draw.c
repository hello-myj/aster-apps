#include "draw.h"
Ink *screen;
int stride;
const Ink hue[7] = {MINT, HEX(0xff7558), SUN, HEX(0x90d881), HEX(0xdd96ff), HEX(0x91e0ff), HEX(0xf7d799)};
void box(int x, int y, int w, int h, Ink c) {
    int end = min(y + h, 480);
    for (int j = max(0, y); j < end; j++) span(x, j, w, c);
}
void shade(int x, int y, int w, int h, Ink c, int a) {
    int l = max(x, 0), r = min(x + w, 480);
    if (l >= r) return;
    for (int k = max(y, 0); k < min(y + h, 480); k++) {
        Ink *p = pixel(l, k);
        for (int j = l; j < r; j++, p++) *p = tone(*p, c, a);
    }
}
void gradient(int y, int h, Ink a, Ink b) {
    FOR (i, h) span(0, y + i, 480, tone(a, b, 32 * i / h));
}
void line(int x, int y, int x1, int y1, int thick, Ink c) {
    int dx = mag(x1 - x), sx = x < x1 ? 1 : -1, dy = -mag(y1 - y), sy = y < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        if (thick == 1)
            put(x, y, c);
        else
            box(x - thick / 2, y - thick / 2, thick, thick, c);
        if (x == x1 && y == y1) break;
        int e = 2 * err;
        if (e >= dy) {
            err += dy;
            x += sx;
        }
        if (e <= dx) {
            err += dx;
            y += sy;
        }
    }
}
void plate(int x, int y, int w, int h, int slant, Ink c) {
    FOR (i, h) span(x + slant - (slant * i) / h, y + i, w - slant, c);
}
void oval(int x, int y, int rx, int ry, Ink c) {
    if (rx <= 0 || ry <= 0) return;
    int dx = rx;
    for (int i = 0; i <= ry; i++) {
        while (dx > 0 && dx * dx > (int)((float)rx * rx * (ry * ry - i * i) / (ry * ry))) dx--;
        span(x - dx, y + i, dx * 2 + 1, c);
        if (i) span(x - dx, y - i, dx * 2 + 1, c);
    }
}
void circle(int x, int y, int r, Ink c) {
    oval(x, y, r, r, c);
}
void sparkle(int x, int y, int r, Ink c) {
    for (int i = 0; i < r; i++) {
        int w = (r - i) * (r - i) / (r * 2);
        span(x - w, y + i, 2 * w + 1, c);
        span(x - w, y - i, 2 * w + 1, c);
    }
}
void star(int x, int y, int r, Ink c) {
    if (r < 2) return;
    for (int i = -r; i <= r; i++) {
        int w = i < -r / 4  ? (i + r) * 4 / 7
                : i < r / 3 ? r - (i + r / 4) * 4 / 5
                            : min(r * 3 / 4, r / 2 + (i - r / 3) / 3);
        int cut = i > r / 2 ? (i - r / 2) * 3 / 2 : 0;
        span(x - w, y + i, w + 1 - cut, c);
        span(x + cut, y + i, w + 1 - cut, c);
    }
}
void mail(int x, int y, int r, Ink paper, Ink seam) {
    int h = r * 2 / 3, s = max(1, r / 8);
    box(x - r - s, y - h - s, 2 * (r + s) + 1, 2 * (h + s) + 1, seam);
    box(x - r, y - h, r * 2 + 1, h * 2 + 1, paper);
    line(x - r, y - h, x, y + max(1, r / 6), s, seam);
    line(x + r, y - h, x, y + max(1, r / 6), s, seam);
}
void arrow(int x, int y, int dir, int r, int width, Ink c) {
    line(x - dir * r / 3, y - r, x + dir * r / 2, y, width, c);
    line(x - dir * r / 3, y + r, x + dir * r / 2, y, width, c);
}
void shock(int x, int y, int r, Ink c) {
    for (int i = -r; i < 0; i++) span(x - r / 2 - i, y + i, r * 3 / 4, c);
    for (int i = 0; i <= r; i++) span(x - r / 4 - i * 2 / 3, y + i, max(1, r - i), c);
}
void checkers(int x, int y, int w, int h, int q, Ink a, Ink b) {
    for (int i = 0; i < h; i += q)
        for (int j = 0; j < w; j += q)
            box(x + j, y + i, min(q, w - j), min(q, h - i), ((i + j) / q) & 1 ? a : b);
}

static uint32_t font[786432 / 4];
static int glyphs;
static const uint8_t *glyph(int size, uint32_t cp) {
    int l = 0, h = glyphs - 1;
    while (l <= h) {
        int k = (l + h) / 2;
        uint32_t *entry = font + 2 + k * 4;
        if (entry[0] < cp)
            l = k + 1;
        else if (entry[0] > cp)
            h = k - 1;
        else
            return (const uint8_t *)font + entry[1 + size];
    }
    return NULL;
}
bool load_font(void) {
    if (!read_file(PATH("font.bin"), 0, font, 8) || font[1] > sizeof font || font[0] == 0 ||
        font[0] > 3000 || font[1] < 8 + 16 * font[0])
        return false;
    glyphs = font[0];
    if (!read_file(PATH("font.bin"), 8, font + 2, font[1] - 8)) return false;
    FOR (i, glyphs)
        FOR (j, 3) {
            uint32_t p = font[3 + i * 4 + j];
            if (p > font[1] - 5) return false;
            const uint8_t *g = (uint8_t *)font + p;
            if (p + 5 + (g[0] * g[1] + 3) / 4 > font[1]) return false;
        }
    return true;
}
static int next(const char **s) {
    const uint8_t *p = (const uint8_t *)*s;
    int a = *p++, n = a < 128 ? 0 : a < 224 ? 1 : a < 240 ? 2 : 3;
    if (n) a &= 0x7f >> (n + 1);
    while (n-- && (*p & 192) == 128) a = (a << 6) | (*p++ & 63);
    *s = (const char *)p;
    return a;
}
static int draw_char(int x, int y, int size, Ink c, int cp) {
    const uint8_t *p = glyph(size, cp);
    if (!p) return 0;
    int w = p[0], h = p[1], step = p[4];
    x += (int8_t)p[2];
    y += (int8_t)p[3] + (size == S ? 13 : size == M ? 17 : 22);
    p += 5;
    if (x >= 480 || y >= 480 || y + h <= 0 || x + w <= 0) return step;
    for (int j = max(0, -y); j < min(h, 480 - y); j++) {
        for (int i = max(0, -x); i < min(w, 480 - x); i++) {
            int k = j * w + i, a = p[k / 4] >> (6 - (k % 4) * 2) & 3;
            if (!a) continue;
            Ink *dst = pixel(x + i, y + j);
            *dst = a == 3 ? c : tone(*dst, c, a * 11);
        }
    }
    return step;
}
int width(int size, const char *s) {
    int w = 0;
    while (*s) {
        const uint8_t *g = glyph(size, next(&s));
        if (g) w += g[4];
    }
    return w;
}
void text(int x, int y, int size, Ink c, const char *s) {
    while (*s) x += draw_char(x, y, size, c, next(&s));
}
void center(int x, int y, int size, Ink c, const char *s) {
    text(x - width(size, s) / 2, y, size, c, s);
}
void right(int x, int y, int size, Ink c, const char *s) {
    text(x - width(size, s), y, size, c, s);
}
void fit(int x, int y, int w, int size, Ink c, const char *s) {
    if (size > S && width(size, s) > w) {
        size--;
        y += 2;
    }
    int a = x;
    while (*s) {
        int cp = next(&s);
        const uint8_t *g = glyph(size, cp);
        if (g && a + g[4] > x + w) break;
        a += draw_char(a, y, size, c, cp);
    }
}
int wrap(int x, int y, int w, int line_h, int size, Ink c, const char *s) {
    int a = x;
    while (*s) {
        int cp = next(&s);
        const uint8_t *g = glyph(size, cp);
        const char *peek = s;
        int nxt = *s ? next(&peek) : 0;
        bool punct = nxt == 0x3002 || nxt == 0xff0c || nxt == 0xff1f || nxt == 0xff01 || nxt == 0x300d;
        if (cp == 10 || (g && a + g[4] * (punct ? 2 : 1) > x + w)) {
            a = x;
            y += line_h;
        }
        if (cp != 10) a += draw_char(a, y, size, c, cp);
    }
    return y + line_h;
}
// Condensed, inclined LED glyphs for the instruments. Each row is a bit mask.
static const int figures[][7] = {
    {14, 27, 27, 27, 27, 27, 14}, {6, 14, 6, 6, 6, 6, 15},   {30, 3, 3, 14, 24, 24, 31},
    {30, 3, 3, 14, 3, 3, 30},     {3, 7, 15, 27, 31, 3, 3},  {31, 24, 24, 30, 3, 3, 30},
    {15, 24, 24, 30, 27, 27, 14}, {31, 3, 6, 6, 12, 12, 12}, {14, 27, 27, 14, 27, 27, 14},
    {14, 27, 27, 15, 3, 3, 30},   {0, 0, 0, 0, 0, 24, 24},   {0, 24, 24, 0, 24, 24, 0},
    {0, 0, 0, 15, 0, 0, 0},       {0, 0, 6, 15, 6, 0, 0}};
int numwidth(int u, const char *s) {
    int w = u;
    while (*s) {
        w += (*s == '.' || *s == ':' ? 3 : 6) * u;
        s++;
    }
    return w;
}
void numerals(int x, int y, int u, Ink c, const char *s) {
    while (*s) {
        int n = *s == '.' ? 10 : *s == ':' ? 11 : *s == '-' ? 12 : *s == '+' ? 13 : *s - '0';
        if ((unsigned)n < 14)
            FOR (j, 7 * u)
                FOR (i, 5)
                    if (figures[n][j / u] & (16 >> i)) span(x + i * u + (7 * u - j) / 4, y + j, u, c);
        x += (n == 10 || n == 11 ? 3 : 6) * u;
        s++;
    }
}
