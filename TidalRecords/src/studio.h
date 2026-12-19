#pragma once
#include "game.h"
extern int playing,deck,beat,silent,writeError;
extern uint32_t elapsed,total;
void restore(void);
void save(void);
void sound_init(void);
void sound_stop(void);
void music(int i);
void cue(int i,int pitch);
void listen(int active);
void note(int n);
void clock_audio(int radio,int studio,int dt);
void toggle_loop(void);
