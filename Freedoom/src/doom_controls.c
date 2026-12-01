/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "doomstat.h"

enum {
    CONTROL_INACTIVE = 0, CONTROL_LEVEL = 1, CONTROL_MENU = 2, CONTROL_AUTOMAP = 3,
    MAX_SWIPE_DELTA = 512, MAX_MOUSE_ACCUMULATION = 512,
    MAX_TOUCH_FORWARD = 50, MAX_TOUCH_SIDE = 40,
};

// g_game.c uses this accumulator for yaw and clears it after each ticcmd.
extern int mousex;
static int touch_forward, touch_side;

static int clamp(int value, int minimum, int maximum)
{
    if (value < minimum)
        return minimum;
    return value > maximum ? maximum : value;
}

static const player_t *level_player(void)
{
    if (gamestate != GS_LEVEL || (unsigned)consoleplayer >= MAXPLAYERS ||
        !playeringame[consoleplayer] || !players[consoleplayer].mo)
        return NULL;
    return &players[consoleplayer];
}

int freedoom_control_context(void)
{
    if (menuactive)
        return CONTROL_MENU;
    if (!level_player() || !usergame || demoplayback || paused)
        return CONTROL_INACTIVE;
    return automapactive ? CONTROL_AUTOMAP : CONTROL_LEVEL;
}

static boolean accepts_motion(void)
{
    return freedoom_control_context() == CONTROL_LEVEL &&
           players[consoleplayer].playerstate == PST_LIVE;
}

void freedoom_turn(int delta)
{
    if (!accepts_motion())
        return;

    // An ev_mouse packet would also replace the mouse button mask and Y.
    // Feed only its horizontal component using G_Responder's sensitivity.
    const int raw = clamp(delta, -MAX_SWIPE_DELTA, MAX_SWIPE_DELTA);
    const int scaled = raw * (clamp(mouseSensitivity, 0, 9) + 5) / 10;
    const int previous = clamp(mousex, -MAX_MOUSE_ACCUMULATION, MAX_MOUSE_ACCUMULATION);
    mousex = clamp(previous + scaled, -MAX_MOUSE_ACCUMULATION, MAX_MOUSE_ACCUMULATION);
}

void freedoom_set_touch_move(int forward, int side)
{
    touch_forward = clamp(forward, -MAX_TOUCH_FORWARD, MAX_TOUCH_FORWARD);
    touch_side = clamp(side, -MAX_TOUCH_SIDE, MAX_TOUCH_SIDE);
    if ((touch_forward || touch_side) && !accepts_motion())
        touch_forward = touch_side = 0;
}

// Called by G_BuildTiccmd before Doom's final movement clamp. One APP sample
// applies to every logic tic until the APP reports a new touch position.
void freedoom_add_touch_move(int *forward, int *side)
{
    if (!touch_forward && !touch_side)
        return;
    if (!accepts_motion()) {
        touch_forward = touch_side = 0;
        return;
    }
    *forward += touch_forward;
    *side += touch_side;
}

unsigned freedoom_owned_weapon_slots(void)
{
    const player_t *player = level_player();
    if (!player)
        return 0;

    unsigned slots = 0;
    for (unsigned weapon = wp_fist; weapon <= wp_bfg; ++weapon)
        if (player->weaponowned[weapon])
            slots |= 1u << weapon;
    if (player->weaponowned[wp_chainsaw])
        slots |= 1u << wp_fist;
    if (gamemode == commercial && player->weaponowned[wp_supershotgun])
        slots |= 1u << wp_shotgun;
    return slots;
}

int freedoom_current_weapon_slot(void)
{
    const player_t *player = level_player();
    if (!player)
        return 0;

    // A follow-up tap should cycle from the latest selection during the swap animation.
    const weapontype_t weapon = player->pendingweapon == wp_nochange ?
                                    player->readyweapon : player->pendingweapon;
    if (weapon == wp_chainsaw)
        return 1;
    if (weapon == wp_supershotgun)
        return 3;
    return (unsigned)weapon <= wp_bfg ? (int)weapon + 1 : 0;
}
