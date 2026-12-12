#include "ink.h"
#include "season.h"
#include "campaign.h"
#include "trials.h"

static const int poses[]={0,140,54,92,112,86};
static void title(const char *word,int d){
    rect(0,0,480,60,BLACK);
    slash(-8,0,75,55,7,BLUE);
    text(15,15,2,BLACK,"<<");
    text(84,15,2,IVORY,word);
    right(454,22,1,dye[d],"M I D N I G H T    F M");
    rect(0,54,270,3,PINK);rect(270,54,210,3,dye[d]);
}
static int actor(int d){return d==5?REI:trial_rival(d);}
static void frame(int d){
    int ix=actor(d);
    for(int j=4;j>=0;j--){
        if(d!=5&&ix!=j)continue;
        int cx=d==5?89+77*j:354;
        sprite(poses[j],cx+4,292,-1,dye[d]);
        sprite(poses[j],cx,290,-1,0);
    }
}
void frequency_screen(void){
    int d=v.trial,n=v.chapter;
    bool active=frequency(d);
    Ink c=dye[d];char buf[120];
    page(0);title("午夜试炼",d);
    for(int i=0;i<6;i++){
        int x=i*80+3;Ink b=i==d?dye[i]:badges(i)==7?MINT:DEEP;
        slash(x,65,69,55,5,b);
        aster_snprintf(buf,sizeof buf,"%02d",i+1);
        mid(x+37,72,2,frequency(i)?b==DEEP?IVORY:BLACK:GRAY,buf);
        for(int j=0;j<3;j++)rect(x+11+j*17,104,13,6,badges(i)&(1<<j)?b==DEEP?MINT:BLACK:DIM);
    }
    slash(-11,128,488,55,10,BLACK);
    text(17,132,2,c,trial_title[d]);
    right(452,140,1,GRAY,zones[d].name);
    if(!active)aster_snprintf(buf,sizeof buf,"先通过 %s 主线，或完成试炼 0%d",zones[d-1].name,d);
    else if(d<4)aster_snprintf(buf,sizeof buf,"残像训练  /  招募%s需通关%s并单挑获胜",fighterName[actor(d)],zones[d].name);
    else aster_snprintf(buf,sizeof buf,"%s",d==4?"与自己交手，找回失踪者的呼号":"最终频段    /    五名伙伴接力挑战");
    text(18,165,1,active?IVORY:GOLD,buf);
    for(int i=0;i<3;i++){
        int y=192+i*69;
        bool can=active&&i<=stage_open(d),selected=can&&i==n;
        slash(10,y,451,63,7,BLACK);
        slash(14,y+3,50,57,6,selected?c:DEEP);
        aster_snprintf(buf,sizeof buf,"%02d",i+1);
        mid(42,y+16,2,selected?BLACK:GRAY,buf);
        text(84,y+5,2,can?IVORY:GRAY,trial_stage[d][i]);
        text(84,y+39,1,selected?c:can?IVORY:DIM,trial_goal[d][i]);
        right(444,y+11,1,!can?GRAY:badges(d)&(1<<i)?MINT:GOLD,!can?"未开放":badges(d)&(1<<i)?"已完成":i==2?"对决":"挑战");
        if(selected)rect(71,y+60,376,3,c);
    }
    pill(24,408,420,54,active?GOLD:DIM,active?"收听广播    >>":"频段未开放",2);
}
static void subtitle(const char *line,int y){
    char rows[4][80];
    int n=wrap_speech(line,rows);
    for(int i=0;i<n&&i<3;i++)mid(240,y+i*27,2,IVORY,rows[i]);
}
void brief_screen(void){
    int d=v.trial,k=v.chapter;
    rect(0,0,480,480,BLACK);page(53);title(trial_title[d],d);
    slash(-12,75,288,47,14,BLACK);
    text(22,85,2,dye[d],trial_stage[d][k]);
    frame(d);
    slash(15,258,436,35,12,dye[d]);
    mid(239,269,1,BLACK,trial_goal[d][k]);
    rect(0,293,480,187,BLACK);
    subtitle(trial_intro[d][k],302);
    pill(45,395,381,62,GOLD,k==2?"迎战残像    >>":"进入试炼    >>",2);
}
void prize_screen(void){
    int d=v.trial,k=v.chapter;
    page(0);title(k==2?"频段修复":"试炼通过",d);
    slash(-9,77,428,65,12,BLACK);
    logo(201,85,4,GOLD,v.recruited&&d<4?"新伙伴加入":k==2?trial_title[d]:trial_stage[d][k]);
    frame(d);
    slash(7,261,448,32,9,dye[d]);
    char buf[112];
    if(k==2&&d<4)aster_snprintf(buf,sizeof buf,"%s   /   %s   /   极技 %s",fighterName[actor(d)],styleName[actor(d)],finisher[actor(d)]);
    else aster_snprintf(buf,sizeof buf,"%s   /   %d 连击   /   余血 %d",zones[d].name,g.peak,P.hp);
    mid(240,271,1,BLACK,buf);
    rect(0,294,480,186,BLACK);
    subtitle(k==2?trial_outro[d]:trial_goal[d][k+1],306);
    pill(8,394,153,64,DEEP,"试炼",2);
    pill(184,394,271,64,GOLD,k<2?"下一关  >>":d<5?"下一频段":"回到标题",2);
}
