#include "font.h"

#include "assets.h"
#include "gfx.h"
#include "platform.h"
#include "util.h"

typedef struct {
    uint32_t codepoint;
    uint16_t glyph;
    uint8_t advance;
    uint8_t reserved;
} CnFontEntry;

static const uint8_t *g_font_data;
static const CnFontEntry *g_font_index;
static uint32_t g_font_count;
static int g_cell_w, g_cell_h, g_bytes_per_glyph, g_row_bytes;

static uint16_t read_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t read_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

bool cn_font_load(const char *relative)
{
    int32_t size = cn_pl_asset_size(relative);
    if (size < 32)
        return false;
    uint8_t *data = (uint8_t *)cn_assets_alloc((uint32_t)size);
    if (!data)
        return false;
    if (cn_pl_asset_read(relative, 0, data, (size_t)size) != size)
        return false;
    if (data[0] != 'C' || data[1] != 'N' || data[2] != 'W' || data[3] != 'F')
        return false;
    if (read_u16(data + 4) != 1)
        return false;
    g_cell_w = read_u16(data + 6);
    g_cell_h = read_u16(data + 8);
    g_font_count = read_u32(data + 12);
    uint32_t index_offset = read_u32(data + 16);
    uint32_t data_offset = read_u32(data + 20);
    g_bytes_per_glyph = (int)read_u32(data + 24);
    g_row_bytes = (g_cell_w + 7) / 8;
    if ((uint64_t)index_offset + (uint64_t)g_font_count * 8u > (uint64_t)size)
        return false;
    g_font_index = (const CnFontEntry *)(const void *)(data + index_offset);
    g_font_data = data + data_offset;
    return true;
}

int cn_font_cell_w(void) { return g_cell_w; }
int cn_font_cell_h(void) { return g_cell_h; }

static const CnFontEntry *find_glyph(uint32_t codepoint)
{
    if (!g_font_index || g_font_count == 0)
        return NULL;
    uint32_t lo = 0, hi = g_font_count;
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2;
        uint32_t cp = read_u32((const uint8_t *)&g_font_index[mid]);
        if (cp == codepoint)
            return &g_font_index[mid];
        if (cp < codepoint)
            lo = mid + 1;
        else
            hi = mid;
    }
    return NULL;
}

/* Decode one UTF-8 sequence; returns bytes consumed (>= 1). */
static uint32_t utf8_next(const char *s, uint32_t *codepoint)
{
    const uint8_t *p = (const uint8_t *)s;
    uint8_t c = p[0];
    if (c < 0x80) {
        *codepoint = c;
        return 1;
    }
    if ((c & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
        *codepoint = ((uint32_t)(c & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
        return 2;
    }
    if ((c & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
        *codepoint = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) |
                     (uint32_t)(p[2] & 0x3F);
        return 3;
    }
    if ((c & 0xF8) == 0xF0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 &&
        (p[3] & 0xC0) == 0x80) {
        *codepoint = ((uint32_t)(c & 0x07) << 18) | ((uint32_t)(p[1] & 0x3F) << 12) |
                     ((uint32_t)(p[2] & 0x3F) << 6) | (uint32_t)(p[3] & 0x3F);
        return 4;
    }
    *codepoint = 0xFFFD;
    return 1;
}

int cn_font_text_width(const char *utf8, int scale)
{
    if (!utf8 || !g_font_index)
        return 0;
    if (scale < 1)
        scale = 1;
    int width = 0;
    const char *p = utf8;
    while (*p) {
        uint32_t cp;
        uint32_t used = utf8_next(p, &cp);
        const CnFontEntry *e = find_glyph(cp);
        width += (e ? e->advance : g_cell_w / 2) * scale;
        p += used;
    }
    return width;
}

static void draw_glyph(const CnFontEntry *e, int x, int y, uint16_t color, int scale)
{
    if (!cn_fb || !e)
        return;
    const uint8_t *bitmap = g_font_data + (size_t)e->glyph * g_bytes_per_glyph;
    for (int row = 0; row < g_cell_h; ++row) {
        const uint8_t *line = bitmap + row * g_row_bytes;
        for (int col = 0; col < g_cell_w; ++col) {
            if (!(line[col >> 3] & (0x80 >> (col & 7))))
                continue;
            int px = x + col * scale;
            int py = y + row * scale;
            if (scale == 1) {
                if (px >= 0 && px < cn_fb_w && py >= 0 && py < cn_fb_h)
                    cn_gfx_rect(px, py, 1, 1, color);
            } else {
                cn_gfx_rect(px, py, scale, scale, color);
            }
        }
    }
}

void cn_font_draw(int x, int y, const char *utf8, uint16_t color, int scale)
{
    if (!utf8 || !g_font_index)
        return;
    if (scale < 1)
        scale = 1;
    const char *p = utf8;
    while (*p) {
        uint32_t cp;
        uint32_t used = utf8_next(p, &cp);
        const CnFontEntry *e = find_glyph(cp);
        if (e) {
            draw_glyph(e, x, y, color, scale);
            x += e->advance * scale;
        } else {
            x += (g_cell_w / 2) * scale;
        }
        p += used;
    }
}

void cn_font_draw_outline(int x, int y, const char *utf8, uint16_t fill, uint16_t outline,
                          int scale)
{
    if (scale < 1)
        scale = 1;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0)
                continue;
            cn_font_draw(x + dx * scale, y + dy * scale, utf8, outline, scale);
        }
    cn_font_draw(x, y, utf8, fill, scale);
}

void cn_font_draw_shadow(int x, int y, const char *utf8, uint16_t fill, uint16_t shadow,
                         int scale)
{
    if (scale < 1)
        scale = 1;
    cn_font_draw(x + scale, y + scale, utf8, shadow, scale);
    cn_font_draw(x, y, utf8, fill, scale);
}

/* Copy one UTF-8 sequence into dst (NUL terminated). */
static uint32_t utf8_copy(const char *s, char *dst, uint32_t cap)
{
    uint32_t cp;
    uint32_t used = utf8_next(s, &cp);
    if (used + 1 > cap)
        used = cap - 1;
    for (uint32_t i = 0; i < used; ++i)
        dst[i] = s[i];
    dst[used] = 0;
    return used;
}

static int wrap_line(const char *utf8, int max_width, int scale, char *out, uint32_t cap)
{
    /* Returns bytes consumed; writes the line that fits into out. */
    int width = 0;
    uint32_t used_total = 0;
    uint32_t written = 0;
    const char *p = utf8;
    while (*p && *p != '\n') {
        char seq[8];
        uint32_t used = utf8_copy(p, seq, sizeof(seq));
        int advance = cn_font_text_width(seq, scale);
        if (width + advance > max_width && written > 0)
            break;
        for (uint32_t i = 0; i < used && written + 1 < cap; ++i)
            out[written++] = p[i];
        width += advance;
        p += used;
        used_total += used;
    }
    out[written] = 0;
    return (int)used_total;
}

int cn_font_draw_wrapped(int x, int y, int max_width, int line_gap, const char *utf8,
                         uint16_t color, int scale)
{
    if (!utf8)
        return 0;
    if (scale < 1)
        scale = 1;
    char line[256];
    int lines = 0;
    const char *p = utf8;
    while (*p) {
        int used = wrap_line(p, max_width, scale, line, sizeof(line));
        cn_font_draw(x, y + lines * (g_cell_h * scale + line_gap), line, color, scale);
        ++lines;
        p += used;
        if (*p == '\n')
            ++p;
        if (used == 0 && *p == 0)
            break;
    }
    return lines;
}

int cn_font_measure_wrapped(int max_width, const char *utf8, int scale)
{
    if (!utf8)
        return 0;
    if (scale < 1)
        scale = 1;
    char line[256];
    int lines = 0;
    const char *p = utf8;
    while (*p) {
        int used = wrap_line(p, max_width, scale, line, sizeof(line));
        ++lines;
        p += used;
        if (*p == '\n')
            ++p;
        if (used == 0 && *p == 0)
            break;
    }
    return lines;
}
