#pragma once
#include "app.h"

static inline int badges(int district){return (save.trials>>(3*district))&7u;}
static inline bool recruited(int hero){return hero==REI||(hero>0&&hero<CREW_COUNT&&(save.roster&(1u<<(hero-1)))!=0);}
static inline bool challenge_open(int district){
    return (unsigned)district<4&&(save.clear120&(1u<<district))&&!recruited(district+1);
}
void challenge_opening(int d,Scene source);
void challenge_screen(void);
void swap_screen(void);
void joined_screen(void);
static inline bool frequency(int d){
    return d==0||(d>0&&d<6&&((save.clear120&(1u<<(d-1)))||badges(d-1)==7));
}
static inline int stage_open(int d){return badges(d)==0?0:badges(d)==1?1:2;}
static inline bool zenith_ready(void){
    if(R.freewalk||showcase||!P.hp||g.finish||g.cinema||P.act==ULT||P.act==HURT||g.meter!=MAX_METER)return false;
    for(int i=0;i<g.count;i++)if(g.e[i].hp>0&&!g.e[i].delay)return true;
    return false;
}
extern const char *const finisher[CREW_COUNT];
void frequency_screen(void);
void brief_screen(void);
void prize_screen(void);
void film_draw(void);
int film_length(void);
void zenith_draw(void);
void finish_back(void);
void finish_actor(void);
void zenith_button(void);
int zenith_cel(void);
void ryo_beam(void);
void flash_crop(int panel,int x,int y,int w,int h,int pan,int dir);
void split_field(int distance,int phase);
void omen(int id,int x,int y,int size,int sine,int cosine, int split);
void negative_wave(int x,int y,int age);
void film_page(int shift);
