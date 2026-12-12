// The studio is draw-only. The game owns selection, sound and save state.
#include "ink.h"
#include "campaign.h"
#include "season.h"

static void studio_header(const char *title,const char *tag){
    rect(0,0,480,56,BLACK);
    slash(-9,0,75,53,9,BLUE);
    text(18,15,2,BLACK,"<<");
    text(87,15,2,IVORY,title);
    right(459,21,1,GOLD,tag);
    rect(0,53,340,3,PINK);
    rect(340,53,140,3,GOLD);
}

static void screw(int x,int y){
    ball(x,y,6,BLACK);
    ball(x,y,4,GRAY);
    stroke((Point){x-2,y+2},(Point){x+2,y-2},2,DEEP);
}

static void spindle(int x,int y,int frame,int roll,Ink edge){
    // 24 discrete positions avoid floating point trigonometry on the P4.
    static const int8_t wave[24]={
        0,5,10,14,17,19,20,19,17,14,10,5,0,-5,-10,-14,-17,-19,-20,-19,-17,-14,-10,-5
    };
    ball(x,y,46,BLACK);
    ring(x,y,45,2,edge);
    ring(x,y,roll,2,DIM);
    ring(x,y,roll-5,1,DIM);
    ball(x,y,29,IVORY);
    ring(x,y,27,2,GRAY);
    ball(x,y,14,DEEP);
    for(int i=0;i<6;i++){
        int a=(frame+i*4)%24;
        int dx=wave[a],dy=wave[(a+6)%24];
        ball(x+dx,y+dy,4,BLACK);
        ball(x+dx/2,y+dy/2,2,IVORY);
    }
    ball(x,y,5,edge);
}

static void spectrum(int tick){
    // A decorative equalizer animation. No PCM capture or audio reads.
    static const uint8_t peak[16]={2,3,5,7,6,4,3,1,3,8,9,6,4,3,4,3};
    for(int i=0;i<15;i++){
        int x=183+i*8;
        int a=peak[(tick+i*3)&15],b=peak[(tick/2+i+v.track)&15];
        int level=v.radioMute?0:1+(a+b)/2;
        for(int j=0;j<10;j++){
            Ink c=j<5?BLUE:j<8?GOLD:PINK;
            rect(x,232-5*j,5,3,j<level?c:DEEP);
        }
    }
}

void radio_screen(void){
    char side[32];
    int index=clamp(v.track,0,MUSIC_COUNT-1);
    int tick=v.radioMute||save.still?0:v.clock/83;
    int wind=mag((tick/5)%10-5);
    page(0);
    studio_header("夜行电台","CHROMA  /  STEREO");

    // Cassette housing. Lay the bands separately to limit pixel overdraw.
    rect(459,86,6,272,BLACK);
    rect(28,352,431,6,BLACK);
    rect(20,77,439,5,BLUE);
    rect(20,82,6,265,BLUE);
    rect(26,82,427,12,DEEP);
    rect(26,94,16,236,DEEP);
    rect(438,94,15,236,DEEP);
    rect(42,94,396,61,IVORY);
    slash(48,101,55,47,7,BLACK);
    mid(79,107,3,GOLD,index<9?"A":index<15?"B":index<19?"C":"D");
    const char *name=tracks_zh[index];
    int scale=strlen(name)>27?1:2;
    text(121,scale==2?106:112,scale,BLACK,name);
    rect(120,136,218,2,BLACK);
    aster_snprintf(side,sizeof side,"%02d / %02d",index+1,MUSIC_COUNT);
    right(424,115,2,BLACK,side);

    rect(42,155,396,7,DEEP);
    rect(42,162,81,112,DEEP);
    rect(357,162,81,112,DEEP);
    rect(123,246,234,28,DEEP);
    rect(123,162,234,10,DEEP);
    for(int j=0;j<3;j++)rect(42,162+9*j,396,8,dye[j]);
    rect(123,172,234,74,BLACK);
    spindle(120,210,tick,37+wind,BLUE);
    spindle(360,210,tick+2,42-wind,PINK);
    spectrum(tick);
    mid(240,254,1,v.radioMute?GRAY:GOLD,v.radioMute?"MUTE":vocal_track(index)?"VOCAL  /  人声":"STEREO  /  PLAY");
    rect(42,274,396,56,DEEP);
    for(int i=0;i<8;i++){
        rect(52,275+i*5,37,2,DIM);
        rect(390,275+i*5,37,2,DIM);
    }
    rect(26,330,427,17,DEEP);
    for(int j=0;j<60;j++)rect(114-j/4,287+j,252+j/2,1,BLACK);
    for(int i=0;i<2;i++){
        int x=136+i*208;
        ball(x,320,11,DIM);ball(x,320,7,DEEP);
        rect(165+i*125,312,23,15,DEEP);
    }
    screw(240,318);
    if(!v.radioMute){
        const char *line=vocal_track(index)?lyric(index,v.playback):NULL;
        if(line){
            rect(35,285,406,45,BLACK);
            mid(238,295,2,IVORY,line);
        }else{
            char clock[16];
            aster_snprintf(clock,sizeof clock,"%02d:%02d",v.playback/60000,v.playback/1000%60);
            mid(240,296,1,GOLD,clock);
        }
    }
    screw(36,91);screw(443,91);screw(36,335);screw(443,335);
    rect(453,82,6,265,PINK);
    rect(20,347,439,5,PINK);
    pill(16,382,126,65,DEEP,"上一首",2);
    pill(172,382,128,65,v.radioMute?BLUE:GOLD,v.radioMute?"开声":"静音",2);
    pill(330,382,125,65,DEEP,"下一首",2);
}

void crew_screen(void){
    static const char *const style[]={
        "连拳攒能，反弹来袭的光球",
        "双掌聚光，极技一拳破阵",
        "二段跳追击，分身封住退路",
        "长刀格挡，成功后自动反斩",
        "闪避后撤，边退边打双星连射"
    };
    static const char *const keys[]={"原地技","方向技","空中技","爆彩"};
    static const uint8_t pose[]={0,38,54,92,112};
    static const int8_t shift[]={0,-1,-3,-10,-15};
    static const Ink accent[]={BLUE,PINK,RGB(255,147,41),RGB(194,149,255),GOLD};
    int choice=clamp(v.selection,0,CREW_COUNT-1);
    Ink active=accent[choice];
    page(0);
    studio_header("出战角色","FIGHTER  SELECT");
    // Match the five 96 px touch lanes. The poses are 63–92 px across,
    // with different foot pivots. The header and foot labels stay fixed.
    for(int i=0;i<CREW_COUNT;i++){
        bool selected=i==choice;
        int x=96*i,cx=x+48,y=selected?65:73,foot=selected?225:232;
        Ink c=accent[i];
        rect(x+1,y,94,267-y,BLACK);
        rect(x+3,y+2,90,233-y,selected?c:DEEP);
        dots(x+6,y+26,84,99,selected?IVORY:DIM);
        slash(x+7,179,60,25,21,selected?IVORY:DIM);
        slash(x+7,y+6,76,19,6,BLACK);
        mid(cx,y+9,1,c,recruited(i)?callSigns[i]:"待招募");
        sprite(pose[i],cx+shift[i]-2,foot+2,1,selected?BLACK:DIM);
        sprite(pose[i],cx+shift[i],foot,1,selected||recruited(i)?0:DIM);
        int z=strlen(fighterName[i])>9?1:2;
        mid(cx,z==2?237:243,z,selected?IVORY:c,fighterName[i]);
        if(selected){
            rect(x+3,263,90,4,c);
            for(int j=0;j<7;j++)rect(cx-6+j,267+j,13-2*j,1,c);
        }
    }
    rect(0,275,480,110,BLACK);
    text(15,281,2,active,fighterName[choice]);
    slash(117,281,103,23,6,active);
    mid(171,286,1,BLACK,styleName[choice]);
    right(461,286,1,IVORY,style[choice]);
    for(int i=0;i<4;i++){
        int x=16+233*(i%2),y=310+36*(i/2);
        slash(x,y,210,32,7,DEEP);
        text(x+15,y+10,1,i==3?GOLD:active,keys[i]);
        right(x+195,y+4,2,IVORY,specials[choice][i]);
    }
    rect(0,382,480,98,BLACK);
    text(20,384,1,GOLD,finisher[choice]);
    char hint[96];
    bool open=recruited(choice),eligible=challenge_open(choice-1);
    bool replacing=open&&save.active&&R.fighter!=choice;
    if(!open)aster_snprintf(hint,sizeof hint,eligible?"%s已通关  /  对决获胜即可招募":"先通关%s，再与本人对决",zones[choice-1].name);
    else if(replacing)aster_snprintf(hint,sizeof hint,"换人将从 %s %d-1 重开",zones[R.d].name,R.d+1);
    else aster_snprintf(hint,sizeof hint,"%s    /    极技消耗 300 能量",save.active?"本局角色":"已招募");
    right(456,384,1,v.toast?RED:replacing?GOLD:BLUE,hint);
    if(choice&&open){
        pill(9,407,98,58,DEEP,"试用",2);
        pill(128,407,95,58,BLUE,"再战",2);
        pill(245,407,214,58,GOLD,replacing?"更换角色  >>":"确认出战  >>",2);
        return;
    }
    pill(12,407,130,58,DEEP,"试用",2);
    const char *button=open?(replacing?"更换角色  >>":"确认出战  >>"):eligible?"单挑招募  >>":"通关后挑战";
    pill(164,407,289,58,open||eligible?GOLD:DIM,button,2);
}

// Perforations around a ticket-sized print of the local who gave it to you.
static void stamp(int n,int x,int y){
    bool found=(save.album&(1<<n))!=0;
    Ink paper=found?IVORY:GRAY,accent=dye[n];
    rect(x,y,142,172,paper);
    for(int j=0;j<14;j++){
        int row=y+8+j*12;
        ball(x,row,3,BLACK);ball(x+141,row,3,BLACK);
    }
    for(int j=0;j<11;j++){
        int col=x+11+j*12;
        ball(col,y,3,BLACK);ball(col,y+171,3,BLACK);
    }
    rect(x+6,y+6,130,122,DEEP);
    dots(x+9,y+11,120,110,DIM);
    ball(x+71,y+69,49,found?accent:DIM);
    if(found){
        ring(x+71,y+69,54,1,accent);
        sprite(86+n,x+68,y+124,-1,BLACK);
        sprite(86+n,x+71,y+122,-1,0);
    }else{
        sprite(86+n,x+71,y+123,-1,BLACK);
        mid(x+71,y+61,2,IVORY,"?");
    }
    slash(x+9,y+10,22,17,4,found?IVORY:accent);
    char id[8];
    aster_snprintf(id,sizeof id,"%02d",n+1);
    mid(x+22,y+12,1,BLACK,id);
    const char *label=found?treasures[n]:"未收集";
    int z=strlen(label)>15?1:2;
    mid(x+71,y+(z==2?129:134),z,BLACK,label);
    if(found){
        char who[64];
        aster_snprintf(who,sizeof who,"%s / %s",zones[n].name,residents[n]);
        mid(x+71,y+153,1,DEEP,who);
    }else mid(x+71,y+153,1,DEEP,zones[n].name);
}

void album_screen(void){
    char tag[32];int count=0;
    for(int i=0;i<6;i++)count+=(save.album>>i)&1;
    aster_snprintf(tag,sizeof tag,"COLLECTION  /  %02d OF 06",count);
    rect(0,56,480,424,BLACK);
    studio_header("街区相册",tag);
    for(int i=0;i<6;i++)stamp(i,9+i%3*160,76+i/3*184);
    mid(240,451,1,GOLD,count==6?"六份纪念，六段夜行。轻触邮票翻看回忆。":
        v.toast?"去这条街和居民聊聊，再来翻看回忆。":"在街上和居民交谈，收集纪念品。");
}

void memory_screen(void){
    static const char *const lines[]={
        "纸船离了手，蓝光沿着水纹，一圈圈推到了对岸。",
        "她把红鞋的鞋带又系紧了一遍。明天要跑很远的路。",
        "末班车已经开远，站台上那盏灯还在等人。",
        "钥匙拧过半圈，沉了七年的水泵咳嗽了一声。",
        "一架纸飞机飞出窗外，名单上少了一个名字。",
        "镜子转向月亮。那一刻，我们都站在了光里。"
    };
    int n=clamp(v.photo,0,5);
    page(56);
    studio_header(zones[n].name,zones[n].en);
    rect(0,376,480,104,BLACK);
    rect(0,376,480,3,dye[n]);
    text(21,391,2,dye[n],treasures[n]);
    right(457,399,1,IVORY,residents[n]);
    text(21,434,1,IVORY,lines[n]);
}
