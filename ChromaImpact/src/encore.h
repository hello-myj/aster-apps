#pragma once
#include "app.h"
// Cues, body positions and damage gates all read this same timeline.
// frame numbers are simulation ticks (16ms), not rendered frame numbers.
enum { CUTS=7, BEATS=12, FANS=24 };
static const uint8_t slash_tick[CUTS]={124,132,140,147,153,159,165};
static const uint8_t strike_tick[BEATS]={70,81,92,103,114,125,136,144,149,154,159,164};
// The outside-in cascade, a traveling fan, then two crossing sweeps.
// These are visual support beams. The bright foreground pillars always
// light up every captured mark on the same tick that damage is applied.
static const struct SkyDrop {int tick,x,width,plane;} fan[FANS]={
    {54,42,9,0},{55,452,12,1},{60,114,10,1},{61,381,10,0},
    {66,189,11,0},{67,337,8,1},{73,245,15,0},{77,427,13,0},
    {82,368,16,1},{86,304,10,1},{90,214,13,0},{94,146,10,1},
    {98,78,17,0},{102,22,12,0},{108,422,14,1},{112,35,12,1},
    {116,353,14,0},{120,138,12,0},{125,239,15,0},{130,185,14,1},
    {136,404,12,0},{142,37,11,1},{149,160,12,0},{157,441,15,1}
};
// One pass, then a silent pause after the latch. Every echo starts
// only once the blade is completely inside the scabbard.
enum { DRAW_BEGIN=57, DRAW_CROSS=62, DRAW_END=67, DRAW_LOCK=110 };
static inline int beat_at(const uint8_t *list,int n,int t){
    for(int j=0;j<n;j++)if(t==list[j])return j;
    return -1;
}
static inline int climb(int t,int begin,int end,int high){
    int u=clamp(t-begin,0,end-begin);
    return 4*high*u*(end-begin-u)/sq(end-begin);
}
static inline int blade_pass(int t){
    int i=0;while(i+1<CUTS&&slash_tick[i+1]<=t)i++;
    return i;
}
static inline int trace_height(int i){
    return ((const int[]){0,44,82,12,60,38,0})[i];
}
