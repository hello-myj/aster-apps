#include "ui.h"
#include "story.h"
typedef struct {int x,y,w,h,id;} Target;
static Target targets[20];
static enum Screen drawn;
static int oldView;
static int count;
static char buf[96];
static const Color tint[]={RGB(0xe94037),GOLD,RGB(0x45c4ff),RGB(0x55ee9a),RGB(0xe89aff)};
static int wave(int phase,int scale){
    int t=phase%1000;
    int a=t%500;
    return (t>=500?-1:1)*a*(500-a)*scale/62500;
}
static void target(int x,int y,int w,int h,int id){
    if(count<20)targets[count++]=(Target){x,y,w,h,id};
}
int hit(int x,int y){
    if(screen!=drawn||viewing!=oldView)return 0;
    for(int k=count-1;k>=0;k--){
        Target b=targets[k];
        if(x>=b.x&&x<b.x+b.w&&y>=b.y&&y<b.y+b.h)return b.id;
    }
    return 0;
}
static void button(int x,int y,int w,int h,int id,Color c,const char *s,int px){
    target(x,y-2,w,h+6,id);
    int dy=pressed==id?3:0;
    int r=h/2;
    box(x,y+4,w,h,r,DEEP);
    box(x,y+dy,w,h,r,c);
    if(c==GOLD||c==MILK)box(x+r-1,y+dy+2,w-2*r+2,2,1,RGB(0xfffbe6));
    mid(x+w/2,y+h/2+dy,px,c==TEAL||c==INK?MILK:INK,s);
}
static void arrow(int x,int y,int dir,int id){
    target(x-25,y-25,50,50,id);
    dot(x,y+2,22,DEEP);
    dot(x,y,22,pressed==id?GOLD:MILK);
    stroke(x-4*dir,y-8,x+5*dir,y,3,INK);
    stroke(x+5*dir,y,x-4*dir,y+8,3,INK);
}
static void sparkle(int x,int y,int offset){
    int r=3+wave(clockMs/2+offset,5);
    if(r>0){star(x,y,r+2,GOLD);star(x,y,r,MILK);}
}
static void sheet(void){
    box(-10,-10,480,480,0,INK);
    FOR(k,8){
        int y=k*61;
        FOR(i,65){
            int x=i*8;
            dot(x,y+wave(i*24+k*63,11),1,SEA);
        }
    }
}
static void home(void){
    art(0);
    sparkle(39,166,120);sparkle(398,54,470);sparkle(307,184,760);sparkle(415,276,110);
    sparkle(41,294,610);sparkle(341,247,340);
    int base=366;
    FOR(i,28)shade(base+i,1,DEEP,i);
    shade(394,76,DEEP,27);
    int n=unlocked();
    const char *name=user.runs[user.recent].rng?"继续采音":n==LEVELS?"重游海岛":n?"下一关":"出发采音";
    button(14,383,202,57,A_START,GOLD,name,24);
    button(225,383,106,57,A_BOOK,MILK,"绘本",24);
    button(340,383,106,57,A_MUSIC,MILK,"唱机",24);
    if(n){
        aster_snprintf(buf,sizeof(buf),"%d / 18",n);
        box(63,351,104,28,14,INK);mid(115,365,18,MILK,buf);
    }
}
static void goal(int x,int type,int n){
    Color c=n?MILK:SKY;
    if(type<=DISC)sprite(type,x+14,50,31);
    else if(type==FOAM){
        dot(x+14,50,13,SKY);dot(x+14,50,10,TEAL);dot(x+10,45,3,MILK);
    }else{
        const char *word=type==ANY?"采集":type==LONG?"五连":"闭环";
        txt(x,50,18,c,word);x+=10;
    }
    if(n){aster_snprintf(buf,sizeof(buf),"%d",n);txt(x+33,50,24,GOLD,buf);}
    else{
        stroke(x+33,50,x+39,56,2,SKY);
        stroke(x+39,56,x+50,44,2,SKY);
    }
}
static int listed(const Path *p,int i){
    FOR(k,p->n)if(p->at[k]==i)return k;
    return -1;
}
static void connect(const Path *p,Color c){
    for(int k=1;k<p->n+p->ring;k++){
        int a=p->at[k-1],b=p->at[k%p->n];
        stroke(cx(a),cy(a),cx(b),cy(b),7,DEEP);
        stroke(cx(a),cy(a),cx(b),cy(b),5,c);
    }
}
static const char *tip(void){
    if(chain.n){
        if(chain.ring)return "闭环！消除所有同类";
        if(chain.n>=6)return "浪花！带走四周伙伴";
        if(chain.n>=3)return "松手或再点末尾消除";
        return "再连相邻的同类";
    }
    if(noticeTime>0)return notice;
    if(freePlay)return "自由采音  ·  不限步数";
    if(showHint>0&&hint.ring)return "跟随光圈，连回起点";
    if(level==0)return "滑过 3 个同类，斜着也行";
    if(level==1)return "收齐上方两种伙伴";
    if(level==2)return "一次连 5 个或更多";
    if(level>=3&&level<6)return "消除泡泡内或旁边的伙伴";
    if(level>=6&&level<9)return "让黑胶落到底行";
    if(level>=9&&level<12)return "连 4 个以上再回起点";
    return (clockMs/4000)%2?"连 6 个可带走四周伙伴":"连回起点可清空同类";
}
static void play(void){
    art(freePlay?max2(1,deck):level/3+1);
    shade(57,359,DEEP,14);
    box(-10,-10,480,83,0,INK);
    box(-10,410,480,60,0,INK);
    box(54,72,352,344,21,SKY);
    box(56,74,348,340,19,DEEP);
    box(59,77,342,334,17,RGB(0x104262));
    int pose=anim?3:chain.n?2:clockMs%3300>3070?1:0;
    sprite(6+pose,39,34+wave(clockMs,2),78);
    if(freePlay){
        txt(84,17,18,SKY,"正在播放");
        txt(84,50,24,MILK,titles[deck]);
        mid(341,17,18,SKY,"已采集");
        aster_snprintf(buf,sizeof(buf),"%d",catchCount);
        mid(341,50,24,GOLD,buf);
        arrow(426,35,-1,A_BACK);
    }else{
        aster_snprintf(buf,sizeof(buf),"%s   %d-%d",islands[level/3],level/3+1,level%3+1);
        txt(84,17,18,SKY,buf);
        const Stage *s=&stages[level];
        goal(84,s->type[0],board->left[0]);
        if(s->amount[1])goal(188,s->type[1],board->left[1]);
        mid(340,17,18,SKY,"步数");
        aster_snprintf(buf,sizeof(buf),"%u / %d",board->moves,s->par);
        mid(340,50,24,grade()==3?GOLD:MILK,buf);
        target(396,6,60,59,A_PAUSE);dot(426,35,23,pressed==A_PAUSE?GOLD:MILK);
        box(417,25,6,20,2,INK);box(429,25,6,20,2,INK);
    }
    const Path *path=chain.n?&chain:showHint>0?&hint:0;
    int age=360-anim;
    FOR(i,N){
        int x=cx(i),y=cy(i);
        box(x-26,y-26,52,52,15,((i+i/6)&1)?RGB(0x195474):RGB(0x184e6d));
        if(board->foam[i]||(anim&&fall.cracked[i]&&age<90)){
            dot(x,y,27,MILK);dot(x,y,25,SKY);
        }
    }
    if(path)connect(path,path->ring?SKY:GOLD);
    FOR(i,N){
        int x=cx(i),y=cy(i),size=48,id=board->tile[i];
        if(anim){
            if(age<104&&!fall.remix){
                id=fall.old[i];
                if(fall.gone[i])size=max2(0,50-age*age/194);
            }else if(fall.drop[i]){
                int t=max2(0,age-104),left=max2(0,210-t);
                y-=fall.drop[i]*56*left*left/44100;
                if(y<82)continue;
                if(t>=210)y+=wave((t-210)*10,3);
                size=min2(size,2*(y-77));
            }
        }
        int k=path?listed(path,i):-1;
        if(k>=0){
            int pulse=chain.n?0:(clockMs/310)%path->n==k?1:0;
            dot(x,y,27+pulse,chain.n?GOLD:MILK);
            dot(x,y,25,chain.n?MILK:RGB(0x268da1));
            size=chain.n?54:48+6*pulse;
        }
        if(id==DISC){
            size=52;
            if(!anim)y+=wave(clockMs+i*84,2);
        }
        sprite(id,x,y,size);
        if(board->foam[i]){dot(x-16,cy(i)-16,4,MILK);dot(x-9,cy(i)-22,2,MILK);}
        if(anim&&fall.gone[i]){
            int d=age/12;
            star(x+d,cy(i)-d,max2(0,8-age/38),MILK);
            star(x-d,cy(i)+d,max2(0,6-age/49),GOLD);
        }
    }
    if(chain.n>=2){
        int a=chain.at[chain.n-1],x=cx(a)<230?431:29,y=cy(a);
        dot(x,y,22,GOLD);
        aster_snprintf(buf,sizeof(buf),"%d",chain.n);mid(x,y,24,INK,buf);
    }
    if(freePlay)button(9,418,73,36,A_FORWARD,TEAL,"切歌",18);
    else button(9,418,73,36,A_MIX,TEAL,"洗牌",18);
    button(378,418,73,36,A_HINT,GOLD,"提示",18);
    mid(230,436,18,chain.n>=3?GOLD:MILK,tip());
}
static void pause_menu(void){
    sheet();sprite(11,230,59,105);
    mid(230,136,32,MILK,islands[level/3]);
    aster_snprintf(buf,sizeof(buf),"第 %d 关    已走 %u 步    金星目标 %d 步",level+1,board->moves,stages[level].par);
    mid(230,174,18,SKY,buf);
    button(54,201,352,53,A_BACK,GOLD,"继续采音",24);
    button(54,268,170,49,A_HELP,MILK,"玩法",24);
    button(236,268,170,49,A_RESTART,MILK,"本关重来",24);
    button(54,330,170,46,A_TUNE,TEAL,user.musicOff?"音乐  关":"音乐  开",18);
    button(236,330,170,46,A_SOUND,TEAL,user.fxOff?"音效  关":"音效  开",18);
    button(54,389,352,47,A_HOME,MILK,"保存并回首页",18);
}
static void help(void){
    sheet();
    mid(230,38,32,MILK,"采音手册");
    const char *lines[]={"滑过至少三个相邻同类，松手消除。","斜线也算。原路滑回可撤销。","也可逐个点，再点末尾确认。","五连算一次，六连还会冲掉四周。","连四个以上回起点，清空同类。","消除泡泡内或上下左右的伙伴。","消除黑胶下方的伙伴，让它落到底。","洗牌用一步，提示免费。","超过目标步数也能通关。"};
    FOR(i,9){
        if(i==3||i==6)box(44,63+i*36,372,1,0,TEAL);
        mid(230,81+i*36,18,i==0||i==4||i==8?GOLD:MILK,lines[i]);
    }
    button(118,398,224,46,A_BACK,GOLD,"知道了",24);
}
static void award(int x,int y,int n){
    FOR(i,3)sprite(1,x+(i-1)*32,y,i<n?32:0);
}
static void story_card(int win){
    int i=win?level:page;
    art(1+i/3);
    if(viewing){target(-10,-10,480,480,A_VIEW);return;}
    target(0,0,460,270,A_VIEW);
    FOR(j,25)shade(256+j,1,DEEP,j);
    shade(281,190,DEEP,30);
    if(win){
        box(12,13,171,42,21,INK);
        aster_snprintf(buf,sizeof(buf),"第 %d 关  ·  %u 步",i+1,board->moves);
        mid(97,34,18,MILK,buf);
        box(313,13,132,42,21,INK);award(379,34,grade());
        sparkle(302,63,80);sparkle(432,75,421);
        if(i%3==2){
            aster_snprintf(buf,sizeof(buf),"唱片入藏  ·  %s",titles[i/3+1]);
            mid(230,295,24,GOLD,buf);
        }else mid(230,295,24,GOLD,islands[i/3]);
    }else{
        arrow(33,34,-1,A_BACK);
        box(72,16,117,36,18,INK);mid(130,34,18,MILK,"轻触看全图");
        box(297,13,148,42,21,INK);
        aster_snprintf(buf,sizeof(buf),"第 %d / 18 页",i+1);mid(371,34,18,MILK,buf);
        aster_snprintf(buf,sizeof(buf),"%s   %d-%d",islands[i/3],i/3+1,i%3+1);
        mid(230,295,24,GOLD,buf);
        if(i>0)arrow(38,424,-1,A_PREV);
        if(i<min2(17,unlocked()))arrow(422,424,1,A_FORWARD);
    }
    if(!win&&!user.stars[i]){
        mid(230,338,24,MILK,"这一页等你写下");
        mid(230,370,18,SKY,"完成采音，翻开阿沫的故事");
    }else{
        mid(230,334,18,MILK,story[i][0]);mid(230,365,18,MILK,story[i][1]);
    }
    if(win){
        button(15,395,101,50,A_HOME,MILK,"首页",18);
        button(125,395,111,50,A_REPLAY,MILK,"再来",18);
        button(245,395,200,50,A_NEXT,GOLD,i==17?"去编曲":"下一关",24);
    }else button(108,396,244,50,A_GO,GOLD,user.runs[i].rng?"继续本关":user.stars[i]?"重玩本关":"开始采音",24);
}
static void album(void){
    sheet();arrow(34,34,-1,A_BACK);
    mid(230,34,32,MILK,"海岛绘本");
    int n=unlocked();
    FOR(i,6){
        int x=19+(i%3)*148,y=78+i/3*168,open=i*3<=n;
        box(x-3,y-3,132,132,14,open?MILK:SEA);
        if(open){
            picture(i,x,y,126,12);target(x-6,y-6,138,164,A_ISLE+i);
            box(x+5,y+95,68,26,13,INK);
            aster_snprintf(buf,sizeof(buf),"%d / 3",min2(n-i*3,3));mid(x+39,y+108,18,MILK,buf);
        }else{
            box(x,y,126,126,12,DEEP);
            dot(x+63,y+53,15,SEA);dot(x+63,y+53,10,DEEP);
            box(x+40,y+51,46,36,7,SEA);dot(x+63,y+68,4,DEEP);
        }
        mid(x+63,y+146,18,open?MILK:SKY,islands[i]);
    }
    int stars=0;FOR(i,18)stars+=user.stars[i];
    aster_snprintf(buf,sizeof(buf),"故事  %d / 18        海星  %d / 54",n,stars);
    mid(230,435,18,GOLD,buf);
}
static void player(void){
    sheet();arrow(34,35,-1,A_BACK);
    mid(230,35,32,MILK,"海边唱机");
    int n=unlocked()/3;
    // The sleeve and label use the same illustration as their chapter.
    int t=radioPaused?0:clockMs;
    dot(292,172,97,DEEP);dot(292,172,94,RGB(0x09172a));
    FOR(i,8){
        int r=89-i*5;
        dot(292,172,r,RGB(0x23364d));dot(292,172,r-1,RGB(0x09172a));
    }
    dot(292,172,42,GOLD);dot(292,172,37,CORAL);dot(292,172,6,MILK);
    dot(292+wave(t/3,27),172+wave(t/3+250,27),4,MILK);
    box(64,79,190,190,12,DEEP);box(61,75,190,190,12,MILK);
    picture(deck?deck-1:6,66,80,180,7);
    mid(230,295,24,MILK,titles[deck]);
    aster_snprintf(buf,sizeof(buf),"曲目 %d / %d    ·    已收录 %d / 6 岛",deck+1,n+1,n);
    mid(230,326,18,SKY,buf);
    box(57,348,346,5,2,SEA);
    if(total)box(57,348,min2(346,elapsed*346/total),5,2,GOLD);
    arrow(39,401,-1,A_PREV);arrow(185,401,1,A_FORWARD);
    button(73,376,78,49,A_TOGGLE,GOLD,radioPaused?"播放":"暂停",18);
    button(218,376,112,49,A_FREE,MILK,"边听边玩",18);
    button(338,376,108,49,A_RECORD,MILK,"我的编曲",18);
}
static void compose(void){
    sheet();arrow(34,34,-1,A_BACK);
    mid(230,34,32,MILK,"八拍小调");
    mid(230,77,18,SKY,"点格子写音符，再点一次留空");
    FOR(j,8){
        int x=48+49*j;
        if(j==beat)box(x-2,101,49,254,14,MILK);
        FOR(row,5){
            int y=105+row*50,n=5-row,selected=user.melody[j]==n;
            box(x,y,45,45,11,selected?MILK:row%2?SEA:TEAL);
            if(selected)sprite(n-1,x+22,y+22,44);
            else dot(x+22,y+22,4,tint[n-1]);
        }
        aster_snprintf(buf,sizeof(buf),"%d",j+1);mid(x+22,369,18,j==beat?GOLD:MILK,buf);
    }
    const char *speed[]={"72 BPM","96 BPM","120 BPM"};
    button(19,393,122,50,A_SPEED,MILK,speed[user.tempo],18);
    button(151,393,158,50,A_LOOP,GOLD,beat<0?"循环试听":"停止",24);
    button(319,393,122,50,A_RESET,MILK,"清空",18);
}
void draw(void){
    if(!begin())return;
    count=0;
    drawn=screen;oldView=viewing;
    switch(screen){
        case HOME:home();break;
        case PLAY:play();break;
        case PAUSE:pause_menu();break;
        case GUIDE:help();break;
        case WIN:story_card(1);break;
        case ALBUM:album();break;
        case BOOK:story_card(0);break;
        case RADIO:player();break;
        case COMPOSE:compose();break;
    }
    if(writeError||silent||(screen!=PLAY&&noticeTime>0)){
        const char *warn=writeError?"存档未写入":silent?"音频不可用":notice;
        int w=width(18,warn)+28;
        box(230-w/2,61,w,32,14,DEEP);mid(230,77,18,GOLD,warn);
    }
    if(present()<0)aster_errfmt("Tidal Records present failed");
}
