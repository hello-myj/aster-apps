/* ChromaNightwalk - immediate-mode UI widgets on top of gfx + font. */
#ifndef CN_UI_H
#define CN_UI_H

#include <stdbool.h>
#include <stdint.h>

#include "game.h"

#define CN_UI_TEXT_H 12

/* Panel with clipped corners and a hard offset shadow. */
void cn_ui_panel(int x, int y, int w, int h, uint16_t fill, uint16_t edge);
/* Same, plus a 2 px accent bar along the top. */
void cn_ui_card(int x, int y, int w, int h, uint16_t fill, uint16_t edge, uint16_t accent);
/* Buttons return true on the frame they are tapped. */
bool cn_ui_button(int x, int y, int w, int h, const char *label, bool enabled);
bool cn_ui_button_accent(int x, int y, int w, int h, const char *label, uint16_t accent, bool enabled);
bool cn_ui_button_icon(int x, int y, int w, int h, int icon_id, const char *label, bool enabled);
/* Circular touch button drawn as a ring with an icon (gameplay controls). */
bool cn_ui_round_button(int cx, int cy, int r, int icon_id, uint16_t color, bool held);

void cn_ui_bar(int x, int y, int w, int h, int value, int max, uint16_t fill, uint16_t back);
void cn_ui_text(int x, int y, const char *utf8, uint16_t color);
void cn_ui_text_center(int cx, int y, const char *utf8, uint16_t color, int scale);
void cn_ui_text_right(int rx, int y, const char *utf8, uint16_t color);
void cn_ui_title(int x, int y, const char *utf8, uint16_t color); /* 2x, outlined */
void cn_ui_wrapped(int x, int y, int max_width, const char *utf8, uint16_t color, int line_gap);
int cn_ui_wrapped_height(int max_width, const char *utf8, int line_gap);
/* Small square colour swatch for a hue. */
void cn_ui_hue_chip(int x, int y, int size, int hue);
/* Darken the whole screen (0..31). */
void cn_ui_dim(int amount);
/* Darken everything outside an opaque panel instead of the whole screen. */
void cn_ui_dim_around(int x, int y, int w, int h, int amount);

/* Vertical scroll helper for long lists. */
typedef struct {
    int16_t offset;
    int16_t drag_from;
    int16_t drag_offset;
    uint8_t dragging;
} CnScroll;
/* Call once per frame before drawing the list; handles drag and returns the
 * current offset. `content_h` is the total height of the list content. */
int cn_ui_scroll(int x, int y, int w, int h, int content_h, CnScroll *s);

/* Screen-level effects driven by the combat module. */
void cn_ui_shake(int *dx, int *dy);
void cn_ui_flash(void);

#endif
