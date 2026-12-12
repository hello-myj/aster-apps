// Streets stay playable when the fighting stops. The same avatar and contact
// state span the victory pose, free movement, residents, and the next exit.
#include "ink.h"
#include "beat.h"
#include "campaign.h"

const char *const places[6][4]={
    {"灰港码头","七号仓库","龙门吊","沿海步道"},
    {"霓虹坡","拱廊商店街","广告塔","老鞋街"},
    {"环状线","末班站台","返程列车","高架栈道"},
    {"白盐区","旧泵房","潮眼","风车堤岸"},
    {"天顶塔","空中大堂","董事会","天桥花园"},
    {"色域回廊","碎镜长廊","月背","星屑栈道"}
};
const char *const residents[6]={"老梁","小满","唐站长","阿焰","小禾","白夜"};
const char *const treasures[6]={"蓝纸船","红球鞋","站台灯","发条钥匙","纸飞机","第二个月"};
const char *const tracks_zh[MUSIC_COUNT]={
    "零点霓虹","调色间","灰港夜雨","鞋街未眠","末班环线","盐雾","天顶塔","回收令","晨星",
    "沿街的风","深夜修理铺","追光疾走","失控色域","黎明来信","旧物回声",
    "红鞋打个节拍","末班车不回头","白纸黑字","天亮以前的蓝",
    "吊钩落潮","霓虹过曝","零号快线","盐蚀浪涌","无色判决","碎镜重燃","月背回廊","死频突围"
};
#include "quests.h"
static const char *const home[6]={"乘船","换街","上车","登堤","上楼","回家"};
int gate_x(void){return R.room==ROAD?1386:810;}
const char *destination(void){
    if(R.room==ROAD)return "选路线";
    if(R.room==0)return places[R.d][ROAD];
    if(R.room==2)return home[R.d];
    if(R.leg==1||R.leg==2)return "夜摊";
    return R.leg==4?"找搭档":city_stops[R.d][R.leg+1];
}
static int local(void){
    if(R.room==1&&R.leg==2&&!R.rest&&mag(P.x-266)<75)return 7;
    if(mag(P.x-gate_x())<62)return 3;
    if(R.room==ROAD)return quest_local();
    if(R.room!=2&&!R.crate&&mag(P.x-stash_x())<75)return 1;
    return 0;
}
void walk_begin(void){
    int cam=R.room==ROAD?clamp(R.where-178,0,960):clamp(R.where-235,0,384);
    if(R.room!=ROAD&&g.finish)cam=g.cam;
    g=(Fight){.cam=cam,.score=R.score,.total=R.total,.peak=R.best,.perfect=R.perfect,.meter=R.meter};
    P=(Player){.x=clamp(R.where,32,gate_x()+20),.dir=1,.hp=R.hp};
    g.local=local();
    clear_keys();
}
void walk_action(void){
    if(g.local==7){beat_start();return;}
    if(R.room==ROAD){
        if(g.talk||g.local==2){q_converse();g.local=local();return;}
        if(g.local>=4&&g.local<=6){q_begin();return;}
    }
    if(g.local==3&&g.walkAge>12){
        g.gate=1;cue(GATE_FX,61000);clear_keys();return;
    }
    P.act=JAB;P.time=0;P.span=11;P.vx=0;
    if(g.local==1){
        stash_get();
    }else cue(RUSH,76200);
}
static void walk_motion(void){
    int d=((g.buttons>>RIGHT)&1)-(g.buttons&1);
    int from_x=P.x;
    if(d&&P.act!=DASH)P.dir=d;
    if((g.press>>ATTACK&1)&&P.act!=DASH){
        walk_action();
        if(g.gate||g.talk||(R.room==ROAD&&LIVE[0])){P.runDir=P.runDist=0;return;}
    }
    if((g.press>>DODGE&1)&&!P.rushcd){
        P.act=DASH;P.time=0;P.span=12;P.rushcd=R.fighter==SAKU?22:32;
        cue(SLIP_FX,71000);
    }
    if((g.press>>JUMP&1)&&P.jumped<(R.fighter==SAKU?2:1)){
        P.vz=P.jumped?8:14;P.jumped++;cue(RUSH,95400);
    }
    if(P.act==DASH)P.x+=(R.fighter==HINA?-12:12)*P.dir;
    else if(P.act==IDLE||P.time>4)P.x+=d*(R.fighter==SAKU?6:5);
    if(P.act!=IDLE&&++P.time>=P.span){P.act=IDLE;P.time=0;}
    P.x=clamp(P.x,30,gate_x()+21);
    step_animation(from_x);
    if(P.vz||P.z){
        P.z+=P.vz--;
        if(P.z>144){P.z=144;P.vz=0;}
        if(P.z<=0){P.z=P.vz=P.jumped=0;cue(STEP_FX,49700);}
    }
    P.rushcd=dec(P.rushcd);
}
void walk_step(void){
    g.walkAge++;
    g.tag=dec(g.tag);
    if(g.talk){g.press=g.release=0;return;}
    if(g.rhythm){beat_step();return;}
    if(g.gate){
        if(++g.gate>=20)depart();
        return;
    }
    if(R.room==ROAD&&LIVE[0]){
        quest_tick();
        g.local=local();
        return;
    }
    g.local=local();
    walk_motion();
    g.local=local();
    int target=clamp(P.x-190,0,R.room==ROAD?960:384);
    g.cam+=clamp((target-g.cam)/4+sign(target-g.cam),-13,13);
    g.burstTime=dec(g.burstTime);
}

#ifndef IMPACT_LOGIC_ONLY
static void crate(int x,int y,Ink c){
    int id=(R.seed+R.d*3+R.leg*5+R.path*2)%8;
    c=dye[id%6];
    if(id==0||id==5||id==6){
        rect(x-17,y-30,34,30,BLACK);rect(x-13,y-27,26,24,c);
        rect(x-8,y-40,16,13,IVORY);rect(x-14,y-37,28,5,BLACK);
        rect(x-7,y-17,14,4,BLACK);rect(x-2,y-22,4,14,BLACK);
        return;
    }
    if(id==1||id==3||id==4){
        int b=y-27-mag(18-g.step%36)/4;
        ball(x,b,23,BLACK);ring(x,b,20,3,c);
        mid(x,b-13,2,c,id==1?"电":id==3?"盾":"速");return;
    }
    rect(x-26,y-45,52,46,BLACK);rect(x-22,y-41,44,36,c);
    rect(x-21,y-38,42,30,DEEP);
    for(int i=-13;i<=13;i+=13)rect(x+i,y-39,3,30,DIM);
    stroke((Point){x-19,y-37},(Point){x+20,y-10},4,c);
    stroke((Point){x-19,y-10},(Point){x+20,y-37},4,c);
    rect(x-8,y-29,16,12,BLACK);rect(x-4,y-26,8,5,IVORY);
}
void walk_objects(void){
    int y=FLOOR+g.sy,x=gate_x()-g.cam;
    if(R.room==ROAD){
        quest_objects();
    }else if(R.room!=2&&!R.crate){
        int a=stash_x()-g.cam;
        if(a<520){
            crate(a,y,GOLD);
            slash(a-41,y-85,75,22,8,BLACK);
            mid(a,y-80,1,GOLD,stash_name());
        }
    }
    if(R.room==1&&R.leg==2)machine_draw();
    if(x<505){
        int left=clamp(x-53,314,358);
        slash(left,138,105,39,10,BLACK);
        mid(left+57,150,1,BLUE,destination());
        for(int i=0;i<3;i++){
            int a=left+25+i*24;
            for(int j=-8;j<=8;j++)rect(a-mag(j),186+j,5,1,(g.step/7)%3==i?IVORY:GOLD);
        }
    }
}
void walk_hints(void){
    if(g.rhythm){beat_draw();return;}
    if(g.gate){
        int cols=min(480,28*g.gate);
        slash(-76,45,cols,330,76,BLACK);slash(cols-90,45,14,330,76,BLUE);
        if(g.gate>11)mid(165,186,2,GOLD,destination());
        return;
    }
    if(R.room==ROAD){quest_hints();return;}
    const char *tip="向右走，在出口按击进入下一处";
    if(g.local==3)tip="按击进入下一处";
    if(g.local==1)tip="按击领取";
    if(g.local==7)tip="按击挑战节奏街机，赢取 100 能量";
    if(g.tag&&g.notice==3)tip="纪念照已收入相册，生命 +30";
    else if(g.tag&&g.notice==1)tip=stash_tip();
    slash(68,345,334,26,8,BLACK);mid(239,352,1,GOLD,tip);
    if((g.walkAge<70||(g.tag&&g.notice==3))&&P.z<76){
        slash(97,69,271,40,12,BLACK);
        mid(239,77,2,IVORY,g.notice==3&&g.tag?treasures[R.d]:R.room==ROAD?places[R.d][ROAD]:"街道已清空");
    }
    if(g.cam+480<gate_x()){
        slash(388,65,83,35,7,BLACK);
        mid(433,76,1,BLUE,"前进 >>");
    }
}
#endif
