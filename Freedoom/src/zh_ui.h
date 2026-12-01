/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef FREEDOOM_ZH_UI_H
#define FREEDOOM_ZH_UI_H

#include <aster_gfx.h>

enum { FREEDOOM_ZH_HEIGHT = 12 };

int freedoom_zh_width(const char *utf8);
void freedoom_zh_draw(int x, int y, const char *utf8, unsigned char palette_index);
void freedoom_zh_draw_rgb(aster_gfx_t *gfx, int x, int y, const char *utf8, uint16_t color);

#endif
