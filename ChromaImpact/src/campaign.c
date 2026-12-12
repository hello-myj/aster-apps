#include "campaign.h"
#include "script.h"
#include "season.h"

// The surface route and the raid share an ending, but change the next two
// encounters, street payout, objective order and the boss' attack pattern.
const char *const city_stops[6][6]={
    {"灰港码头","潮汐闸","七号仓库","离岸渡轮","货舱封条","龙门吊"},
    {"霓虹坡","卷帘巷","拱廊商街","天台舞池","直播间","广告塔"},
    {"环状线","检票闸","末班站台","疾行车厢","转辙桥","返程列车"},
    {"白盐区","结晶池","旧泵房","地下水库","风车堤","潮眼"},
    {"天顶塔","人事处","空中大堂","档案高墙","工牌库","董事会"},
    {"色域回廊","昼夜门","碎镜长廊","月蚀海","旧城倒影","月背"}
};
const char *const branch_names[6][2]={
    {"守住渡口","突入货船"},{"疏散夜市","突袭天台"},{"护送乘客","登上快车"},
    {"修复堤岸","下潜水库"},{"带走证人","截取名单"},{"引回旅人","穿越月蚀"}
};
const char *const dueltips[6]={
    "把电箱打向铁臂。上锁后，用重击开锁。",
    "把下落的灯牌打回去。高处的灯要跳起来打。",
    "看信号倒计时。绿灯跳起，紫灯闪过。",
    "站进绿色净水区破防，满潮时跳离水面。",
    "绕到金标侧进攻。半血后从那侧连打两次。",
    "看镜纹依次使出普攻、空击或重击。爆彩可代替一格。"
};
const Upgrade gear[MODS]={
    {"薄荷汽水","击倒对手时，回复 4 点生命",5},
    {"拆表齿轮","专属技冷却缩短三分之一",4},
    {"绝缘靴","抵消每战前两次环境伤害",3},
    {"弹簧鞋","空中可再跳一次，空击伤害提高",4},
    {"黄铜筹码","下一场起每次清场多得两枚代币",2},
    {"旧急救包","本区一次，从致命一击中恢复 40 生命",6},
    {"街角药膏","现在回复 35 生命并获得 15 能量",2},
    {"热光镜","重击与冲刺攻击额外造成 12 伤害",5},
    {"备份电池","每战开始时额外获得 30 能量",4},
    {"过载线圈","极限闪避重置专属技，反击额外回能",4},
    {"磨损唱针","六连击起，每次命中再加 8 伤害",4},
    {"货舱衬板","受到的伤害减少四分之一",6}
};
static const char *const loot[]={"罐装热汤","过充电容","储物柜","反光贴","夜车票","洗印液","急救糖","汽水机"};
static const char *const tips[]={"热汤  /  生命恢复 24","电容  /  能量增加 42","储物柜  /  获得三枚代币",
    "反光贴  /  下场抵消一次伤害","夜车票  /  下场专属技更快恢复",
    "洗印液  /  生命与能量各增加 15","急救糖  /  生命越低，回复越多","汽水机  /  获得一枚代币与少量生命"};
int stash_x(void){
    const int xs[]={146,376,532,674};
    return xs[(R.seed+R.d+R.leg*3+R.path)%4];
}
static int loot_id(void){return (R.seed+R.d*3+R.leg*5+R.path*2)%8;}
const char *stash_name(void){return loot[loot_id()];}
const char *stash_tip(void){return tips[loot_id()];}
void stash_get(void){
    int k=loot_id();
    int heal=(int[]){24,0,0,0,0,15,12+(120-P.hp)/4,12}[k];
    int power=(int[]){0,42,0,0,0,15,0,0}[k];
    if(k==3||k==4)R.stash=k;
    if(k==2)R.coins+=3;
    if(k==7)R.coins++;
    P.dir=P.x<stash_x()?1:-1;
    P.hp=min(120,P.hp+heal);g.meter=min(MAX_METER,g.meter+power);
    g.score+=190;R.crate=1;g.tag=76;g.notice=1;g.burstTime=20;
    cue(CACHE_FX,56400+k*3300);save_walk();
}
int stock(int j){
    // A shop is stable over retries. Only one visit can buy from the offer.
    int first=(R.seed+R.d*5+R.leg*3+R.path)%MODS;
    int available[3]={QUENCH,-1,-1},n=1;
    for(int a=0;a<MODS&&n<3;a++){
        int k=(first+a*5)%MODS;
        if(k!=QUENCH&&!equipped(k))available[n++]=k;
    }
    return available[(j+1)%3];
}
void play_part(int act){
    R.leg=act;R.room=act==5?2:act?1:0;
    R.freewalk=0;R.where=0;R.crate=0;R.phase=0;
    store();show(ARENA);
}
void buy_item(int j){
    if(j>=0){
        int id=stock(j);
        if(gear[id].price>R.coins){v.toast=970;v.dirty=true;cue(ERROR_TONE,65536);return;}
        R.coins-=gear[id].price;
        if(id==QUENCH){R.hp=min(120,R.hp+35);R.meter=min(MAX_METER,R.meter+15);}
        else R.kit|=1<<id;
    }else R.meter=min(MAX_METER,R.meter+12);
    play_part(R.leg+1);cue(CACHE_FX,67000);
}
void handle_path(int path){
    R.path=path;save.paths|=1u<<(2*R.d+path);
    if(path)R.coins+=3;
    else R.hp=min(120,R.hp+20);
    play_part(1);
}
void checkpoint_scene(int scene){
    R.phase=scene;store();show(scene>=100?CHRONICLE:(Scene)scene);
}
void story_begin(void){
    R.seed=(int)((save.serial*2654435761u+R.d*17u+R.fighter)%9923u);
    R.coins=2;
    save.active=1;
    checkpoint_scene(100);
}
void story_advance(bool skip){
    int id=R.phase-100;
    if(!skip&&v.frame+1<scene_pages(id)){v.frame++;v.dirty=true;v.age=0;cue(TALK_FX,59300+3600*(v.frame%4));return;}
    if(id==0)play_part(0);
    else if(id==1)checkpoint_scene(FORK);
    else if(id==2)checkpoint_scene(SHOP);
    else if(id==3)play_part(5);
    else if(id==4){
        R.phase=0;save.active=0;store();
        if(challenge_open(R.d))challenge_opening(R.d,VICTORY);
        else show(VICTORY);
        cue(WIN,65536);
    }
    else {R.phase=0;save.active=0;store();show(ENDING);}
}
