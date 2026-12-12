// Test-only fixed-step controller. The shipping package sees ordinary keys
// and touches only. Keep the original observation indices for gait.cjs.
#include "../src/app.h"
#include "../src/campaign.h"
#include "../src/season.h"
#ifdef IMPACT_LOGIC_ONLY
#include "../src/walk.c"
#endif
Save save;
void music(int track){(void)track;}
void cue(int id,int pitch){(void)id;(void)pitch;}
void prep_stage(void){}
void backdrop(int k){(void)k;}
void path_art(int k){(void)k;}
void road_art(int k,bool memory){(void)k;(void)memory;}
void store(void){save.serial++;}
int out[176];
int inspect(void){
    int danger=0,x=0,near=9999;
    for(int i=0;i<g.count;i++){
        Enemy *e=g.e+i;
        if(!e->hp||e->delay)continue;
        int gap=mag(e->x-P.x);
        if(gap<near){near=gap;x=e->x-P.x;}
        if(e->act==TELL&&e->span-e->time<=8&&gap<155)danger=1;
    }
    for(int j=0;j<MAX_BALL;j++){
        Orb *o=g.orbs+j;
        if(o->ttl&&mag(o->x-P.x)<52&&o->z<90)danger=1;
    }
    int state[]={v.scene,v.age,R.d,R.room,P.hp,P.x,P.z,P.act,P.time,P.rushcd,
        P.ready,g.meter,g.combo,g.peak,g.perfect,g.damage,g.age,x,danger,g.finish,g.stop,
        g.cinema,g.e[0].hp,g.e[0].act,g.e[0].time,g.e[0].span,g.e[0].broken,g.slow,
        g.total,g.step,g.score,save.cleared,R.hard,R.mod,R.hp,g.count,P.link,g.buttons,
        R.freewalk,R.notes,R.spoken,R.crate,g.talk,g.gate,g.local,g.walkAge,save.album,
        g.e[0].move,g.e[0].focus,g.e[0].sequence,g.e[0].cap,g.burstTime,g.advice,
        g.e[0].kind,g.e[1].kind,g.e[2].kind,g.e[3].kind,R.fighter,
        R.leg,R.coins,R.kit,R.favor,R.path,R.phase,v.frame,save.allies,save.paths,save.clear120,
        stash_x(),R.rest,g.rhythm,g.hits,g.objective,g.captured[0],g.captured[1],g.captured[2],
        g.seal,g.reward,g.alarm,g.warning,g.streak,g.nextFoe,g.totalFoes,g.hazardX,g.hazardTime,
        g.hazardKind,g.ward,P.cooldown,P.inv,P.guard,P.dir,P.hold,P.vz,R.stash,R.seed,g.kills};
    _Static_assert(sizeof(state)==96*sizeof(int),"observation offsets");
    for(unsigned i=0;i<sizeof(state)/sizeof(int);i++)out[i]=state[i];
    for(int i=0;i<14;i++)out[96+i]=g.questLive[i];
    out[110]=g.aimX;out[111]=g.aimZ;out[112]=g.shieldTicks;out[113]=g.trophy;
    out[114]=g.armed;out[115]=g.attackSerial;out[116]=g.revived;out[117]=g.tag;
    out[118]=R.mode;out[119]=g.cam;
    for(int i=0;i<MAX_ENEMY;i++){
        Enemy *e=g.e+i;
        int *p=out+120+i*10;
        p[0]=e->x;p[1]=e->z;p[2]=e->delay?0:e->hp;p[3]=e->act;p[4]=e->move;
        p[5]=e->span-e->time;p[6]=e->mark;p[7]=e->dir;p[8]=e->armor;p[9]=e->kind;
    }
    // Keep offsets 0..159 stable for the existing combat and quest tests.
    out[160]=v.scene==CHRONICLE&&v.film;
    out[161]=v.filmAge;out[162]=save.trials;out[163]=save.encore;
    out[164]=save.choice;out[165]=v.selection;out[166]=story_pace();
    out[167]=g.super;out[168]=v.trial;out[169]=v.chapter;
    out[170]=g.damage;out[171]=save.active;
    out[172]=save.roster;out[173]=R.meter;out[174]=save.serial;
    out[175]=v.testHero;
    return (int)(uintptr_t)out;
}
void init(void){save=(Save){0};v=(View){0};g=(Fight){0};show(TITLE);}
void beginTest(int d,int hard){
    init();
    R=(Run){.d=d,.hard=hard,.mode=STORY,.hp=120,.meter=25};
    story_begin();
}
int price(int index){return gear[stock(index)].price;}
#ifdef IMPACT_LOGIC_ONLY
// Roster matrix only. A normal run never receives this fixture, and
// neither the export nor the test save is present in the released game.
void lineupRecruitments(void){save.roster=15u;}
int checkpointBytes(void){return sizeof(Run);}
int checkpointAddress(void){return (int)(uintptr_t)&R;}
#endif
void input(int c,int p){key(c,p!=0);}
void tap(int x,int y){Point a={x,y};touch(0,1,a);touch(0,3,a);}


// Isolate animation assertions without exposing controls to the shipped app.
void runTest(int fighter, int street){
    init();
    R=(Run){.fighter=fighter,.hp=120,.mode=street?STORY:TRAIN,
            .freewalk=street,.room=street?ROAD:0,.where=630};
    show(ARENA);
}
int phaseTest(void){return P.runDir*(P.runDist+1);}
int cameraTest(void){return g.cam;}
void shootTest(int side,int z){
    runTest(HINA,0);
    P.x=432;P.z=z;P.dir=side;
    g.e[0].x=P.x+side*274;
}
// Snapshot the newest pulse before the next simulation tick.
int emission(int k){
    if(k==0)return P.emitPose;
    if(k==1)return P.emitHand;
    if(k==2)return P.emitAct;
    if(k==3)return P.emitTicks;
    for(int i=0;i<10;i++){
        if(g.rays[i].age!=1||g.rays[i].time!=27)continue;
        if(k==4)return g.rays[i].fromX;
        if(k==5)return g.rays[i].fromZ;
        if(k==6)return g.rays[i].vx;
    }
    return -1000;
}
