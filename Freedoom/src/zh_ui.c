/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "zh_ui.h"

#include <stddef.h>

typedef struct {
    uint16_t codepoint;
    uint16_t rows[FREEDOOM_ZH_HEIGHT];
} ZhGlyph;

#include "freedoom_zh_font.inc"

extern unsigned char *I_VideoBuffer;

enum { DOOM_WIDTH = 320, DOOM_HEIGHT = 200 };

static unsigned next_codepoint(const char **text)
{
    const unsigned char *bytes = (const unsigned char *)*text;
    const unsigned first = *bytes++;
    *text = (const char *)bytes;
    if (first < 0x80)
        return first;

    unsigned cp, extra, minimum;
    if (first >= 0xc2 && first <= 0xdf) {
        cp = first & 0x1f;
        extra = 1;
        minimum = 0x80;
    } else if (first >= 0xe0 && first <= 0xef) {
        cp = first & 0x0f;
        extra = 2;
        minimum = 0x800;
    } else if (first >= 0xf0 && first <= 0xf4) {
        cp = first & 0x07;
        extra = 3;
        minimum = 0x10000;
    } else {
        return '?';
    }
    while (extra--) {
        if ((*bytes & 0xc0) != 0x80)
            return '?';
        cp = cp << 6 | (*bytes++ & 0x3f);
    }
    *text = (const char *)bytes;
    return cp < minimum || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff) ? '?' : cp;
}

static int advance(unsigned cp)
{
    return cp == ' ' ? 4 : cp < 0x80 ? 6 : 12;
}

int freedoom_zh_width(const char *text)
{
    int longest = 0, line = 0;
    while (*text) {
        const unsigned cp = next_codepoint(&text);
        if (cp == '\n') {
            if (line > longest)
                longest = line;
            line = 0;
        } else {
            line += advance(cp);
        }
    }
    return line > longest ? line : longest;
}

static const ZhGlyph *find_glyph(unsigned cp)
{
    if (cp >= ' ' && cp <= '~')
        return &zh_glyphs[cp - ' '];

    size_t low = 95, high = sizeof(zh_glyphs) / sizeof(zh_glyphs[0]);
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (zh_glyphs[middle].codepoint == cp)
            return &zh_glyphs[middle];
        if (zh_glyphs[middle].codepoint < cp)
            low = middle + 1;
        else
            high = middle;
    }
    return &zh_glyphs['?' - ' '];
}

static void draw_text(aster_gfx_t *gfx, int x, int y, const char *text, uint16_t color)
{
    const unsigned width = gfx ? gfx->w : DOOM_WIDTH;
    const unsigned height = gfx ? gfx->h : DOOM_HEIGHT;
    const int origin = x;
    while (*text) {
        const unsigned cp = next_codepoint(&text);
        if (cp == '\n') {
            x = origin;
            y += FREEDOOM_ZH_HEIGHT + 2;
            continue;
        }
        const int glyph_width = advance(cp);
        if (cp != ' ' && x < (int)width && x + glyph_width > 0 &&
            y < (int)height && y + FREEDOOM_ZH_HEIGHT > 0) {
            const ZhGlyph *glyph = find_glyph(cp);
            for (int row = 0; row < FREEDOOM_ZH_HEIGHT; ++row) {
                const unsigned dest_y = (unsigned)(y + row);
                if (dest_y >= height)
                    continue;
                const uint16_t bits = glyph->rows[row];
                for (int col = 0; bits && col < glyph_width; ++col) {
                    const unsigned dest_x = (unsigned)(x + col);
                    if ((bits & (0x8000u >> col)) == 0 || dest_x >= width)
                        continue;
                    if (gfx)
                        gfx->px[dest_y * (gfx->pitch / 2) + dest_x] = color;
                    else
                        I_VideoBuffer[dest_y * DOOM_WIDTH + dest_x] = (unsigned char)color;
                }
            }
        }
        x += glyph_width;
    }
}

void freedoom_zh_draw(int x, int y, const char *text, unsigned char palette_index)
{
    if (I_VideoBuffer)
        draw_text(NULL, x, y, text, palette_index);
}

void freedoom_zh_draw_rgb(aster_gfx_t *gfx, int x, int y, const char *text, uint16_t color)
{
    draw_text(gfx, x, y, text, color);
}
