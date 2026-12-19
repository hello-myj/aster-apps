/* ChromaNightwalk - touch input.
 *
 * Up to four fingers are tracked. Scenes use immediate-mode queries: a widget
 * asks "was this rect tapped this frame?" while it draws itself.
 */
#ifndef CN_INPUT_H
#define CN_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include "platform.h"

#define CN_MAX_POINTERS 4

typedef struct {
    bool down;
    int16_t x, y;
    int16_t start_x, start_y;
    uint32_t down_ms;
} CnPointer;

extern CnPointer cn_pointers[CN_MAX_POINTERS];

/* Feed raw touch events (called by the app shell). */
void cn_input_touch(CnTouch phase, int slot, int x, int y, uint32_t now_ms);
/* Explicitly discard any queued edges at a frame boundary. */
void cn_input_begin_frame(void);

/* A finger went down inside the rect this frame. */
bool cn_input_pressed(int x, int y, int w, int h);
/* A tap completed inside the rect this frame (down, or down+up within one frame). */
bool cn_input_clicked(int x, int y, int w, int h);
/* A finger that started inside the rect is still down. */
bool cn_input_held(int x, int y, int w, int h);
/* A finger that started inside the rect is still down; returns its index or -1. */
int cn_input_holder(int x, int y, int w, int h);
/* Vertical drag (pixels, positive = down) of the finger that started in the rect. */
int cn_input_drag_dy(int x, int y, int w, int h);
/* True if any finger went down this frame. */
bool cn_input_any_pressed(void);
/* Discard queued edges after frame queries or when a modal swallows input. */
void cn_input_consume(void);

#endif
