/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MINEPARTY_LAN_H
#define MINEPARTY_LAN_H
#include "party.h"

/* A host owns the simulation. A guest needs only the eight digits from the
 * host's lobby. The existing WebSocket transport remains independent. */
int lan_begin(match_t *host, const char *digits, uint32_t now, uint32_t seed, int desktop);
int lan_command(unsigned action, unsigned arg, unsigned seen, unsigned serial, uint32_t now);
/* 1 = fresh validated snapshot, 0 = pending, negative = terminal ASTER error.
 * A nonzero rule is a game error to display, independent of transport status. */
int lan_poll(uint32_t now, snapshot_t *next, char digits[9], int *rule);
void lan_leave(uint32_t now);
void lan_drain(uint32_t now);
#endif
