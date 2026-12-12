// Midnight broadcast. Keep all transient trial state here, outside Save.
#include "trials.h"
#include "campaign.h"
#include "season.h"
#include "ports.h"
#ifndef IMPACT_LOGIC_ONLY
#include "ink.h"
#endif

const char *const trial_title[6]={
    "逆潮的拳印","他从天台经过","刀光过站","漂浮的星图","遗失的工号","最后一段合声"
};
const char *const trial_stage[6][3]={
    {"退回发件人","空港回声","燎的双手"},
    {"楼顶邮差","穿灯引路","风的落点"},
    {"换轨密语","迎面来车","紫苑的盲区"},
    {"海水育苗","泄压连锁","双星校准"},
    {"纸上人名","逆向核验","零号签名"},
    {"借影敲门","五段呼号","破晓联播"}
};
const char *const trial_goal[6][3]={
    {"把两箱录音带打进发光的泊位","击回四次飞来的回声","避开燎的砸地，贴身反打"},
    {"起跳收回五封高处的信","用闪避穿过四道灯幕","躲开朔夜的俯冲与折返踢"},
    {"按亮灯次序敲响四座道岔","看信号跳过或闪过三班车","闪过紫苑的连斩，追击收招"},
    {"跳取水珠，送到树苗旁三次","击打冒汽阀门，重击一次泄压","越过比奈的星弹，别让她拉开距离"},
    {"追着纸飞机收回四份档案","从金色标记一侧击破三枚印章","躲开零的连拳和残像突进"},
    {"利用镜中人敲响四个反向目标","按呼号完成五种动作","连续击败五名伙伴的残像"}
};
const char *const trial_intro[6][3]={
    {"停电了，码头的喇叭却在叫燎的名字。丢失的录音带正漂向外海。",
     "箱子里是七年前的拳击课。每敲一下，水面就多送回来一声。",
     "广播里的燎从不松拳。真正的他，还得腾出一双手给大家做饭。"},
    {"朔夜说他跑遍全城，从没丢过一封信。可屋顶上飘的全是他的退件。",
     "退件地址写在灯的背面。趁霓虹交叠的瞬间穿过去，别停在光里。",
     "屋顶上有两个朔夜。一个只认得终点，一个还记得有人等他敲门。"},
    {"紫苑听见了两组报站声。先找到正确的岔道，别让假车把声音带走。",
     "列车在雾里没有轮廓，只剩车头的灯。绿灯起跳，紫灯闪避。",
     "紫苑的倒影先一步出了刀。她摘下眼罩，等你指出那一拍的破绽。"},
    {"水库里浸着比奈的图纸。纸上画的不是星座，是一棵还没发芽的树。",
     "泵房的压力表又在转。顺着白汽找阀门，把积起来的力气送进地下。",
     "比奈的残像只会向天上数星星。你看，真正的她正蹲在树苗边。"},
    {"名单被风吹散了。零认得每个名字，连她以为自己早已忘掉的也认得。",
     "背面还有一层印泥。站到金标那一边，才能把签名从纸上敲出来。",
     "广播念到零号时停住了。眼前那个人，会打出零没有挥出的最后一拳。"},
    {"镜子里的人伸出手，动作正好跟你相反。请她替你敲一敲门。",
     "断电前，五个人各留了一段呼号。让广播听见，你还记得怎样回答。",
     "最后一卷磁带上，五段脚步接在一起。打破残像，别让他们再走一次。"}
};
const char *const trial_outro[6]={
    "燎松开手。掌心里躺着一枚没花掉的船票钱。",
    "朔夜把信塞进你口袋。收件人那一栏写着，明早见。",
    "紫苑听了听车轮声。这回，她听见了回程。",
    "比奈在图纸上添了一片叶子。第一个春天到了。",
    "零把工牌翻过来，在背面写下自己的名字。",
    "广播终于停了。第六个人推开门，说了声早。"
};

enum Contract {
    CARGO, RETURN, DUEL_ONE, MAIL, GATES, DUEL_TWO, ROUTE, CROSSING, DUEL_THREE,
    SEEDS, STEAM, DUEL_FOUR, PAPERS, STAMPS, DUEL_FIVE, REFLECT, CALLS, RELAY
};
// Also exposed as g.captured[2] to the fixed-clock tests.
enum Action { MOVE_TO, HIT_AT, JUMP_AT, DASH_AT, AIR_HIT, POWER_HIT };
enum { CONTACTS=3 };
typedef struct {
    int x,z,vx,vz,side,age,first,live,move,delay,cargo;
    int serial,last,good,miss,display,flash,spawnGlow,beat,visited,animation;
    int rival,rage,recover,blows,arc,attack,hit,flip,hpAt,escape,ice;
} Trial;
static Trial b;
// Separate from the broadcast trials. Only the post-chapter invitation uses
// these attack strings, guarding rules and charge meter.
typedef struct {
    int turn,charge,special,stage,follow,guard,stun,lights,hp;
    int start,dir,wait,bank,previous,life,skill,chain;
} Challenge;
static Challenge challenge;
static bool invitation(void){
    return R.mode==TRIAL&&R.side==1&&R.leg==2&&(unsigned)R.d<4;
}
static const uint8_t team[]={RYO,SAKU,SHION,HINA,REI};
int trial_rival(int d){return (unsigned)d<5?team[d]:-1;}
static bool duel(void){return R.leg==2;}
static int round_id(void){return g.captured[0];}
static int need(void){return g.captured[1];}
static int aim(int a,int z){return a<z?1:-1;}
static void award(int points,int energy){
    g.score+=points;
    g.meter=min(MAX_METER,g.meter+energy);
}
static void effect(int x,int z,int kind,int dir,int size){
    g.fx[g.fxpos++%MAX_FX]=(Fx){x,z,kind,1,size,dir,0};
}
static void place(int x,int action){
    g.seal=clamp(x,45,WORLD-45);
    g.captured[2]=action;
}
static void feedback(bool good){
    if(good){b.good=38;b.miss=0;cue(CACHE_FX,60500+3600*round_id());}
    else if(!b.miss){b.miss=30;cue(GUARD_FX,48000);}
}
static void win(void){
    if(g.finish||!P.hp)return;
    award(500+P.hp*4,0);
    g.stop=max(g.stop,5);
    g.slow=21;g.finish=1;
    set_notice(5,55);
}

typedef struct {uint8_t n,goal,mob[7];} Session;
static const Session roster[6][2]={
    {{4,2,{THUG,DANCER,THUG,TANK}},{4,4,{DJ,THUG,SKATER,THUG}}},
    {{4,5,{SKATER,DANCER,THUG,FROG}},{5,4,{DANCER,SKATER,DJ,THUG,SKATER}}},
    {{5,4,{THUG,SKATER,DANCER,WARDEN,DJ}},{5,3,{SKATER,DJ,FROG,THUG,SKATER}}},
    {{5,3,{FROG,THUG,DJ,FROG,TANK}},{5,3,{TANK,THUG,FROG,MAGE,DANCER}}},
    {{5,4,{MAGE,THUG,WARDEN,SKATER,DANCER}},{6,3,{WARDEN,DJ,THUG,FROG,SKATER,TANK}}},
    {{6,4,{THUG,MAGE,SKATER,FROG,DJ,DANCER}},{7,5,{DANCER,THUG,SKATER,MAGE,THUG,DJ,WARDEN}}}
};
static void add_mob(int slot){
    int n=g.nextFoe++,kind=g.plan[n];
    int hp=(int[]){74,135,94,81,0,74,92,76,128}[kind]+7*R.d+20*R.hard;
    int side=P.x<240?1:P.x>630?-1:(n&1)?-1:1;
    int x=clamp(P.x+side*(146+36*(n%3)),45,819);
    g.e[slot]=(Enemy){.x=x,.dir=-side,.hp=hp,.cap=hp,.kind=kind,.delay=n?28+13*(n%3):0,.reload=22};
}
static void add_rival(int n){
    int actor=team[R.d==5?n:R.d];
    int hp=(R.d==5?296+25*n:505+54*R.d)+R.hard*95;
    if(invitation()){
        hp=((int[]){724,708,766,732})[R.d]+84*R.hard;
        challenge=(Challenge){.previous=-1,.life=hp,.follow=-1};
    }
    int side=aim(P.x,432),x=clamp(P.x+side*186,49,815);
    b.rival=actor;b.rage=0;b.blows=0;b.attack=0;b.flip=0;b.hit=0;
    b.escape=0;b.ice=0;b.hpAt=hp;
    g.e[0]=(Enemy){.x=x,.dir=-side,.hp=hp,.cap=hp,.kind=THUG,.reload=9,.delay=n?16:0};
    b.spawnGlow=42;
    ++g.nextFoe;
    cue(CHIME_FX,56500+4000*actor);
}

static int side(int i){return (i&1)?-1:1;}
static int mirror_point(void){return WORLD-b.x;}
static void new_task(void){
    int i=round_id();
    b.cargo=0;b.age=0;b.live=1;b.flash=0;
    b.side=side(i);b.vx=b.vz=b.z=0;
    if(i>=need()){g.seal=0;b.live=0;return;}
    switch(g.objective){
    case CARGO:
        b.x=i?498:302;
        place(b.x-b.side*62,HIT_AT);
        break;
    case RETURN:
        b.x=clamp(P.x+b.side*245,45,819);
        b.vx=aim(b.x,P.x)*5;b.z=i&1?81:49;b.delay=35;
        place(P.x,HIT_AT);
        break;
    case MAIL:
        b.x=((int[]){552,733,409,152,474})[i];b.z=160;
        place(b.x,JUMP_AT);
        break;
    case GATES:
        b.x=((int[]){193,641,336,729})[i];
        place(b.x,DASH_AT);break;
    case ROUTE:
        b.x=((int[]){180,696,424,180})[i];
        place(b.x,HIT_AT);break;
    case CROSSING:
        b.x=b.side>0?0:WORLD;b.vx=b.side*8;b.delay=37;
        place(P.x,i==1?DASH_AT:JUMP_AT);break;
    case SEEDS:
        b.x=((int[]){220,720,398})[i];b.z=157;
        place(b.x,JUMP_AT);break;
    case STEAM:
        b.x=((int[]){649,169,426})[i];place(b.x,POWER_HIT);break;
    case PAPERS:
        b.x=P.x>440?152:712;b.z=196;b.vx=aim(b.x,P.x)*3;
        place(b.x,MOVE_TO);break;
    case STAMPS:
        b.x=((int[]){556,263,601})[i];place(b.x-67*b.side,HIT_AT);break;
    case REFLECT:
        b.x=((int[]){649,152,478,206})[i];place(mirror_point(),HIT_AT);break;
    case CALLS:
        b.x=((int[]){422,664,228,712,426})[i];
        b.move=((int[]){HIT_AT,JUMP_AT,DASH_AT,AIR_HIT,POWER_HIT})[i];
        place(b.x,b.move);break;
    default:break;
    }
}
void trials_begin(void){
    b=(Trial){.serial=-1,.rival=-1};
    g.objective=3*R.d+R.leg;
    g.captured[0]=g.captured[2]=g.seal=g.kills=g.nextFoe=0;
    if(duel()){
        g.totalFoes=g.captured[1]=R.d==5?5:1;
        g.count=1;add_rival(0);
    }else{
        const Session *plan=&roster[R.d][R.leg];
        g.totalFoes=plan->n;g.captured[1]=plan->goal;
        g.count=R.d>=4?3:2;
        for(int i=0;i<g.totalFoes;i++)g.plan[i]=plan->mob[i];
        for(int i=0;i<g.count;i++)add_mob(i);
        new_task();
    }
}

static void shut_down(int x,int radius){
    for(int i=0;i<g.count;i++){
        Enemy *e=&g.e[i];
        if(e->delay||!e->hp||mag(x-e->x)>radius)continue;
        e->act=STUN;e->time=0;e->span=31;e->vz=7;e->vx=3*aim(x,e->x);e->flash=4;
        e->broken=24;
    }
}
static void success(void){
    ++g.captured[0];
    feedback(true);
    int x=g.objective==REFLECT?mirror_point():b.x;
    effect(x,54,RING,1,2);
    award(240,13);
    if(g.kills<g.totalFoes){
        P.hp=min(120,P.hp+4);
        shut_down(P.x,205);
    }
    new_task();
}
static bool power(void){
    return P.act==HEAVY||P.act==ULT||P.act==COUNTER||P.act==RIPOSTE||P.act==ART||
           P.act==SHIFT||P.act==DESCENT||P.act==DIVE||P.act==RISE;
}
static void pressure(void){
    b.cargo+=power()?3:1;
    cue(CRUSH,53500+7000*b.cargo);
    if(b.cargo>=3)success();
}
void trials_contact(void){
    if(R.mode!=TRIAL||duel()||g.finish||!b.live||b.serial==g.attackSerial)return;
    int radius=P.act==ULT?266:power()?143:109;
    int x=g.objective==REFLECT?mirror_point():b.x;
    if(mag(P.x-x)>radius)return;
    b.serial=g.attackSerial;
    switch(g.objective){
    case CARGO:
        if((b.x-P.x)*b.side< -26){feedback(false);break;}
        b.vx=b.side*(power()?20:13);
        b.vz=power()?10:6;b.flash=14;
        cue(CRUSH,55800);effect(b.x,36,CRIT,b.side,3);
        break;
    case RETURN:
        if(!b.delay&&!b.cargo){
            b.cargo=1;b.vx=b.x>WORLD/2?14:-14;
            award(120,6);cue(SNAP_FX,78200);effect(b.x,b.z,BLOCK,1,3);
        }
        break;
    case ROUTE:case REFLECT:success();break;
    case STEAM:pressure();break;
    case STAMPS:
        if((b.x-P.x)*b.side>=15)success();else feedback(false);
        break;
    case CALLS:
        if(b.move==HIT_AT||(b.move==AIR_HIT&&(P.z>=10||P.act==RISE||P.act==ULT)))success();
        else if(b.move==POWER_HIT)pressure();
        else feedback(false);
        break;
    default:break;
    }
}
static void fail_pulse(int damage){
    if(g.kills<g.totalFoes)hazard_hit(damage,sign(b.vx));
    feedback(false);
    new_task();
}
static void task_tick(void){
    int i=round_id();
    ++b.age;
    if(!b.live)return;
    b.flash=dec(b.flash);
    switch(g.objective){
    case CARGO:
        b.x+=b.vx;b.vx-=sign(b.vx);
        b.z=max(0,b.z+b.vz--);if(!b.z)b.vz=0;
        if(b.flash)shut_down(b.x,52);
        if((b.side>0&&b.x>=714)||(b.side<0&&b.x<=150))success();
        else place(b.x-62*b.side,HIT_AT);
        break;
    case RETURN:
        if(b.delay){--b.delay;return;}
        b.x+=b.vx;
        if(b.cargo){
            if(b.x<35||b.x>829)success();
            else if(b.x%3==0)effect(b.x,b.z,DUST,1,1);
        }else if(mag(b.x-P.x)<21&&mag(b.z-P.z-54)<54)fail_pulse(6);
        else if(b.x<8||b.x>856||b.age>190)new_task();
        else place(P.x,HIT_AT);
        break;
    case MAIL:
        b.z=152+mag((b.age+13*i)%56-28);
        b.x+=b.age%32<16?1:-1;place(b.x,JUMP_AT);
        if(P.z+100>=b.z&&mag(b.x-P.x)<54)success();
        break;
    case GATES:
        b.x+=b.age%48<24?1:-1;place(b.x,DASH_AT);
        if(mag(P.x-b.x)<=65&&P.act==DASH)success();
        break;
    case CROSSING:{
        if(b.delay){--b.delay;break;}
        b.x+=b.vx;
        int dx=(P.x-b.x)*b.side;
        if(dx>=-30&&dx<=38){
            if(i==1?(P.act==DASH||P.act==COUNTER||P.act==RUSH_HIT):P.z>33)success();
            else if(dx< -7)fail_pulse(8);
        }else if(dx< -30)fail_pulse(6);
        break;
    }
    case SEEDS:
        if(!b.cargo&&P.z>=50&&mag(P.x-b.x)<51){
            b.cargo=1;b.x=i==1?158:678;place(b.x,MOVE_TO);cue(CHIME_FX,78400);
        }
        if(b.cargo&&mag(P.x-b.x)<48&&P.z<21)success();
        break;
    case STEAM:
        if(b.age%147==0&&P.z<23&&g.kills<g.totalFoes&&mag(P.x-b.x)>60)hazard_hit(5,b.side);
        break;
    case PAPERS:
        b.x+=b.vx;b.z=max(39,196-b.age*2);
        if(b.x<82||b.x>782)b.vx=-b.vx;
        if(b.z<=43)b.vx=0;
        place(b.x,MOVE_TO);
        if(mag(P.x-b.x)<39&&mag(P.z+59-b.z)<62)success();
        break;
    case CALLS:
        if(mag(P.x-b.x)<74&&((b.move==JUMP_AT&&P.z>37)||(b.move==DASH_AT&&P.act==DASH)))success();
        break;
    default:break;
    }
}


// A rival keeps the original opponent knockback, wall and landing model,
// but uses the corresponding fighter's actions and a second attack phrase.
static int phrase(const Enemy *e,int distance){
    static const uint8_t pattern[CREW_COUNT][2][5]={
        {{HOOK,RAM,HOOK,JUMP_CRASH,RAM},{RAM,FLY,JUMP_CRASH,HOOK,RAM}},
        {{STOMP,RAM,HOOK,STOMP,HOOK},{RAM,STOMP,HOOK,RAM,STOMP}},
        {{LEAP,FLY,SLIDE,LEAP,FLY},{SLIDE,LEAP,FLY,LEAP,SLIDE}},
        {{RAM,HOOK,SWEEP,HOOK,RAM},{SWEEP,RAM,HOOK,RAM,SWEEP}},
        {{PULSE,SLIDE,PULSE,HAIL,PULSE},{HAIL,PULSE,SLIDE,PULSE,HAIL}}
    };
    if(distance>310&&b.rival==SAKU)return LEAP;
    if(distance<92&&b.rival==HINA&&b.rage)return SLIDE;
    if(distance>222&&b.rival==SHION)return SWEEP;
    return pattern[b.rival][b.rage][e->sequence%5];
}
static int reach(int m){
    if(m==HOOK)return 106;
    if(m==STOMP)return 143;
    if(m==FLY)return 160;
    if(m==RAM||m==SLIDE)return 210;
    return 320;
}
static void cast_orb(const Enemy *e,int z,int speed,int rise){
    for(int j=0;j<MAX_BALL;j++)if(!g.orbs[j].ttl){
        g.orbs[j]=(Orb){e->x+e->dir*46,z,e->dir*speed,rise,104,0};
        return;
    }
}
static void tell(Enemy *e,int m){
    e->act=TELL;e->time=0;e->move=m;e->mark=clamp(P.x,42,822);
    int hold=m==HOOK?23:m==SLIDE?28:m==HAIL||m==STOMP?43:m==LEAP?36:32;
    e->span=hold-4*b.rage-2*R.hard;
    e->kind=(m==STOMP||m==RAM||m==LEAP||b.rage)?TANK:THUG;
    e->dir=aim(e->x,P.x);e->sequence++;
    b.hit=0;b.first=e->x;
    cue(RUSH,51000+3000*b.rival);
}
static void launch(Enemy *e){
    int m=e->move;
    e->act=SWING;e->time=0;e->kind=TANK;
    e->span=m==LEAP||m==JUMP_CRASH?28:m==HAIL||m==PULSE?25:m==SWEEP?24:17;
    b.first=e->x;b.hit=0;
    int sfx[]={RUSH,CRUSH,CYCLONE_FX,MOONCUT_FX,STARLIGHT_FX};
    cue(sfx[b.rival],57000+4900*b.rage);
}
static void punish(Enemy *e,int amount){
    if(b.hit)return;
    b.hit=1;
    hazard_hit(amount+R.hard*2,e->dir);
}
static void rival_swing(Enemy *e){
    int t=e->time,m=e->move,d=e->dir;
    if(m==LEAP||m==JUMP_CRASH){
        int u=min(21,t+1);
        e->x=b.first+(e->mark-b.first)*u/21;
        e->z=u*(21-u)*11/10;
        if(t==20){
            effect(e->x,26,RING,1,2);cue(SLAM_FX,62700);
            if(mag(P.x-e->x)<86&&P.z<64)punish(e,14);
        }
    }else if(m==PULSE){
        if(t==0||t==11||t==19){
            cast_orb(e,t==11?85:51,b.rage?8:6,t==0?1:0);
            if(t==11&&b.rage)cast_orb(e,30,7,0);
            e->x-=9*d;
        }
    }else if(m==HAIL){
        if(t==2||t==11||t==18){
            for(int i=0;i<MAX_BALL;i++)if(!g.orbs[i].ttl){
                g.orbs[i]=(Orb){e->mark+(t==2?-132:t==11?0:132),250,0,-9,42,0};break;
            }
        }
    }else if(m==STOMP){
        if(t==3){
            cast_orb(e,20,6,0);
            e->dir=-d;cast_orb(e,20,6,0);e->dir=d;
            effect(e->x,18,SHOCK,d,2);cue(SLAM_FX,50000);
            if(mag(P.x-e->x)<142&&P.z<38)punish(e,17);
        }
    }else if(m==SWEEP){
        if(t==0||t==13)cast_orb(e,t?84:38,9,0);
        if(t<6)e->x+=7*d;
        if(t<12&&mag(P.z-e->z)<72&&(P.x-e->x)*d>=-19&&(P.x-e->x)*d<105)punish(e,11);
    }else{
        int step=m==RAM?14:m==FLY?10:m==SLIDE?15:3;
        if(t<(m==HOOK?5:13))e->x+=d*step;
        if(m==FLY)e->z=t*(17-t)*4/5;
        int delta=(P.x-e->x)*d;
        int high=m==SLIDE?39:m==RAM?86:100;
        if(t<14&&delta>=-20&&delta<=(m==HOOK?95:64)&&P.z<high)punish(e,m==RAM?15:11);
    }
    e->x=clamp(e->x,30,WORLD-30);
    if(++e->time>=e->span){
        e->z=0;e->time=0;e->act=RECOVER;e->kind=THUG;
        e->span=(b.rage&&e->sequence%2?9:29)+(m==STOMP?9:0);
    }
}

// A counter can cut a string short, including the finale. On a whiff the
// opponent is open to any starter and a real juggle. Outside those openings
// they brace against light strings, banking charge from the blocked attacks.
bool trials_guard(Enemy *e,int move,int *value){
    if(!invitation()||e!=g.e||!e->hp)return false;
    Challenge *q=&challenge;
    bool counter=move==COUNTER||move==RIPOSTE||(move==VOLLEY&&P.act==COUNTER);
    bool light=(move>=JAB&&move<=DIVE)||(move==VOLLEY&&P.act<ART&&P.act!=HEAVY);
    bool free=e->act==RECOVER||(e->act==STUN&&(!light||q->lights<2));
    bool early=e->act==TELL&&e->span-e->time>10&&!q->special&&!q->stage;
    bool breakGuard=move==HEAVY||move==DESCENT||
        (move==VOLLEY&&(P.act==HEAVY||P.act==DESCENT||R.fighter==REI));
    if(free||counter||move==ULT||(!b.escape&&breakGuard&&(early||e->act==WALK))){
        if(e->act!=STUN){b.hpAt=e->hp;q->stun=q->lights=0;}
        q->lights=light?q->lights+1:0;
        if(counter)*value+=*value/4;
        if(e->act==RECOVER&&move!=ULT)*value+=*value/(q->special?2:4);
        q->follow=-1;
        q->special=q->stage=q->guard=b.escape=0;
        return false;
    }
    if(!q->guard){
        if(!rival_cast(e))q->charge=min(MAX_METER,q->charge+10);
        cue(GUARD_FX,b.rival==SHION?84400:57500);
    }
    q->guard=12;
    effect(e->x+aim(e->x,P.x)*26,e->z+55,BLOCK,e->dir,2);
    return true;
}

#include "rival_ai.h"

bool trials_enemy(Enemy *e,int idx){
    if(R.mode!=TRIAL||!duel()||idx||!e->hp||e->delay)return false;
    if(g.finish||!P.hp)return true;
    if(invitation())return challenge_enemy(e);
    b.ice=dec(b.ice);e->evade=dec(e->evade);
    if(!b.rage&&e->hp*2<=e->cap){
        b.rage=1;b.spawnGlow=54;
        cue(CHIME_FX,86800);effect(e->x,e->z+55,SHOCK,e->dir,2);
    }
    if(e->act==STUN){
        if((b.hpAt-e->hp<111||b.ice||e->z>30||e->time<3)&&b.hpAt-e->hp<175)return false;
        b.hpAt=e->hp;b.ice=58;b.escape=11;
        b.flip=e->x<178?1:e->x>686?-1:aim(P.x,e->x);
        e->vx=e->vz=e->z=e->broken=e->wall=0;
        e->time=0;e->act=WALK;e->reload=0;
        effect(e->x,40,BLOCK,b.flip,2);cue(SLIP_FX,59200);
    }
    e->flash=dec(e->flash);
    if(b.escape){
        --b.escape;e->kind=TANK;
        e->x=clamp(e->x+b.flip*12,33,831);
        e->dir=aim(e->x,P.x);e->z=b.escape*(11-b.escape);
        if(!b.escape)tell(e,phrase(e,mag(P.x-e->x)));
        return true;
    }
    if(e->act==TELL){
        if(++e->time>=e->span)launch(e);
    }else if(e->act==SWING)rival_swing(e);
    else if(e->act==RECOVER){
        if(b.rival==HINA&&e->time<10)e->x=clamp(e->x-4*e->dir,34,830);
        if(++e->time>=e->span){e->act=WALK;e->time=0;e->reload=4;}
    }else{
        int dist=mag(P.x-e->x),m=phrase(e,dist);
        e->dir=aim(e->x,P.x);e->reload=dec(e->reload);
        if(dist>reach(m)-18)e->x+=e->dir*(b.rival==RYO?3:5);
        else if(dist<52)e->x-=e->dir*2;
        e->x=clamp(e->x,34,WORLD-34);
        if(!e->reload&&dist<=reach(m))tell(e,m);
    }
    return true;
}
void trials_tick(void){
    if(R.mode!=TRIAL||!P.hp||g.finish)return;
    b.miss=dec(b.miss);b.good=dec(b.good);b.spawnGlow=dec(b.spawnGlow);
    if(duel()){
        Enemy *e=&g.e[0];
        if(!e->hp){
            g.captured[0]=g.kills;
            if(g.kills>=g.totalFoes){win();return;}
            if(e->time>=e->span){
                for(int i=0;i<MAX_BALL;i++)g.orbs[i].ttl=0;
                for(int i=0;i<10;i++)g.rays[i].time=0;
                P.hp=min(120,P.hp+26);P.hitmask=0;
                award(300,28);add_rival(g.kills);
            }
        }
        return;
    }
    for(int i=0;i<g.count;i++){
        Enemy *e=&g.e[i];
        if(!e->hp&&e->act==DEAD&&e->time>=e->span&&g.nextFoe<g.totalFoes)add_mob(i);
    }
    task_tick();
    if(g.kills>=g.totalFoes&&round_id()>=need())win();
}

#ifndef IMPACT_LOGIC_ONLY
#include "blade.h"
static const int bases[]={0,38,54,92,108};
static const Ink rival_ink[]={BLUE,PINK,RGB(255,129,30),RGB(197,144,255),GOLD};
static const char *const key_name[]={"靠近","击","跳","闪","跳起击","重击"};
static int sx(int x){return x-g.cam+g.sx;}
static int floor_y(void){return FLOOR+g.sy;}
static void line(int x,int y,int u,int v,int fill,Ink c){
    stroke((Point){x,y},(Point){u,v},fill,c);
}
static void tab(int x,int y,const char *label,Ink c,int w){
    slash(x-w/2-3,y,w,24,7,BLACK);mid(x,y+6,1,c,label);
}
static void arrow(int x,int y,int d,Ink c){
    for(int i=-9;i<=9;i++)rect(x+(9-mag(i))*d,y+i,4,1,c);
}
static void ripple(int x,int y,Ink c){
    ring(x,y,22+(g.step/3)%25,2,c);
    ring(x,y,22,2,IVORY);
}

#include "rival_fx.h"
static int enemy_pose(const Enemy *e){
    int t=e->time;
    if(e->act==STUN||e->act==DEAD)return 11;
    if(b.escape)return 10;
    if(invitation()){
        int left=e->span-t;
        if(e->act==WALK)return e->reload?1:2+(g.step/4)%2;
        if(e->act==RECOVER)return t<4?15:t<10?1:0;
        if(e->act==TELL){
            if(e->move==LEAP&&e->z)return left>7?12:14;
            if(e->move==HAIL)return t<6?4:t<11?5:7;
            if(e->move==PULSE)return left<7?4:1;
            if(e->move==SLIDE)return left<9?10:15;
            if(e->move==FLY)return left<9?12:15;
            if(t<5)return challenge.stage?15:1;
            if(left<6&&(e->move==RAM||e->move==TRAIN_RUSH))return 10;
            return 8;
        }
        if(e->act==SWING&&e->move==HOOK)return t<4?4:t<8?5:1;
        if(e->act==SWING&&e->move==FLY)return t<3?12:t<11?13:14;
        if(e->act==SWING&&e->move==PULSE)return t<=8?4:5;
        if(e->act==SWING&&e->move==LEAP)return 15;
        if(e->act==SWING&&e->move==TRAIN_RUSH)return t<4?10:t<13?9:6;
        if(e->act==SWING&&e->move==SWEEP&&b.rival==HINA)return 9;
    }
    if(e->act==WALK)return e->reload?0:2+(g.step/5)%2;
    if(e->act==RECOVER)return t<7?15:1;
    if(e->act==TELL)return e->move==PULSE?1:8;
    switch(e->move){
    case STOMP:return t<4?8:15;
    case HAIL:return 7;
    case PULSE:return t%12<6?4:5;
    case LEAP:case JUMP_CRASH:return t<11?12:t<21?14:15;
    case RAM:return t<4?10:t<13?9:1;
    case FLY:return 13;
    case SLIDE:return t<10?10:6;
    default:return t<6?4:t<11?5:6;
    }
}
bool trials_sprite(const Enemy *e,int x,int y){
    if(R.mode!=TRIAL||!duel()||b.rival<0)return false;
    if(e->delay||(!e->hp&&e->time>=e->span))return true;
    if(!g.super&&rival_cast(e)){
        rival_power_actor(e,x,y);
        return true;
    }
    int id=bases[b.rival]+enemy_pose(e),d=e->dir;
    Ink c=rival_ink[b.rival];
    if(b.rival==SHION&&e->act==SWING){
        int move=e->move==HOOK?JAB:e->move==SWEEP?KICK:SHIFT;
        if(invitation()&&e->move==LEAP)move=DIVE;
        if(invitation()&&e->move==HOOK&&challenge.stage)move=CROSS;
        Edge frame=blade_frame(move,e->time);
        if(frame.id){id=frame.id;x+=frame.dx*d;y-=frame.dz;}
    }
    if(e->act==SWING||b.escape){
        int shift=b.escape?b.flip:d;
        if(b.rival!=HINA)sprite(id,x-shift*24,y,shift,DIM);
        sprite(id,x-shift*11,y,shift,c);
        for(int i=0;i<6;i++){
            int x0=x-shift*(19+(i*43+g.step*12)%61);
            rect(x0-(shift>0?24:0),y-26-10*i,24,2,i%2?c:IVORY);
        }
    }
    if(invitation()){
        // The recruit is present in the arena, without the recording's
        // scan lines. The second phase gets an outline in the actor's ink.
        if(b.rage)sprite(id,x-d*3,y+2,d,c);
        sprite(id,x,y,d,e->flash>2?IVORY:e->flash?c:0);
        if(challenge.guard){
            int u=x+aim(e->x,P.x)*32;
            line(u-9,y-86,u+6,y-58,4,BLUE);line(u+6,y-58,u-9,y-30,4,IVORY);
        }
        if(e->act==TELL&&e->move!=LEAP){
            int left=e->span-e->time;
            ring(x+28*d,y-71,10+min(left,20),2,left<=8?IVORY:c);
        }
        return true;
    }
    // Two offset ink plates plus a scanner streak distinguish the broadcast
    // from the real player even in a mirror match.
    sprite(id,x-3,y+1,d,c);
    sprite(id,x,y,d,e->flash>2?IVORY:e->flash?c:0);
    int scan=y-19-(g.step*3)%94;
    for(int i=0;i<4;i++)rect(x-32+19*i,scan,11,1,c);
    if(e->act==TELL){
        int left=e->span-e->time;
        ring(x+28*d,y-71,10+min(left,20),2,left<=8?IVORY:c);
    }
    return true;
}

static void reel_crate(int x,int y){
    int dock=sx(b.side==1?747:117);
    rect(dock-48,y-4,96,10,BLACK);
    for(int i=0;i<6;i++)slash(dock-45+i*15,y-2,8,6,4,MINT);
    rect(dock-36,y-44,4,44,MINT);rect(dock+34,y-44,4,44,MINT);
    tab(dock,y-79,"泊位",MINT,67);
    int z=y-b.z;
    rect(x-32,z-51,64,51,BLACK);
    rect(x-28,z-47,56,42,b.flash?IVORY:RGB(100,60,105));
    for(int j=0;j<5;j++)rect(x-23+j*10,z-44,4,35,DEEP);
    rect(x-23,z-36,46,20,BLACK);
    for(int j=-1;j<=1;j++)arrow(x+b.side*(j*12-5),z-26,b.side,GOLD);
    rect(sx(g.seal)-25,y-2,50,6,GOLD);
    if(b.flash)ring(x,z-29,48-b.flash,3,GOLD);
}
static void pulse(int x,int y){
    int z=y-b.z;
    Ink c=b.cargo?GOLD:BLUE;
    for(int i=0;i<4;i++){
        int side=-sign(b.vx);
        ball(x+(i+1)*11*side,z,9-2*i,i==0?c:DIM);
    }
    ball(x,z,19,BLACK);ball(x,z,15,c);ball(x,z,9,IVORY);
    ring(x,z,b.delay?22+b.delay:22,2,c);
    if(!b.cargo)tab(x,z-57,"击回",BLUE,62);
}
static void envelope(int x,int y,bool plane){
    Ink c=plane?GOLD:PINK;
    if(plane){
        for(int j=0;j<24;j++)rect(x-23+j,y-14+j,48-j*2,1,IVORY);
        line(x-22,y-13,x,y+1,3,c);line(x,y+1,x+23,y-13,3,c);
    }else{
        rect(x-23,y-15,46,30,BLACK);
        rect(x-20,y-12,40,24,IVORY);
        for(int i=-1;i<=1;i+=2)line(x,y+3,x+i*20,y-12,3,PINK);
        ball(x,y+3,5,RED);
    }
    ring(x,y,27+mag(g.step%28-14)/3,2,c);
}
static void light_gate(int x,int y){
    for(int i=-1;i<=1;i+=2){
        rect(x+i*33-3,y-137,7,139,BLACK);
        rect(x+i*33-1,y-134,3,132,PINK);
    }
    for(int i=0;i<12;i++){
        int yy=y-8-((i*11+g.step*2)%126);
        rect(x-31,yy,62,1,i%3==0?IVORY:PINK);
    }
    tab(x,y-162,"闪穿",GOLD,74);
}
static void signals(int y){
    for(int j=0;j<3;j++){
        int pos=((int[]){180,424,696})[j],x=sx(pos);
        Ink c=pos==b.x?MINT:DIM;
        rect(x-6,y-114,12,115,BLACK);
        rect(x-3,y-114,4,111,GRAY);
        rect(x-21,y-118,42,85,BLACK);
        for(int i=0;i<3;i++)ball(x,y-50-25*i,10,i==1?c:DEEP);
        if(pos==b.x){ripple(x,y-75,c);tab(x,y-173,"击绿灯",c,78);}
    }
}
static void train(int x,int y){
    bool jump=g.captured[2]==JUMP_AT;
    Ink c=jump?MINT:RGB(196,129,255);
    int d=b.side;
    for(int i=0;i<480;i+=28)rect(i,y,18,3,c);
    for(int i=0;i<3;i++)arrow(d>0?18+i*18:456-i*18,y-56,d,c);
    int seconds=b.delay+max(0,(P.x-b.x)*d/8);
    if(seconds<52){
        int u=clamp(sx(P.x),73,407);
        tab(u,y-163,jump?"绿灯  /  跳":"紫灯  /  闪",c,105);
        rect(u-49,y-138,seconds*98/52,4,c);
    }
    if(x<-64||x>544)return;
    rect(x-61,y-69,122,69,BLACK);
    rect(x-58,y-66,116,54,DIM);
    rect(x-59,y-25,117,8,c);
    for(int i=0;i<3;i++)rect(x-52+i*37,y-60,33,26,DEEP);
    ball(x+46*d,y-25,9,IVORY);
    for(int i=0;i<6;i++){
        int k=x-d*68;
        line(k,y-52+i*8,k-d*(23+3*i),y-52+i*8,2,c);
    }
}
static void nursery(int x,int y){
    int planter=sx(round_id()==1?158:678);
    rect(planter-31,y-37,62,36,BLACK);
    rect(planter-26,y-30,52,26,DIM);
    rect(planter-33,y-36,66,7,GOLD);
    rect(planter-3,y-65,6,29,MINT);
    for(int d=-1;d<=1;d+=2)for(int j=0;j<13;j++)
        rect(planter+j*d-5,y-61-j,4+j,2,MINT);
    if(b.cargo){
        tab(planter,y-112,"浇水",GOLD,70);
        ball(sx(P.x),y-P.z-131,8,BLUE);
    }else{
        int z=y-b.z;
        ball(x,z,17,BLUE);ring(x,z,24,2,IVORY);
        for(int j=0;j<28;j++)rect(x-j/2,z-30+j,1+j,1,BLUE);
        ball(x-5,z-5,5,IVORY);
    }
}
static void valve(int x,int y){
    int z=y-65;
    rect(x-28,z,56,65,BLACK);
    rect(x-22,z,44,63,DIM);
    ball(x,z,31,BLACK);ring(x,z,27,4,GOLD);
    for(int i=0;i<4;i++)rect(x-13+i*8,z-76-(g.step+i*8)%26,3,25,GRAY);
    for(int i=0;i<3;i++)rect(x-23+i*16,z-3,12,7,b.cargo>i?MINT:IVORY);
    if(b.age%147>99){
        int dy=b.age%147-99;
        for(int i=0;i<480;i+=16)rect(i,y-3-dy/2,11,3,RED);
    }
}
static void emblem(int x,int y,Ink color,const char *symbol){
    ball(x,y,32,BLACK);ring(x,y,29,3,color);
    mid(x,y-12,2,IVORY,symbol);
}
static void stamps(int x,int y){
    emblem(x,y-74,RED,"印");
    int leg=sx(g.seal);
    rect(leg-32,y-4,64,8,BLACK);
    rect(leg-29,y-2,58,5,GOLD);
    for(int i=-1;i<2;i++)arrow(leg+i*16,y-39,b.side,GOLD);
}

// The shared arena warning draws the red range, the locked landing marks
// and the last-eight-tick flash. Add only the information specific to the
// duel, including the actual reach of the low beam and all three columns.
static void invitation_draw(const Enemy *e,int y){
    int x=sx(e->x),d=e->dir,m=e->move,t=e->time;
    Ink c=rival_ink[b.rival];
    if(rival_cast(e)){
        rival_power_fx(e,y);
        return;
    }
    if(e->act==TELL){
        int left=e->span-t;
        Ink signal=left<=8?IVORY:challenge.special?GOLD:c;
        if(challenge.special){
            for(int j=0;j<5;j++){
                int z=(g.step*6+j*26)%130;
                rect(x-d*(38+5*(j&1))-12,y-z,22,2,signal);
            }
            int i=b.rival==RYO?(m==STOMP?0:m==LEAP?2:1):
                b.rival==SAKU?(m==FLY?0:m==SLIDE?1:2):
                b.rival==SHION?(m==LEAP?2:1):(m==HAIL?2:m==PULSE?0:1);
            const char *label=b.rival==SHION&&m==SWEEP?"弦月斩":
                b.rival==HINA&&m==SWEEP?"贴地光束":specials[b.rival][i];
            if(!challenge.stage)tab(clamp(x,64,416),y-203,label,signal,84);
        }
        if(m==HAIL){
            for(int j=-1;j<=1;j++){
                int cx=sx(e->mark+j*132),cy=y-207+3*t;
                line(cx-11,cy,cx,cy+11,4,signal);line(cx+11,cy,cx,cy+11,4,signal);
            }
        }else if(m==SWEEP||m==PULSE){
            int r=m==PULSE?88:40;
            for(int i=0;i<320;i+=20)rect(x+d*i-6,y-r+(m==PULSE?i/4:0),12,2,signal);
            int a=clamp(t*9,32,309);
            arrow(x+d*a,y-r+(m==PULSE?a/4:0),d,signal);
        }else if(m==TRAIN_RUSH){
            for(int i=0;i<3;i++)arrow(x+(62+i*29+t*4)*d,y-57,d,signal);
        }
    }else if(e->act==SWING){
        if(m==HAIL){
            for(int i=-1;i<=1;i++){
                int u=sx(e->mark+i*132),w=t<6?31:7*(10-t);
                for(int j=-1;j<=1;j+=2)rect(u+j*w-2,91,4,y-88,c);
                rect(u-w/2,91,w,y-90,t<6?IVORY:c);
                ring(u,y-8,15+3*t,3,c);
            }
        }else if(m==SWEEP){
            int a=d>0?x:x-320,h=t<8?19:7;
            rect(a,y-21-h,320,2*h,c);rect(a,y-24,320,7,IVORY);
            for(int k=0;k<5;k++)slash(a+((t*19+k*67)%300),y-34,13,22,d*7,BLACK);
        }else if(m==TRAIN_RUSH){
            int tx=x+86*d;
            for(int j=-2;j<=2;j++)line(x-83*d,y-59+20*j,tx,y-60+j*8,4,c);
            ring(tx,y-60,29,4,c);ring(tx,y-60,21,3,IVORY);
        }else if(m==LEAP||m==STOMP){
            int r=m==LEAP?72:144;
            for(int i=-r;i<=r;i+=18){
                int h=max(3,26+mag(i%35)-4*t);
                slash(x+i-4,y-h,8,h,sign(i)*8,c);
            }
            rect(x-r,y,2*r,5,IVORY);
        }else if(b.rival==SHION){
            line(sx(b.first)-d*18,y-20,x+d*79,y-82,6,c);
            line(sx(b.first)-d*18,y-27,x+d*79,y-83,2,IVORY);
        }
    }
}

static void invitation_bars(const Enemy *e){
    Ink c=rival_ink[b.rival];
    Challenge *q=&challenge;
    bool paid=rival_cast(e);
    Ink power=q->special==RIVAL_LIMIT?GOLD:PINK;
    char value[12];
    slash(305,54,157,25,7,BLACK);
    slash(305,54,6,25,7,paid?power:c);
    if(paid){
        text(320,60,1,power,q->special==RIVAL_LIMIT?"极":"爆彩");
        right(454,60,1,IVORY,q->special==RIVAL_LIMIT?finisher[b.rival]:specials[b.rival][3]);
    }else{
        text(320,60,1,c,fighterName[b.rival]);
        aster_snprintf(value,sizeof value,"%03d",q->charge);
        right(454,60,1,q->charge==MAX_METER?GOLD:IVORY,value);
    }
    rect(302,79,162,25,BLACK);rect(305,84,156,7,DIM);
    rect(305,84,156*e->hp/e->cap,7,c);
    for(int i=0;i<3;i++){
        int u=305+53*i;
        rect(u,95,50,6,DIM);
        rect(u,95,clamp(q->charge-100*i,0,100)/2,6,q->charge==MAX_METER?GOLD:i?PINK:BLUE);
    }
}
static void invitation_label(const Enemy *e){
    Challenge *q=&challenge;
    invitation_bars(e);
    if(P.ready||g.cinema)return;
    const char *hint="白光时闪避，接击反打";
    Ink ink=IVORY;
    if(rival_cast(e)){
        hint=((const char*[]){"白光时迎面闪，绕到背后反打","离开风眼，落地后反击",
            "离开刀痕，收刀后才会命中","站进两道光柱之间"})[R.d];
        if(q->special==RIVAL_BURST){
            if(b.rival==HINA)hint=R.fighter==REI?"回音拳反弹，或迎着星弹闪":"迎着星弹闪，近身再反击";
            if(b.rival==SHION)hint="撤出交叉刀痕，再反击";
            if(b.rival==SAKU)hint="闪出连踢范围，落地后追击";
        }
        ink=q->special==RIVAL_LIMIT?GOLD:IVORY;
    }else if(e->act==TELL||e->act==SWING){
        int m=e->move;
        if(m==LEAP)hint="离开落点，落地后追击";
        else if(m==HAIL)hint="星落三线，站进空隙";
        else if(m==SWEEP||m==SLIDE||m==STOMP)hint="低位攻击，起跳避开";
        else if(m==PULSE)hint=R.fighter==REI?"专属技反弹，或跳过双星":"跳过两颗星弹";
        else if(m==TRAIN_RUSH)hint="白光闪过重拳，留心追击";
        else if(q->follow>=0)hint="闪过突进，留心折返";
        else hint="白光时闪到身后，按击反打";
        if(q->special)ink=GOLD;
    }else if(e->act==RECOVER){
        hint="破绽  /  靠近用专属技或重击";ink=MINT;
    }else if(e->act==STUN){
        hint="两击后换专属技，别连续轻击";ink=MINT;
    }else if(q->charge==MAX_METER){
        hint="对手能量已满，注意极技";ink=GOLD;
    }
    if(q->guard&&!rival_cast(e)){hint="连打被挡，等白光闪避反击";ink=BLUE;}
    slash(5,345,458,27,9,BLACK);slash(5,345,74,27,9,q->special?PINK:GOLD);
    const char *tag=e->act==RECOVER?"反击":q->stage?"追击":q->special==RIVAL_LIMIT?"极":
        q->special==RIVAL_BURST?"爆彩":q->special?"专属技":b.rage?"二段":"一段";
    mid(47,353,1,BLACK,tag);
    mid(269,353,1,ink,hint);
}

void trials_draw(void){
    if(R.mode!=TRIAL||g.finish)return;
    int x=sx(b.x),y=floor_y();
    if(duel()){
        if(b.spawnGlow){
            int u=sx(g.e[0].x);
            for(int i=0;i<7;i++)rect(u-49+16*i,y-(b.spawnGlow*5+i*17)%166,3,20,rival_ink[b.rival]);
        }
        if(invitation()){
            invitation_draw(g.e,y);
        }
        return;
    }
    if(!b.live)return;
    switch(g.objective){
    case CARGO:reel_crate(x,y);break;
    case RETURN:pulse(x,y);break;
    case MAIL:envelope(x,y-b.z,false);break;
    case GATES:light_gate(x,y);break;
    case ROUTE:signals(y);break;
    case CROSSING:train(x,y);break;
    case SEEDS:nursery(x,y);break;
    case STEAM:valve(x,y);break;
    case PAPERS:envelope(x,y-b.z,true);break;
    case STAMPS:stamps(x,y);break;
    case REFLECT:{
        int xx=sx(WORLD-P.x);
        sprite(hero_sprite(P.act>=JAB&&P.act<=RISE?3+P.act:0),xx,y-P.z,-P.dir,RGB(164,100,209));
        if(sx(432)>0&&sx(432)<480)for(int i=54;i<y;i+=9)rect(sx(432)-1,i,3,6,GRAY);
        emblem(x,y-76,BLUE,"镜");
        rect(sx(g.seal)-38,y-3,76,6,GOLD);
        break;
    }
    case CALLS:
        emblem(x,y-105,GOLD,key_name[b.move]);
        rect(x-46,y-4,92,6,GOLD);
        break;
    default:break;
    }
}

void trials_label(void){
    if(R.mode!=TRIAL||g.finish)return;
    if(invitation()){invitation_label(g.e);return;}
    char progress[32];
    aster_snprintf(progress,sizeof progress,"%d / %d",round_id(),need());
    slash(5,345,458,27,9,BLACK);slash(5,345,74,27,9,GOLD);
    mid(47,353,1,BLACK,progress);
    if(duel()){
        const Enemy *e=&g.e[0];
        Ink c=rival_ink[b.rival];
        tab(383,60,fighterName[b.rival],c,113);
        rect(301,88,164,10,BLACK);rect(304,91,max(0,158*e->hp/e->cap),4,c);
        const char *line=e->evade?"残像防住了连打，换重击或专属技":b.rage?"强音段  /  躲过第一招，留心追击":"残像  /  白色叹号出现时按闪";
        if(e->act==RECOVER)line="收招空隙  /  立刻反击";
        else if(!e->hp)line="下一位接入  /  生命 +26";
        else if(e->act==TELL){
            if(e->move==STOMP||e->move==SLIDE)line="低位攻击  /  起跳";
            if(e->move==HAIL||e->move==LEAP||e->move==JUMP_CRASH)line="离开地面红标";
            if(e->move==RAM||e->move==FLY)line="突进  /  闪到身后";
            if(e->move==PULSE||e->move==SWEEP)line="闪过第一波，向前压制";
        }
        mid(262,353,1,IVORY,line);return;
    }
    const char *goal=trial_goal[R.d][R.leg];
    if(!b.live)goal="信号已恢复，击倒余下守卫";
    else if(g.objective==CARGO)goal=b.side>0?"站到金标，向右打进绿泊位":"站到金标，向左打进绿泊位";
    else if(g.objective==SEEDS)goal=b.cargo?"走到树苗旁浇水":"跳起来接住水珠";
    else if(g.objective==REFLECT)goal="站到金标上出拳，让倒影击中镜子";
    else if(g.objective==CALLS)goal=((const char*[]){"","按击回应","按跳回应","按闪回应","跳起后按击","重击或连打三次"})[b.move];
    else if(g.objective==CROSSING)goal=g.captured[2]==JUMP_AT?"绿灯  /  列车靠近时起跳":"紫灯  /  列车靠近时闪避";
    else if(g.objective==RETURN)goal=b.cargo?"回声正在折返":"光球靠近时按击，送回发射塔";
    if(b.miss)goal="信号偏离  /  重新对准";
    mid(244,353,1,b.miss?RED:IVORY,goal);
    aster_snprintf(progress,sizeof progress,"%d KO",g.kills);right(447,353,1,BLUE,progress);
    if(b.live&&g.seal&&mag(g.seal-P.x)>58){
        int d=aim(P.x,g.seal);
        for(int i=0;i<2;i++)arrow(d>0?437+16*i:35-16*i,204,d,GOLD);
    }
}
#endif
