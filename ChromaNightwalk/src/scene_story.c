/* ChromaNightwalk - story playback. */
#include "scenes.h"

#include <string.h>

#include "art.h"
#include "audio.h"
#include "font.h"
#include "gfx.h"
#include "input.h"
#include "meta.h"
#include "ui.h"

enum {
    CHAR_MS = 25,
    SKIP_X = 392, SKIP_Y = 10, SKIP_W = 76, SKIP_H = 34,
    CG_Y = 56, CG_H = 320,
    PORTRAIT_X = 120, PORTRAIT_Y = 40, PORTRAIT_W = 240, PORTRAIT_H = 320,
};

static int g_story_id;
static const CnStorySeg *g_segment;
static int g_line;
static size_t g_revealed_bytes;
static uint32_t g_char_ms;
static bool g_complete, g_finished;

static const CnStoryLine *current_line(void)
{
    if (!g_segment || g_line >= g_segment->line_count)
        return NULL;
    return &cn_story_lines[g_segment->line_off + g_line];
}

static void reset_line(void)
{
    const CnStoryLine *line = current_line();
    g_revealed_bytes = 0;
    g_char_ms = 0;
    g_complete = !line || !line->text || !line->text[0];
}

void cn_story_enter(void)
{
    g_story_id = cn_story_pending();
    g_segment = g_story_id >= 0 && g_story_id < CnStoryId_COUNT
                    ? &cn_story[g_story_id] : NULL;
    g_line = 0;
    g_finished = false;
    reset_line();
}

static void finish_story(void)
{
    g_finished = true;
    if (g_segment && (g_segment->key || g_segment->line_count)) {
        cn_meta_see_story(g_story_id);
        if (g_segment->cg)
            cn_meta_see_cg(g_segment->cg - 1);
        cn_meta_save();
    }
    cn_goto(cn_story_after());
}

void cn_story_update(uint32_t dt_ms)
{
    if (g_finished)
        return;
    const CnStoryLine *line = current_line();
    if (!line) {
        finish_story();
        return;
    }

    /* Use the down edge so a release in a later frame cannot advance again. */
    if (cn_input_pressed(SKIP_X, SKIP_Y, SKIP_W, SKIP_H)) {
        cn_sfx(CN_SFX_MOVE);
        finish_story();
        return;
    }
    if (cn_input_any_pressed()) {
        cn_sfx(CN_SFX_MOVE);
        if (!g_complete) {
            g_complete = true;
        } else if (++g_line == g_segment->line_count) {
            finish_story();
        } else {
            reset_line();
        }
        return;
    }

    if (g_complete)
        return;
    g_char_ms += dt_ms;
    while (g_char_ms >= CHAR_MS && !g_complete) {
        g_char_ms -= CHAR_MS;
        do {
            ++g_revealed_bytes;
        } while (((unsigned char)line->text[g_revealed_bytes] & 0xC0u) == 0x80u);
        g_complete = !line->text[g_revealed_bytes];
    }
}

static void paper_frame(int x, int y, int w, int h)
{
    cn_gfx_frame(x, y, w, h, CN_C_PAPER);
    cn_gfx_frame(x + 1, y + 1, w - 2, h - 2, CN_C_PAPER);
}

/* Scene art has a nonnegative origin. Copy every pixel, including RGB565 black. */
static void draw_opaque_image(const uint16_t *pixels, int w, int h, int x, int y)
{
    int width = cn_min(w, cn_fb_w - x);
    int height = cn_min(h, cn_fb_h - y);
    if (!cn_fb || width <= 0)
        return;
    for (int row = 0; row < height; ++row) {
        memcpy(cn_fb + (y + row) * cn_fb_pitch + x, pixels + row * w,
               (size_t)width * sizeof(*pixels));
    }
}

static void draw_art(const char *title)
{
    int w = 0, h = 0;
    if (g_segment->cg) {
        const uint16_t *pixels = cn_art_cg(g_segment->cg - 1, &w, &h);
        if (pixels) {
            draw_opaque_image(pixels, w, h, 0, CG_Y);
        } else {
            w = CN_SCREEN_W;
            h = CG_H;
            cn_gfx_rect(0, CG_Y, w, h, CN_C_DEEP);
            cn_ui_text_center(w / 2, CG_Y + h / 2 - 12, title, CN_C_PAPER, 2);
        }
        paper_frame(0, CG_Y, w, h);
    } else if (g_segment->portrait) {
        const uint16_t *bg = cn_art_bg(CN_BG_BOSS, &w, &h);
        if (bg)
            draw_opaque_image(bg, w, h, 0, 0);
        const uint16_t *pixels = cn_art_portrait(g_segment->portrait - 1, &w, &h);
        if (pixels)
            draw_opaque_image(pixels, w, h, PORTRAIT_X, PORTRAIT_Y);
        else
            cn_gfx_rect(PORTRAIT_X, PORTRAIT_Y, PORTRAIT_W, PORTRAIT_H, CN_C_DEEP);
        paper_frame(PORTRAIT_X - 2, PORTRAIT_Y - 2,
                    PORTRAIT_W + 4, PORTRAIT_H + 4);
    }
}

void cn_story_draw(void)
{
    cn_gfx_clear(CN_C_NIGHT);
    if (!g_segment)
        return;
    const char *title = g_segment->title ? g_segment->title : "";
    draw_art(title);

    if (g_line == 0)
        cn_ui_title(16, 14, title, CN_C_YELLOW);
    cn_ui_panel(SKIP_X, SKIP_Y, SKIP_W, SKIP_H, CN_C_DEEP, CN_C_PAPER);
    cn_ui_text_center(SKIP_X + SKIP_W / 2, SKIP_Y + 11, "跳过", CN_C_PAPER, 1);

    const CnStoryLine *line = current_line();
    if (!line)
        return;
    cn_ui_panel(10, 384, 460, 86, CN_C_INK, CN_C_PAPER);
    if (line->speaker && line->speaker[0]) {
        int tab_w = cn_font_text_width(line->speaker, 1) + 26;
        cn_ui_panel(22, 374, tab_w, 26, CN_C_CYAN, CN_C_PAPER);
        cn_font_draw(35, 381, line->speaker, CN_C_INK, 1);
    }

    char visible[512];
    const char *body = line->text ? line->text : "";
    if (!g_complete && g_revealed_bytes < sizeof visible) {
        memcpy(visible, body, g_revealed_bytes);
        visible[g_revealed_bytes] = '\0';
        body = visible;
    }
    cn_ui_wrapped(24, 408, 414, body, CN_C_PAPER, 3);
    if (g_complete && (cn_now / 350u & 1u) == 0)
        cn_ui_text_right(454, 449, "▼", CN_C_YELLOW);
}
