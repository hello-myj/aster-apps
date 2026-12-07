/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef READER_SCROLL_H
#define READER_SCROLL_H

#include <stdint.h>

typedef struct {
    int64_t offset;
    int velocity;
    uint64_t updated;
} Scroll;

int scroll_position(const Scroll *scroll);
void scroll_to(Scroll *scroll, int position, int limit);
void scroll_hold(Scroll *scroll, uint64_t now);
void scroll_drag(Scroll *scroll, int distance, int limit, uint64_t now);
void scroll_release(Scroll *scroll, uint64_t now);
int scroll_coast(Scroll *scroll, int limit, uint64_t now);

#endif
