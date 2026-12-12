#include "app.h"
#include "campaign.h"
#include "duel.h"
#include "blade.h"
#include "trials.h"
#include "season.h"

Fight g;

// One logic tick = 16 ms. Input edges remain queued across contact freezes.
static int down(int k){return (g.buttons>>k)&1;}
static int pressed(int k){return (g.press>>k)&1;}
static int axis(void){return down(RIGHT)-down(LEFT);}
static bool living(const Enemy *e){return e->hp>0&&e->delay==0;}
static void fx(int x,int z,int kind,int dir,int force,int damage){
    g.fx[g.fxpos++%MAX_FX]=(Fx){x,z,kind,1,force,dir,damage};
}
static void freeze(int n,int shake){
    g.stop=max(n,g.stop);
    if(!save.still)g.shake=max(g.shake,shake);
}
void set_notice(int n,int duration){g.notice=n;g.tag=duration;}

static const struct {int n;int types[4];} packs[6][2]={
    {{2,{THUG,THUG}},{3,{THUG,TANK,SKATER}}},
    {{3,{DANCER,SKATER,THUG}},{3,{DJ,SKATER,DANCER}}},
    {{3,{DJ,DANCER,THUG}},{4,{FROG,THUG,DJ,SKATER}}},
    {{3,{TANK,FROG,FROG}},{4,{DANCER,MAGE,TANK,FROG}}},
    {{4,{WARDEN,THUG,DJ,THUG}},{4,{MAGE,TANK,DANCER,WARDEN}}},
    {{4,{SKATER,FROG,MAGE,DJ}},{4,{WARDEN,MAGE,TANK,DANCER}}}
};
static Enemy make_enemy(int kind,int i,int delay){
    int life=(int[]){86,159,108,91,562,78,104,86,145}[kind];
    life+=(kind==BOSS?72:11)*R.d;
    if(R.hard)life=life*5/4;
    // Most of the extra time comes from the new flanks and punish windows.
    // Leave enough health per interval for a stocked ultimate to matter.
    if(kind==BOSS&&R.mode==STORY&&!showcase)life=life*14/10;
    if(R.mode==ARCADE)life+=min(170,6*R.level);
    int x=(int[]){450,604,165,718}[i];
    if(kind==BOSS)x=525;
    if(mission()&&R.leg==4&&i==0&&!g.nextFoe)life=life*2+80;
    if(R.d||R.room){
        if(i==1)x=209;
        if(i==2)x=617;
        if(i==3)x=125;
    }
    Enemy e={.x=x,.dir=x<P.x?1:-1,.hp=life,.cap=life,.kind=kind,
        .reload=(R.d||R.room)?18+10*i:i?42:35,.delay=delay,.armor=kind==BOSS?150:0};
    if(R.mode==STORY&&!showcase){
        e.elite=kind!=BOSS&&R.leg==4&&i==0&&!g.nextFoe;
        if(kind!=BOSS&&R.leg>0&&R.leg<4&&i==1&&!g.nextFoe){
            // One visible lieutenant guards the mission. They have a
            // follow-up and a retreat, but still flinch from ordinary hits.
            e.elite=2;
            e.hp=e.cap=life+38;
        }
        e.pattern=(R.d*5+R.leg+R.path*3+i+g.nextFoe)%6;
        // Give a new player space for the first chain. Later opponents
        // approach from separate lanes rather than stacking into one target.
        if(R.d||R.leg||R.hard){
            e.reload=(R.hard?5:9)+(i%3)*6;
            e.delay=delay*3/4;
            if(i==1&&R.path)e.x=238;
        }
    }
    return e;
}
void fight_begin(void){
    g=(Fight){.cam=174,.meter=R.meter,.score=R.score,.total=R.total,.peak=R.best,.perfect=R.perfect};
    P=(Player){.x=363,.hp=R.hp,.dir=1};
    if(R.mode==TRIAL){trials_begin();return;}
    if(equipped(CAPACITOR))g.meter=min(MAX_METER,g.meter+30);
    if(R.stash==3)g.ward=1;
    if(equipped(INSULATE))g.shieldTicks=2;
    if(R.room==2){
        g.count=1;
        g.e[0]=make_enemy(BOSS,0,0);
        duel_reset();
    }else if(mission()){
        build_plan();
        g.count=min(g.totalFoes,(!R.d&&!R.leg)?2:3);
        for(int i=0;i<g.count;i++)g.e[i]=make_enemy(g.plan[i],i,i*46);
        g.nextFoe=g.count;
    }else{
        g.count=R.mode==TRAIN?1:packs[R.d][R.room].n;
        for(int i=0;i<g.count;i++){
            int k=R.mode==TRAIN?THUG:packs[R.d][R.room].types[i];
            g.e[i]=make_enemy(k,i,i<2?0:50*(i-1));
        }
    }
    if(!g.totalFoes)g.totalFoes=g.count;
    if(R.mode==TRAIN){g.meter=MAX_METER;g.e[0].hp=g.e[0].cap=950;}
    set_notice(R.room==2?8:1,52);
}
static Enemy *nearest(void){
    int best=2000;Enemy *q=NULL;
    for(int i=0;i<g.count;i++){
        Enemy *e=g.e+i;
        if(!living(e))continue;
        int rank=mag(e->x-P.x)+((e->x-P.x)*P.dir<0?16:0);
        if(rank<best){best=rank;q=e;}
    }
    return q;
}
static void act(int id,int ticks){
    P.act=id;P.time=0;P.span=ticks;P.hitmask=0;
}
static void meter(int n){g.meter=min(MAX_METER,g.meter+n);}
// The runner is driven by grounded locomotion alone. No timers or physics
// depend on the animation; even when a render is skipped, contacts stay in sync.
void step_animation(int from_x){
    int dx=P.x-from_x;
    if(!dx||P.act!=IDLE||P.z||P.dir!=sign(dx)){
        P.runDir=P.runDist=0;
        return;
    }
    int prev=P.runDist;
    bool first=P.runDir!=P.dir;
    P.runDist=first?0:(prev+mag(dx))%160;
    P.runDir=P.dir;
    if(!g.footstep&&(first||prev/80!=P.runDist/80)){
        cue(STEP_FX,P.runDist<80?61700:69600);
        g.footstep=7;
    }
}
static void perfect(void){
    if(P.evaded)return;
    P.evaded=1;P.ready=42;P.inv=32;P.rushcd=0;
    g.slow=31;g.perfect++;g.score+=300;
    meter(R.mod==MIRROR?45:24);
    if(equipped(PARRY)){P.cooldown=0;meter(15);}
    fx(P.x,55,BLOCK,P.dir,3,0);
    freeze(4,4);cue(SNAP_FX,71200);set_notice(2,40);
}
static void receive(int damage,int dir){
    if(P.act==DASH&&P.time<=11){perfect();return;}
    if(P.inv||!P.hp||g.finish||P.act==ULT)return;
    if(P.guard){
        P.guard=0;P.inv=27;P.dir=-dir;P.stage=0;P.cooldown=12;
        act(RIPOSTE,24);g.attackSerial++;
        fx(P.x,65,BLOCK,dir,4,0);cue(SNAP_FX,88900);
        g.perfect++;meter(25);freeze(5,4);return;
    }
    if(g.ward){--g.ward;P.inv=32;cue(GUARD_FX,55000);return;}
    if(equipped(ARMOR))damage=max(1,damage*3/4);
    if(R.fighter==RYO&&P.act==CHARGE)damage=max(1,damage/2);
    if(R.mode!=TRAIN)P.hp=max(0,P.hp-damage);
    if(!P.hp&&equipped(REVIVE)&&!g.revived){
        g.revived=1;P.hp=40;fx(P.x,56,SHOCK,1,4,0);
    }
    P.inv=42;P.vx=dir*7;
    if(P.z)P.vz=2;
    act(HURT,15);
    P.link=P.stage=P.hold=P.buffer=P.charge=0;P.charged=0;
    g.damage+=damage;g.combo=0;g.decay=0;
    fx(P.x,58+P.z,FLASH,dir,2,-damage);
    cue(BRUISE_FX,60500);meter(8);freeze(4,6);
    g.flash=10;
}
void hazard_hit(int damage,int dir){receive(damage,dir);}

static void strike(Enemy *e,int move,int value){
    bool boss=e->kind==BOSS;
    int dir=e->x==P.x?P.dir:sign(e->x-P.x);
    bool heavy=move==HEAVY||move==COUNTER||move==DIVE||move==RISE||move==ART||move==SHIFT||
               move==DESCENT||move==RIPOSTE||(move==ULT&&(g.super||P.time>=25));
    bool launch=(move==KICK&&R.fighter!=HINA)||move==RISE||move==COUNTER||move==HEAVY||move==RIPOSTE;
    if(R.fighter==SAKU&&move==ART)launch=true;
    if(equipped(SHARP)&&g.combo>=6)value+=8;
    if(equipped(HOT)&&(move==HEAVY||move==RUSH_HIT))value+=12;
    bool limit=g.super&&move==ULT;
    if(R.mode==TRIAL&&R.side==1&&R.leg==2&&trials_guard(e,move,&value))return;
    if(boss){
        int calculated=duel_hit(e,move,value);
        value=limit?max(value*4/5,calculated):calculated;
    }
    if(move==HEAVY&&R.mod==FURY)value*=2;
    if(R.fighter==RYO&&heavy&&!limit)value+=value*3/10;
    if(move==COUNTER&&R.mod==MIRROR)value+=35;
    if(!limit&&(P.z>0||e->z>0)&&(R.mod==REBOUND||equipped(BOUNCE)))value+=value/2;
    if(e->broken)value+=value/3;
    bool armor=(boss&&!e->broken)||(e->kind==TANK&&e->act!=RECOVER&&!heavy);
    if(R.mode==TRIAL&&R.leg==2&&R.side!=1){
        // Rivals learn a repeated light string. An opening after their
        // own swing, a heavy, a technique or a counter still gets through.
        bool change=heavy||move==ULT||move==RUSH_HIT||move==AIR||
                    (move==VOLLEY&&(P.act==HEAVY||P.act>=ART||P.act==COUNTER));
        if(change||e->act==RECOVER){
            e->evade=e->repeats=0;
        }else{
            if(e->seenSerial!=g.attackSerial){
                e->seenSerial=g.attackSerial;
                if(g.step>e->commit)e->repeats=0;
                e->commit=g.step+90;
                if(++e->repeats>=4){e->evade=58;e->repeats=0;}
            }
            if(e->evade||e->act==SWING||e->act==TELL){
                armor=true;value=max(2,value/3);
            }
        }
    }
    if(e->kind==WARDEN&&!heavy&&move!=ULT&&e->act!=RECOVER&&dir==-e->dir)armor=true;
    if(boss&&!e->broken){
        int impact=move==COUNTER?100:move==HEAVY?(R.mod==FURY?90:60):heavy?29:move==ULT?15:9;
        e->armor-=limit?max(55,value/2):impact;
        if(!limit&&e->act!=RECOVER&&move!=COUNTER&&move!=HEAVY)value=value*2/3;
        if(e->armor<=0){
            armor=false;e->armor=0;e->broken=80;
            if(R.mod==DRAIN)P.hp=min(120,P.hp+12);
            cue(SHATTER,60000);set_notice(3,45);
            freeze(7,7);fx(e->x,80,SHOCK,dir,4,0);
        }
    }
    if(armor&&!boss)value=(value+1)/2;
    if(boss&&!e->focus&&e->hp-value<=e->cap/2&&value<e->hp){
        // The second phase creates space for a new pattern, even during a juggle.
        e->focus=1;e->broken=0;e->armor=150;e->act=RECOVER;e->time=0;e->span=14;
        e->reload=0;e->z=e->vz=e->vx=0;armor=true;
        fx(e->x,61,SHOCK,dir,4,0);
        set_notice(7,38);
    }
    // A juggling or targeting pulse holds the victim for the actual
    // finishing blow, even when a low-health opponent would fall early.
    e->hp=max(limit&&g.cut.age<0?1:0,e->hp-value);
    if(R.mode==TRAIN&&e->hp<=0)e->hp=e->cap;
    bool ko=!e->hp;
    e->flash=4;
    g.combo++;g.total++;g.peak=max(g.peak,g.combo);
    g.decay=83;g.comboFlash=10;
    g.score+=value*(10+min(20,g.combo))/2;
    if(move!=ULT){
        int gain=(heavy?8:5)+(R.mod==TURBO?4:0);
        meter(gain+(R.fighter==REI?(gain*15+50)/100:0));
    }
    if(!armor||ko){
        e->act=ko?DEAD:STUN;e->time=0;
        e->span=ko?39:heavy?31:move==KICK?29:21;
        e->reload=10;
        e->vx=dir*(ko?12:move==ULT?2:heavy?10:move==VOLLEY?1:3);
        if(ko||launch)e->vz=ko?11:move==KICK?11:8;
        if(e->z&&!launch)e->vz=move==DIVE?-15:4;
        e->wall=heavy||ko;
    }
    if(ko){
        ++g.kills;g.score+=500;
        if(equipped(VAMP))P.hp=min(120,P.hp+4);
    }
    int impact=(move==VOLLEY||move==ULT||R.fighter==HINA)?e->x:P.x+clamp(e->x-P.x,-72,72);
    if(limit){
        // A single authored impact replaces stacked hit stars and the
        // voice-stealing generic strike sound during a finisher.
        g.burstDamage+=value;g.burstAge=41;
        g.burstX=g.cut.focus;g.burstZ=180;
        return;
    }
    if(R.fighter==SHION&&move!=VOLLEY){
        Edge b=blade_frame(P.act,P.time);
        int width=b.tx-b.hx;
        int at=clamp((e->x-P.x)*P.dir,b.hx,max(b.hx,b.tx));
        int z=P.z+b.hz+(b.tz-b.hz)*(at-b.hx)/max(1,width);
        if(move==ULT&&P.time>=34){at=(e->x-P.x)*P.dir;z=e->z+57;}
        fx(P.x+at*P.dir-(P.dir<0),z,CUT_FX,dir,ko?5:heavy?4:2,move==ULT?0:value);
    }else fx(impact,clamp(e->z+57,P.z+22,P.z+89),ko||heavy?CRIT:armor?BLOCK:FLASH,dir,ko?5:heavy?4:2,move==ULT?0:value);
    if(move==ULT){
        g.burstDamage+=value;g.burstAge=34;
        g.burstX=e->x;g.burstZ=e->z+160;
    }
    if(ko||heavy||limit)fx(e->x,6,DUST,dir,3,0);
    if(!g.stop||ko||heavy){
        int sound=ko||move==DIVE?SLAM_FX:armor?GUARD_FX:heavy?CRUSH:
            move==KICK||move==AIR?BOOT_FX:move==JAB?JAB_FX:STRIKE;
        cue(sound,ko?58300:heavy?64400:61700+2100*(g.combo%6));
    }
    freeze(ko?7:move==VOLLEY?1:heavy?5:move==KICK?4:2,ko?7:heavy?6:3);
    if(R.mode!=TRIAL&&ko&&g.kills>=g.totalFoes&&(!mission()||objective_done())){
        freeze(10,7);g.slow=32;g.finish=1;set_notice(5,55);
    }
}
static void interaction(void){
    if(R.mode==TRIAL)trials_contact();
    else if(R.room==2)duel_attack(g.e);
    else if(mission())objective_contact();
}

// One contact per target and move. The finisher opens four separate windows.
static void contact(int move,int range,int damage){
    interaction();
    for(int i=0;i<g.count;i++){
        Enemy *e=g.e+i;
        if(!living(e)||(P.hitmask&(1<<i)))continue;
        int pad=e->kind==BOSS?36:e->kind==TANK?15:0;
        int d=(e->x-P.x)*P.dir;
        if(R.fighter==SHION){
            if(move==ULT&&P.time>=34){
                if(mag(e->x-g.aimX)>range+pad)continue;
            }else{
                Edge b=blade_frame(P.act,P.time);
                if(d< -9||d>range+pad)continue;
                // Intersect the vertical span of the current cel with
                // the opponent after movement, including an airborne target.
                if(P.z+max(b.hz,b.tz)<e->z-6||
                   P.z+min(b.hz,b.tz)>e->z+118+pad)continue;
            }
        }else if(move==ULT&&R.fighter==RYO){
            if(d< -28||mag(e->z-P.z)>138)continue;
        }else if(move!=ULT){
            if(d< -32-pad||d>range+pad)continue;
            int high=move==RISE||move==AIR||move==DIVE?138:85;
            if(mag(e->z-P.z)>high+pad)continue;
        }else if(mag(d)>range+pad)continue;
        P.hitmask|=1<<i;
        strike(e,move,damage);
    }
}
static void move_toward(int maxDist,int speed){
    Enemy *e=nearest();
    if(e){
        int dx=(e->x-P.x)*P.dir;
        if(dx>=0&&dx<=maxDist){P.x+=P.dir*clamp(dx-60,0,speed);return;}
    }
    if(axis()==P.dir||P.act==RUSH_HIT||P.act==HEAVY)P.x+=P.dir*speed;
    else if(P.time==0)P.x+=P.dir*3;
}
static void aim(void){
    if(axis()){
        for(int i=0;i<g.count;i++){
            Enemy *e=g.e+i;
            if(living(e)&&(e->x-P.x)*axis()>0&&mag(e->x-P.x)<165){
                P.dir=axis();return;
            }
        }
    }
    Enemy *e=nearest();
    if(e&&mag(e->x-P.x)>3)P.dir=sign(e->x-P.x);
    else if(axis())P.dir=axis();
}
#include "limit.h"
static void start_blow(int m){
    static const int duration[]={0,13,15,19,24,16,23,14,19,0,25,22,38};
    aim();
    act(m,duration[m]);P.buffer=P.charged=P.charge=0;
    ++g.attackSerial;P.guard=0;
    if(R.fighter==RYO&&m<=RISE)P.span+=3;
    if(R.fighter==SHION&&m<=KICK)P.span=((int[]){0,14,15,20})[m];
    if(R.fighter==HINA&&m<=RISE)P.span=m==RISE?24:12;
    P.link=34;
    if(m==JAB)P.stage=1;
    else if(m==CROSS)P.stage=2;
    else if(m==KICK)P.stage=3;
    else P.stage=0;
    if(m==COUNTER){P.ready=0;P.inv=24;}
    if(m==RISE&&R.fighter!=HINA&&R.fighter!=RYO){P.vz=11;P.inv=max(P.inv,9);}
    if(m==HEAVY)P.inv=max(P.inv,8);
    if(m==AIR){P.air++;P.vz=3;}
    if(m==DIVE){P.vz=-13;P.air=2;}
    if(m==ULT){
        g.meter-=g.super?MAX_METER:100;P.vz=0;
        g.burstAge=g.burstDamage=0;
        g.cinema=17;
        P.span=((int[]){38,73,51,48,62})[R.fighter];
        P.inv=P.span+7;
        P.originX=P.x;P.originZ=P.z;g.aimX=nearest()?nearest()->x:P.x+P.dir*120;
        if(g.super||R.fighter==RYO){P.z=P.air=P.jumped=0;}
        if(g.super)limit_begin();
        else cue(BURST_FX,((int[]){65536,47800,78600,84700,68700})[R.fighter]);
    }
    else cue(RUSH,m==HEAVY?47000:78000+3500*P.stage);
}
static void jump(void){
    P.vz=P.jumped?9:13;P.jumped++;P.air=0;act(IDLE,0);
    fx(P.x,3,DUST,P.dir,2,0);cue(RUSH,94800);
}

#include "moves.h"
static void motions(void){
    int m=P.act,t=P.time;
    if(m>=ART){tech_motion(m,t);return;}
    if(m==ULT){ultimate(t);return;}
    if(R.fighter!=REI&&variant_attack(m,t))return;
    switch(m){
    case JAB:case CROSS:case KICK:
        if(t<4)move_toward(136,m==KICK?7:6);
        if(t>=2&&t<=7)contact(m,m==KICK?112:92,m==JAB?15:m==CROSS?18:24);
        break;
    case RISE:
        if(t<=6)move_toward(175,7);
        if(t>=1&&t<=9)contact(m,94,33);
        break;
    case AIR:
        if(t<=5)move_toward(194,10);
        if(t>=1&&t<=9)contact(m,116,23);
        break;
    case DIVE:
        if(t<=8)move_toward(200,10);
        if(t>=1&&t<=11)contact(m,116,32);
        break;
    case DASH:P.x+=(R.fighter==HINA?-P.dir:P.dir)*(t<8?14:6);break;
    case HEAVY:case COUNTER:case RUSH_HIT:
        if(t<8)move_toward(320,m==COUNTER?23:m==HEAVY?14:12);
        if(t>=2&&t<=10)contact(m,m==COUNTER?140:116,m==COUNTER?68:m==HEAVY?48:27);
        break;
    case HURT:P.x+=P.vx;P.vx-=sign(P.vx);break;
    default:break;
    }
}

static void hero(void){
    int from_x=P.x;
    P.rushcd=dec(P.rushcd);P.ready=dec(P.ready);P.inv=dec(P.inv);
    P.emitTicks=dec(P.emitTicks);
    P.guard=dec(P.guard);P.cooldown=dec(P.cooldown);P.techBuf=dec(P.techBuf);
    if(pressed(TECH))P.techBuf=9;
    P.link=dec(P.link);P.buffer=dec(P.buffer);P.lock=dec(P.lock);
    if(!P.link)P.stage=0;
    if(pressed(ATTACK)){P.buffer=11;P.hold=0;}
    if(down(ATTACK))P.hold++;
    if(g.release&(1<<ATTACK)){
        if(P.act==CHARGE)P.charged=P.hold>=23?2:1;
        P.hold=0;
    }
    if((pressed(SPECIAL)&&g.meter<100)||(pressed(ZENITH)&&g.meter<MAX_METER))set_notice(6,37);
    bool free=P.act!=HURT&&P.act!=ULT;
    if(free&&pressed(ZENITH)&&zenith_ready()){g.super=1;P.techBuf=0;start_blow(ULT);return;}
    else if(free&&pressed(SPECIAL)&&g.meter>=100){g.super=0;P.techBuf=0;start_blow(ULT);}
    else if(free&&P.techBuf&&!P.cooldown&&P.act!=RIPOSTE)start_tech();
    else if(free&&pressed(DODGE)&&P.rushcd<=0){
        if(R.fighter==HINA){
            Enemy *target=nearest();
            if(target&&mag(target->x-P.x)>4)P.dir=sign(target->x-P.x);
            if(!P.z){P.vz=6;P.jumped=1;}
        }else P.dir=axis()?axis():P.dir;
        P.inv=16;P.evaded=0;P.rushcd=R.fighter==SAKU?23:35;P.hold=P.charged=P.guard=0;
        P.buffer=pressed(ATTACK)?11:0;
        act(DASH,14);cue(SLIP_FX,66800);fx(P.x,P.z,DUST,P.dir,3,0);
        for(int i=0;i<g.count;i++){
            Enemy *e=g.e+i;
            if(!living(e)||e->act!=TELL||e->span-e->time>8)continue;
            int m=e->move,dx=(P.x-e->x)*e->dir;
            int r=m==HOOK?107:m==FLY?173:186;
            bool threat=dx>=-12&&dx<=r;
            if(m==STOMP)threat=mag(dx)<150;
            if(m==SLIDE||m==RAM)threat=dx>=0&&dx<=(m==SLIDE?244:212)&&P.z<(m==SLIDE?33:82);
            if(m==LEAP||m==SPELL)threat=mag(P.x-e->mark)<=(m==LEAP?72:32);
            if(m==MARK||m==HAIL||m==JUMP_CRASH){
                int off=mag(P.x-e->mark);
                threat=off<=(m==JUMP_CRASH?85:36)||(m==HAIL&&mag(off-132)<36);
            }
            if(R.mode==TRIAL&&rival_cast(e))threat=rival_threat(e);
            if(threat){perfect();break;}
        }
    }else if(free&&pressed(JUMP)&&P.jumped<((R.mod==REBOUND||equipped(BOUNCE)||R.fighter==SAKU)?2:1)&&(P.act==IDLE||P.act==LAND||P.time>=4)){
        P.guard=0;
        jump();
    }else if(P.act==CHARGE){
        P.charge=min(P.hold,60);
        if(P.charged||!down(ATTACK)||P.hold>=55){
            int id=(P.charged==2||P.hold>=23)?HEAVY:CROSS;
            P.hold=0;start_blow(id);
        }
    }else if(free){
        bool can=P.act==IDLE||P.act==LAND||P.time>=P.span-4;
        if(P.act==DASH&&P.buffer&&P.time>=4)start_blow(P.ready?COUNTER:RUSH_HIT);
        else if(can&&P.buffer){
            if(P.ready)start_blow(COUNTER);
            else if(P.z>9&&P.air<2)start_blow(P.air||P.vz<0?DIVE:AIR);
            else if(P.z<=9)start_blow(JAB+P.stage);
        }else if(can&&!P.z&&P.hold>=15&&down(ATTACK)){
            act(CHARGE,100);P.charge=P.hold;
        }
    }
    if(P.act==IDLE){
        int d=axis();
        if(d){P.dir=d;P.x+=d*(P.z?4:R.fighter==RYO?4:5);}
        else aim();
    }
    motions();
    P.x=clamp(P.x,32,WORLD-32);
    if(P.z||P.vz){
        P.z+=P.vz;
        if(P.z>144){P.z=144;P.vz=0;}
        if(P.act!=ULT&&!(P.act==AIR&&P.time<5)&&!(P.act==DESCENT&&P.time<8))P.vz--;
        if(P.z<=0){
            P.z=P.vz=P.jumped=P.air=0;
            if(P.act==DIVE){if(R.fighter!=HINA&&R.fighter!=SHION)contact(DIVE,136,32);fx(P.x,2,DUST,P.dir,4,0);}
            if(P.act==DIVE&&R.fighter==SHION){
                // Finish the downward cut even if started just above the floor.
                P.span=min(P.span,max(6,P.time+2));
            }else if(P.act==DIVE||P.act==AIR||P.act==IDLE||P.act==RISE)act(LAND,4);
        }
    }
    if(R.fighter==SHION&&P.act!=ULT)shion_cut(P.act,P.time);
    emit_star();
    if(R.fighter==SHION)blade_track();
    step_animation(from_x);
    if(P.act!=IDLE&&++P.time>=P.span){P.guard=g.super=0;act(IDLE,0);}
}


static void orb(int x,int z,int vx,int vz,int kind){
    for(int i=0;i<MAX_BALL;i++)if(g.orbs[i].ttl<=0){
        g.orbs[i]=(Orb){x,z,vx,vz,130,kind};return;
    }
}
static void bullets(void){
    for(int i=0;i<MAX_BALL;i++){
        Orb *o=g.orbs+i;
        if(o->ttl<=0)continue;
        o->x+=o->vx;o->z+=o->vz;--o->ttl;
        if(o->x<-8||o->x>WORLD+8||o->z<0){o->ttl=0;continue;}
        if(mag(o->x-P.x)<32&&o->z>=P.z-5&&o->z<=P.z+101){
            receive(R.hard?16:11,o->vx?sign(o->vx):-P.dir);o->ttl=0;
        }
    }
}
static int boss_move(Enemy *e){
    // In phase two each group opens with a pair. The second attack has
    // its own windup, and both the second and third leave a punish window.
    static const uint8_t patterns[6][2][6]={
        {{STOMP,HOOK,STOMP,TRAIN_RUSH,HOOK,JUMP_CRASH},
         {STOMP,TRAIN_RUSH,HOOK,JUMP_CRASH,STOMP,HOOK}},
        {{MARK,PULSE,SWEEP,MARK,HAIL,PULSE},
         {MARK,SWEEP,HAIL,PULSE,MARK,SWEEP}},
        {{TRAIN_RUSH,SWEEP,TRAIN_RUSH,STOMP,TRAIN_RUSH,PULSE},
         {TRAIN_RUSH,TRAIN_RUSH,STOMP,SWEEP,TRAIN_RUSH,PULSE}},
        {{JUMP_CRASH,HAIL,STOMP,JUMP_CRASH,MARK,HAIL},
         {JUMP_CRASH,STOMP,HAIL,MARK,JUMP_CRASH,PULSE}},
        {{SWEEP,PULSE,MARK,TRAIN_RUSH,HAIL,SWEEP},
         {SWEEP,MARK,PULSE,HAIL,TRAIN_RUSH,SWEEP}},
        {{HAIL,TRAIN_RUSH,JUMP_CRASH,SWEEP,STOMP,HOOK},
         {MARK,TRAIN_RUSH,HAIL,SWEEP,JUMP_CRASH,STOMP}}
    };
    int m=patterns[R.d][e->focus!=0][(e->sequence+2*R.path)%6];
    if(R.mode!=STORY||showcase)return m;
    // A second, district-specific set takes over after each escape.
    // Position also matters. Zoning invites a rush, camping invites a mark.
    static const uint8_t reversal[6][4]={
        {JUMP_CRASH,HOOK,STOMP,TRAIN_RUSH},{PULSE,HAIL,SWEEP,MARK},
        {TRAIN_RUSH,STOMP,TRAIN_RUSH,SWEEP},{HAIL,JUMP_CRASH,MARK,STOMP},
        {MARK,SWEEP,HAIL,PULSE},{TRAIN_RUSH,HAIL,JUMP_CRASH,SWEEP}
    };
    int gap=mag(P.x-e->x),quarter=e->hp*4/e->cap;
    if(quarter==2||quarter==0)m=reversal[R.d][(e->sequence+R.path)%4];
    if(gap>229&&m==HOOK)m=TRAIN_RUSH;
    if(gap>194&&m==STOMP&&R.d!=2)m=JUMP_CRASH;
    if(gap<76&&m==PULSE&&R.d>1)m=MARK;
    return m;
}
static void telegraph(Enemy *e,int m){
    static const uint8_t windup[]={
        [HOOK]=24,[STOMP]=41,[FLY]=27,[PULSE]=30,[TRAIN_RUSH]=42,
        [MARK]=40,[HAIL]=43,[SWEEP]=34,[JUMP_CRASH]=40,
        [SLIDE]=31,[LEAP]=35,[SPELL]=38,[RAM]=39
    };
    e->move=m;e->time=0;e->act=TELL;
    e->span=windup[m]-4*R.hard+(R.mode==STORY&&!R.hard?6:0);
    if(e->kind==BOSS&&e->focus)e->span=max(18,e->span-(e->sequence%3==1?8:4));
    if(R.mode==STORY&&!showcase){
        bool first=!R.d&&!R.leg&&!R.hard;
        if(!first)e->span=max(18,e->span-(R.hard?3:5)-(e->elite?2:0));
        // The alternating half-beat remains fully signalled, foiling
        // fixed-interval dodging without tracking the player mid-swing.
        if((e->elite||e->kind==BOSS)&&e->sequence%3==2)e->span+=8;
        if((m==STOMP||m==TRAIN_RUSH)&&e->kind==BOSS)e->span=max(25,e->span);
        if(e->kind==BOSS&&e->evade>0)e->span=max(19,e->span-3);
    }
    e->mark=P.x;
    e->sequence++;
}
static void begin_swing(Enemy *e){
    e->time=0;e->act=SWING;
    switch(e->move){
    case TRAIN_RUSH:e->span=32;break;
    case JUMP_CRASH:e->span=21;break;
    case SLIDE:e->span=23;break;
    case LEAP:e->span=26;break;
    case SPELL:e->span=19;break;
    case RAM:e->span=25;break;
    default:e->span=15;break;
    }
}
static void end_swing(Enemy *e){
    e->z=0;e->act=RECOVER;e->time=0;
    if(e->kind==BOSS){
        e->span=e->focus?(e->sequence%3==1?10:34):26;
        if(e->span>10)e->span-=4*R.hard;
    }else{
        int rest=e->move==RAM?46:e->move==SLIDE?39:e->move==LEAP?38:33;
        e->span=rest-5*R.hard;
    }
    if(R.mode==STORY&&!showcase){
        if(e->kind==BOSS){
            // Longer recovery after a linked sequence. A 14-tick recovery
            // is reserved by the original choreography for the phase change.
            int group=e->focus&&R.hard?4:3;
            bool link=(e->focus||R.hard||R.d>=2)&&e->sequence%group==1;
            if(e->focus&&R.hard&&e->sequence%group==2)link=true;
            e->span=link?10:(R.hard?22:27);
        }else if(e->elite)e->span=e->sequence%2?11:34;
        else if(R.d||R.leg||R.hard)e->span=max(22,e->span-5);
    }
}
static void swing(Enemy *e){
    int t=e->time,d=e->dir,x=e->x,m=e->move;
    int delta=(P.x-x)*d;
    bool boss=e->kind==BOSS;
    int damage=(boss?17:e->kind==TANK||m==RAM?14:m==SLIDE?9:10)+(R.hard?5:0);
    if(!t){
        if(m==PULSE||m==SWEEP){
            orb(x,23,d*6,0,1);
            if(m==SWEEP)orb(x-103*d,118,d*6,0,1);
            if(boss&&m==PULSE)orb(x-64*d,45,d*6,0,1);
        }
        if(m==MARK||m==HAIL||m==SPELL){
            orb(e->mark,270,0,m==SPELL?-12:-13,2);
            if(m==HAIL&&!e->focus){
                orb(e->mark-132,270,0,-11,2);orb(e->mark+132,270,0,-11,2);
            }
        }
        if(m==STOMP){
            fx(x,7,DUST,d,5,0);
            orb(x,16,-6,0,0);orb(x,16,6,0,0);
            if(boss){orb(x,25,-3,0,0);orb(x,25,3,0,0);}
        }
        if(m==HOOK||m==FLY||m==TRAIN_RUSH||m==RAM||m==SLIDE||m==LEAP)
            cue(RUSH,m==SLIDE?84800:m==RAM?46700:57000);
    }
    // Every later strike still lands on the marker shown at windup.
    if(m==SPELL&&t==12)orb(e->mark,270,0,-12,2);
    if(m==HAIL&&e->focus&&(t==5||t==10))orb(e->mark+(t==5?-132:132),270,0,-11,2);
    if(m==PULSE&&e->focus&&t==10)orb(x,23,d*7,0,1);
    if(m==HOOK){
        if(t<4)e->x+=5*d;
        if(t<=5&&delta>=-12&&delta<96&&P.z<72)receive(damage,d);
    }else if(m==FLY||m==TRAIN_RUSH){
        if(t<e->span-3)e->x+=d*(m==FLY?7:12);
        if(m==FLY)e->z=max(0,38-sq(t-7));
        if(delta>=-14&&delta<(m==FLY?85:58)&&P.z<(m==FLY?94:63))receive(damage,d);
    }else if(m==SLIDE){
        // A low first burst, then wheels coast to a stop. No tracking.
        if(t<19){
            e->x+=d*(t<9?14:14-t/2);
            if(delta>=-10&&delta<=48&&P.z<33)receive(damage,d);
            if(t%6==0)fx(e->x-d*30,3,DUST,d,2,0);
        }
    }else if(m==RAM){
        if(t<17){
            e->x+=d*(t<4?5+t*2:10);
            if(delta>=-12&&delta<60&&P.z<82)receive(damage,d);
            if((d<0&&e->x<27)||(d>0&&e->x>WORLD-27)){
                fx(e->x,32,CRIT,-d,3,0);
                cue(CRUSH,54500);
                end_swing(e);return;
            }
        }
    }else if(m==LEAP){
        // The leap is committed on takeoff; only landing deals damage.
        if(t<18){
            e->x+=(e->mark-e->x)/(18-t);
            e->z=(t+1)*(18-t);
        }else if(t==18){
            e->z=0;fx(e->x,3,DUST,d,3,0);
            if(mag(P.x-e->x)<72&&P.z<48)receive(damage,P.x<e->x?-1:1);
        }
    }else if(m==JUMP_CRASH){
        if(t<14){
            e->x+=(e->mark-e->x)/(14-t);
            e->z=(t+1)*(14-t)*3;
        }else if(t==14){
            e->z=0;fx(e->x,3,DUST,d,5,0);
            orb(e->x,14,-5,0,0);orb(e->x,14,5,0,0);
            if(mag(P.x-e->x)<83&&P.z<60)receive(damage,d);
        }
    }
    if(++e->time>=e->span)end_swing(e);
}
static void blink(Enemy *e){
    // Only after an uninterrupted cast. Move to a visible flank and
    // remain vulnerable for the rest of recovery, never blink mid-combo.
    int left=max(40,g.cam+40),right=min(WORLD-40,g.cam+440);
    int target=clamp(P.x+e->dir*175,left,right);
    if(mag(target-P.x)<110)target=clamp(P.x-e->dir*175,left,right);
    if(mag(target-e->x)<95)return;
    fx(e->x,50,BLOCK,e->dir,2,0);
    e->x=target;e->dir=sign(P.x-target);
    fx(e->x,50,BLOCK,e->dir,2,0);
}
// Street AI is kept out of practice, the attract loop, arcade and trials.
// Never start a damaging move while fully off-camera. Limit converging
// attacks by their predicted release ticks and allow an overlap to resolve.
static bool can_commit(const Enemy *e,int move){
    if(e->x<g.cam+9||e->x>g.cam+471)return false;
    int busy=0;
    static const uint8_t lead[]={24,41,27,30,42,40,43,34,40,31,35,38,39};
    int eta=lead[move]-(R.hard?7:0);
    for(int j=0;j<g.count;j++){
        const Enemy *q=g.e+j;
        if(q==e||!living(q))continue;
        if(q->act==TELL){
            if(mag(q->span-q->time-eta)<(R.hard?10:16))return false;
            ++busy;
        }else if(q->act==SWING)++busy;
    }
    if(g.hazardKind&&g.hazardTime&&mag(g.hazardTime-eta)<12)return false;
    return busy<2;
}
static int field_move(const Enemy *e,int normal,int distance){
    // Captain variants are committed in advance and reuse the exact
    // windup strips and strike volumes of the corresponding regular moves.
    static const uint8_t command[6][4]={
        {STOMP,RAM,HOOK,STOMP},{FLY,SLIDE,HOOK,FLY},
        {SLIDE,LEAP,FLY,SLIDE},{LEAP,STOMP,LEAP,SPELL},
        {RAM,HOOK,STOMP,RAM},{SPELL,SWEEP,MARK,HAIL}
    };
    if(e->elite==1)return command[R.d][(e->sequence+R.path)%4];
    if(e->elite==2&&e->sequence%2){
        static const uint8_t follow[]={FLY,RAM,SLIDE,SWEEP,HOOK,FLY,STOMP,PULSE,HOOK};
        return follow[e->kind];
    }
    if(!R.d&&!R.leg&&!R.hard)return normal;
    if((e->sequence+e->pattern)%3==2){
        if(e->kind==DANCER)return SLIDE;
        if(e->kind==WARDEN&&distance<96)return HOOK;
        if(e->kind==TANK&&distance>125)return RAM;
        if(e->kind==SKATER&&distance<145)return FLY;
        if(e->kind==DJ&&(R.d>=2||R.hard))return SWEEP;
        if(e->kind==MAGE&&distance>158)return PULSE;
    }
    return normal;
}
static void read_attack(Enemy *e){
    if(e->seenSerial==g.attackSerial||P.act==IDLE||P.act==DASH||
       P.act==CHARGE||P.act==HURT||P.act==LAND||P.act==ULT)return;
    e->seenSerial=g.attackSerial;
    int form=P.act<=RISE?JAB:P.act;
    e->repeats=e->readMove==form?min(9,e->repeats+1):1;
    e->readMove=form;
}
static bool sidestep(Enemy *e,int idx){
    if(e->evade){
        // The first six frames show an arrow. The remaining frames move
        // the rival to that side. Striking them can interrupt the step.
        if(e->evade<=15){
            e->x+=(e->mark-e->x)/e->evade;
            int n=15-e->evade;
            e->z=n*(14-n);
        }
        if(!--e->evade){e->z=0;e->reload=4;}
        return true;
    }
    if(e->commit>g.step||e->broken||e->z||(!R.d&&!R.leg&&!R.hard))return false;
    int dist=mag(e->x-P.x),side=e->x<P.x?-1:1;
    if(dist>235||dist<30)return false;
    int threshold=e->readMove==JAB?(R.hard?4:5):(R.hard?2:3);
    bool punish=e->repeats>=threshold&&dist<152;
    bool mobile=e->kind==SKATER||e->kind==DANCER||e->kind==FROG;
    if(!mobile&&!e->elite&&!punish)return false;
    bool covered=false;
    for(int j=0;j<g.count;j++){
        const Enemy *q=g.e+j;
        if(!living(q)||j==idx)continue;
        if(q->evade)return false;
        int ahead=(q->x-P.x)*side;
        if(ahead<0&&!punish)return false;
        if(ahead>0&&ahead<dist)covered=true;
    }
    if(!punish&&!covered)return false;
    int target=P.x+(punish&&!mobile?side*175:-side*106);
    if(target<43||target>WORLD-43||mag(target-e->x)<43)return false;
    e->mark=target;e->evade=21;e->repeats=0;
    e->commit=g.step+(R.hard?100:148);
    return true;
}
static void foe(Enemy *e,int idx){
    if(e->delay){e->delay--;return;}
    if(!e->cap)return;
    e->flash=dec(e->flash);
    if(e->broken&&!--e->broken)e->armor=150;
    bool street=R.mode==STORY&&!showcase&&e->kind!=BOSS;
    if(street){
        read_attack(e);
        if(e->act!=WALK)e->evade=0;
        // Recovery rolls are interruptible. Launching the target or
        // alternating attack families keeps the ground roll unavailable.
        if(e->act==STUN&&e->time>=8&&!e->z&&!e->broken&&P.act!=ULT&&
           e->repeats>=(R.hard?3:4)&&g.step>=e->commit){
            if(sidestep(e,idx)){
                e->act=WALK;e->time=0;e->vx=e->vz=0;
                return;
            }
        }
    }
    if(e->act==DEAD||e->act==STUN){
        if(e->act==DEAD&&e->time>=e->span)return;
        e->x+=e->vx;
        if((e->x<=28||e->x>=WORLD-28)&&e->wall){
            e->wall=0;e->vx=-e->vx*2/3;e->vz=6;
            fx(e->x,e->z+44,CRIT,sign(e->vx),3,0);freeze(3,4);
            cue(CRUSH,76400);
            if(e->hp){g.combo++;g.peak=max(g.peak,g.combo);g.score+=120;}
        }
        if(e->time%2==0)e->vx-=sign(e->vx);
        e->z=max(0,e->z+e->vz);e->vz--;
        if(!e->z)e->vz=0;
        if(street&&e->hp&&!e->broken&&(e->elite||R.hard))e->span=min(e->span,e->elite?13:17);
        if(++e->time>=e->span&&e->hp&&!e->z){
            e->act=WALK;e->reload=2;e->time=0;e->vx=e->vz=0;
        }
    }else if(e->broken){e->act=STUN;e->span=2;e->time=0;}
    else if(e->act==TELL){
        if(e->kind==BOSS&&e->move==HOOK&&e->time<9)e->x+=e->dir*4;
        if(++e->time>=e->span)begin_swing(e);
    }else if(e->act==SWING)swing(e);
    else if(e->act==RECOVER){
        if(e->kind==BOSS&&e->span==14){
            int escape=sign(e->x-P.x);
            if(!e->time){
                e->dir=(e->x<185)?-1:(e->x>WORLD-185)?1:escape?-escape:e->dir;
                e->sequence=0;
            }
            e->x-=e->dir*11;
        }
        if(e->kind==MAGE&&e->time==5&&mag(e->x-P.x)<154)blink(e);
        if(++e->time>=e->span){
            e->act=WALK;e->reload=(e->kind==BOSS&&e->span==10)?0:7;e->time=0;
            if(street)e->reload=e->elite?0:4;
        }
    }else{
        int delta=P.x-e->x,dist=mag(delta);
        if(dist>1)e->dir=sign(delta);
        if(R.mode==TRAIN&&!g.practice)return;
        if(street&&sidestep(e,idx))return;
        e->reload=dec(e->reload);
        static const uint8_t moves[]={
            [THUG]=HOOK,[TANK]=STOMP,[DANCER]=FLY,[DJ]=PULSE,
            [SKATER]=SLIDE,[FROG]=LEAP,[MAGE]=SPELL,[WARDEN]=RAM
        };
        static const uint8_t speeds[]={2,1,3,2,2,4,2,2,1};
        static const uint16_t reaches[]={87,176,158,309,355,335,330,330,300,223,259,291,201};
        int m=e->kind==BOSS?boss_move(e):moves[e->kind];
        if(street)m=field_move(e,m,dist);
        int reach=reaches[m],pace=speeds[e->kind]+R.hard;
        bool unseen=street&&(e->x<g.cam+9||e->x>g.cam+471);
        if(street&&(e->elite||e->pattern%3==1||R.d>=3))pace++;
        if(dist>reach-13||unseen)e->x+=e->dir*pace;
        else if((e->kind==DJ||e->kind==MAGE)&&dist<185&&e->reload)e->x-=e->dir*3;
        else if(dist<49)e->x-=e->dir*2;
        if(!e->reload&&dist<=reach&&(!street||can_commit(e,m)))telegraph(e,m);
        for(int j=0;j<idx;j++){
            Enemy *q=g.e+j;
            if(living(q)&&mag(q->x-e->x)<56)e->x+=q->x>e->x?-3:3;
        }
    }
    e->x=clamp(e->x,26,WORLD-26);
}

static void step(void){
    if(g.shake){
        g.sx=(g.shake%2?1:-1)*g.shake;
        g.sy=(g.shake%3-1)*g.shake/2;g.shake--;
    }else g.sx=g.sy=0;
    if(g.stop){--g.stop;return;}
    if(g.super){limit_tick();return;}
    if(g.cinema){
        --g.cinema;
        return;
    }
    if(g.slow&&--g.slow%2)return;
    g.step++;
    g.footstep=dec(g.footstep);
    if(R.freewalk){
        walk_step();
        g.press=g.release=0;
        return;
    }
    g.flash=dec(g.flash);
    g.burstAge=dec(g.burstAge);
    g.comboFlash=dec(g.comboFlash);
    if(g.decay&&!--g.decay)g.combo=0;
    if(g.tag)--g.tag;
    for(int i=0;i<MAX_FX;i++){
        Fx *f=g.fx+i;
        if(f->time>0&&++f->time>23)f->time=0;
    }
    int previous=g.meter;
    if(g.finish){
        if(++g.finish>42){outcome(P.hp>0);return;}
    }else if(P.hp){
        hero();
        if(g.super){g.press=g.release=0;return;}
        projectile_tick();
        bullets();
    }
    g.press=g.release=0;
    if(R.room==2&&!g.finish)duel_tick(g.e);
    for(int i=0;i<g.count;i++){
        Enemy *e=g.e+i;
        if(R.mode!=TRIAL||!trials_enemy(e,i))foe(e,i);
        if(mission()&&e->act==DEAD&&e->time>=e->span&&g.nextFoe<g.totalFoes){
            int n=g.nextFoe++;
            *e=make_enemy(g.plan[n],i,18+(n%3)*12);
            int side=(n+R.path)%2?1:-1;
            if(P.x<256)side=1;
            if(P.x>WORLD-256)side=-1;
            e->x=clamp(P.x+side*(216+n%3*38),42,WORLD-42);e->dir=-side;
        }
    }
    if(R.mode==TRIAL&&!g.finish&&P.hp>0)trials_tick();
    if(mission()&&!g.finish&&P.hp>0){
        objective_tick();
        if(P.hp>0&&g.kills>=g.totalFoes&&objective_done()){g.finish=1;set_notice(5,38);}
    }
    if(previous<MAX_METER&&g.meter>=MAX_METER&&!g.finish)cue(CHIME_FX,65536);
    if(!P.hp&&!g.finish){g.finish=1;g.slow=21;set_notice(4,52);}
    int target=clamp(P.x+P.dir*44-240,0,WORLD-480);
    Enemy *e=nearest();
    if(e&&mag(P.x-e->x)<310)target=clamp((2*P.x+e->x)/3-240,0,WORLD-480);
    // During a dodge keep both the committed lane and its escape route
    // in frame. A fast pass must not whip the camera to the other side.
    if(e&&R.mode==TRIAL&&rival_cast(e)){
        int focus=e->mark;
        if(e->move==TRAIN_RUSH||e->move==PULSE)focus+=e->dir*57;
        int center=clamp((P.x+2*focus)/3,P.x-162,P.x+162);
        target=clamp(center-240,0,WORLD-480);
    }
    int delta=target-g.cam;
    g.cam=clamp(g.cam+clamp(delta/5+sign(delta),-14,14),0,WORLD-480);
}
void fight_update(int dt){
    g.age+=dt;
    // Keep all contact windows in simulation ticks. Only scale the story
    // combat clock. Street puzzles, music, dialogue and travel use real time.
    if((R.mode==STORY||R.mode==TRIAL)&&!showcase&&!R.freewalk&&!g.cinema&&!g.super){
        int scaled=dt*story_pace()+g.fraction;
        g.fraction=scaled%100;
        dt=scaled/100;
    }
    g.acc+=dt;
    while(g.acc>=16&&v.scene==ARENA){
        g.acc-=16;step();
    }
    v.dirty=true;
}
