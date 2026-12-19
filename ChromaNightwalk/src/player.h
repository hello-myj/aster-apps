/* ChromaNightwalk - the player: movement, dash, weapons, skills, pickups. */
#ifndef CN_PLAYER_H
#define CN_PLAYER_H

#include <stdbool.h>
#include <stdint.h>

#include "game.h"

/* What the run scene resolved from touch input this frame. */
typedef struct {
    int move_x, move_y; /* -100..100, length <= 100 */
    bool fire;          /* hold to fire the active weapon */
    bool dash;          /* pressed this frame */
    bool skill;         /* pressed this frame */
    int swap_to;        /* 0..2 to select a weapon slot, -1 for none */
    bool use_heal;      /* pressed this frame */
} CnControls;

/* Rebuild the player from a loadout. weapons/levels are 3 entries each. */
void cn_player_reset(int char_id, const uint8_t *weapons, const uint8_t *levels,
                     const uint8_t *chips, int chip_count);
/* Recompute cn_player.stats from character passive + chips + base upgrades +
 * run bonuses. Call after any change. */
void cn_player_recalc_stats(void);
void cn_player_update(uint32_t dt_ms, const CnControls *ctl);
void cn_player_draw(void);

void cn_player_heal(int amount);
void cn_player_add_pigment(int amount);
bool cn_player_take_chip(int chip_id);          /* false when the slots are full */
void cn_player_replace_chip(int slot, int chip_id);
bool cn_player_take_weapon(int weapon_id);      /* levels up or swaps the same-hue slot */
void cn_player_on_room_enter(void);
void cn_player_on_room_clear(void);
/* Extra stats for this run only (events, curses). */
extern CnStats cn_run_bonus;

#endif
