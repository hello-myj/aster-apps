/* ChromaNightwalk - baked 12px bitmap font (Fusion Pixel, SIL OFL 1.1). */
#ifndef CN_FONT_H
#define CN_FONT_H

#include <stdbool.h>
#include <stdint.h>

bool cn_font_load(const char *relative);

int cn_font_cell_w(void);
int cn_font_cell_h(void);

/* Width in pixels of the whole string at the given integer scale. */
int cn_font_text_width(const char *utf8, int scale);

/* Draw with the top-left corner of the text cell at (x, y). */
void cn_font_draw(int x, int y, const char *utf8, uint16_t color, int scale);
void cn_font_draw_outline(int x, int y, const char *utf8, uint16_t fill, uint16_t outline,
                          int scale);
void cn_font_draw_shadow(int x, int y, const char *utf8, uint16_t fill, uint16_t shadow,
                         int scale);

/* Greedy wrap on UTF-8 boundaries. Returns the number of lines drawn. */
int cn_font_draw_wrapped(int x, int y, int max_width, int line_gap, const char *utf8,
                         uint16_t color, int scale);
int cn_font_measure_wrapped(int max_width, const char *utf8, int scale);

#endif
