// This file only belongs to the isolated trial harness. Include the trial
// implementation to observe its transient stage props, never to mutate them.
#ifndef IMPACT_LOGIC_ONLY
#error "Compile this observer only for tests"
#endif
#include "../src/trials.c"

Save save;
View v;
int showcase;
void cue(int id,int pitch){(void)id;(void)pitch;}
void walk_step(void){__builtin_trap();}
void outcome(bool won){v.scene=won?PRIZE:LOST;}

void trial_test(int d,int leg,int fighter,int pace){
    save=(Save){.pace=pace};
    v=(View){.scene=ARENA};
    R=(Run){.mode=TRIAL,.d=d,.leg=leg,.hp=120,.meter=35,.fighter=fighter};
    fight_begin();
}
// Replay the same controller edges, including simultaneous buttons, as
// game.c::sync_input. No intervention in world state during the fight.
void tick(int held,int ms){
    g.press|=held&~g.buttons;
    g.release|=g.buttons&~held;
    g.buttons=held;
    fight_update(ms);
}
int observe(void){
    static int out[48];
    int near=10000,danger=0,gap=0;
    for(int j=0;j<g.count;j++){
        const Enemy *e=&g.e[j];
        if(!e->hp||e->delay)continue;
        if(mag(P.x-e->x)<near){near=mag(P.x-e->x);gap=e->x-P.x;}
        if(e->act==TELL&&e->span-e->time<=8&&mag(P.x-e->x)<230)danger=1;
    }
    for(int i=0;i<MAX_BALL;i++){
        const Orb *o=&g.orbs[i];
        if(o->ttl&&mag(P.x-o->x)<67&&mag(o->z-P.z-45)<70)danger=1;
    }
    int vals[]={P.x,P.z,P.hp,P.act,P.time,P.rushcd,P.ready,P.cooldown,g.meter,
      g.objective,g.captured[0],g.captured[1],g.captured[2],g.seal,g.kills,g.totalFoes,
      g.age,g.step,g.stop,g.cinema,g.finish,g.score,g.peak,g.perfect,g.total,
      b.x,b.z,b.side,b.delay,b.cargo,b.live,b.rival,b.rage,b.hit,
      gap,danger,near,v.scene==PRIZE?1:v.scene==LOST?-1:0,g.e[0].hp,g.e[0].cap,g.count};
    for(unsigned i=0;i<sizeof vals/sizeof(int);i++)out[i]=vals[i];
    return (int)(uintptr_t)out;
}
