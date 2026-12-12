// Street encounters. The fight owns attackers and damage. We own the
// scenery, the rescue/raid objective and the current environmental event.
#include "campaign.h"
#include "ink.h"

enum { HARBOUR, NIGHT_MARKET, RAIL, WORKS, SPIRE, GLASS };
enum { QUIET, BOOTS, TURNED, CLEARED, RESCUED, SUPPLY, RHYTHM, CAPTAIN, RECALLED };

typedef struct {
    uint8_t regular,raid;
    uint8_t roster[10];
} Encounter;

// The first fighter of the fifth encounter is the captain, not a random
// replacement. Reinforcements at a given stop echo that captain's style.
static const Encounter lineup[6][5]={
    {
        {STRIKE_TEAM,STRIKE_TEAM,{THUG,THUG,DANCER,THUG}},
        {REPAIR,DISRUPT,{THUG,DANCER,THUG,DJ,THUG,SKATER}},
        {BATTERY,RESONATE,{TANK,THUG,DJ,THUG,DANCER,THUG}},
        {ESCORT,BATTERY,{SKATER,THUG,DJ,DANCER,THUG,TANK,THUG}},
        {HUNT,HUNT,{TANK,THUG,DANCER,THUG,DJ,THUG,SKATER}}
    },{
        {STRIKE_TEAM,STRIKE_TEAM,{DANCER,THUG,DJ,SKATER,DANCER,THUG}},
        {ESCORT,RESONATE,{SKATER,THUG,DANCER,DJ,DANCER,THUG,MAGE}},
        {REPAIR,DISRUPT,{DJ,DANCER,THUG,DANCER,SKATER,TANK,DJ,THUG}},
        {RESONATE,BATTERY,{DANCER,DJ,SKATER,THUG,DANCER,THUG,MAGE,DJ}},
        {HUNT,HUNT,{DANCER,THUG,SKATER,DJ,MAGE,THUG,DANCER,TANK,DJ}}
    },{
        {STRIKE_TEAM,STRIKE_TEAM,{SKATER,THUG,DJ,TANK,SKATER,DANCER}},
        {ESCORT,BATTERY,{THUG,SKATER,DANCER,TANK,DJ,SKATER,FROG}},
        {DISRUPT,REPAIR,{DJ,THUG,WARDEN,SKATER,DANCER,DJ,THUG,TANK}},
        {BATTERY,RESONATE,{FROG,DANCER,SKATER,DJ,THUG,TANK,SKATER,DANCER}},
        {HUNT,HUNT,{SKATER,THUG,TANK,FROG,DJ,DANCER,THUG,WARDEN,SKATER}}
    },{
        {STRIKE_TEAM,STRIKE_TEAM,{FROG,THUG,TANK,MAGE,THUG,DANCER,SKATER}},
        {REPAIR,DISRUPT,{TANK,THUG,FROG,THUG,MAGE,DJ,SKATER,FROG}},
        {BATTERY,REPAIR,{DANCER,FROG,THUG,SKATER,FROG,THUG,TANK,MAGE,DANCER}},
        {DISRUPT,RESONATE,{MAGE,THUG,FROG,TANK,THUG,DANCER,FROG,SKATER,DJ}},
        {HUNT,HUNT,{FROG,TANK,THUG,MAGE,DJ,SKATER,THUG,FROG,DANCER,WARDEN}}
    },{
        {STRIKE_TEAM,STRIKE_TEAM,{WARDEN,THUG,DANCER,DJ,TANK,THUG,SKATER}},
        {ESCORT,DISRUPT,{WARDEN,THUG,DJ,SKATER,MAGE,THUG,DANCER,TANK}},
        {RESONATE,BATTERY,{DANCER,MAGE,SKATER,THUG,WARDEN,DJ,THUG,DANCER,SKATER}},
        {REPAIR,DISRUPT,{DJ,WARDEN,THUG,MAGE,DANCER,THUG,SKATER,FROG,WARDEN}},
        {HUNT,HUNT,{WARDEN,THUG,DJ,FROG,DANCER,MAGE,THUG,TANK,SKATER,WARDEN}}
    },{
        {STRIKE_TEAM,STRIKE_TEAM,{MAGE,DANCER,SKATER,THUG,TANK,WARDEN,DJ}},
        {ESCORT,RESONATE,{DANCER,SKATER,THUG,FROG,DJ,MAGE,THUG,WARDEN}},
        {DISRUPT,REPAIR,{MAGE,THUG,WARDEN,DJ,SKATER,THUG,DANCER,FROG,TANK}},
        {BATTERY,DISRUPT,{FROG,DANCER,THUG,MAGE,DJ,SKATER,TANK,DANCER,WARDEN}},
        {HUNT,HUNT,{MAGE,THUG,DANCER,FROG,WARDEN,SKATER,DJ,THUG,TANK,MAGE}}
    }
};
typedef struct {
    int pos[3],hit[3],glow[3],spawned;
    int walker,rescued,captain,reserves;
    int wait,round,windup,active,travel,dir,mark,contacted;
    int effect,fade,echoX,echoZ;
} Field;
static Field f;

static int remaining(void){return max(0,g.totalFoes-g.kills);}
static int progress(void){
    int n=0;
    for(int i=0;i<3;i++)n+=g.captured[i]>=100;
    return n;
}
static int rhythm_phase(void){return (g.step+R.d*11)%56;}
static bool on_beat(void){return mag(rhythm_phase()-28)<=10;}
static void bonus(int which,int points,int energy){
    f.effect=which;f.fade=55;
    g.score+=points;
    g.meter=min(MAX_METER,g.meter+energy);
    cue(CACHE_FX,55000+which*4100);
}
static void stagger(int center,int range,int duration){
    for(int i=0;i<g.count;i++){
        Enemy *e=&g.e[i];
        if(!e->hp||e->delay||mag(e->x-center)>range)continue;
        e->act=STUN;e->time=0;e->span=duration;e->reload=12;
        e->vx=e->x<center?-3:3;e->vz=max(3,e->vz);e->flash=4;
        e->broken=max(e->broken,duration/2);
    }
}
static void fill_node(int i,int value){
    if(g.captured[i]>=100)return;
    g.captured[i]=min(100,g.captured[i]+value);
    if(g.captured[i]<100)return;
    f.glow[i]=27;
    if(g.objective==DISRUPT)stagger(f.pos[i],197,39);
    if(g.objective==REPAIR)P.hp=min(120,P.hp+4);
    if(g.objective==BATTERY)P.cooldown=0;
    if(g.objective==RESONATE&&on_beat()){
        stagger(f.pos[i],250,34);
        bonus(RHYTHM,350,17);
    }else bonus(g.objective==BATTERY?SUPPLY:CLEARED,remaining()?210:90,
                g.objective==BATTERY?25:9);
}
// g.seal is the next world landmark, never a victory timer. If the player
// returns after a fight, every unfinished objective still has a valid target.
static void navigate(void){
    g.seal=0;
    if(g.objective==STRIKE_TEAM||g.objective==HUNT)return;
    if(g.objective==ESCORT){
        if(f.walker<676)g.seal=f.rescued?748:f.walker;
        return;
    }
    int best=WORLD+1;
    for(int i=0;i<3;i++){
        if(g.captured[i]>=100)continue;
        if(g.objective==BATTERY&&i>=f.spawned)break;
        int delta=mag(P.x-f.pos[i]);
        if(delta<best){best=delta;g.seal=f.pos[i];}
        if(g.objective==RESONATE)break;
    }
}
void build_plan(void){
    const int leg=clamp(R.leg,0,4);
    const Encounter *e=&lineup[R.d][leg];
    const int extra=R.path&&leg;
    g.objective=extra?e->raid:e->regular;
    g.totalFoes=(R.d==0?((int[]){4,5,5,6,6})[leg]:
        6+(R.d>=3)+(leg>=2)+(leg==4))+extra;
    for(int i=0;i<g.totalFoes;i++)g.plan[i]=e->roster[i];
    if(extra){
        // One new flanker and an extra defender instead of another filler.
        g.plan[1]=(int[]){SKATER,DJ,FROG,SKATER,MAGE,DANCER}[R.d];
        if(leg<4)g.plan[g.totalFoes-1]=(int[]){TANK,MAGE,SKATER,FROG,WARDEN,MAGE}[R.d];
    }
    f=(Field){.walker=121,.wait=leg?(R.hard?68:92):168,.captain=leg==4};
    // Reinforcements are queued in the existing plan, never spawned on
    // top of a live wave. Solve the street objective while it still matters
    // to turn back the reserve team; the people already on screen stay.
    if(R.mode==STORY&&!showcase&&(R.d||leg||R.hard)){
        static const uint8_t backup[6][3]={
            {TANK,SKATER,THUG},{DANCER,DJ,MAGE},{SKATER,FROG,WARDEN},
            {FROG,MAGE,TANK},{WARDEN,DANCER,DJ},{MAGE,SKATER,WARDEN}
        };
        // Add a district specialist on later routes. The plan has room
        // for 16 slots; the largest route here uses 10 + 1 + 3.
        if(R.d>=2||extra)g.plan[g.totalFoes++]=backup[R.d][(leg+2)%3];
        f.reserves=2+R.hard;
        for(int j=0;j<f.reserves;j++)
            g.plan[g.totalFoes++]=backup[R.d][(j+leg+R.path)%3];
        if(g.objective==STRIKE_TEAM)f.reserves=0;
    }
    g.hazardKind=g.hazardTime=0;
    for(int i=0;i<3;i++){
        g.captured[i]=0;f.hit[i]=-1;
        f.pos[i]=140+i*288+((R.d*13+i*9+leg*5)%43)-21;
    }
    if(g.objective==RESONATE){
        if(extra){f.pos[0]=707;f.pos[1]=184;f.pos[2]=418;}
        else {f.pos[0]=187;f.pos[1]=686;f.pos[2]=444;}
    }
    navigate();
}
bool objective_done(void){
    if(!mission()||g.objective==STRIKE_TEAM||g.objective==HUNT)return true;
    if(g.objective==ESCORT)return f.walker>=676;
    return progress()==3;
}

static void rescue(void){
    if(f.walker>=676)return;
    if(!f.rescued&&mag(P.x-f.walker)<84){
        f.rescued=1;
        bonus(RESCUED,150,8);
    }
    if(!f.rescued)return;
    int distance=P.x-f.walker;
    // The civilian follows the player out of danger but never runs backwards.
    // A fight can push the player past a straggler, who then sprints to catch up.
    if(distance>25){
        int speed=distance>154?9:distance>77?6:4;
        if(remaining()&&distance<155){
            for(int i=0;i<g.count;i++){
                Enemy *e=g.e+i;
                if(e->hp&&!e->delay&&e->act!=STUN&&e->x>f.walker&&e->x<P.x-8)
                    speed=1;
            }
        }
        f.walker=min(676,f.walker+speed);
    }
    for(int i=0;i<3;i++)g.captured[i]=clamp((f.walker-121)*100/185-i*100,0,100);
    if(f.walker>=676){bonus(RESCUED,460,28);P.hp=min(120,P.hp+10);}
}

static void batteries(void){
    // Three actual drops. Freeze their landing coordinates so they cannot
    // disappear when the defeated slot is replaced or the player turns away.
    while(f.spawned<min(g.kills,3)){
        int i=f.spawned++;
        int away=P.x>486?-1:P.x<370?1:((i&1)?-1:1);
        int x=clamp(P.x+away*(126+17*i),85,770);
        for(int j=0;j<i;j++)if(mag(f.pos[j]-x)<88)x=clamp(x+away*117,85,770);
        f.pos[i]=x;
    }
    for(int i=0;i<f.spawned;i++){
        int gap=mag(f.pos[i]-P.x);
        if(g.captured[i]>=100)continue;
        if(gap<=49||(gap<105&&P.act==DASH))fill_node(i,100);
    }
}

static void captain(void){
    if(!f.captain||!g.count)return;
    if(!g.e[0].hp){
        f.captain=0;
        stagger(P.x,WORLD,45);
        bonus(CAPTAIN,460+(g.kills<=3?370:0),23);
        f.wait+=140;
        return;
    }
    // A live captain calls for quicker attacks. Prioritising the leader
    // cancels the command and briefly staggers everyone else in the room.
    if(g.step%5==0)for(int i=1;i<g.count;i++){
        Enemy *e=g.e+i;
        if(e->hp&&e->act==WALK)e->reload=dec(e->reload);
    }
}

static int lane_width(void){return R.favor?88:61;}
static void retire_hazard(void){
    g.hazardKind=g.hazardTime=0;
    f.wait=(R.path?106:137)+(R.favor?23:0)+(f.round%3)*12-18*R.hard;
}
static void start_hazard(void){
    ++f.round;
    f.contacted=0;
    f.dir=P.x<WORLD/2?-1:1;
    f.mark=clamp(P.x,72,WORLD-72);
    f.echoX=clamp(P.x-f.dir*130,51,WORLD-51);
    f.echoZ=P.z;
    f.windup=(int[]){56,51,48,60,54,55}[R.d]+8*R.favor-6*R.hard;
    g.hazardKind=1+R.d;
    g.hazardTime=f.windup;
    g.hazardX=f.mark;
    f.active=0;f.travel=0;
    if(R.d==RAIL)g.hazardX=f.dir>0?-40:WORLD+40;
    if(R.d==WORKS)g.hazardX=clamp(P.x-f.dir*108,90,WORLD-90);
    if(R.d==GLASS)g.hazardX=f.echoX;
    cue(STEP_FX,45600);
}
static void evade_or_hit(int damage,int direction){
    if(f.contacted)return;
    f.contacted=1;
    if(P.act==DASH||P.guard||P.inv||P.act==ULT){
        hazard_hit(damage,direction);
        return;
    }
    if(g.shieldTicks>0){
        --g.shieldTicks;bonus(BOOTS,50,3);
        return;
    }
    hazard_hit(max(2,damage+R.hard*2-R.favor*2),direction);
}
static int nightclub_safe(void){
    return f.mark-f.dir*125;
}
static void hazards(void){
    if(!remaining()||(R.d==0&&R.leg==0)){
        g.hazardTime=g.hazardKind=0;
        return;
    }
    if(!g.hazardKind){
        if(f.wait>0){--f.wait;return;}
        start_hazard();
    }
    if(g.hazardTime){
        // The sentry follows the player for half its charge, then locks on.
        if(R.d==SPIRE&&g.hazardTime>f.windup/2)
            g.hazardX+=clamp(P.x-g.hazardX,-4,4);
        if(--g.hazardTime)return;
    }
    int t=f.active++;
    switch(R.d){
    case HARBOUR:
        if(!t){
            int x=g.hazardX;
            if(mag(P.x-x)<66)evade_or_hit(7,P.x<x?-1:1);
            stagger(x,98,40);
            if(!save.still)g.shake=max(3,g.shake);
            cue(SLAM_FX,44200);
        }
        if(t>=12)retire_hazard();
        break;
    case NIGHT_MARKET:
        // Twin outer lamps flash first; step into the dark middle for an
        // energy rebate, then hold your ground or dash through the curtain.
        if(!t){
            int gap=mag(P.x-nightclub_safe());
            if(gap<=lane_width())bonus(TURNED,135,16);
            else if(gap<197)evade_or_hit(6,f.dir);
            cue(SNAP_FX,95000);
        }
        if(t>=13)retire_hazard();
        break;
    case RAIL:
        g.hazardX+=f.dir*17;
        if(mag(P.x-g.hazardX)<55&&P.z<47)evade_or_hit(9,f.dir);
        for(int i=0;i<g.count;i++){
            Enemy *e=&g.e[i];
            if(!e->hp||e->delay||e->z>=47||mag(e->x-g.hazardX)>9)continue;
            stagger(g.hazardX,48,28);
        }
        if(t==2)cue(RUSH,48000);
        if(t>=58)retire_hazard();
        break;
    case WORKS:
        if(t==0||t==33){
            if(mag(P.x-g.hazardX)<=lane_width()){
                g.meter=min(MAX_METER,g.meter+6);
                if(!t)P.hp=min(120,P.hp+5);
            }else if(P.z<34)evade_or_hit(6,f.dir);
        }
        if(t>=42)retire_hazard();
        break;
    case SPIRE:
        if(!t&&mag(P.x-g.hazardX)<57)evade_or_hit(8,f.dir);
        if(t>=13)retire_hazard();
        break;
    case GLASS:
        f.travel+=12;g.hazardX=f.echoX+f.dir*f.travel;
        if(mag(P.x-g.hazardX)<49&&mag(P.z-f.echoZ)<67)evade_or_hit(7,f.dir);
        if(t>=21)retire_hazard();
        break;
    }
}

void objective_contact(void){
    if(!mission()||R.freewalk||g.finish)return;
    int move=P.act;
    bool power=move==ULT||move==HEAVY||move==COUNTER||move==DIVE||
        move==DESCENT||move==RIPOSTE||move==ART||move==RISE;
    int reach=move==ULT?266:R.fighter==HINA?185:power?132:105;
    int delta=(g.hazardX-P.x)*P.dir;
    if(g.hazardKind&&g.hazardTime&&delta>=-61&&delta<reach){
        if((R.d==SPIRE&&(P.z>26||move==RISE||move==ULT))||
           (R.d==GLASS&&mag(P.z-f.echoZ)<84)){
            bonus(TURNED,285,24);
            stagger(g.hazardX,196,30);
            retire_hazard();
        }
    }
    if(g.objective!=DISRUPT&&g.objective!=REPAIR&&g.objective!=RESONATE)return;
    int next=progress();
    for(int i=0;i<3;i++){
        int dx=(f.pos[i]-P.x)*P.dir;
        if(g.captured[i]>=100||f.hit[i]==g.attackSerial)continue;
        if(g.objective==RESONATE&&i!=next)continue;
        if(dx< -65||dx>reach)continue;
        if(P.z>94&&!power)continue;
        f.hit[i]=g.attackSerial;
        if(g.objective==REPAIR){
            if(mag(dx)<67)fill_node(i,19);
        }else{
            // Multi-hit moves only spend one panel contact. A precise
            // beat is an instant activation. Off-beat attacks still work.
            int amount=g.objective==RESONATE?(on_beat()?100:power?49:26):
                power?100:move==KICK?54:32;
            fill_node(i,amount);
            if(g.captured[i]<100){
                f.glow[i]=11;
                cue(SNAP_FX,61000+g.captured[i]*300);
            }
        }
    }
}

void objective_tick(void){
    if(!mission()||R.freewalk||g.finish||!P.hp)return;
    f.fade=dec(f.fade);
    for(int i=0;i<3;i++)f.glow[i]=dec(f.glow[i]);
    switch(g.objective){
    case ESCORT:rescue();break;
    case REPAIR:
        for(int i=0;i<3;i++)if(P.z<=28&&mag(P.x-f.pos[i])<55)
            fill_node(i,remaining()?2:4);
        break;
    case BATTERY:batteries();break;
    case HUNT:captain();break;
    default:break;
    }
    if(f.reserves&&(g.objective==HUNT?!f.captain:objective_done())){
        int recalled=min(f.reserves,g.totalFoes-g.nextFoe);
        if(recalled>0){
            g.totalFoes-=recalled;
            bonus(RECALLED,300*recalled,7*recalled);
        }
        f.reserves=0;
    }
    navigate();
    hazards();
}


#ifndef IMPACT_LOGIC_ONLY
static int camera_x(int world){return world-g.cam+g.sx;}
static int ground(void){return FLOOR+g.sy;}
static void pennant(int x,int y,Ink c){
    int bob=save.still?0:mag(g.step%24-12)/3;
    for(int j=0;j<8;j++)rect(x-7+j,y+j+bob,15-2*j,1,c);
}
static void pointer(int x,int y,int dir,Ink c){
    for(int j=-6;j<=6;j++)rect(x+dir*(6-mag(j)),y+j,4,1,c);
}
static void board(int x,int y,int width,Ink c,const char *msg){
    slash(x-width/2-3,y,width,22,6,BLACK);
    mid(x,y+5,1,c,msg);
}
static void meter_bar(int x,int y,int count,Ink c){
    rect(x-33,y-2,66,10,BLACK);
    rect(x-30,y,60,6,DIM);
    rect(x-30,y,60*count/100,6,c);
}
static void station(int i){
    int x=camera_x(f.pos[i]),y=ground(),power=g.captured[i];
    if(x< -96||x>576)return;
    if(f.glow[i])ring(x,y-46,55-f.glow[i],2,GOLD);
    if(power==100){
        if(g.objective!=BATTERY){
            rect(x-30,y-5,60,6,BLACK);
            rect(x-22,y-4,44,3,MINT);
        }
        return;
    }
    Ink c=BLUE;bool target=g.seal==f.pos[i];
    if(g.objective==BATTERY){
        if(i>=f.spawned)return;
        int cy=y-52+(save.still?0:mag(g.step%54-27)/3);
        ball(x,cy,21,BLACK);
        ring(x,cy,19,2,GOLD);
        rect(x-8,cy-11,16,23,GOLD);rect(x-5,cy-14,10,4,IVORY);
        for(int j=0;j<3;j++)rect(x-6,cy-7+6*j,12,4,DEEP);
        ring(x,cy,24+(g.step/5)%8,1,BLUE);
        if(target)pennant(x,cy-45,GOLD);
        return;
    }
    if(g.objective==REPAIR){
        rect(x-55,y-4,110,8,BLACK);rect(x-53,y-3,106,5,BLUE);
        rect(x-15,y-67,30,64,BLACK);rect(x-10,y-58,20,54,DIM);
        for(int j=0;j<5;j++)rect(x-9,y-12-7*j,18,3,power>j*20?MINT:DEEP);
        rect(x-30,y-79,60,40,BLACK);
        rect(x-26,y-75,52,32,DEEP);
        rect(x-12,y-63,24,7,BLUE);rect(x-4,y-71,8,23,BLUE);
        meter_bar(x,y-98,power,MINT);
    }else if(g.objective==DISRUPT){
        c=f.glow[i]?IVORY:PINK;
        rect(x-34,y-13,68,13,BLACK);
        rect(x-25,y-66,50,58,BLACK);rect(x-21,y-60,42,47,DEEP);
        for(int j=0;j<5;j++)slash(x-17,y-22-7*j,30,3,4,DIM);
        ball(x,y-71,27,BLACK);
        ring(x,y-71,23,4,c);ball(x,y-71,14,c);
        stroke((Point){x-6,y-77},(Point){x+6,y-65},3,BLACK);
        stroke((Point){x+6,y-77},(Point){x-6,y-65},3,BLACK);
        meter_bar(x,y-108,100-power,c);
    }else{
        c=target?(on_beat()?GOLD:BLUE):DIM;
        rect(x-27,y-49,54,48,BLACK);
        for(int j=0;j<6;j++){
            int height=target?4+mag((g.step+13*j)%48-24):6;
            rect(x-22+8*j,y-height-8,5,height,c);
        }
        ball(x,y-66,31,BLACK);ring(x,y-66,26,2,c);
        ring(x,y-66,21,1,c);ball(x,y-66,8,c);
        if(target){
            ring(x,y-66,28+mag(rhythm_phase()-28)/2,2,c);
            meter_bar(x,y-116,power,c);
        }
    }
    if(target)pennant(x,y-137,c);
}

static void civilian(void){
    int x=camera_x(f.walker),y=ground(),goal=camera_x(710);
    if(goal<490){
        for(int i=0;i<2;i++){
            int j=goal-36+72*i;rect(j-3,y-128,7,128,BLACK);
            rect(j-1,y-123,3,118,MINT);
        }
        board(goal,y-145,88,MINT,"安全区");
    }
    if(x< -58||x>538)return;
    bool running=f.rescued&&P.x-f.walker>25&&f.walker<676;
    rect(x-25,y-2,50,5,BLACK);
    sprite(86+R.d,x,y-(running?mag(g.step%16-8)/2:0),1,0);
    if(!f.rescued){
        board(x,y-155,88,GOLD,"靠近接应");
        pennant(x,y-132,GOLD);
    }else if(f.walker<676){
        meter_bar(x,y-126,(f.walker-121)*100/555,MINT);
    }
}
static void hunt(void){
    if(!f.captain||!g.count||!g.e[0].hp)return;
    Enemy *e=g.e;
    int x=camera_x(e->x),y=max(89,ground()-e->z-170);
    if(x<0||x>480)return;
    board(x,y,81,GOLD,e->act==TELL&&e->sequence%2?"队长连攻":"队长");
    for(int j=-1;j<=1;j++)pennant(x+13*j,y+21,j?PINK:GOLD);
}

// Cheap ground hatch: three pixels per bar, independent of hazard height.
static void range_mark(int x,int r,Ink ink){
    int y=ground();
    rect(x-r,y+1,r*2,8,BLACK);
    for(int p=x-r+2;p<x+r-6;p+=12)slash(p,y+2,6,6,4,ink);
    rect(x-r,y-12,3,17,ink);rect(x+r-3,y-12,3,17,ink);
}
static void crate_drop(int x,int floor,Ink c){
    int y=floor-182*min(18,g.hazardTime)/18;
    range_mark(x,66,c);
    int roof=y-54;
    rect(x-18,45,4,roof-45,BLACK);rect(x+15,45,4,roof-45,BLACK);
    rect(x-16,45,1,roof-45,GRAY);rect(x+17,45,1,roof-45,GRAY);
    rect(x-49,roof,98,54,BLACK);
    rect(x-45,roof+4,90,45,DEEP);
    for(int i=0;i<6;i++)rect(x-40+15*i,roof+6,6,29,DIM);
    for(int i=0;i<5;i++)slash(x-44+i*17,y-15,10,9,7,GOLD);
    for(int j=0;j<12;j++)rect(x-11+j,roof+12+j,23-2*j,1,c);
    if(g.hazardTime){
        for(int i=roof+60;i<floor-14;i+=16){
            rect(x-39,i,2,8,c);rect(x+37,i,2,8,c);
        }
    }
}
static void spotlights(int center,int floor,Ink c){
    int d=lane_width();
    range_mark(center,d,MINT);
    for(int i=-1;i<=1;i+=2){
        int edge=center+i*197,middle=center+i*d;
        int top=center+i*99;
        stroke((Point){top,60},(Point){middle,floor},2,c);
        stroke((Point){top,60},(Point){edge,floor},2,c);
        if(!g.hazardTime)for(int j=20;j<130;j+=14)
            stroke((Point){top,60},(Point){middle+i*j,floor},4,c);
        range_mark((edge+middle)/2,(197-d)/2,c);
        ball(top,69,14,BLACK);ball(top,69,9,c);
    }
}
static void passing_train(int x,int floor,Ink c){
    if(g.hazardTime){
        int d=f.dir;
        for(int j=0;j<7;j++)pointer(d>0?10+j*13:460-j*13,floor-31,d,j==(g.step/7)%7?GOLD:c);
        for(int j=0;j<480;j+=60)rect(j,floor-4,36,4,c);
        return;
    }
    rect(x-56,floor-49,112,48,BLACK);rect(x-51,floor-46,102,38,DIM);
    rect(x-53,floor-19,106,5,GOLD);
    for(int j=0;j<4;j++)rect(x-47+25*j,floor-42,20,18,DEEP);
    for(int j=0;j<6;j++){
        int yy=floor-43+j*7;
        stroke((Point){x-f.dir*54,yy},(Point){x-f.dir*(62+4*j),yy},2,BLUE);
    }
    ball(x+f.dir*47,floor-26,7,IVORY);
}
static void flood(int x,int floor,Ink c){
    int depth=g.hazardTime?min(24,3+(f.windup-g.hazardTime)/3):
        max(4,35-mag(f.active-(f.active>16?33:0))*2);
    int w=lane_width();
    for(int i=0;i<480;i+=12){
        if(mag(i-x)<w)continue;
        int yy=floor-depth+mag((g.step+3*i)%18-9)/2;
        rect(i,yy,12,floor-yy+1,g.hazardTime?DIM:RGB(43,103,149));
        rect(i,yy,12,2,c);
    }
    range_mark(x,w,MINT);
    for(int i=0;i<10;i++){
        int h=(g.step+17*i)%43;
        rect(x-w+10+((i*43)%(2*w-18)),floor-h-1,2,7,MINT);
    }
}
static void drone(int x,int floor,Ink c){
    int y=floor-157;
    for(int j=0;j<3;j++){
        int xx=x+(j-1)*32;
        for(int i=y+17;i<floor;i+=18)rect(xx,i,g.hazardTime?2:6,12,c);
    }
    range_mark(x,57,c);
    rect(x-45,y-6,90,12,BLACK);
    for(int i=-1;i<=1;i+=2){
        int xx=x+38*i;
        rect(xx-2,y-17,5,20,BLACK);rect(xx-13,y-16,28,3,GRAY);
    }
    ball(x,y,23,BLACK);ring(x,y,19,3,PINK);ball(x,y,11,c);
}
static void echo(int x,int floor,Ink c){
    int y=floor-f.echoZ;
    sprite(hero_sprite(g.hazardTime?0:10),x,y,f.dir,g.hazardTime?DIM:PINK);
    for(int j=0;j<6;j++){
        int xx=x+f.dir*(48+j*28);
        pointer(xx,y-29,f.dir,c);
        rect(xx-11,y-19,20,2,c);
    }
}

void objective_draw(void){
    if(!mission()||R.freewalk||g.finish)return;
    if(g.objective==ESCORT)civilian();
    else if(g.objective==HUNT)hunt();
    else if(g.objective!=STRIKE_TEAM)for(int i=0;i<3;i++)station(i);
    // Cyan chevrons indicate a non-damaging evasive step. Its endpoint
    // is fixed before the movement and does not follow a retreating hero.
    for(int j=0;j<g.count;j++){
        const Enemy *e=g.e+j;
        if(e->elite==2&&e->hp&&!e->delay&&e->act!=TELL){
            int u=camera_x(e->x),h=max(89,ground()-e->z-167);
            board(u,h,55,BLUE,"精锐");
        }
        if(!e->evade||!e->hp)continue;
        int end=camera_x(e->mark),x=camera_x(e->x),y=ground()+12;
        int d=end<x?-1:1;
        for(int k=0;k<mag(end-x);k+=16)rect(x+k*d,y,8,2,BLUE);
        rect(end-14,y-2,29,4,MINT);
        pointer(end-d*12,y-14,d,BLUE);
    }
    if(!g.hazardKind)return;
    int x=camera_x(g.hazardX),y=ground();
    Ink c=g.hazardTime>12?RED:g.hazardTime?GOLD:IVORY;
    switch(R.d){
    case HARBOUR:crate_drop(x,y,c);break;
    case NIGHT_MARKET:spotlights(camera_x(nightclub_safe()),y,c);break;
    case RAIL:passing_train(x,y,c);break;
    case WORKS:flood(x,y,c);break;
    case SPIRE:drone(x,y,c);break;
    case GLASS:echo(x,y,c);break;
    }
}
void objective_label(void){
    if(!mission()||R.freewalk||g.finish)return;
    static const char *const hazard_tip[]={
        "吊箱砸落，带敌人入圈后闪开","离开红灯，绿区可回能",
        "快车过轨，起跳或闪过","潮水两次涨起，绿区回血",
        "警报锁定，跳击可摧毁","镜影突袭，迎击可打散"
    };
    static const char *const reward_tip[]={
        "","绝缘靴抵消伤害","反制成功  /  回能","装置已启动",
        "护送成功","电池入手  /  专属技就绪","合拍  /  周围敌人硬直","队长倒下  /  全队硬直",
        "目标达成  /  后备队已撤退"
    };
    static const char *const task[]={
        "清除敌人","站上蓝台维修","接应居民，带到右侧","击碎红色终端",
        "收集敌人掉落的电池","优先击倒队长","击打亮起的音箱，金圈加速"
    };
    char line[96];
    int x=g.seal?camera_x(g.seal):240;
    const char *goal=task[g.objective];
    if(objective_done())goal=g.objective==HUNT&&f.captain?"优先击倒队长":"清除剩余敌人";
    if(g.objective==ESCORT&&f.rescued&&!objective_done())goal="向右领路，别让敌人挡住居民";
    if(g.objective==BATTERY&&!g.seal&&!objective_done())goal="击倒敌人，获得电池";
    if(f.fade&&remaining()&&!g.hazardKind){
        goal=f.effect==RESCUED&&!objective_done()?"接应成功，向右领路":reward_tip[f.effect];
        if(f.effect==CLEARED&&g.objective==DISRUPT)goal="击碎终端，震退附近敌人";
        if(f.effect==CLEARED&&g.objective==REPAIR)goal="修复完成  /  生命 +4";
        if(f.effect==TURNED&&R.d==NIGHT_MARKET)goal="避开灯幕  /  能量 +16";
    }
    if(g.hazardKind)goal=hazard_tip[R.d];
    if(f.reserves&&g.nextFoe<g.totalFoes&&!g.hazardKind&&!f.fade&&g.step%260>191)
        goal=g.objective==HUNT?"先击倒队长，截断增援":"先完成目标，截断增援";
    // Leave the original first-fight onboarding visible.
    if(!R.d&&!R.leg&&!save.cleared&&g.age<9200)return;
    if(g.objective!=STRIKE_TEAM&&g.objective!=HUNT)
        aster_snprintf(line,sizeof line,"%s   %d/3",goal,progress());
    else aster_snprintf(line,sizeof line,"%s",goal);
    slash(10,345,449,27,7,BLACK);
    slash(10,345,76,27,7,g.hazardKind?RED:GOLD);
    char enemies[20];
    aster_snprintf(enemies,sizeof enemies,"%d/%d",g.kills,g.totalFoes);
    mid(51,353,1,BLACK,enemies);
    mid(261,353,1,g.hazardKind?GOLD:IVORY,line);
    if(!g.hazardKind&&g.seal&&mag(P.x-g.seal)>40){
        int dir=P.x>g.seal?-1:1;
        for(int j=0;j<2;j++)pointer(421+j*15,358,dir,BLUE);
        if(x<28||x>454)pointer(clamp(x,18,454),276,dir,GOLD);
    }
}
#endif
