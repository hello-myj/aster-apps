/* ChromaNightwalk - combat pools: shots, zones, pickups, particles, damage.
 *
 * This module owns the pools declared in game.h and every rule that touches
 * more than one of them (shield breaks, explosions, pickups). Enemy behaviour
 * lives in enemies.c, player control in player.c.
 */
#ifndef CN_COMBAT_H
#define CN_COMBAT_H

#include <stdbool.h>
#include <stdint.h>

#include "game.h"

void cn_combat_reset(void);   /* empty every pool */
void cn_combat_update(uint32_t dt_ms);
/* True during hit-stop: the run scene must not advance enemies or the player. */
bool cn_combat_frozen(void);
void cn_combat_draw_under(void); /* floor zones and pickups */
void cn_combat_draw_over(void);  /* shots, particles, popups */

/* --- spawning ------------------------------------------------------------- */
CnShot *cn_shot_spawn(int kind, bool from_player, int hue, int x, int y, int vx, int vy,
                      int r, int dmg, int life_ms);
CnZone *cn_zone_spawn(int kind, int x, int y, int r, int dur_ms, int dmg);
void cn_pick_spawn(int kind, int id, int x, int y, int value, int group);
/* Drops scatter outward and settle; value is the amount for pigment. */
void cn_pick_drop(int kind, int id, int x, int y, int value);

/* --- effects -------------------------------------------------------------- */
void cn_fx_burst(int x, int y, int count, uint16_t color, int speed, int life_ms);
void cn_fx_popup(int x, int y, const char *text, uint16_t color, bool big);
void cn_fx_popup_num(int x, int y, int value, uint16_t color, bool big);
void cn_fx_shake(int ms);
void cn_fx_flash(int ms, uint16_t color);
void cn_fx_hitstop(int ms);
bool cn_fx_busy(void); /* shake, flash or hit-stop still running */

/* --- enemies -------------------------------------------------------------- */
int cn_enemy_spawn(int def, int x, int y, int spawn_ms);
int cn_enemy_spawn_boss(int def, int x, int y);
int cn_enemy_count(void);                 /* alive, including those still spawning */
int cn_enemy_nearest(int x, int y, int max_dist);
/* Applies damage with the chroma rules. Returns the damage dealt. */
int cn_damage_enemy(int index, int dmg, int hue, int src_x, int src_y);
void cn_damage_player(int dmg, int src_x, int src_y);
/* Area damage. from_player: hurts enemies (and breaks shields); otherwise hurts
 * the player. Enemy bullets are cleared inside the blast when from_player. */
void cn_explode(int x, int y, int r, int dmg, int hue, bool from_player);

/* Set when a chip pickup cannot be taken because the slots are full; the run
 * scene shows the swap dialog and clears it. -1 when idle. */
extern int cn_pending_chip;
/* Set when the player walks into the exit portal; the run scene clears it. */
extern bool cn_exit_reached;

#endif
