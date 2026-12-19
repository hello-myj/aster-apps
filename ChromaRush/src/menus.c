#include "ink.h"

static const char *rank[]={"-","B","A","S"};
static char s[112];
static void header(const char *title,const char *en){
    rect(0,0,480,54,BLACK);
    slash(-8,0,73,54,12,BLUE);
    text(19,15,2,BLACK,"<<");
    text(88,15,2,IVORY,title);
    right(459,21,1,GOLD,en);
    rect(0,53,308,3,PINK);rect(308,53,172,3,GOLD);
}
static void title(void){
    page(0);
    int t=save.still?4:v.clock/100;
    slash(-22,39,363,103,24,BLACK);
    dots(0,44,310,85,DEEP);
    slash(-14,30,284,18,6,BLUE);
    text(17,33,1,BLACK,"NEW CRESCENT CITY    /    2069    +++");
    logo(164,57,6,IVORY,"極彩夜行");
    slash(290,76,150,75,19,PINK);
    slash(286,70,150,75,19,GOLD);
    mid(369,78,5,BLACK,"破色");
    slash(19,137,300,27,6,BLACK);
    text(31,144,1,IVORY,"C H R O M A    /    N I G H T W A L K");
    for(int i=0;i<4;i++)slash(291+i*9,137,5,27,6,dye[(t+i)%3]);
    if(!save.still)for(int i=0;i<16;i++){
        int x=(47+i*137-t*4+480*1000)%480,y=173+(t*11+71*i)%135;
        stroke((Point){x,y},(Point){x-4,y+9},1,i%2?BLUE:IVORY);
    }
    slash(84,328,309,64,14,PINK);
    pill(81,320,307,62,GOLD,save.active?"继续夜行":"开始夜行",3);
    for(int i=0;i<3;i++)slash(340+12*i,337,7,27,8,(t/2)%3==i?PINK:BLACK);
    const char *labels[]={"玩法","画廊","设置"};
    for(int i=0;i<3;i++)pill(26+146*i,408,130,48,DEEP,labels[i],2);
}
static void map(void){
    page(0);header("街区","SELECT  /  01");
    int k=v.d;
    slash(-26,88,209,29,6,GOLD);
    aster_snprintf(s,sizeof s,"0%d   /   %s",k+1,city[k].code);
    text(17,97,1,BLACK,s);
    slash(-25,117,65+24*strlen(city[k].name),86,19,BLACK);
    logo(25+12*strlen(city[k].name),123,6,IVORY,city[k].name);
    pill(8,220,48,44,DEEP,"<",2);
    pill(411,220,48,44,DEEP,">",2);
    slash(65,275,346,34,9,BLACK);
    if(k>save.cleared)mid(242,286,1,GOLD,"尚未抵达   /   先完成上一区");
    else{
        aster_snprintf(s,sizeof s,"首领  %s     /     最高  %06d    %s",city[k].boss,save.high[v.hard][k],rank[save.medal[v.hard][k]]);
        mid(244,286,1,IVORY,s);
    }
    rect(0,319,480,161,BLACK);
    for(int i=0;i<6;i++){
        int x=17+75*i;
        Ink c=i==k?dye[i]:DEEP;
        slash(x,333,62,45,8,c);
        aster_snprintf(s,sizeof s,"0%d",i+1);
        mid(x+35,343,2,i==k?BLACK:i<=save.cleared?IVORY:DIM,s);
        if(i<save.cleared)rect(x,381,50,2,MINT);
    }
    pill(16,401,142,57,DEEP,v.hard?"逆光":"标准",2);
    pill(181,401,270,57,k>save.cleared?GRAY:GOLD,k>save.cleared?"未解锁":"选择搭档  >>",2);
}

static void cast_screen(void){
    page(0);
    rect(0,50,480,256,BLACK);
    mug(v.hero,0,56,23,249);
    slash(217,56,32,251,35,BLACK);
    const Hero *h=heroes+v.hero;
    Ink c=dye[v.hero];
    dots(251,60,211,88,DEEP);
    slash(272,80,140,30,7,c);
    mid(348,83,2,BLACK,h->code);
    text(266,126,3,IVORY,h->name);
    text(265,192,1,c,"PASSIVE  //  常驻天赋");
    text(257,222,1,IVORY,h->skill);
    text(258,270,1,GRAY,v.hard?"逆光   /   5 颗心":"标准   /   7 颗心");
    rect(0,306,480,174,BLACK);
    for(int i=0;i<6;i++){
        int x=16+75*i;
        rect(x,318,70,66,i==v.hero?dye[i]:DEEP);
        if(i<=save.cleared)stamp(i,x+35,351);
        else {
            mid(x+35,334,2,DIM,"?");
            aster_snprintf(s,sizeof s,"过 0%d 区",i);
            mid(x+35,363,1,GRAY,s);
        }
    }
    aster_snprintf(s,sizeof s,"出发  /  %s",city[v.d].name);
    pill(26,402,419,56,GOLD,s,2);
    header("搭档","SELECT  /  02");
}
static void story(void){
    int k=v.scene==GALLERY?v.page:2*R.d+chief(&R);
    const District *a=city+k/2;
    page(55);
    rect(0,375,480,105,BLACK);
    header(a->name,k%2?"SIDE B  /  BOSS":"SIDE A  /  STORY");
    if(v.scene==GALLERY){
        aster_snprintf(s,sizeof s,"<  %02d  /  %02d  >",k+1,2*save.cleared);
        mid(240,399,2,IVORY,s);
        mid(240,440,1,GOLD,"点击画面左侧或右侧翻页");
    }else{
        if(k%2){
            text(20,388,2,GOLD,a->boss);
            text(23,426,1,IVORY,a->challenge);
        }else{
            text(23,396,1,GOLD,a->open[0]);
            text(23,424,1,IVORY,a->open[1]);
        }
        right(455,451,1,BLUE,"轻触出击  >>>");
    }
}
static void help(void){
    rect(0,0,480,480,BLACK);
    header("玩法","HOW TO PLAY");
    const char *heads[]={"一笔穿过敌人","三色一起引爆","看准落点"};
    const char *rows[][4]={
        {"从任意敌人起笔，划过更多敌人。","松手后，搭档会沿着连线冲到你的落点。","每笔墨量有限。划过白色墨罐能补充 190。","回划到上个目标撤销，拖到底栏取消整笔。"},
        {"每击伤害为一。按青、红、黄循环，后一击加一。","一笔收齐三色，不限顺序，全场再受一次伤害。","每划中一个敌人充一格电。蓄满后点右下角爆彩。","下一笔墨量无限，每击伤害加一。再点可取消。"},
        {"倒数到一的敌人，松手后会攻击红纹区域。","提前击倒它能消除攻击。拖到空地能换落点。","右上数字是剩余安全笔数，耗尽后每笔再扣一心。","击破首领立即过关。少受伤、少用笔能拿到 S。"}
    };
    mid(240,80,3,IVORY,heads[v.page]);
    for(int j=0;j<3;j++){
        int x=110+130*j;
        ball(x,180,35,v.page==2?RED:dye[j]);
        stamp(6+j,x,180);
        if(j<2)mid(x+65,168,2,IVORY,">>");
    }
    for(int i=0;i<4;i++){
        rect(28,244+35*i,7,12,dye[i%3]);
        text(49,244+35*i,1,i==0?GOLD:IVORY,rows[v.page][i]);
    }
    aster_snprintf(s,sizeof s,"%d / 3",v.page+1);
    pill(27,404,111,49,DEEP,v.page?"上页":s,2);
    pill(158,404,285,49,GOLD,v.page==2?"明白了":"下一页  >>",2);
}
static void perk(void){
    rect(0,0,480,480,BLACK);
    header("调色间","PICK  ONE");
    aster_snprintf(s,sizeof s,"%s    /    生命 %d/%d    /    任选一枚芯片",city[R.d].name,R.hp,R.life);
    mid(240,85,1,IVORY,s);
    for(int i=0;i<3;i++){
        int x=v.cards[i],y=131+i*99;
        slash(16,y,436,85,13,dye[i]);
        slash(104,y,348,85,13,DEEP);
        aster_snprintf(s,sizeof s,"%02d",x+1);
        mid(68,y+23,3,BLACK,s);
        text(134,y+15,2,dye[i],perks[x].title);
        text(128,y+53,1,IVORY,perks[x].detail);
    }
    mid(240,447,1,GRAY,"持续至本区结束    /    PASSIVE");
}
static void results(void){
    page(0);
    header(city[R.d].name,v.won?"DISTRICT  CLEAR":"SIGNAL  LOST");
    slash(-25,78,333,84,17,BLACK);
    logo(147,89,5,IVORY,v.won?"街区复色":"夜行中断");
    if(v.won){
        ball(380,126,57,BLACK);ball(380,126,50,GOLD);
        mid(381,89,6,BLACK,rank[award()]);
    }
    slash(17,185,425,177,23,BLACK);
    text(64,207,1,GOLD,v.won?city[R.d].close:"试着在红纹外松手，或优先击破倒数到一的敌人。");
    aster_snprintf(s,sizeof s,"%06d",R.score);
    text(63,237,4,IVORY,s);
    right(408,255,1,BLUE,v.won?(v.record?"NEW  RECORD":"SCORE"):levels[R.d][R.room].name);
    aster_snprintf(s,sizeof s,"%d 笔    /    最长 %d 连    /    三色 %d 次    /    失血 %d",R.turns,R.best,R.bursts,R.hurt);
    text(51,310,1,IVORY,s);
    pill(22,392,173,62,DEEP,"街区",2);
    pill(216,392,233,62,GOLD,v.won?(R.d==5?"打开主阀":"下一站"):"重新出发",2);
}
static void options(void){
    rect(0,0,480,480,BLACK);
    if(v.scene==PAUSE){
        header("暂停","TIME  OUT");
        aster_snprintf(s,sizeof s,"%s  /  %s    +    %s",city[R.d].name,levels[R.d][R.room].name,heroes[R.hero].name);
        mid(240,73,1,BLUE,s);
        const char *a[]={"继续","玩法","设置","保存并返回标题","放弃本区"};
        for(int i=0;i<5;i++)pill(68,110+69*i,337,52,i?DEEP:GOLD,a[i],2);
    }else if(v.scene==QUIT){
        header("放弃本区","RETIRE");
        mid(240,134,3,IVORY,"结束这场夜行？");
        mid(240,200,1,GRAY,"将清除本区的临时进度，保留最高分和已解锁的内容。");
        pill(26,272,194,59,GOLD,"取消",2);
        pill(253,272,194,59,RED,"确认放弃",2);
    }else{
        header("设置","OPTIONS");
        const char *a[]={"音乐","音效","动态特效"};
        int off[]={save.mute,save.quiet,save.still};
        for(int i=0;i<3;i++){
            int y=115+i*77;
            slash(27,y,416,56,9,DEEP);
            text(59,y+16,2,IVORY,a[i]);
            pill(322,y+7,103,42,off[i]?GRAY:BLUE,off[i]?"关":"开",2);
        }
        mid(240,349,1,GRAY,"只调整本游戏。关闭动态特效可减少待机刷新。");
        pill(57,393,354,52,GOLD,"完成",2);
    }
}

void menus(void){
    switch(v.scene){
    case TITLE:title();break;
    case MAP:map();break;
    case CAST:cast_screen();break;
    case INTRO:case GALLERY:story();break;
    case GUIDE:help();break;
    case PERK:perk();break;
    case RESULT:results();break;
    case ENDING:
        page(55);header(v.ending?"无色之月":"归还","END  /  2069");
        rect(0,375,480,105,BLACK);
        mid(240,400,1,IVORY,v.ending?"最后一面镜子碎了。灰月下，从此没人给颜色编号。":"有人把门刷成了自己喜欢的颜色。第二天，又换了一种。");
        mid(240,443,1,GOLD,"轻触返回标题");
        break;
    case CHOICE:
        page(0);header("主阀","THE  LAST  SWITCH");
        slash(40,112,371,59,10,BLACK);
        mid(235,128,2,IVORY,"颜色该去哪里？");
        pill(37,232,395,83,BLUE,"开闸，还给每条街",2);
        pill(37,335,395,83,GOLD,"打碎色库，永远停机",2);
        break;
    default:options();break;
    }
}
