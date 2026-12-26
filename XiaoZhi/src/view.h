/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef XIAOZHI_VIEW_H
#define XIAOZHI_VIEW_H
#include "protocol.h"

typedef enum {
    SETUP, IDLE, CONNECTING, HELLO, READY, ARMING, RECORDING, SENDING,
    WAITING, PLAYING, DRAINING, ABORTING
} Phase;

typedef struct {
    Phase phase;
    const char *notice;
    char host[96], heard[CAPTION], reply[CAPTION];
    int error, check, pressed;
    uint32_t now, entered;
} Screen;

int view_init(void);
int view_draw(const Screen *s);
int view_hit(unsigned x, unsigned y);
void view_close(void);
#endif
