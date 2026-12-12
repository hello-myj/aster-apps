#include "season.h"
#include "ink.h"
#include "campaign.h"

static const int pose[]={0,38,54,92,112};
static const Ink color[]={BLUE,PINK,RGB(255,154,32),RGB(199,155,255),GOLD};
static const char *const line[]={
    "码头的事谢了。现在，接我一拳试试。",
    "信都送完了。来，追上我再谈搭档。",
    "我只出一刀。看清了，再说同行的事。",
    "我数三下。你可别只顾着看天。"
};
static const char *const hint[]={
    "重拳蓄满前用重击打断，砸地时起跳",
    "第一脚闪过去，别在回程路线上停下",
    "压低身子时准备闪，留神回身的第二刀",
    "离开落星标记，看到贴地光束就跳起"
};
static void bar(const char *label,const char *tag,Ink c){
    rect(0,0,480,54,BLACK);
    slash(-9,0,74,52,10,c);text(16,14,2,BLACK,"<<");
    text(86,14,2,IVORY,label);right(462,20,1,c,tag);
    rect(0,51,480,3,c);
}
static void cutout(int id,int x,int y,int d){
    sprite(pose[id],x-5*d,y+2,d,BLACK);
    sprite(pose[id],x-3*d,y,d,color[id]);
    sprite(pose[id],x,y,d,0);
}
void challenge_screen(void){
    int district=v.trial,id=district+1;
    int hero=recruited(save.choice)?save.choice:REI;
    Ink c=color[id];char textline[100];
    page(0);
    bool rematch=recruited(id);
    bar(rematch?"伙伴再战":"招募对决","CHALLENGER  /  1 ON 1",c);
    slash(-9,66,257,32,12,BLACK);
    aster_snprintf(textline,sizeof textline,rematch?"%s   /   与%s再战":"%s已通关   /   %s的挑战",zones[district].name,fighterName[id]);
    text(15,76,1,IVORY,textline);
    slash(193,110,43,132,45,BLACK);slash(220,103,12,139,50,c);
    logo(237,145,5,GOLD,"VS");
    cutout(hero,96,232,1);cutout(id,373,232,-1);
    slash(6,232,184,36,12,BLACK);slash(272,232,187,36,12,BLACK);
    mid(104,237,2,color[hero],fighterName[hero]);mid(372,237,2,c,fighterName[id]);
    rect(0,271,480,209,BLACK);
    mid(240,281,2,IVORY,line[district]);
    mid(240,319,1,c,hint[district]);
    mid(240,343,1,GOLD,rematch?"满血、零能量、无装备    /    不影响主线进度":"满血、零能量、无装备    /    单挑获胜解锁角色");
    mid(240,364,1,GRAY,"对手也能用爆彩和极，注意右上方的能量条");
    pill(12,394,181,62,DEEP,"稍后再战",2);
    pill(214,394,246,62,GOLD,"接受挑战  >>",2);
}
void joined_screen(void){
    int id=v.trial+1;
    Ink c=color[id];char buf[96];
    page(0);bar(v.recruited?"新伙伴加入":"再战获胜",v.recruited?"NEW  FIGHTER":"REMATCH  /  WIN",c);
    rect(6,72,217,178,BLACK);
    mug(((int[]){0,1,3,5,2})[id],8,75,34,172);
    slash(173,67,284,188,38,BLACK);
    cutout(id,337,232,1);
    slash(-8,251,483,12,14,c);
    rect(0,263,480,217,BLACK);
    logo(240,272,4,c,fighterName[id]);
    if(!v.recruited){
        aster_snprintf(buf,sizeof buf,"最高 %d 连    /    极限闪避 %d 次    /    余血 %d",g.peak,g.perfect,P.hp);
        mid(240,334,1,IVORY,buf);
        mid(240,362,1,MINT,"本场切磋不影响主线进度");
        pill(12,394,164,64,BLUE,"再战一场",2);
        pill(200,394,257,64,GOLD,"返回角色页  >>",2);
        return;
    }
    aster_snprintf(buf,sizeof buf,"%s   /   极技  %s",styleName[id],finisher[id]);
    mid(240,332,1,IVORY,buf);
    mid(240,362,1,GOLD,v.offerFrom==VICTORY?"已解锁，返回标题后可在角色页选择":"已解锁，返回角色页后可选择出战");
    pill(36,394,398,64,GOLD,v.offerFrom==VICTORY?"返回街区结算  >>":"返回角色页  >>",2);
}
void swap_screen(void){
    int next=v.selection;char buf[112];
    page(0);bar("确认换人","CHANGE  FIGHTER",GOLD);
    slash(12,66,444,35,10,BLACK);
    aster_snprintf(buf,sizeof buf,"%s    /    %s   %d-%d   >>   %d-1",zones[R.d].name,
        R.hard?"硬派":"标准",R.d+1,R.leg+1,R.d+1);
    mid(238,77,1,GOLD,buf);
    cutout(R.fighter,113,231,1);cutout(next,358,231,-1);
    for(int i=0;i<3;i++)slash(198+25*i,152,12,42,13,i==2?GOLD:GRAY);
    rect(0,231,480,249,BLACK);
    mid(114,237,2,GRAY,fighterName[R.fighter]);
    mid(360,237,2,color[next],fighterName[next]);
    aster_snprintf(buf,sizeof buf,"换人将从第 %d 街区第一关重开",R.d+1);
    mid(240,277,2,GOLD,buf);
    mid(240,319,1,IVORY,"本区检查点、路线、装备和代币将重置");
    mid(240,340,1,IVORY,"换回原角色也无法恢复这次进度");
    mid(240,362,1,MINT,"已解锁角色、历史通关、相册与纪录保留");
    pill(12,394,181,61,DEEP,"保留进度",2);
    pill(219,394,234,61,GOLD,"换人重开",2);
}
