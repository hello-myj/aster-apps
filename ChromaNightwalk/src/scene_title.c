/* ChromaNightwalk - title screen. */
#include "scenes.h"

#include <string.h>

#include "art.h"
#include "audio.h"
#include "font.h"
#include "gfx.h"
#include "input.h"
#include "meta.h"
#include "ui.h"

static uint32_t g_blink_ms;

void cn_title_enter(void)
{
    g_blink_ms = 0;
    cn_music(CN_MUS_TITLE);
}

void cn_title_update(uint32_t dt_ms)
{
    g_blink_ms = (g_blink_ms + dt_ms) % 1000u;
    if (!cn_input_pressed(0, 0, CN_SCREEN_W, CN_SCREEN_H) ||
        !cn_input_clicked(0, 0, CN_SCREEN_W, CN_SCREEN_H))
        return;

    cn_input_consume();
    cn_sfx(CN_SFX_SELECT);
    for (int id = 0; id < CN_STORY_COUNT; ++id) {
        const char *key = cn_story[id].key;
        if (key && strcmp(key, "prologue") == 0 && !cn_meta_story_seen(id)) {
            cn_story_play(id, CN_SC_HUB);
            return;
        }
    }
    cn_goto(CN_SC_HUB);
}

void cn_title_draw(void)
{
    int w = 0, h = 0;
    const uint16_t *bg = cn_art_bg_dim(CN_BG_TITLE, 6, &w, &h);
    if (bg) {
        /* Already darkened when it was decoded, so this is a plain copy. */
        cn_gfx_blit_dim(bg, w, h, 0, 0, 0);
    } else {
        cn_gfx_clear(CN_C_NIGHT);
        for (int band = 0; band < 3; ++band) {
            for (int row = 0; row < 16; row += 2) {
                for (int x = 12 + row % 4; x < 464; x += 4)
                    cn_gfx_rect(x, 90 + 138 * band + row, 2, 1, CN_C_DEEP);
            }
        }
    }

    const char *logo = "極彩夜行";
    int center = CN_SCREEN_W / 2;
    cn_font_draw_shadow(center - cn_font_text_width(logo, 3) / 2, 161,
                        logo, CN_C_PAPER, CN_C_INK, 3);
    cn_gfx_rect(center - 84, 213, 112, 2, CN_C_MAGENTA);
    cn_gfx_rect(center + 28, 213, 56, 2, CN_C_YELLOW);
    cn_ui_text_center(center, 228, "CHROMA NIGHTWALK", CN_C_CYAN, 1);

    if (g_blink_ms < 500u)
        cn_ui_text_center(center, 387, "点击开始", CN_C_PAPER, 1);
    cn_ui_text_right(460, 451, "v0.1", CN_C_ASH);
}
