/* ChromaNightwalk - one night run: map, rooms, waves, rewards, shop, events. */
#ifndef CN_RUN_H
#define CN_RUN_H

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "player.h"

/* Start a run in `district` (1..6). Endless uses district 6 and loops depths. */
void cn_run_start(int district, bool endless, uint32_t seed);
/* Per-frame logic of the room the player is in. */
void cn_run_update(uint32_t dt_ms, const CnControls *ctl);
/* Room, props, zones, entities, shots, particles - everything except the HUD. */
void cn_run_draw(void);
bool cn_run_over(void);  /* dead or won */
bool cn_run_won(void);
bool cn_run_active(void); /* a run is in progress (the run scene resumes it) */
int cn_run_district(void);
bool cn_run_endless(void);
int cn_run_depth(void);

/* Map: rooms reachable from the current one. */
int cn_run_option_count(void);
int cn_run_option(int i);
bool cn_run_choose(int option); /* enter the chosen room */
const char *cn_run_room_name(void);
int cn_run_room_type(void);

/* Shop (state CN_RS_SHOP). */
bool cn_run_shop_buy(int slot);
bool cn_run_shop_reroll(void);
int cn_run_shop_price(int slot);
/* Rest room (state CN_RS_REST). */
bool cn_run_rest_heal(void);
bool cn_run_rest_upgrade(int weapon_slot);
/* Event room (state CN_RS_EVENT). */
int cn_run_event_choices(void);
bool cn_run_event_choose(int choice);
const char *cn_run_event_result(void);
/* After a room's content is done: leave through the portal (also used by the
 * special rooms once the player is finished with them). */
void cn_run_leave(void);
/* Number of reward pickups still on the floor. */
int cn_run_rewards_left(void);

#endif
