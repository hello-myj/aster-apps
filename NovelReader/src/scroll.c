/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "scroll.h"

#define SUBPIXEL 256
#define MAX_VELOCITY (5 * SUBPIXEL)

static int clamp(int64_t value, int low, int high)
{
    return value < low ? low : value > high ? high : (int)value;
}

int scroll_position(const Scroll *scroll)
{
    return (int)(scroll->offset / SUBPIXEL);
}

static void move(Scroll *scroll, int64_t target, int limit)
{
    int64_t end = (int64_t)limit * SUBPIXEL;
    scroll->offset = target < 0 ? 0 : target > end ? end : target;
    if ((scroll->offset == 0 && scroll->velocity < 0) || (scroll->offset == end && scroll->velocity > 0))
        scroll->velocity = 0;
}

void scroll_to(Scroll *scroll, int position, int limit)
{
    scroll->velocity = 0;
    move(scroll, (int64_t)position * SUBPIXEL, limit);
}

void scroll_hold(Scroll *scroll, uint64_t now)
{
    scroll->velocity = 0;
    scroll->updated = now;
}

void scroll_drag(Scroll *scroll, int distance, int limit, uint64_t now)
{
    if (!distance)
        return;
    int dt = clamp(now - scroll->updated, 8, 90);
    int sample = clamp((int64_t)distance * SUBPIXEL / dt, -MAX_VELOCITY, MAX_VELOCITY);
    scroll->velocity = (scroll->velocity + 2 * sample) / 3;
    scroll->updated = now;
    move(scroll, scroll->offset + (int64_t)distance * SUBPIXEL, limit);
}

void scroll_release(Scroll *scroll, uint64_t now)
{
    if (now - scroll->updated > 85)
        scroll->velocity = 0;
    scroll->updated = now;
}

int scroll_coast(Scroll *scroll, int limit, uint64_t now)
{
    if (!scroll->velocity || now <= scroll->updated)
        return 0;
    int before = scroll_position(scroll);
    int dt = clamp(now - scroll->updated, 1, 40);
    scroll->updated = now;
    move(scroll, scroll->offset + (int64_t)scroll->velocity * dt, limit);
    scroll->velocity = scroll->velocity * (160 - dt) / 160;
    if (scroll->velocity > -24 && scroll->velocity < 24)
        scroll->velocity = 0;
    return before != scroll_position(scroll);
}
