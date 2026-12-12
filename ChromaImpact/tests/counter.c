// Same combat and input edges as trial-driver. Only the initial Run differs.
#include "trial-driver.c"
void invite(int district,int fighter,int pace,int hard){
    save=(Save){.pace=pace};
    v=(View){.scene=ARENA};
    R=(Run){.mode=TRIAL,.leg=2,.side=1,.d=district,.hp=120,.fighter=fighter,.hard=hard};
    fight_begin();
}
int signals(void){
    // Keep the original first twelve observation fields stable for replays.
    // Counter windows and projectiles are observed only after real input.
    static int out[25];
    const Enemy *e=g.e;
    int incoming=0,nearest=10000,orbX=0,orbZ=0;
    for(int i=0;i<MAX_BALL;i++){
        const Orb *o=g.orbs+i;
        if(!o->ttl)continue;
        ++incoming;
        int d=mag(o->x-P.x);
        if(d<nearest){nearest=d;orbX=o->x-P.x;orbZ=o->z;}
    }
    int values[]={e->act,e->time,e->span,e->move,e->dir,e->mark,e->x,e->z,
                  challenge.charge,challenge.special,challenge.stage,b.escape,
                  P.inv,P.guard,P.dir,P.vz,P.jumped,P.span,g.super,g.attackSerial,
                  incoming,orbX,orbZ,P.evaded,R.fighter};
    _Static_assert(sizeof out==sizeof values,"counter signal layout");
    for(unsigned i=0;i<sizeof values/sizeof(int);i++)out[i]=values[i];
    return (int)(uintptr_t)out;
}
