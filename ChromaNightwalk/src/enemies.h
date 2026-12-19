/* ChromaNightwalk - enemy and boss behaviour. */
#ifndef CN_ENEMIES_H
#define CN_ENEMIES_H

#include <stdint.h>

#include "game.h"

/* Advance every live enemy (movement, attacks, boss patterns). */
void cn_enemies_update(uint32_t dt_ms);
/* Draw enemies sorted by y, with shields, telegraphs and health bars. */
void cn_enemies_draw(void);
/* Radius of the collision circle for an enemy or boss definition. */
int cn_enemy_radius(int def, bool boss);
/* Boss pattern helpers shared with the run module. */
void cn_enemy_boss_shift(int index);

#endif
