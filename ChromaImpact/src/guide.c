// The move list can open over a paused fight. Only use the resident sprite
// atlas here so the paused runner, portrait and control deck remain intact.
#include "campaign.h"
#include "season.h"
#include "ink.h"

static const int base[CREW_COUNT]={0,38,54,92,108};
static const Ink accent[CREW_COUNT]={BLUE,PINK,RGB(255,147,41),RGB(194,149,255),GOLD};

static void guide_header(int n,int fighter){
    rect(0,0,480,480,BLACK);
    slash(-9,0,75,53,9,BLUE);
    text(18,15,2,BLACK,"<<");
    text(87,15,2,IVORY,"出招手册");
    right(313,20,1,accent[fighter],callSigns[fighter]);
    for(int i=0;i<6;i++)slash(333+21*i,19,14,15,4,i==n?GOLD:i<n?BLUE:DIM);
    rect(0,53,340,3,PINK);
    rect(340,53,140,3,GOLD);
}
static void fig(int id,int x,int foot,int dir,Ink c){
    sprite(id,x-4,foot+2,dir,c);
    sprite(id,x,foot,dir,0);
}
static void strip(int n,int who,int district){
    static const char *const titles[]={"地面连段","闪避追击","专属招式","街头委托","路线补给","首领破绽"};
    static const char *const tags[]={"01   COMBO","02   EVASION","03   TECHNIQUE",
                                     "04   REQUEST","05   ROUTE","06   BREAK"};
    static const int move[]={6,10,4,0,2,7};
    Ink c=accent[who];
    rect(0,65,480,139,DEEP);
    dots(7,70,465,128,DIM);
    for(int i=0;i<3;i++)slash(187+16*i,65,8,139,31,i==1?c:BLACK);
    slash(-42,65,209,139,36,BLACK);
    text(15,79,1,c,tags[n]);
    mid(87,105,3,IVORY,titles[n]);
    text(16,163,2,GOLD,n>=3?zones[district].name:fighterName[who]);
    int id=base[who]+move[n];
    if(who==HINA&&!n)id=base[who]+5;
    if(n==3){
        fig(id,271,199,1,DIM);
        fig(86+district,393,199,-1,DIM);
        slash(312,85,51,26,5,GOLD);
        mid(340,92,1,BLACK,"交谈");
    }else if(n==4){
        fig(id,278,199,1,DIM);
        rect(391,108,7,90,BLACK);
        for(int i=0;i<2;i++){
            Ink signColor=i?GOLD:BLUE;
            slash(352,87+i*45,76,34,8,signColor);
            mid(394,98+i*45,1,BLACK,i?"代币 +3":"生命 +20");
        }
    }else if(n==5){
        // Full boss poses are taller than the illustration strip.
        // The gold label is painted last to frame the bust cleanly.
        fig(32+district,366,218,-1,DIM);
        slash(236,165,110,35,8,GOLD);
        mid(295,170,2,BLACK,zones[district].boss);
        rect(221,204,259,16,BLACK);
    }else if(n==2){
        slash(242,114,180,35,17,c);
        fig(id,321,198,1,BLACK);
        mid(422,92,1,IVORY,styleName[who]);
    }else{
        fig(n?16:19,396,201,-1,DIM);
        if(n){
            sprite(id,250,197,1,PINK);
            sprite(id,266,197,1,BLUE);
            ball(399,74,13,BLACK);
            ball(399,74,10,IVORY);
            mid(399,68,1,BLACK,"!");
        }
        fig(id,287,195,1,BLACK);
        if(!n){
            int x=353,y=131;
            for(int j=-1;j<=1;j+=2){
                stroke((Point){x-18,y-j*22},(Point){x+18,y+j*22},3,GOLD);
            }
            ball(x,y,7,IVORY);
        }
    }
}
static void row(int i,const char *control,const char *instruction){
    int y=218+i*41;
    Ink c=i==3?GOLD:i%2?IVORY:BLUE;
    slash(13,y,87,29,7,c);
    mid(60,y+8,1,BLACK,control);
    text(119,y+8,1,IVORY,instruction);
    if(i<3)rect(117,y+34,343,1,DEEP);
}
static void techniques(int who){
    static const char *const controls[]={"原地技 U","方向 + U","空中技 U","爆彩 L"};
    for(int i=0;i<4;i++){
        int y=210+i*35;
        Ink c=i==3?GOLD:accent[who];
        slash(12,y,81,32,6,c);
        mid(55,y+10,1,BLACK,controls[i]);
        text(111,y+4,2,IVORY,specials[who][i]);
        text(231,y+10,1,i==3?GOLD:GRAY,moveHelp[who][i]);
    }
    slash(12,351,81,32,6,GOLD);
    mid(55,361,1,BLACK,"极  I");
    text(111,354,2,GOLD,finisher[who]);
    right(459,361,1,IVORY,"攒满 300，轻触关卡下方的极");
}
void guide_screen(void){
    static const char *const tip[CREW_COUNT]={
        "先连击积攒能量。敌人射出光球时，用专属技反弹。",
        "把敌人引到同一侧，等他们排成一线再放激光。",
        "挑空后跳起追打，留下第二次跳跃调整落点。",
        "靠近敌人等它出手，格挡成功会自动用长刀反击。",
        "按闪向后跳开，紧接着按击回射。注意身后空间。"
    };
    int n=clamp(v.page,0,5),who=clamp(v.parent==PAUSE?R.fighter:save.choice,0,CREW_COUNT-1);
    int district=clamp(v.parent==PAUSE?R.d:v.d,0,5);
    guide_header(n,who);
    strip(n,who,district);
    switch(n){
    case 0:
        row(0,"左右  A / D","按住方向接近敌人。面对夹击，先冲出包围。");
        row(1,"击  J",((const char *[]){"连按四次，踢起再升龙。蓝盾出现时换招。",
            "拳速偏慢，接地震破甲。蓄力时受到伤害减半。",
            "连踢可挑空。跳起追击，接空中专属技。",
            "近身快斩后接转身双斩。蓄力可打出回旋刀光。",
            "连射第三段压低弹道，第四段向上扫射。"})[who]);
        row(2,"按住 J","看到蓄力提示再松手，重击能把对手打向墙壁。");
        row(3,callSigns[who],tip[who]);
        break;
    case 1:
        row(0,"闪  K","红色叹号变白时闪避，成功后时间会放慢。");
        row(1,"K 再按 J",who==HINA?"闪向身后退开，保持面向敌人，途中按击回射。":"慢动作中按击反打。普通闪避后也能接冲拳。");
        row(2,"跳  空格","跳过贴地攻击，空中按击飞踢，再按一次下砸。");
        row(3,"暂停  Esc","在练习场暂停，可开启陪练反击，专门练闪避。");
        break;
    case 2:techniques(who);break;
    case 3:
        row(0,"交谈  J","清场后向右走。在街上靠近居民，按击接委托。");
        row(1,"沿街调查","依次找三处标记。按击开始，看屏幕下方提示。");
        row(2,"交付  J","做完三件事，在出口前找到居民，交谈到结束。");
        row(3,"居民支援","交付后恢复生命和能量，还能帮你对付本区首领。");
        break;
    case 4:
        row(0,"选路线","两条路通往同一首领，沿途的任务和敌人会变。");
        row(1,"收集  J","靠近补给再按击。热汤补血，电容回能。");
        row(2,"任务","看清本场目标，留意需要保护或击破的标记。");
        row(3,"商店","每次限买一件。保留代币离开也能获得能量。");
        break;
    default:
        row(0,"破防","首领的黄条是护甲。重击和闪反破甲更快。");
        row(1,"本区诀窍",dueltips[district]);
        row(2,"趁机追打","抓住破绽会清除场上光球，趁这时打出连段。");
        row(3,"爆彩  L","爆彩消耗 100。蓄满 300 可点极，或按 I。");
        break;
    }
    pill(17,398,128,57,DEEP,n?"上一页":"1 / 6",2);
    pill(168,398,283,57,GOLD,n==5?"明白了":"下一页  >>",2);
}
