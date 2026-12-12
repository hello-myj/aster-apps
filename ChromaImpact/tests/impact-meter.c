// Isolated combat fixture. Compile once against each source directory.
// Include the duel implementation to open a genuine, timed vulnerability
// window, without editing the release or faking its damage calculation.
#ifndef IMPACT_LOGIC_ONLY
#error "This observer is for test builds only"
#endif
#include "app.h"
#include "season.h"
#include "duel.c"

Save save;
View v;
int showcase;
static int knockout,charge;
static int finalContact;
void cue(int id,int pitch){
    (void)pitch;
    if(id==KNOCKOUT_FX)knockout=g.age/16;
    if(id==OVERCHARGE_FX)charge=g.age/16;
}
void walk_step(void){__builtin_trap();}
void outcome(bool won){v.scene=won?VICTORY:LOST;}

enum { DUMMY, HEAVY_TARGET, GUARDED, EXPOSED, INCOMING, NEW_WAVE, RIVALS };
static int initialSlotCount;
static int targetClass;
static int initialNext;
static int replaced[MAX_ENEMY];

void prepare_cast(int fighter,int target,int district,int distance,int dir,int wall,int high){
    targetClass=target;
    save=(Save){.pace=2};
    v=(View){.scene=ARENA};
    bool boss=target==GUARDED||target==EXPOSED;
    R=(Run){.mode=target<GUARDED?TRAIN:target==RIVALS?TRIAL:STORY,.d=district,
            .leg=boss?5:target==RIVALS?2:0,.room=boss?2:0,
            .fighter=fighter,.hp=120,.meter=MAX_METER};
    fight_begin();
    P.dir=dir;
    P.x=wall==1?(dir<0?30+distance:WORLD-30-distance):
        wall==2?(dir>0?32:WORLD-32):WORLD/2;
    g.cam=clamp(P.x+dir*distance/2-240,0,WORLD-480);
    int x=P.x+dir*distance;
    for(int i=0;i<g.count;i++){
        Enemy *e=&g.e[i];
        e->x=clamp(x+dir*i*12,28,WORLD-28);
        e->dir=-dir;e->delay=0;
        if(target==HEAVY_TARGET)e->kind=TANK;
        if(target==NEW_WAVE||target==INCOMING||target==RIVALS)e->hp=1;
    }
    if(target==INCOMING){
        // A prior KO is one tick from removal on this button-down.
        g.e[0].hp=0;g.e[0].act=DEAD;g.e[0].span=39;g.e[0].time=38;g.kills=1;
    }
    if(boss){
        duel_reset();
        if(target==EXPOSED)expose(&g.e[0]);
    }
    knockout=charge=finalContact=0;
    initialSlotCount=g.count;initialNext=g.nextFoe;
    for(int i=0;i<MAX_ENEMY;i++)replaced[i]=0;
    g.buttons=g.press=1<<(high?ZENITH:SPECIAL);
}
void step_cast(void){
    int dead[MAX_ENEMY]={0};
    for(int i=0;i<initialSlotCount;i++)dead[i]=g.e[i].hp<=0;
    fight_update(16);
#ifdef MEASURE_CUT
    if(g.super&&g.cut.hit>0&&P.time>=g.cut.hit&&!finalContact)finalContact=g.age/16;
#endif
    g.release|=g.buttons;g.buttons=0;
    if(targetClass>=INCOMING&&g.nextFoe>initialNext){
        for(int i=0;i<initialSlotCount;i++){
            Enemy *e=&g.e[i];
            if(e->cap>1&&e->hp==e->cap&&(dead[i]||e->delay>0))replaced[i]=1;
        }
    }
}
// Issue another ordinary ability at the first idle edge. Do not reset HP,
// position, cooldowns or damage between casts in the equal-cost scenario.
void repeat_ordinary(void){
    if(P.act==ULT||g.cinema||g.finish||g.meter<100)__builtin_trap();
    g.buttons=g.press=1<<SPECIAL;
}
// Distinguish absent, defeated and still-entering targets from live ones.
// Test both the HUD readiness result and the underlying raw input path.
int gate_probe(int hero,int mode){
    prepare_cast(hero,DUMMY,0,80,1,0,1);
    if(mode==0)g.count=0;
    if(mode==1){g.e[0].hp=0;g.e[0].act=DEAD;g.e[0].span=39;}
    if(mode==2)g.e[0].delay=90;
    if(mode==3)g.meter=299;
    if(mode==4)g.meter=200;
    if(mode==5){P.act=HURT;P.span=12;}
    if(mode==6){
        g.count=2;g.e[1]=g.e[0];g.e[0].delay=80;
    }
    int cost=g.meter,ready=zenith_ready();
    step_cast();
    return ready|(g.super?2:0)|(g.meter!=cost?4:0);
}
int snapshot(void){
    static int o[44];
    int rays=0,spawns=0,replacementHurt=0;
    int force=0;
    for(int i=0;i<10;i++)rays+=g.rays[i].time!=0;
    for(int i=0;i<MAX_FX;i++)if(g.fx[i].time==1)force=max(force,g.fx[i].force);
    for(int i=0;i<initialSlotCount;i++)if(replaced[i]){
        spawns++;if(g.e[i].hp<g.e[i].cap)replacementHurt++;
    }
    int state[]={P.act==ULT,g.super,g.cinema,g.stop,g.shake,g.meter,g.total,
      g.burstDamage,g.e[0].hp,g.e[0].cap,g.e[0].armor,g.e[0].broken,g.e[0].focus,
      g.nextFoe,g.kills,g.finish,rays,spawns,replacementHurt,P.x,P.z,P.dir,
      g.e[0].x,g.e[0].z,g.age,g.step,P.time,P.span,g.score,v.scene!=ARENA,force,
      P.hp,initialNext,finalContact?finalContact:knockout,charge};
    for(int i=0;i<(int)(sizeof state/sizeof *state);i++)o[i]=state[i];
    return (int)(uintptr_t)o;
}
