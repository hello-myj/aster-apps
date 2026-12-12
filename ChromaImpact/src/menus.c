#include "ink.h"
#include "campaign.h"
#include "season.h"
static char s[128];
static const char *const ranks[]={"-","B","A","S"};
static void header(const char *name,const char *en){
    rect(0,0,480,55,BLACK);
    slash(-10,0,74,54,9,BLUE);
    text(15,14,2,BLACK,"<<");
    text(89,15,2,IVORY,name);
    right(459,21,1,GOLD,en);
    rect(0,53,340,3,PINK);rect(340,53,140,3,GOLD);
}
static void title(void){
    page(0);
    int t=save.still?0:v.clock/160;
    slash(-25,38,329,95,17,BLACK);
    dots(1,40,278,86,DEEP);
    slash(-8,27,266,22,9,BLUE);
    text(18,32,1,BLACK,"CHROMA NIGHTWALK    /    1.4");
    logo(145,55,5,IVORY,"極彩夜行");
    slash(226,111,188,81,19,BLACK);
    slash(235,106,186,76,19,PINK);
    logo(332,108,6,GOLD,"重击");
    slash(178,184,229,23,6,BLACK);
    mid(295,189,1,IVORY,"C H R O M A    I M P A C T");
    pill(403,12,57,39,DEEP,"设置",1);
    const char *options[]={"角色","试炼","相册","电台"};
    for(int i=0;i<4;i++)pill(10+118*i,245,97,46,i==0?BLUE:DEEP,options[i],2);
    for(int i=0;i<13;i++){
        int x=(i*59+480-t*6%480)%480,y=212+(t*9+i*25)%95;
        stroke((Point){x,y},(Point){x-6,y+9},1,i%2?BLUE:IVORY);
    }
    slash(51,320,380,64,13,PINK);
    pill(48,313,374,62,GOLD,save.active?"继续街战":"立即开打",3);
    for(int i=0;i<3;i++)slash(361+13*i,331,7,25,8,(t/2)%3==i?PINK:BLACK);
    if(save.active){
        aster_snprintf(s,sizeof s,"%s    /    %s  %d-%d    /    %s",fighterName[R.fighter],zones[R.d].name,R.d+1,R.leg+1,R.hard?"硬派":"标准");
        slash(69,384,337,18,5,BLACK);mid(240,387,1,IVORY,s);
    }
    const char *buttons[]={"街区","练习","无尽","出招"};
    for(int i=0;i<4;i++)pill(10+i*118,405,95,53,DEEP,buttons[i],2);
}
static void map(void){
    page(0);header("街区","DISTRICT  SELECT");
    int d=v.d;
    slash(-20,83,230,28,6,GOLD);
    aster_snprintf(s,sizeof s,"0%d   /   %s",d+1,zones[d].en);
    text(17,91,1,BLACK,s);
    slash(-20,111,333,77,10,BLACK);
    logo(136,116,5,IVORY,zones[d].name);
    sprite(32+d,367,258,-1,0);
    slash(18,255,425,47,10,BLACK);
    if(v.toast)mid(236,273,1,GOLD,save.active?"再次点击将替换当前街区进度":"先通过这一区的标准难度");
    else{
        aster_snprintf(s,sizeof s,"首领  %s    /    %06d    /    %s",zones[d].boss,save.high[v.hard][d],ranks[save.rank[v.hard][d]]);
        mid(240,272,1,IVORY,s);
    }
    slash(-8,202,237,35,7,BLACK);
    text(12,213,1,save.allies&(1u<<d)?MINT:GRAY,save.allies&(1u<<d)?"已结盟":"待结盟");
    for(int i=0;i<2;i++){
        int x=69+i*76;
        Ink c=save.paths&(1u<<(2*d+i))?(i?PINK:BLUE):DIM;
        slash(x,207,67,23,4,c);mid(x+35,212,1,BLACK,i?"强袭线":"救援线");
    }
    rect(0,314,480,166,BLACK);
    for(int i=0;i<6;i++){
        int x=14+i*76;
        slash(x,325,64,51,7,d==i?dye[i]:DEEP);
        aster_snprintf(s,sizeof s,"0%d",i+1);
        mid(x+35,338,2,d==i?BLACK:i>save.cleared?DIM:IVORY,s);
    }
    pill(15,402,145,55,DEEP,v.hard?"硬派":"标准",2);
    pill(184,402,267,55,d>save.cleared?DIM:GOLD,d>save.cleared?"未解锁":"出击  >>",2);
}
static void story(void){
    page(55);
    header(zones[R.d].name,R.room==2?"BOSS  /  FIGHT":"ON  THE  ROAD");
    rect(0,375,480,105,BLACK);
    text(19,387,2,GOLD,R.room==2?zones[R.d].boss:"苍崎零");
    text(20,424,1,IVORY,R.room==2?zones[R.d].warn:zones[R.d].line);
    right(456,450,1,BLUE,"轻触开战  >>");
}
static void settings(void){
    rect(0,0,480,480,BLACK);header("设置","OPTIONS");
    const char *labels[]={"音乐","打击音效","震屏","主线配乐"};
    int off[]={save.mute,save.quiet&MUTE_FX,save.still,0};
    for(int i=0;i<4;i++){
        int y=80+i*65;
        slash(22,y,423,53,13,DEEP);
        if(i==1){
            for(int j=0;j<2;j++){
                bool muted=(save.quiet&(j?MUTE_ACTORS:MUTE_FX))!=0;
                text(42+199*j,y+14,2,IVORY,j?"喊声":"音效");
                pill(130+193*j,y+6,90,41,muted?GRAY:BLUE,muted?"关":"开",2);
            }
            continue;
        }
        const char *value=i==3?(save.vocals?"含人声":"纯音乐"):(off[i]?"关":"开");
        text(50,y+14,2,IVORY,labels[i]);pill(311,y+6,113,41,off[i]?GRAY:BLUE,value,2);
    }
    slash(22,334,423,48,13,DEEP);
    text(50,347,2,IVORY,"战斗速度");
    pill(311,338,113,39,BLUE,save.pace==2?"100%":save.pace?"85%":"70%",2);
    pill(44,387,381,60,GOLD,"完成",2);
}
static void pause_screen(void){
    rect(0,0,480,480,BLACK);
    header("暂停","TIME  OUT");
    aster_snprintf(s,sizeof s,"%s  /  最长 %d 连  /  闪反 %d  /  %s",zones[R.d].name,g.peak,g.perfect,modName[R.mod]);
    mid(240,76,1,BLUE,s);
    if(R.mode==STORY){
        int n=0;
        for(int i=0;i<MODS;i++)if(equipped(i))text(247+97*n++,98,1,GOLD,gear[i].name);
        aster_snprintf(s,sizeof s,"%s  /  代币 %d   %s",fighterName[R.fighter],R.coins,R.favor?"有居民支援":"");
        text(42,98,1,IVORY,s);
    }
    const char *buttons[]={"继续",R.mode==TRAIN?(g.practice?"关闭陪练反击":"开启陪练反击"):"出招表","设置",R.freewalk?"回到街口":"重试本场","返回标题"};
    for(int i=0;i<5;i++)pill(52,122+66*i,364,50,i?DEEP:GOLD,buttons[i],2);
    mid(240,457,1,GRAY,R.mode==STORY?(R.freewalk?"已保存到当前位置":"战斗从本场开头继续"):"本次挑战将在返回标题后结束");
}
static void draft(void){
    page(0);header("搭档支援","PICK  ONE");
    slash(34,64,405,27,7,BLACK);
    mid(239,72,1,GOLD,"搭档仅提供支援，通关后单挑获胜可招募");
    for(int i=0;i<3;i++){
        int k=(R.d+i)%5+1,y=110+112*i;
        rect(19,y,442,102,BLACK);
        mug(k,-48,y+3,65,96);
        slash(120,y+1,78,100,22,BLACK);
        text(159,y+17,2,dye[k],modName[k]);
        text(153,y+62,1,IVORY,modInfo[k]);
    }
}
static void results(void){
    bool won=v.scene==VICTORY;
    if(won){page(54);rect(0,374,480,106,BLACK);}
    else page(0);
    header(zones[R.d].name,won?"DISTRICT CLEAR":"K.O.");
    slash(-35,86,316,72,20,BLACK);
    logo(147,89,5,IVORY,won?"夺回街区":R.mode==TRIAL&&R.side==1?"对决落败":"夜行中断");
    if(won){ball(375,120,49,GOLD);mid(375,84,6,BLACK,ranks[medals()]);}
    slash(16,215,426,136,19,BLACK);
    text(52,231,1,GOLD,won?zones[R.d].end:R.mode==ARCADE?"无尽挑战结束。":"蓄力重拳能破防。注意留一次闪避躲开反击。");
    aster_snprintf(s,sizeof s,"%06d",won?R.score:g.score);
    text(49,257,3,IVORY,s);
    if(R.mode==ARCADE)aster_snprintf(s,sizeof s,"第 %d 波    /    最高 %d    /    最长 %d 连",R.level+1,save.endless,g.peak);
    else aster_snprintf(s,sizeof s,"%d 次命中    /    最长 %d 连    /    极限闪避 %d 次",
            won?R.total:g.total,won?R.best:g.peak,won?R.perfect:g.perfect);
    text(46,315,1,IVORY,s);
    if(won)rect(0,351,480,25,BLACK);
    if(!won&&R.mode==TRIAL&&R.side==1){rect(0,351,480,29,BLACK);mid(240,357,1,GOLD,"通关记录已保留，稍后可在角色页重新挑战");}
    if(!won&&R.mode==STORY&&!R.hard&&R.hp<45)mid(240,360,1,MINT,"重试本场会恢复至 45 生命");
    if(won){
        aster_snprintf(s,sizeof s,"%s    /    已结识 %d 位盟友    /    战斗 %d 分 %02d 秒",
            branch_names[R.d][R.path],allies(),R.seconds/60,R.seconds%60);
        mid(240,358,1,MINT,s);
    }
    if(won){
        pill(9,392,92,64,DEEP,"标题",2);
        pill(119,392,108,64,BLUE,challenge_open(R.d)?"招募":"试炼",2);
        pill(245,392,212,64,GOLD,R.d==5?"黎明":"下一区",2);
    }else{
        pill(20,392,154,64,DEEP,R.mode==TRIAL?(R.side==1?"稍后":"试炼"):"标题",2);
        pill(201,392,246,64,GOLD,R.mode!=ARCADE?"重试本场":"再来一次",2);
    }
}
void menus(void){
    switch(v.scene){
    case RADIO:radio_screen();break;
    case CREW:crew_screen();break;
    case ALBUM:album_screen();break;
    case MEMORY:memory_screen();break;
    case TITLE:title();break;
    case MAP:map();break;
    case INTRO:story();break;
    case PAUSE:pause_screen();break;
    case GUIDE:guide_screen();break;
    case CHRONICLE:if(v.film)film_draw();else chapter_screen();break;
    case TRIALS:frequency_screen();break;
    case BRIEF:brief_screen();break;
    case PRIZE:if(R.side==1)joined_screen();else prize_screen();break;
    case CHALLENGE:challenge_screen();break;
    case SWAP:swap_screen();break;
    case FORK:fork_screen();break;
    case SHOP:shop_screen();break;
    case SETTINGS:settings();break;
    case DRAFT:draft();break;
    case LOST:case VICTORY:results();break;
    case ENDING:
        page(0);
        slash(-20,231,484,154,27,BLACK);
        logo(236,251,4,IVORY,allies()>=6?"七人的合影":"新弦月的黎明");
        mid(232,322,1,BLUE,allies()>=6?"六张相片拼起来，缺席七年的她，终于又站在大家中间。":"还有几条街没走完。也许有人记得她从前的模样。");
        mid(234,351,1,GOLD,"FIN   /   轻触返回");
        if(!save.mute){
            const char *line=lyric(v.nowPlaying,v.playback);
            if(line){rect(0,414,480,45,BLACK);mid(240,424,2,IVORY,line);}
        }
        break;
    default:break;
    }
}
