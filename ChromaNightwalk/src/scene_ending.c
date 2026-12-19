/* ChromaNightwalk - the final choice. */
#include "scenes.h"

#include <string.h>

#include "art.h"
#include "audio.h"
#include "gfx.h"
#include "input.h"
#include "meta.h"
#include "ui.h"

enum {
    CHOICE_X = 16,
    CHOICE_Y = 130,
    CHOICE_W = 448,
    CHOICE_H = 88,
    CHOICE_STEP = 104,
    CHOICE_COUNT = 3,
};

static const struct {
    const char *label;
    const char *desc;
    const char *key;
    uint16_t accent;
} k_choices[CHOICE_COUNT] = {
    { "归还", "让整座城市重新拥有颜色。", "end_a", CN_C_CYAN },
    { "垄断", "把颜色留给调色师。", "end_b", CN_C_MAGENTA },
    { "毁掉", "摧毁管制系统，让城市在灰色中自由。", "end_c", CN_C_YELLOW },
};

void cn_ending_enter(void)
{
    cn_music(CN_MUS_ENDING);
}

void cn_ending_update(uint32_t dt_ms)
{
    (void)dt_ms;
    for (int i = 0; i < CHOICE_COUNT; ++i) {
        int y = CHOICE_Y + i * CHOICE_STEP;
        if (!cn_input_pressed(CHOICE_X, y, CHOICE_W, CHOICE_H) ||
            !cn_input_clicked(CHOICE_X, y, CHOICE_W, CHOICE_H))
            continue;

        cn_input_consume();
        cn_sfx(CN_SFX_SELECT);
        cn_meta_set_ending(i);
        cn_meta_save();
        for (int id = 0; id < CN_STORY_COUNT; ++id) {
            const char *key = cn_story[id].key;
            if (key && strcmp(key, k_choices[i].key) == 0) {
                cn_story_play(id, CN_SC_TITLE);
                return;
            }
        }
        cn_goto(CN_SC_TITLE);
        return;
    }
}

void cn_ending_draw(void)
{
    int w = 0, h = 0;
    const uint16_t *bg = cn_art_bg(CN_BG_ENDING, &w, &h);
    if (bg) {
        cn_gfx_blit_dim(bg, w, h, 0, 0, 0);
    } else {
        cn_gfx_clear(CN_C_NIGHT);
        for (int band = 0; band < 3; ++band) {
            for (int row = 0; row < 16; row += 2) {
                for (int x = 12 + row % 4; x < 464; x += 4)
                    cn_gfx_rect(x, 112 + 116 * band + row, 2, 1, CN_C_DEEP);
            }
        }
    }

    cn_ui_title(26, 34, "抉择", CN_C_PAPER);
    cn_ui_text(26, 78, "颜色回来了。现在它属于谁？", CN_C_PAPER);
    for (int i = 0; i < CHOICE_COUNT; ++i) {
        int y = CHOICE_Y + i * CHOICE_STEP;
        cn_ui_card(CHOICE_X, y, CHOICE_W, CHOICE_H, CN_C_DEEP, CN_C_SLATE,
                   k_choices[i].accent);
        cn_ui_text(36, y + 22, k_choices[i].label, k_choices[i].accent);
        cn_ui_text(36, y + 51, k_choices[i].desc, CN_C_PAPER);
    }
}
