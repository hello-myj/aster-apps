/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef FREEDOOM_CONTROLS_H
#define FREEDOOM_CONTROLS_H

#include <stdbool.h>
#include <stdint.h>

void freedoom_controls_touch(unsigned slot, int x, int y, unsigned action);
void freedoom_controls_update(bool loaded);
void freedoom_controls_draw(uint16_t *pixels);
bool freedoom_controls_dirty(void);
void freedoom_controls_reset(void);
int DG_GetKey(int *pressed, uint8_t *key);

#endif
