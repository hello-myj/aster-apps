#include "campaign.h"
#include "ink.h"
#include "script.h"

static void strip(const char *title,const char *right_tag,int number){
    rect(0,0,480,55,BLACK);
    slash(-10,0,76,53,9,BLUE);
    text(18,15,2,BLACK,"<<");
    if(number){
        char num[8];
        aster_snprintf(num,sizeof num,"%02d",number);
        text(91,15,2,GOLD,num);
        slash(127,15,4,25,6,PINK);
    }
    text(number?147:90,15,2,IVORY,title);
    right(461,21,1,GOLD,right_tag);
    rect(0,53,311,3,PINK);rect(311,53,169,3,GOLD);
}

// Keep the authored pause between lines. If a sentence exceeds 18 large
// characters, divide it at a natural break instead of shrinking the type.
static int continuation(const char *s){
    return ((unsigned char)*s&0xc0)==0x80;
}
static int pause_after(const char *first,const char *next){
    static const char punctuation[]="。！？；，、……";
    if(next-first!=3)return 0;
    for(int i=0;punctuation[i];i+=3)
        if(!memcmp(first,punctuation+i,3))return i<12?2:1;
    return 0;
}
int wrap_speech(const char *s,char rows[4][80]){
    int used=0;
    while(*s&&used<4){
        if(*s=='\n'){++s;continue;}
        const char *at[37]={s};
        int n=0;
        while(*s&&*s!='\n'&&n<36){
            do{++s;}while(continuation(s));
            at[++n]=s;
        }
        int take=n;
        if(n>18){
            int best=-100;
            for(int j=max(5,n-18);j<=18;j++){
                int score=pause_after(at[j-1],at[j])*10-mag(n-2*j);
                if(pause_after(at[j],at[j+1]))score-=50;
                if(score>best){take=j;best=score;}
            }
        }
        int bytes=(int)(at[take]-at[0]);
        memcpy(rows[used],at[0],bytes);
        rows[used++][bytes]=0;
        s=at[take];
    }
    return used;
}
static Ink voice(const char *name){
    static const char *const team[]={"零","燎","比奈","朔夜","翠","紫苑"};
    for(int i=0;i<6;i++)if(!strcmp(name,team[i]))return dye[i];
    if(!strcmp(name,zones[R.d].boss))return RED;
    return GOLD;
}
void chapter_screen(void){
    int id=clamp(R.phase-100,0,5),d=R.d;
    int total=scene_pages(id),p=clamp(v.frame,0,total-1);
    int help=id==5?allies():R.favor;
    const char *name=line_who(d,id,p,R.path,help);
    const char *speech=line_text(d,id,p,R.path,help);
    char rows[4][80];
    int n=wrap_speech(speech,rows);
    int top=min(375,449-27*n);
    Ink c=voice(name);
    page(id==5?0:55);
    strip(id==5?"天亮以后":chapter_title(d),"",id==5?0:d+1);
    slash(378,8,85,37,8,DEEP);
    mid(424,15,2,GOLD,"跳过");

    // Keep the district card legible over the full-bleed art. A speaker
    // ribbon straddles the gutter so the picture occupies most of the glass.
    const char *tag=id==5?"尾声":id==2?branch_names[d][R.path]:zones[d].name;
    slash(-11,69,135,25,8,BLACK);
    text(15,76,1,IVORY,tag);
    rect(0,top,480,480-top,BLACK);
    rect(0,top,480,3,c);
    slash(9,top-36,143,38,9,BLACK);
    slash(14,top-33,134,34,9,c);
    mid(86,top-28,2,BLACK,name);
    if(id==3){
        static const char *const allies_tip[]={
            "电箱已解锁，把它打向铁臂，等吊臂落下。",
            "灯牌已减速。站在地面也能打回高牌。",
            "绿灯跳，紫灯闪。过闸能额外充能。",
            "站进绿区加速净化。满潮时跳离水面。",
            "绕到金标侧，一击破盾并回能。",
            "首枚镜纹已亮，照着剩下的图案出招。"
        };
        slash(158,top-33,315,33,8,BLACK);
        mid(319,top-23,1,R.favor?MINT:GOLD,R.favor?allies_tip[d]:dueltips[d]);
    }
    for(int i=0;i<n;i++)text(21,top+7+27*i,2,IVORY,rows[i]);
    for(int i=0;i<total;i++)slash(19+i*26,460,21,6,2,i==p?GOLD:i<p?c:DIM);
    static const char *const finish[]={"前往街区","选择路线","前往补给站","挑战首领","查看战绩","走向黎明"};
    right(458,457,1,BLUE,p+1<total?"轻触继续  >>":finish[id]);
}

// The two routes list the same three encounters as the mission director,
// in play order. The fourth fight always targets the district captain.
static const char *const itinerary[6][2]={
    {"修好渡口电台，收回电池，护送乘客。","击碎货船终端，敲响音箱，抢回电池。"},
    {"护送街坊，修好卷帘门，再让舞池响起来。","击响天台音箱，拆掉终端，搜集电池。"},
    {"护送乘客过闸，破坏封锁，回收电池。","拾取车厢电池，修复线路，合拍击响音箱。"},
    {"修好堤岸，找回电池，击碎水库终端。","拆掉终端，接通泵房，再敲响水库音箱。"},
    {"带证人离开，击响警报，修复档案柜。","摧毁终端，取走电池，再破坏备份。"},
    {"接应旅人，打破镜阵，收回月光电池。","合拍击响音箱，修复长廊，击碎终端。"}
};
static void fork_row(int path){
    int y=path?329:197;
    Ink c=path?PINK:BLUE;
    int d=R.d;
    char effect[40];
    if(path)aster_snprintf(effect,sizeof effect,"代币 +3");
    else if(R.hp>=120)aster_snprintf(effect,sizeof effect,"生命已满");
    else aster_snprintf(effect,sizeof effect,"生命 +%d",min(20,120-R.hp));
    slash(12,y,441,111,13,BLACK);
    slash(17,y+4,70,103,12,c);
    mid(58,y+13,4,BLACK,path?"B":"A");
    mid(55,y+75,1,BLACK,path?"强袭":"救援");
    text(108,y+13,2,IVORY,branch_names[d][path]);
    right(436,y+13,2,path?GOLD:MINT,effect);
    rect(108,y+47,324,1,DIM);
    text(108,y+59,1,IVORY,itinerary[d][path]);
    text(108,y+84,1,c,path?"每战多一名守卫，机关更频繁":"守卫较少，机关间隔更长");
    if(save.paths&(1u<<(d*2+path)))right(430,y+84,1,GRAY,"走过");
}
void fork_screen(void){
    char balance[48];
    page(55);rect(0,375,480,105,BLACK);
    strip("选择路线",zones[R.d].en,0);
    slash(-12,88,229,42,10,BLACK);
    text(16,97,2,GOLD,zones[R.d].name);
    aster_snprintf(balance,sizeof balance,"生命 %d / 120    代币 %d",R.hp,R.coins);
    slash(-9,132,222,26,7,BLACK);
    text(16,139,1,IVORY,balance);
    fork_row(0);fork_row(1);
    mid(240,457,1,GRAY,"轻触路线出发    /    选择会改变首领的出招顺序");
}

static void token(int x,int y,Ink c){
    ball(x+1,y+2,12,BLACK);
    ball(x,y,11,c);ring(x,y,9,2,BLACK);
    slash(x-3,y-5,4,11,3,BLACK);
}
static void gear_mark(int id,int x,int y){
    // Little screen-printed shop labels, drawn without loading another atlas.
    switch(id){
    case VAMP:
        rect(x-13,y-16,26,35,BLACK);rect(x-7,y-22,14,6,BLACK);
        rect(x-9,y-7,18,21,IVORY);rect(x-3,y-3,6,13,PINK);
        rect(x-7,y+1,14,5,PINK);break;
    case QUICK:
        for(int i=-1;i<=1;i+=2){
            rect(x-4,y+15*i-6,8,12,BLACK);rect(x+15*i-6,y-4,12,8,BLACK);
            for(int j=-1;j<=1;j+=2)rect(x+13*i-4,y+13*j-4,8,8,BLACK);
        }
        ring(x,y,17,10,BLACK);break;
    case INSULATE:case BOUNCE:
        rect(x-17,y-18,17,28,BLACK);rect(x-14,y-5,21,15,BLACK);
        rect(x-17,y+3,35,11,BLACK);rect(x-17,y+16,35,3,BLACK);
        if(id==INSULATE){slash(x-12,y-12,7,15,6,GOLD);}
        else for(int j=0;j<3;j++)slash(x+3,y-17+5*j,12,3,5,BLACK);
        break;
    case COIN:token(x-7,y-6,IVORY);token(x+5,y+5,GOLD);break;
    case REVIVE:case QUENCH:
        rect(x-8,y-19,16,7,BLACK);rect(x-19,y-13,38,30,BLACK);
        rect(x-3,y-8,6,20,IVORY);rect(x-10,y-1,20,6,IVORY);break;
    case HOT:
        ring(x-11,y,11,5,BLACK);ring(x+11,y,11,5,BLACK);
        rect(x-4,y-4,8,5,BLACK);break;
    case CAPACITOR:
        rect(x-14,y-18,28,38,BLACK);rect(x-6,y-23,12,6,BLACK);
        for(int j=0;j<4;j++)rect(x-10,y-13+8*j,20,5,IVORY);
        break;
    case PARRY:
        for(int j=-1;j<=1;j+=2)for(int i=0;i<5;i++)slash(x-18,y-16+8*i,33,3,5*j,BLACK);
        break;
    case SHARP:
        ball(x,y,19,BLACK);ring(x,y,14,1,DIM);ball(x,y,7,IVORY);
        stroke((Point){x+18,y-19},(Point){x+9,y+6},3,IVORY);break;
    case ARMOR:
        rect(x-18,y-18,36,20,BLACK);
        for(int i=0;i<18;i++)rect(x-18+i,y+2+i,36-i*2,1,BLACK);
        stroke((Point){x-8,y-4},(Point){x,y+5},4,IVORY);
        stroke((Point){x,y+5},(Point){x+10,y-10},4,IVORY);break;
    }
}

void shop_screen(void){
    page(0);
    strip("深夜修理铺","",0);
    token(369,26,GOLD);
    char amount[64];
    aster_snprintf(amount,sizeof amount,"%02d",R.coins);
    right(449,13,2,GOLD,amount);
    slash(11,64,449,24,7,BLACK);
    aster_snprintf(amount,sizeof amount,"生命 %d / 120     能量 %d / 300",R.hp,R.meter);
    text(28,70,1,IVORY,amount);
    right(445,70,1,v.toast?RED:BLUE,v.toast?"代币不足":"选购一件后出发");
    for(int j=0;j<3;j++){
        int id=stock(j),y=101+j*93;
        const Upgrade *item=&gear[id];
        bool enough=R.coins>=item->price;
        Ink c=j==2?MINT:dye[j];
        slash(10,y,447,83,12,BLACK);
        slash(16,y+4,73,75,11,enough?c:DIM);
        gear_mark(id,58,y+41);
        text(108,y+12,2,enough?IVORY:GRAY,item->name);
        text(106,y+52,1,IVORY,item->info);
        right(361,y+17,1,c,id==QUENCH?"立即使用":"本区装配");
        for(int h=0;h<8;h++)rect(373,y+10+h*8,2,4,DIM);
        token(399,y+39,enough?GOLD:DIM);
        aster_snprintf(amount,sizeof amount,"%d",item->price);
        right(439,y+27,2,enough?GOLD:GRAY,amount);
    }
    if(R.meter<MAX_METER)aster_snprintf(amount,sizeof amount,"略过补给   /   能量 +%d",min(12,MAX_METER-R.meter));
    pill(22,398,429,62,GOLD,R.meter>=MAX_METER?"略过补给   /   能量已满":amount,2);
}
