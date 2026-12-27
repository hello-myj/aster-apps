/* SPDX-License-Identifier: GPL-3.0-or-later
 * Each room owns a small independent wasm instance. No WASI or host imports. */
#include "party.h"
static match_t room;
#define EXPOSE(name) __attribute__((export_name(#name))) int name

EXPOSE(init)(unsigned code, unsigned seed)
{
    match_new(&room, code, seed, 0);
    return (int)(uintptr_t)&room.s;
}
EXPOSE(join)(void) { return match_join(&room); }
EXPOSE(leave)(unsigned id) { match_leave(&room, id); return room.s.host; }
EXPOSE(resume)(unsigned id) { return match_rejoin(&room, id); }
EXPOSE(tick)(void) { match_tick(&room); return room.s.phase; }
EXPOSE(command)(unsigned id, unsigned action, unsigned arg, unsigned seen)
{
    return match_command(&room, id, action, arg, seen);
}
EXPOSE(size)(void) { return BASE_SIZE + room.s.ore_count * sizeof(ore_t); }
