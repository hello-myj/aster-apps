#include "ui.h"

#include "art.h"
#include "audio.h"
#include "font.h"
#include "gfx.h"
#include "input.h"

enum {
    PANEL_CUT = 6,
    PANEL_EDGE = 2,
    PANEL_SHADOW = 3,
    BUTTON_TRAVEL = 2,
    BUTTON_ICON_SIZE = 16,
    FLASH_FULL_MS = 100,
};

static bool rect_visible(int x, int y, int w, int h)
{
    return w > 0 && h > 0 && x < CN_SCREEN_W && y < CN_SCREEN_H &&
           x > -w && y > -h;
}

/* One clipped rect restricted to a row and column range. Rows are local to the
 * rect, columns are absolute screen columns. Panels use it for the shadow
 * strips the panel body would otherwise paint over. */
static void clipped_rect_rows(int x, int y, int w, int h, int cut, uint16_t color,
                              int row0, int row1, int col0, int col1)
{
    if (!rect_visible(x, y, w, h))
        return;
    cut = cn_min(cut, cn_min(w, h) / 2);
    for (int row = row0; row < row1 && row < h; ++row) {
        if (row < 0)
            continue;
        int trim = row < cut ? cut - row : (row >= h - cut ? cut - (h - 1 - row) : 0);
        int a = row < cut ? x + trim : x;
        int b = row >= h - cut ? x + w - trim : x + w;
        int c0 = a > col0 ? a : col0;
        int c1 = b < col1 ? b : col1;
        if (c0 < c1)
            cn_gfx_rect(c0, y + row, c1 - c0, 1, color);
    }
}

/* Panel body in a single sweep: each row writes the edge ring and the fill
 * once per pixel instead of painting three overlapping full-size rects. */
static void draw_panel(int x, int y, int w, int h, uint16_t fill, uint16_t edge,
                       int shadow)
{
    if (!rect_visible(x, y, w, h))
        return;
    int cut = cn_min(PANEL_CUT, cn_min(w, h) / 2);
    int t = PANEL_EDGE;
    if (shadow > 0) {
        /* The shadow is only visible below and to the right of the body. The
         * right strip starts one cut-width early so the body's rounded corner
         * still shows it; the body is painted afterwards and covers the rest. */
        clipped_rect_rows(x + shadow, y + shadow, w, h, cut, CN_C_INK,
                          h - shadow, h, 0, CN_SCREEN_W);
        clipped_rect_rows(x + shadow, y + shadow, w, h, cut, CN_C_INK,
                          0, h - shadow, x + w - cut, x + w + shadow);
    }
    int ih = h - 2 * t;
    int icut = cn_max(0, cut - 1);
    for (int row = 0; row < h; ++row) {
        int trim = row < cut ? cut - row : (row >= h - cut ? cut - (h - 1 - row) : 0);
        int a = row < cut ? x + trim : x;
        int b = row >= h - cut ? x + w - trim : x + w;
        int irow = row - t;
        int ia = b, ib = b;
        if (irow >= 0 && irow < ih) {
            int itrim = irow < icut ? icut - irow
                                    : (irow >= ih - icut ? icut - (ih - 1 - irow) : 0);
            ia = irow < icut ? x + t + itrim : x + t;
            ib = irow >= ih - icut ? x + w - t - itrim : x + w - t;
        }
        if (ia > a)
            cn_gfx_rect(a, y + row, ia - a, 1, edge);
        if (ib > ia)
            cn_gfx_rect(ia, y + row, ib - ia, 1, fill);
        if (b > ib)
            cn_gfx_rect(ib, y + row, b - ib, 1, edge);
    }
}

void cn_ui_panel(int x, int y, int w, int h, uint16_t fill, uint16_t edge)
{
    if (rect_visible(x, y, w, h))
        draw_panel(x, y, w, h, fill, edge, PANEL_SHADOW);
}

void cn_ui_card(int x, int y, int w, int h, uint16_t fill, uint16_t edge,
                uint16_t accent)
{
    if (!rect_visible(x, y, w, h))
        return;
    draw_panel(x, y, w, h, fill, edge, PANEL_SHADOW);
    int cut = cn_min(PANEL_CUT, cn_min(w, h) / 2);
    for (int row = 0; row < cn_min(3, h); ++row) {
        int left = cn_max(0, cut - row);
        int right = cn_max(0, cut - (h - 1 - row));
        cn_gfx_rect(x + left, y + row, w - left - right, 1, accent);
    }
}

static void draw_button_icon(int icon_id, int x, int y)
{
    int w = 0;
    int h = 0;
    const uint16_t *icon = cn_art_icon(icon_id, &w, &h);
    if (!icon) {
        cn_art_draw_icon(icon_id, x + 4, y + 4, 1);
        return;
    }

    int side = cn_max(w, h);
    if (side <= BUTTON_ICON_SIZE) {
        cn_art_draw_icon(icon_id, x + (BUTTON_ICON_SIZE - w) / 2,
                         y + (BUTTON_ICON_SIZE - h) / 2, 1);
        return;
    }

    /* The icon helper only supports integer upscaling. */
    uint16_t small[BUTTON_ICON_SIZE * BUTTON_ICON_SIZE];
    int sw = cn_max(1, w * BUTTON_ICON_SIZE / side);
    int sh = cn_max(1, h * BUTTON_ICON_SIZE / side);
    for (int row = 0; row < sh; ++row) {
        const uint16_t *source = icon + (row * h / sh) * w;
        for (int col = 0; col < sw; ++col)
            small[row * sw + col] = source[col * w / sw];
    }
    cn_gfx_blit(small, sw, sh, x + (BUTTON_ICON_SIZE - sw) / 2,
                y + (BUTTON_ICON_SIZE - sh) / 2);
}

static bool draw_button(int x, int y, int w, int h, const char *label, bool enabled,
                        uint16_t fill, uint16_t edge, int icon_id)
{
    if (!rect_visible(x, y, w, h))
        return false;

    bool clicked = enabled && cn_input_clicked(x, y, w, h);
    int shift = enabled && cn_input_held(x, y, w, h) ? BUTTON_TRAVEL : 0;
    x += shift;
    y += shift;
    if (rect_visible(x, y, w, h)) {
        draw_panel(x, y, w, h, fill, enabled ? edge : CN_C_SLATE,
                   BUTTON_TRAVEL - shift);
        uint16_t text_color = enabled ? CN_C_PAPER : CN_C_STEEL;
        int label_y = y + (h - CN_UI_TEXT_H) / 2;
        if (icon_id >= 0) {
            draw_button_icon(icon_id, x + 8, y + (h - BUTTON_ICON_SIZE) / 2);
            cn_ui_text(x + 28, label_y, label, text_color);
        } else {
            cn_ui_text_center(x + w / 2, label_y, label, text_color, 1);
        }
    }
    if (clicked)
        cn_sfx(CN_SFX_SELECT);
    return clicked;
}

bool cn_ui_button(int x, int y, int w, int h, const char *label, bool enabled)
{
    return draw_button(x, y, w, h, label, enabled, CN_C_VIOLET, CN_C_PAPER, -1);
}

bool cn_ui_button_accent(int x, int y, int w, int h, const char *label, uint16_t accent,
                         bool enabled)
{
    return draw_button(x, y, w, h, label, enabled, CN_C_DEEP, accent, -1);
}

bool cn_ui_button_icon(int x, int y, int w, int h, int icon_id, const char *label,
                       bool enabled)
{
    return draw_button(x, y, w, h, label, enabled, CN_C_VIOLET, CN_C_PAPER, icon_id);
}

bool cn_ui_round_button(int cx, int cy, int r, int icon_id, uint16_t color, bool held)
{
    int x = cx - r;
    int y = cy - r;
    int diameter = 2 * r;
    if (!rect_visible(x, y, diameter, diameter))
        return false;

    cn_gfx_disc(cx, cy, r, color);
    if (!held) {
        if (r > 2)
            cn_gfx_disc(cx, cy, r - 2, CN_C_INK);
        else if (r == 2)
            cn_gfx_rect(cx, cy, 1, 1, CN_C_INK);
    }
    cn_art_draw_icon_centered(icon_id, cx, cy, 1);
    return cn_input_pressed(x, y, diameter, diameter);
}

static int proportional_size(int size, int value, int max)
{
    if ((uint32_t)value <= UINT32_MAX / (uint32_t)size)
        return (int)((uint32_t)size * (uint32_t)value / (uint32_t)max);
    return (int)((uint64_t)size * (uint32_t)value / (uint32_t)max);
}

void cn_ui_bar(int x, int y, int w, int h, int value, int max, uint16_t fill, uint16_t back)
{
    if (!rect_visible(x, y, w, h))
        return;
    cn_gfx_rect(x, y, w, h, back);
    if (w > 2 && h > 2 && max > 0 && value > 0) {
        int fill_w = proportional_size(w - 2, cn_min(value, max), max);
        cn_gfx_rect(x + 1, y + 1, fill_w, h - 2, fill);
    }
    cn_gfx_frame(x, y, w, h, CN_C_INK);
}

static void outlined_text(int x, int y, const char *utf8, uint16_t color, int scale,
                          int width)
{
    /* A glyph bitmap can extend past its advance. */
    int extra = (cn_font_cell_w() + 2) * scale;
    if (width > 0 && rect_visible(x - scale, y - scale, width + extra,
                                  (CN_UI_TEXT_H + 2) * scale))
        cn_font_draw_outline(x, y, utf8, color, CN_C_INK, scale);
}

void cn_ui_text(int x, int y, const char *utf8, uint16_t color)
{
    outlined_text(x, y, utf8, color, 1, cn_font_text_width(utf8, 1));
}

void cn_ui_text_center(int cx, int y, const char *utf8, uint16_t color, int scale)
{
    scale = cn_max(1, scale);
    int width = cn_font_text_width(utf8, scale);
    outlined_text(cx - width / 2, y, utf8, color, scale, width);
}

void cn_ui_text_right(int rx, int y, const char *utf8, uint16_t color)
{
    int width = cn_font_text_width(utf8, 1);
    outlined_text(rx - width, y, utf8, color, 1, width);
}

void cn_ui_title(int x, int y, const char *utf8, uint16_t color)
{
    int width = cn_font_text_width(utf8, 2);
    outlined_text(x + 2, y + 2, utf8, CN_C_INK, 2, width);
    outlined_text(x, y, utf8, color, 2, width);
}

int cn_ui_wrapped_height(int max_width, const char *utf8, int line_gap)
{
    if (max_width <= 0)
        return 0;
    int lines = cn_font_measure_wrapped(max_width, utf8, 1);
    return lines > 0 ? lines * CN_UI_TEXT_H + (lines - 1) * line_gap : 0;
}

void cn_ui_wrapped(int x, int y, int max_width, const char *utf8, uint16_t color,
                   int line_gap)
{
    if (max_width <= 0 || x > CN_SCREEN_W || y > CN_SCREEN_H ||
        x + max_width + 2 * cn_font_cell_w() < 0 ||
        (y < 0 && y + cn_ui_wrapped_height(max_width, utf8, line_gap) < 0))
        return;

    /* Render the full outline first so adjacent lines cannot cover the fill. */
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx != 0 || dy != 0)
                cn_font_draw_wrapped(x + dx, y + dy, max_width, line_gap, utf8,
                                     CN_C_INK, 1);
        }
    }
    cn_font_draw_wrapped(x, y, max_width, line_gap, utf8, color, 1);
}

void cn_ui_hue_chip(int x, int y, int size, int hue)
{
    if (!rect_visible(x, y, size, size))
        return;
    cn_gfx_rect(x, y, size, size, cn_hue_color((uint8_t)hue));
    cn_gfx_frame(x, y, size, size, CN_C_INK);
}

void cn_ui_dim(int amount)
{
    cn_gfx_darken(0, 0, CN_SCREEN_W, CN_SCREEN_H, amount);
}

/* Darken the frame and clipped corners around an opaque panel, skipping the
 * middle that the panel will overwrite. */
void cn_ui_dim_around(int x, int y, int w, int h, int amount)
{
    if (w <= 0 || h <= 0 || amount <= 0)
        return;
    int x0 = cn_clamp(x, 0, CN_SCREEN_W);
    int y0 = cn_clamp(y, 0, CN_SCREEN_H);
    int x1 = cn_clamp(x + w, 0, CN_SCREEN_W);
    int y1 = cn_clamp(y + h, 0, CN_SCREEN_H);
    if (y0 > 0)
        cn_gfx_darken(0, 0, CN_SCREEN_W, y0, amount);
    if (y1 < CN_SCREEN_H)
        cn_gfx_darken(0, y1, CN_SCREEN_W, CN_SCREEN_H - y1, amount);
    if (y1 > y0) {
        if (x0 > 0)
            cn_gfx_darken(0, y0, x0, y1 - y0, amount);
        if (x1 < CN_SCREEN_W)
            cn_gfx_darken(x1, y0, CN_SCREEN_W - x1, y1 - y0, amount);
    }
    int cut = cn_min(PANEL_CUT, cn_min(w, h) / 2);
    cn_gfx_darken(x, y, cut, cut, amount);
    cn_gfx_darken(x + w - cut, y + h - cut, cut, cut, amount);
}

int cn_ui_scroll(int x, int y, int w, int h, int content_h, CnScroll *s)
{
    int view_h = cn_max(0, h);
    int max_offset = content_h > view_h ? cn_min(INT16_MAX, content_h - view_h) : 0;
    s->offset = (int16_t)cn_clamp(s->offset, 0, max_offset);
    if (max_offset == 0 || !rect_visible(x, y, w, h)) {
        s->dragging = 0;
        return s->offset;
    }

    int slot = s->dragging - 1;
    if (slot < 0 || slot >= CN_MAX_POINTERS || !cn_pointers[slot].down)
        slot = cn_input_holder(x, y, w, h);
    if (slot < 0) {
        s->dragging = 0;
    } else {
        const CnPointer *pointer = &cn_pointers[slot];
        if (s->dragging != slot + 1 || s->drag_from != pointer->start_y ||
            cn_input_pressed(pointer->start_x, pointer->start_y, 1, 1)) {
            s->dragging = (uint8_t)(slot + 1);
            s->drag_from = pointer->start_y;
            s->drag_offset = s->offset;
        }
        int offset = s->drag_offset + s->drag_from - pointer->y;
        s->offset = (int16_t)cn_clamp(offset, 0, max_offset);
    }

    int track_w = cn_min(3, w);
    int track_x = x + w - track_w;
    int thumb_h = cn_min(h, cn_max(8, proportional_size(h, h, content_h)));
    int travel = h - thumb_h;
    int thumb_y = travel > 0 ? proportional_size(travel, s->offset, max_offset) : 0;
    cn_gfx_rect(track_x, y, track_w, h, CN_C_INK);
    cn_gfx_rect(track_x, y + thumb_y, track_w, thumb_h, CN_C_PAPER);
    return s->offset;
}

void cn_ui_shake(int *dx, int *dy)
{
    *dx = 0;
    *dy = 0;
    if (cn_shake_ms > 0) {
        CnRng rng;
        cn_rng_seed(&rng, cn_frame);
        /* Alternate cell parity so consecutive frames cannot repeat. */
        int parity = (int)(cn_frame & 1u);
        int cell = 2 * cn_rng_range(&rng, 0, 24 - parity) + parity;
        *dx = cell % 7 - 3;
        *dy = cell / 7 - 3;
    }
}

void cn_ui_flash(void)
{
    if (cn_flash_ms == 0)
        return;
    unsigned strength = (unsigned)cn_min(cn_flash_ms, FLASH_FULL_MS);
    unsigned r = (cn_flash_color >> 11) * strength / FLASH_FULL_MS;
    unsigned g = ((cn_flash_color >> 5) & 63u) * strength / FLASH_FULL_MS;
    unsigned b = (cn_flash_color & 31u) * strength / FLASH_FULL_MS;
    uint16_t color = (uint16_t)((r << 11) | (g << 5) | b);
    if (color != 0)
        cn_gfx_add_rect(0, 0, CN_SCREEN_W, CN_SCREEN_H, color);
}
