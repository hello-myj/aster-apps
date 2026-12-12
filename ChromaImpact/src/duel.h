#pragma once
#include "app.h"

// All timing is in 16 ms simulation steps. Only g.e[0] participates.
void duel_reset(void);
void duel_tick(Enemy *boss);
int duel_hit(Enemy *boss,int move,int damage);
void duel_attack(Enemy *boss);
void hazard_hit(int damage,int dir);
#ifndef IMPACT_LOGIC_ONLY
void duel_draw(void);
void duel_hint(void);
#endif
