// Six stage interactions. Damage from an ordinary hit is never gated by
// a puzzle. Solving one interrupts the dangerous move and buys a punish.
#include "duel.h"
#ifndef IMPACT_LOGIC_ONLY
#include "ink.h"
#endif

enum { DOCK, ARCADE_SIGN, LINE, BRINE, OFFICE, MIRROR_CORE };
enum { GROUND_BEAT, SKY_BEAT, POWER_BEAT };
enum { SIGNAL_JUMP, SIGNAL_DASH };
typedef struct {
    int phase,round,open,age,goal,step,side,grace;
    int x,z,start,mark,flight,fill,blip,follow;
} Duel;
static Duel q;
// A crossing belongs to the encounter, not to a particular object cycle.
// The gold notches on the boss bar indicate when they can leave a corner.
static struct {
    unsigned crossed;
    int flight,span,from,to,loft,lift,lastUlt;
} escape;
enum { LEARNED_ULT=3 };
static bool ranked(void){return R.mode==STORY&&!showcase;}
static int opening(void){
    if(!ranked())return R.favor?63:51;
    return (R.favor?43:36)-4*R.hard;
}

static bool encounter(const Enemy *b){
    return b&&b->kind==BOSS&&b->hp>0&&P.hp>0&&!g.finish&&R.room==2&&!R.freewalk;
}
static int direction(int x,int y){return x<y?1:-1;}
static int choice(void){return (q.round+R.path)&1;}
static int filter_width(void){return R.favor?68:46;}
static int filter_level(void){return q.phase?132:160;}
static int sign_height(void){return q.phase&&!(q.round&1)?135:56;}
static int fall_length(void){return R.favor?68:48;}
static int return_window(void){return (R.favor?26:21)-R.hard*4;}
static bool can_return(void){return !ranked()||17+fall_length()-q.age<=return_window();}
static int rail_window(void){return (R.favor?20:12)-(ranked()?3+R.hard:0);}
static bool locked(void){return q.phase&&!R.favor;}
static int wall_side(const Enemy *e,int side){
    if(e->x<112)return 1;
    if(e->x>WORLD-112)return -1;
    return side;
}
static bool power(int m){
    return m==HEAVY||m==DIVE||m==COUNTER||m==ART||m==SHIFT||m==DESCENT||m==RIPOSTE||m==ULT;
}
static int symbol(int m){
    // A ranged fighter's heavy and airborne shots are both delivered as
    // VOLLEY. Read the current attack family when the projectile connects.
    if(m==VOLLEY&&R.fighter==HINA&&P.act!=ULT)m=P.act;
    if(m==AIR||m==RISE||m==DIVE||m==DESCENT)return SKY_BEAT;
    if(power(m))return POWER_BEAT;
    return P.z>22?SKY_BEAT:GROUND_BEAT;
}
static int want(int i){
    // In the mirror, the route determines which end of a phrase plays first.
    static const unsigned char phrases[2][2][3]={
        {{GROUND_BEAT,SKY_BEAT,0},{SKY_BEAT,GROUND_BEAT,0}},
        {{POWER_BEAT,SKY_BEAT,GROUND_BEAT},{GROUND_BEAT,SKY_BEAT,POWER_BEAT}}
    };
    return phrases[q.phase][choice()][i];
}

static int lane(int dir,int distance){
    int l=max(42,g.cam+40),r=min(WORLD-42,g.cam+440);
    if(P.x+dir*distance<l||P.x+dir*distance>r)dir=-dir;
    return clamp(P.x+dir*distance,l,r);
}
static void prepare(const Enemy *b,int phase,int round){
    q=(Duel){.phase=phase,.round=round};
    int dir=direction(P.x,b->x);
    switch(R.d){
    case DOCK:
        q.x=lane(choice()?dir:-dir,ranked()?(choice()?151:136):(choice()?125:119));
        q.start=q.x;
        q.z=31;
        break;
    case ARCADE_SIGN:
        q.start=q.x=lane(choice()?-dir:dir,165);
        q.mark=P.x;
        q.z=196;
        break;
    case LINE:
        q.goal=phase?SIGNAL_DASH:SIGNAL_JUMP;
        break;
    case BRINE:
        q.start=q.x=lane(choice()?dir:-dir,117);
        break;
    case OFFICE:
        q.side=wall_side(b,dir);
        break;
    case MIRROR_CORE:
        q.step=R.favor?1:0;
        break;
    }
}
void duel_reset(void){
    q=(Duel){0};
    escape.crossed=0;escape.flight=0;escape.lastUlt=-1;
    if(encounter(&g.e[0]))prepare(&g.e[0],g.e[0].focus!=0,0);
}
static void shift_phase(Enemy *e){
    if(q.phase!=(e->focus!=0)){
        escape.flight=0;
        if(e->focus)escape.crossed|=ranked()?3u:1u;
        prepare(e,e->focus!=0,0);
    }
}

static void expose(Enemy *b){
    q.open=opening();
    q.flight=q.fill=0;
    // An interrupted leap must fall under the existing stagger physics.
    b->act=STUN;b->span=24;b->time=0;
    b->armor=0;b->broken=q.open;
    b->vx=0;b->vz=min(0,b->vz);b->wall=0;b->flash=4;
    for(int i=0;i<MAX_BALL;i++)g.orbs[i].ttl=0;
    g.score+=450+75*R.d;
    g.meter=min(MAX_METER,g.meter+((R.d==LINE&&R.favor)?31:14));
    if(ranked())b->evade=b->repeats=0;
    if(R.d==BRINE)P.hp=min(120,P.hp+10);
    g.stop=max(g.stop,4);
    if(!save.still)g.shake=max(g.shake,4);
    cue(SHATTER,71500);
}
static void ping(void){
    q.blip=13;
    cue(SNAP_FX,75000);
}
static void returned(Enemy *b){
    int tx=b->x, tz=b->z+63;
    int vx=R.d==DOCK?13:18;
    q.x+=clamp(tx-q.x,-vx,vx);
    q.z+=clamp(tz-q.z,-9,9);
    if(mag(tx-q.x)<46&&mag(tz-q.z)<54)expose(b);
}

static void dock(Enemy *b){
    if(q.flight){returned(b);return;}
    if(ranked()&&q.phase){
        // In phase two the cable winds the box back and forth on the rail.
        int t=q.age%144;
        q.x=clamp(q.start+(choice()?1:-1)*(36-mag(t-72)),36,WORLD-36);
    }
    // Cables can pull a stranded box back onto the visible section of rail.
    if(q.x<g.cam-14||q.x>g.cam+494){
        if(++q.grace>=38){
            q.start=q.x=lane(direction(P.x,b->x),86);q.grace=0;
        }
    }else q.grace=0;
    if(b->act!=SWING)return;
    bool slam=b->move==STOMP&&b->time==0;
    bool landing=b->move==JUMP_CRASH&&b->time==14;
    int impact=b->x+(landing?0:68*b->dir);
    if((slam||landing)&&mag(q.x-impact)<(R.favor?111:68))expose(b);
}

static void neon(Enemy *b){
    if(q.flight){returned(b);return;}
    // The sign travels to a fixed location, never following a dodge.
    int n=fall_length(),t=clamp(q.age-17,0,n);
    q.x=q.start+(q.mark-q.start)*t/n;
    q.z=196+(sign_height()-196)*t/n;
    if(q.age>=17+n){
        if(mag(P.x-q.x)<=35&&P.z<=q.z+4&&P.z+101>=q.z)
            hazard_hit(R.hard?10:7,direction(q.start,q.mark));
        prepare(b,q.phase,q.round+1);
    }
}
static void train(Enemy *b){
    // Sync with the first active frame so a successful gate cuts the
    // approaching locomotive off before the collision test, even at 30 FPS.
    if(b->act==TELL){
        q.goal=q.phase&&((b->sequence+R.path)&1)?SIGNAL_DASH:SIGNAL_JUMP;
        q.step=b->span-b->time;
        int window=rail_window();
        if(q.step>window)q.grace=0;
        if(q.step<=window){
            bool ok=q.goal==SIGNAL_DASH?P.act==DASH||P.act==COUNTER||P.act==RIPOSTE:P.z>=(R.favor?20:45);
            if(ok)q.grace=R.favor?20:10;
        }
    }else if(b->act==SWING&&!b->time){
        bool ok=q.goal==SIGNAL_DASH?P.act==DASH||P.act==COUNTER||P.act==RIPOSTE:P.z>=(R.favor?20:45);
        if(ok||q.grace)expose(b);
        q.step=0;
    }else q.step=0;
    q.grace=dec(q.grace);
}

static void brine(Enemy *b){
    // Standing safely on a moving purifier fills it. It remembers partial
    // progress, so running out to punch the dragon is never a dead turn.
    if(q.phase){
        int t=q.age%168;
        int offset=42-mag(t-84);
        q.x=clamp(q.start+(choice()?offset:-offset),48,WORLD-48);
    }
    bool clean=mag(P.x-q.x)<=filter_width();
    if(clean&&P.z<12&&P.act!=HURT)q.fill+=R.favor?2:1;
    int needed=ranked()?32:24;
    if(q.fill>=needed){expose(b);return;}
    if(q.age>=filter_level()){
        // Never stack a flood hit with the dragon's slam or the last
        // frames of its telegraph. Airborne and grounded shelter both work.
        if(!clean&&P.z<40&&b->act!=SWING&&!(b->act==TELL&&b->span-b->time<=12))
            hazard_hit(R.hard?10:7,direction(q.x,P.x));
        prepare(b,q.phase,q.round+1);
    }
}
// Every district has its own movement profile. Grounded machines roll
// along a rail, the dragon leaps, and the two illusions change sides.
// A retreat is harmless and fully hittable. Cancelling a windup here
// would discard the signal game, so let any committed attack finish.
static bool breakaway(Enemy *b){
    if(!escape.flight){
        int stage=q.phase?1:0;
        if(ranked()){
            stage=2*q.phase;
            if(escape.crossed&(1u<<stage))++stage;
            if(5*b->hp>(4-stage)*b->cap)return false;
            // Always let the player cash in a new vulnerability before
            // the boss flees, even if the hit itself crossed a notch.
            if(q.open>opening()-13)return false;
        }else if(4*b->hp>(q.phase?1:3)*b->cap)return false;
        unsigned bit=1u<<stage;
        if(escape.crossed&bit)return false;
        if(b->act==TELL||b->act==SWING||(b->act==RECOVER&&b->span==14))return false;
        escape.crossed|=bit;
        int side=direction(P.x,b->x);
        if(R.d==ARCADE_SIGN||R.d==OFFICE||R.d==MIRROR_CORE||mag(P.x-b->x)>158)side=-side;
        if(ranked()&&(stage&1))side=-side;
        int dist=((int[]){212,221,238,185,203,224})[R.d];
        if(P.x+side*dist<52||P.x+side*dist>WORLD-52)side=-side;
        escape.span=((int[]){24,19,21,26,18,22})[R.d];
        escape.loft=((int[]){12,61,4,115,36,83})[R.d];
        if(ranked()&&(stage&1)){
            escape.loft=R.d==LINE?4:92-escape.loft/2;
            dist=R.hard?188:173;
            if(P.x+side*dist<52||P.x+side*dist>WORLD-52)side=-side;
        }
        escape.lift=b->z;
        escape.from=b->x;
        escape.to=clamp(P.x+dist*side,46,WORLD-46);
        q.open=0;q.flight=0;
        b->act=RECOVER;b->time=0;b->span=escape.span+2;
        b->armor=150;b->broken=b->vx=b->vz=b->wall=0;
        cue(SLIP_FX,60000+R.d*4100);
    }
    int t=++escape.flight,n=escape.span;
    b->x=escape.from+(escape.to-escape.from)*t*(2*n-t)/(n*n);
    b->z=escape.lift*(n-t)/n+4*escape.loft*t*(n-t)/(n*n);
    if(P.x!=b->x)b->dir=sign(P.x-b->x);
    if(t>=n){
        escape.flight=0;
        b->act=WALK;b->time=b->reload=0;
        prepare(b,q.phase,q.round+1);
    }
    return true;
}
void duel_tick(Enemy *b){
    if(!encounter(b))return;
    shift_phase(b);
    if(ranked())b->evade=dec(b->evade);
    if(breakaway(b))return;
    q.blip=dec(q.blip);
    if(q.open){
        if(!--q.open)prepare(b,q.phase,q.round+1);
        return;
    }
    // Unassisted guard breaks still reward a powerful combo. A full
    // objective break gives a much longer opening, even at low energy.
    b->broken=min(b->broken,ranked()?19:29);
    if(!b->broken&&b->act==TELL)b->armor=min(150,b->armor+1+(ranked()&&R.hard));
    ++q.age;
    switch(R.d){
    case DOCK:dock(b);break;
    case ARCADE_SIGN:neon(b);break;
    case LINE:train(b);break;
    case BRINE:brine(b);break;
    case OFFICE:q.side=wall_side(b,q.side);break;
    default:break;
    }
}

// Only called during an active contact window. A lamp or box is an
// independent target; hitting one does not spend the hit mask for the boss.
void duel_attack(Enemy *b){
    if(!encounter(b)||R.d>ARCADE_SIGN)return;
    shift_phase(b);
    if(q.open||q.flight||escape.flight)return;
    int m=P.act;
    int reach=(R.fighter==HINA||m==VOLLEY)?300:m==ULT?325:power(m)?138:104;
    int delta=q.x-P.x;
    if(mag(delta)>reach)return;
    if(m!=ULT&&mag(delta)>116&&delta*P.dir<0)return;
    if(R.d==DOCK){
        if(P.z>85&&m!=DIVE&&m!=DESCENT&&m!=ULT)return;
        if(delta*P.dir<0&&mag(delta)>43)return;
        if(locked()&&!power(m)){q.blip=14;return;}
    }else{
        if(q.age<18||!can_return())return;
        int height=P.z+105;
        if(m==RISE||m==AIR||m==DESCENT)height+=32;
        if(!R.favor&&m!=ULT&&(height<q.z||P.z>q.z+22))return;
    }
    q.flight=1;
    ping();
}

// The guard learns one attack family at a time. An entire multi-hit move
// counts once. Switch families to disarm it, or solve the district objective.
// The resistance times out, never protects a broken guard and never reflects
// damage back into the player. Super attacks pass through a learned stance.
static int read_guard(Enemy *b,int move){
    if(!ranked()||g.super||q.open||b->broken)return 0;
    int form=move==ULT?LEARNED_ULT:symbol(move);
    if(g.attackSerial!=b->seenSerial){
        b->seenSerial=g.attackSerial;
        int changed=b->readMove!=form;
        bool response=changed&&b->evade;
        if(changed||g.step>b->commit){
            b->repeats=0;b->evade=0;
        }
        b->readMove=form;
        b->commit=g.step+95;
        if(++b->repeats>=(form==GROUND_BEAT?4:3)-R.hard&&!b->evade){
            b->evade=R.hard?79:64;
            b->repeats=0;
            cue(GUARD_FX,68000);
        }
        if(response){
            b->armor=max(1,b->armor-33);
            g.meter=min(MAX_METER,g.meter+8);
            g.score+=115;ping();
            return 1;
        }
    }
    return b->evade?-1:0;
}

int duel_hit(Enemy *b,int move,int damage){
    if(!encounter(b))return damage;
    shift_phase(b);
    if(escape.flight){
        // A deliberate aerial pursuit or dash strike can catch a retreat.
        // No passive projectile, lingering ultimate or old multi-hit window
        // should bank this bonus for the player.
        bool chase=move==RUSH_HIT||move==AIR||move==DIVE||move==DESCENT||
                   (R.fighter==HINA&&move==VOLLEY&&(P.act==AIR||P.act==DIVE));
        if(!chase||escape.flight<4)return max(1,damage/3);
        escape.flight=0;
        prepare(b,q.phase,q.round+1);
        b->armor=0;b->broken=27;
        g.score+=300;g.meter=min(MAX_METER,g.meter+10);
        ping();
        return damage+damage/4;
    }
    if(!q.open&&R.d==OFFICE){
        q.side=wall_side(b,q.side);
        if((P.x-b->x)*q.side>0||move==RIPOSTE||(!ranked()&&move==COUNTER)){
            if(R.favor&&q.step==0)g.meter=min(MAX_METER,g.meter+12);
            if(++q.step>=(locked()?2:1))expose(b);
            else ping();
        }
    }else if(!q.open&&R.d==MIRROR_CORE){
        bool wildcard=move==ULT&&g.attackSerial!=escape.lastUlt;
        if(wildcard)escape.lastUlt=g.attackSerial;
        if(wildcard||(move!=ULT&&symbol(move)==want(q.step))){
            if(++q.step>=2+q.phase)expose(b);
            else ping();
        }
    }
    // The strongest part of a punish is the first clean contact. Repeated
    // pulses share one opening, rather than each earning a fresh multiplier.
    if(ranked()){
        if(g.super&&move==ULT){
            // A stocked finisher remains powerful anywhere. Reserve it for
            // a proper opening to make the most of its one-off cost.
            return damage*(q.open?95:b->broken?76:64)/100;
        }
        if(q.open){
            // A cut into an aerial or a heavy follow-up is stronger than
            // mashing the same family. A normal ultimate is one long pulse.
            int form=move==ULT?LEARNED_ULT:symbol(move);
            int scale=q.fill==0?115:form!=q.follow?91:move==ULT?37:53;
            q.follow=form;
            q.fill++;
            return max(2,damage*scale/100);
        }
        if(b->broken)return max(2,damage*4/7);
        int response=read_guard(b,move);
        if(response>0)return damage;
        int scale=move==ULT?22:power(move)?38:30;
        // Recoveries reward timing even when the set piece was missed.
        if(b->act==RECOVER)scale+=14;
        if(b->act==TELL){
            // A winding-up boss commits to a side. Passing through the
            // guard is valuable even if the special objective is missed.
            if((P.x-b->x)*b->dir<0)scale+=17;
            else scale=scale*(R.hard?6:7)/10;
        }
        if(response<0)scale=scale/2;
        return max(2,damage*scale/100);
    }
    if(q.open){
        int reward=q.fill++==0?11:move==ULT?6:9;
        return max(1,damage*reward/10);
    }
    if(b->broken)return max(1,damage*2/3);
    return max(1,damage*(move==ULT?4:power(move)?6:5)/10);
}


#ifndef IMPACT_LOGIC_ONLY
static int screen(int x){return x-g.cam+g.sx;}
static void line(int x,int y,int a,int b,int w,Ink c){
    stroke((Point){x,y},(Point){a,b},w,c);
}
static void edge(int x,int y,Ink c){
    if(x>10&&x<470)return;
    int d=x<=10?-1:1,a=d<0?8:471;
    line(a,y,a-11*d,y-9,5,c);line(a,y,a-11*d,y+9,5,c);
}
static void glimmer(int x,int y,int size,Ink c){
    rect(x-size,y-1,size*2+1,3,c);
    rect(x-1,y-size,3,size*2+1,c);
    rect(x-1,y-1,3,3,IVORY);
}
static void relay(int x,int y,int dir){
    Ink c=locked()?GOLD:BLUE;
    if(q.flight){
        for(int j=0;j<5;j++){
            int u=x-dir*(23+6*j),v=y-16+8*j;
            line(u,v,u-dir*(18+(j*7)%21),v,2,j%2?IVORY:c);
        }
    }else{
        rect(x-33,y+26,66,6,BLACK);rect(x-29,y+27,58,2,c);
        for(int j=0;j<3;j++){
            int h=y-42-6*j;
            int off=x+dir*mag(q.age%20-10)/2;
            line(off-6,h,off,h+4,2,c);line(off,h+4,off+6,h,2,c);
        }
    }
    rect(x-24,y-25,48,50,BLACK);
    rect(x-21,y-22,42,44,c);rect(x-18,y-18,36,36,DEEP);
    for(int i=-1;i<=1;i+=2){
        rect(x+i*16-2,y-23,4,46,BLACK);
        rect(x+i*16-1,y-18,2,4,IVORY);
        rect(x+i*16-1,y+14,2,4,IVORY);
    }
    if(locked()&&!q.flight){
        ring(x,y-6,7,3,c);rect(x-10,y-3,21,14,c);
        rect(x-1,y,3,8,BLACK);
    }else{
        slash(x-8,y-15,9,16,7,IVORY);
        slash(x-6,y-2,9,16,8,c);
        rect(x-7,y-3,17,4,c);
    }
    if(!save.still)glimmer(x-17,y-17,4+(q.age/4)%5,c);
    edge(x,y,c);
}
static void lightbox(int x,int y,int dir){
    Ink c=q.flight?GOLD:sign_height()>100?BLUE:PINK;
    bool high=sign_height()>100;
    if(!q.flight&&!can_return())c=GRAY;
    if(!q.flight){
        int mx=screen(q.mark),my=FLOOR-sign_height()+g.sy;
        for(int j=1;j<8;j++){
            int u=x+(mx-x)*j/8,vv=y+(my-y)*j/8;
            rect(u-1,vv-1,3,3,c);
        }
        for(int j=-1;j<=1;j+=2){
            rect(mx+18*j,my-7,2,15,c);
            rect(mx+16*j-3,my-8,7,2,c);rect(mx+16*j-3,my+7,7,2,c);
        }
    }else{
        for(int i=-1;i<=1;i++)line(x-dir*25,y+8*i,x-dir*60,y+12*i,2,c);
    }
    slash(x-33,y-20,61,41,5,BLACK);
    slash(x-30,y-17,55,35,5,c);
    slash(x-27,y-14,49,29,5,BLACK);
    mid(x,y-12,2,IVORY,q.flight?"返":!can_return()?"等":high&&!R.favor?"跳":"击");
    for(int k=-1;k<=1;k+=2)for(int j=-1;j<=1;j+=2)
        rect(x+21*k-1,y+9*j-1,3,3,(q.age/4)%2?c:IVORY);
    if(!save.still)glimmer(x+24,y-14,4+q.age%6,c);
    edge(x,y,c);
}
static void signal(const Enemy *e,int x){
    bool evade=q.goal==SIGNAL_DASH;
    Ink c=evade?RGB(212,130,255):MINT;
    int top=119,u=clamp(x,36,444),n=max(1,e->span);
    // Traverse the sign from the outside in. The lit centre is the window.
    rect(u-37,top-7,74,40,BLACK);
    rect(u-36,top-6,72,2,c);
    for(int j=-1;j<=1;j+=2){
        int at=u+j*26;
        ball(at,top+11,8,DIM);
        ball(at,top+11,6,q.step<=rail_window()?c:RED);
        if(q.grace)glimmer(at,top+11,6,c);
    }
    mid(u,top,2,q.grace?GOLD:IVORY,evade?"闪":"跳");
    rect(u-33,top+26,66,4,DIM);
    if(q.step)rect(u-33,top+26,66*clamp(e->time,0,n)/n,4,c);
}
static void tide(int x,int y){
    int h=32*q.age/filter_level();
    Ink c=q.age+30>filter_level()?RED:BLUE;
    for(int j=0;j<2;j++){
        int water=y+6-h+j*6;
        for(int i=-40+(q.age*(2+j)%40);i<480;i+=40){
            int offset=mag((q.age/3+(i+42)/8)%8-4);
            line(i,water+offset,i+13,water-offset,2,c);
            line(i+13,water-offset,i+35,water+3,1,IVORY);
        }
    }
    int r=filter_width();
    rect(x-r,y+9,2*r,6,BLACK);
    rect(x-r,y+10,2*r,4,MINT);
    for(int j=-1;j<=1;j+=2){
        int u=x+r*j;
        rect(u-2,y-58,4,70,MINT);
        rect(u-1,y-59,2,60,IVORY);
        line(u,y-58,u-8*j,y-66,3,MINT);
    }
    for(int i=0;i<7;i++){
        int t=(q.age+i*13)%80;
        int u=x-r+12+(i*33)%(2*r-18);
        rect(u-1,y-t,2,10,MINT);
    }
    rect(x-26,y-67,52,10,BLACK);
    rect(x-24,y-65,48,6,DEEP);
    rect(x-24,y-65,q.fill*48/(ranked()?32:24),6,MINT);
    edge(x,y-35,MINT);
}
static void flank(int x,int y){
    int d=q.side;
    int target=x+d*85;
    for(int i=-3;i<=3;i++){
        int u=x-d*(93-3*i*i),v=y-74+i*16;
        rect(u-2,v-6,5,12,PINK);
        rect(u-1,v-5,2,8,IVORY);
    }
    int point=target+d*(18-mag(q.age%24-12));
    for(int j=0;j<3;j++){
        for(int i=-1;i<=1;i+=2)
            line(point+d*(j*11+9),y-70+9*i,point+d*j*11,y-70,4,j==0?IVORY:GOLD);
    }
    rect(target-30,y+10,60,7,BLACK);
    rect(target-28,y+11,56,4,GOLD);
    for(int j=0;j<(locked()?2:1);j++){
        int u=target+j*19-(locked()?10:0);
        ball(u,y-107,10,BLACK);
        ball(u,y-107,7,j<q.step?MINT:GOLD);
    }
    edge(target,y-70,GOLD);
}
static const char *const rune[]={"拳","空","重"};
static void mirror(int x){
    int n=2+q.phase;
    int center=clamp(x,74,406);
    int y=121;
    for(int i=0;i<n;i++){
        int u=center+(2*i-n+1)*22;
        Ink c=i<q.step?MINT:i==q.step?GOLD:DIM;
        for(int j=-1;j<=1;j+=2){
            line(u-18,y,u,y+18*j,5,BLACK);
            line(u+18,y,u,y+18*j,5,BLACK);
            line(u-18,y,u,y+18*j,2,c);
            line(u+18,y,u,y+18*j,2,c);
        }
        for(int j=-15;j<=15;j++){
            int w=15-mag(j);
            rect(u-w,y+j,w*2+1,1,i==q.step?c:BLACK);
        }
        mid(u,y-6,1,i==q.step?BLACK:i<q.step?MINT:IVORY,rune[want(i)]);
        if(q.blip&&i+1==q.step)glimmer(u+11,y-11,q.blip/2+4,IVORY);
    }
}
void duel_draw(void){
    const Enemy *e=g.e;
    if(!encounter(e))return;
    int x=screen(e->x),y=FLOOR+g.sy-e->z;
    if(escape.flight){
        int u=screen(escape.to),ground=FLOOR+g.sy;
        int d=direction(escape.from,escape.to);
        Ink c=dye[R.d];
        int r=22+(escape.span-escape.flight);
        // The chevrons mark the landing spot from the very first frame.
        for(int j=-1;j<=1;j+=2){
            line(u+r*j,ground-13,u+16*j,ground,4,GOLD);
            line(u+r*j,ground+13,u+16*j,ground,4,GOLD);
        }
        edge(u,ground-27,GOLD);
        if(!save.still)for(int j=0;j<6;j++){
            int a=x-d*(35+(j*27+g.step*7)%55);
            int z=y-22-16*j;
            line(a,z,a-d*(25+j*6),z+2*j-5,j%2?2:4,j%2?IVORY:c);
        }
        return;
    }
    if(q.open){
        int t=opening()-q.open;
        if(t<19){
            for(int j=-1;j<=1;j+=2){
                for(int i=0;i<5;i++){
                    int u=x+j*(18+t*5),v=y-126+i*25;
                    line(u,v,u+j*(23-t),v+(i-2)*6,3,i%2?BLUE:GOLD);
                }
            }
        }
        return;
    }
    if(ranked()&&e->act==TELL&&!e->broken){
        // Three hinged plates on the armoured side. The rear stays clear.
        int d=e->dir;
        for(int i=-1;i<=1;i++){
            int u=x+d*(90-mag(i)*5),v=y-72+i*21;
            line(u,v-8,u+d*4,v+8,4,BLACK);
            line(u,v-8,u+d*4,v+8,2,e->evade?RED:BLUE);
        }
    }
    int pos=screen(q.x),bottom=FLOOR+g.sy;
    switch(R.d){
    case DOCK:relay(pos,bottom-q.z,direction(q.x,e->x));break;
    case ARCADE_SIGN:lightbox(pos,bottom-q.z,direction(q.x,e->x));break;
    case LINE:if(q.step)signal(e,x-e->dir*66);break;
    case BRINE:tide(pos,bottom);break;
    case OFFICE:flank(x,y);break;
    case MIRROR_CORE:mirror(x);break;
    }
}

static const char *guidance(void){
    if(escape.flight)return "首领换位 · 跳击或闪后接击可拦截";
    if(q.open){
        static const char *const hit[]={"电箱过载","灯牌反弹","紧急制动","净水成功，生命 +10","侧盾破碎","镜纹全亮"};
        return hit[R.d];
    }
    switch(R.d){
    case DOCK:
        if(q.flight)return "电箱滑行中，追上去连击";
        return locked()?"重击解锁电箱，或引铁臂砸箱":"打飞电箱撞向铁臂，或引它砸箱";
    case ARCADE_SIGN:
        if(q.flight)return "反弹命中前靠近，准备追击";
        if(!can_return())return sign_height()>100&&!R.favor?"准备跳起，灯牌变蓝再打":"等灯牌变红，靠近后按击打回";
        return sign_height()>100&&!R.favor?"高牌袭来，跳起打回":"灯牌靠近时，按击打回";
    case LINE:
        if(!q.step)return "看信号灯，绿灯跳起，紫灯闪避";
        if(q.grace)return "保持动作，等列车制动";
        if(q.goal==SIGNAL_DASH)return q.step<=rail_window()?"紫灯亮，立即按闪":"紫灯将亮，准备闪避";
        return q.step<=rail_window()+5?"绿灯亮，现在跳起":"绿灯将亮，准备跳跃";
    case BRINE:
        if(q.age+30>filter_level())return "涨潮了！进入绿区或跳起";
        return q.phase?"跟住移动绿区，落地净水":"站进绿区净水，满潮前跳起";
    case OFFICE:
        if(locked())return q.side>0?(q.step?"右侧再打一击":"绕到右侧打两击"):(q.step?"左侧再打一击":"绕到左侧打两击");
        return q.side>0?"绕到金标右侧出手，击破侧盾":"绕到金标左侧出手，击破侧盾";
    default:
        switch(want(q.step)){
        case GROUND_BEAT:return "镜纹 · 落地后按击";
        case SKY_BEAT:return "镜纹 · 跳起后按击";
        default:return "镜纹 · 用技能或蓄力重击";
        }
    }
}
void duel_hint(void){
    if(!encounter(g.e)||P.ready||g.cinema||showcase)return;
    int marks=ranked()?4:2;
    for(int i=0;i<marks;i++)if(!(escape.crossed&(1u<<i))){
        int x=281+(ranked()?(4-i)*131/5:i?33:98);
        rect(x-1,18,4,12,BLACK);rect(x,18,2,12,GOLD);
    }
    if(ranked()&&!escape.flight&&!q.open&&!g.e[0].broken){
        Enemy *e=g.e;
        const char *const counter[]={"防普攻 · 改用重击","防空击 · 换地面招","防重击 · 换普攻","防爆彩 · 改用空击"};
        if(e->evade){
            slash(343,56,124,24,6,BLACK);
            mid(409,62,1,GOLD,counter[e->readMove]);
            rect(349,78,118*e->evade/(R.hard?79:64),2,RED);
        }else if(e->act==TELL&&R.d!=OFFICE){
            slash(358,56,108,24,6,BLACK);
            mid(415,62,1,BLUE,"正面防御");
        }
    }
    int n=0;
    Ink c=GOLD;
    if(escape.flight)n=350*(escape.span-escape.flight)/escape.span;
    else if(q.open){n=350*q.open/opening();c=MINT;}
    else if(R.d==BRINE){
        n=350*min(q.age,filter_level())/filter_level();
        c=q.age+30>=filter_level()?RED:BLUE;
    }else if(R.d==LINE)c=q.goal==SIGNAL_DASH?RGB(212,130,255):MINT;
    else if(R.d==ARCADE_SIGN&&q.age>=18&&!q.flight){
        n=350*clamp(q.age-17,0,fall_length())/fall_length();c=PINK;
    }
    slash(55,345,363,27,7,BLACK);
    if(n)rect(62,369,n,2,c);
    if(R.favor)text(71,352,1,MINT,"援");
    mid(239,352,1,c,guidance());
    if(q.open)right(407,352,1,IVORY,ranked()&&q.fill?"换招追打":"追击");
}
#endif
