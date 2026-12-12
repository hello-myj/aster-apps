#pragma once
#include "app.h"

// Six frequencies. A contract number is the encounter within that chapter.
extern const char *const trial_title[6];
extern const char *const trial_stage[6][3];
extern const char *const trial_goal[6][3];
extern const char *const trial_intro[6][3];
extern const char *const trial_outro[6];
int trial_rival(int district);

void trials_begin(void);
void trials_tick(void);
void trials_contact(void);
bool trials_enemy(Enemy *enemy,int slot);
bool trials_guard(Enemy *e,int move,int *value);
bool rival_cast(const Enemy *e);
bool rival_threat(const Enemy *e);
bool trials_sprite(const Enemy *enemy,int x,int y);
void trials_draw(void);
void trials_label(void);
