#include "ink.h"

static const int sway[12]={0,1,2,2,2,1,0,-1,-2,-2,-2,-1};
static int beat;
static char s[112];

static void zone(Box b,bool strike){
    int x=max(0,b.x),y=max(58,b.y),x2=min(480,b.x+b.w),y2=min(417,b.y+b.h);
    if(x2<=x||y2<=y)return;
    Ink shade=strike?RED:RGB(162,40,78);
    int interval=strike?10:18;
    for(int i=y;i<y2;i++){
        int j=x+(1440-i-x+beat)%interval;
        for(;j<x2;j+=interval)rect(j,i,min(x2-j,strike?5:2),1,shade);
    }
    Ink edge=strike?GOLD:RED;
    rect(x,y,x2-x,2,edge);rect(x,y2-2,x2-x,2,edge);
    rect(x,y,2,y2-y,edge);rect(x2-2,y,2,y2-y,edge);
}
static void warnings(void){
    for(int i=0;i<=N;i++){
        if(i<N&&L.mask&&F.hit[i]>=R.u[i].hp)continue;
        Box boxes[4];int count=zones(&R,i,boxes);
        for(int j=0;j<count;j++)zone(boxes[j],v.phase==RETALIATE&&inside(L.end,boxes[j]));
    }
}

static void heart(int x,int y,Ink c){
    ball(x-4,y,5,c);ball(x+4,y,5,c);
    for(int i=0;i<10;i++)rect(x-9+i,y+i,19-2*i,1,c);
}
static void can(int x,int y){
    ball(x,y,23,BLACK);ring(x,y,23,2,IVORY);
    rect(x-10,y-10,20,24,IVORY);rect(x-5,y-15,10,5,GOLD);
    rect(x-9,y-7,18,17,BLACK);
    rect(x-6,y,12,3,MINT);rect(x-1,y-5,3,13,MINT);
}

static void unit(int i){
    const Unit *u=R.u+i;
    if(!u->hp)return;
    int j=0;
    while(j<L.n&&L.ids[j]!=i)j++;
    bool selected=j<L.n;
    bool big=u->kind==BOSS;
    int x=u->p.x,y=u->p.y,r=big?51:32;
    int lift=sway[save.still?0:(beat+i*3)%12];
    int hit=F.hit[i];
    Ink c=dye[u->hue];
    if(v.phase>=BLAST&&hit>=u->hp&&v.phase!=REVEAL)return;
    if(u->kind==REFILL){
        can(x,y+lift);
        if(selected)ring(x,y,27,3,MINT);
        return;
    }
    ball(x,y,r+3,BLACK);
    ball(x,y,r,c);
    ball(x,y,r-5,DEEP);
    if(selected)ring(x,y,r+4,3,IVORY);
    stamp(big?10+R.d:6+u->kind,x,y+lift);
    if(selected){
        ball(x-r+8,y-r+9,13,BLACK);
        ball(x-r+8,y-r+9,11,IVORY);
        aster_snprintf(s,sizeof s,"%d",j+1);
        mid(x-r+8,y-r+3,1,BLACK,s);
    }
    if(!big){
        int left=x-4*u->cap;
        rect(left-3,y+26,u->cap*8+5,12,BLACK);
        for(int n=0;n<u->cap;n++)rect(left+n*8,y+29,7,6,n>=u->hp?DIM:n>=u->hp-hit?IVORY:c);
        if(!selected&&u->wait==1){
            ball(x+24,y-23,11,BLACK);
            ball(x+24,y-23,9,RED);
            mid(x+24,y-29,1,IVORY,"!");
        }else if(!selected){
            ball(x+24,y-23,9,BLACK);
            aster_snprintf(s,sizeof s,"%d",u->wait);
            mid(x+24,y-29,1,IVORY,s);
        }
    }
    // Index colours with distinct silhouettes for players with limited colour vision.
    int bx=x-r+8,by=y+r-11;
    ball(bx,by,11,BLACK);
    if(u->hue==0)ball(bx,by,7,c);
    if(u->hue==1)for(int k=-8;k<=8;k++)rect(bx-8+mag(k),by+k,17-2*mag(k),1,c);
    if(u->hue==2)for(int k=0;k<=14;k++)rect(bx-k/2,by-7+k,k+1,1,c);
}

static void path(Point a,Point b,Ink c,int w){
    stroke(a,b,w+4,BLACK);
    stroke(a,b,w,c);
    stroke(a,b,2,IVORY);
    for(int j=0;j<3;j++){
        int u=(beat*3+j*12)%36;
        ball(a.x+(b.x-a.x)*u/36,a.y+(b.y-a.y)*u/36,3,IVORY);
    }
}
static Point trail(void){
    Point a=R.p,lead=R.p;
    if(!L.n||v.phase>BLAST)return lead;
    for(int j=0;j<=L.n;j++){
        Point b=j<L.n?R.u[L.ids[j]].p:L.end;
        Ink c=j<L.n?dye[R.u[L.ids[j]].hue]:IVORY;
        if(v.phase==RUSH&&j==v.step){
            int u=min(110,v.elapsed);
            lead=(Point){a.x+(b.x-a.x)*u/110,a.y+(b.y-a.y)*u/110};
            path(a,lead,GOLD,13);
            for(int k=1;k<=4;k++)ball(lead.x+(a.x-lead.x)*k/5,lead.y+(a.y-lead.y)*k/5,11-2*k,c);
            break;
        }
        if(v.phase!=BLAST||v.elapsed<145)path(a,b,c,7);
        a=b;
    }
    if(v.phase==BLAST)lead=L.end;
    return lead;
}
static void player(Point p){
    bool idle=!v.phase;
    if(idle||v.phase==RETALIATE){
        if(!idle)p=L.end;
        for(int i=0;i<N;i++)if(R.u[i].hp&&d2(p,R.u[i].p)<sq(53)){
            p.x=clamp(p.x+(p.x<240?47:-47),33,447);
            p.y=clamp(p.y+(p.y<240?38:-38),91,382);
            stroke(p,idle?R.p:L.end,3,IVORY);break;
        }
    }
    int bob=idle?sway[beat]:0;
    ball(p.x,p.y,32,BLACK);
    ring(p.x,p.y,33,3,IVORY);
    stamp(R.hero,p.x,p.y+bob);
    if(idle){
        for(int i=0;i<10;i++)rect(p.x-9+i,p.y-41+i+bob,19-i*2,1,IVORY);
    }
}

static void burst(void){
    int t=v.elapsed;
    for(int i=0;i<N;i++)if(F.hit[i]&&R.u[i].kind!=REFILL){
        int x=R.u[i].p.x,y=R.u[i].p.y;
        Ink c=dye[R.u[i].hue];
        if(!save.still&&t<230){
            ring(x,y,17+t/5,max(1,8-t/30),c);
            for(int j=0;j<10;j++){
                int dx=(j*139%23)-11,dy=(j*75%19)-9;
                Point a={x+dx*(t+30)/34,y+dy*(t+10)/30+t*t/1800};
                stroke(a,(Point){a.x+dx,a.y+dy},j%3+2,j%2?IVORY:c);
            }
        }
        aster_snprintf(s,sizeof s,"-%d",F.hit[i]);
        y-=min(32,t/8);
        mid(x+2,y-12,2,BLACK,s);mid(x,y-14,2,IVORY,s);
    }
    if(F.shock){
        int x=save.still?0:min(0,(t-80)*5);
        slash(55+x,202,338,62,22,BLACK);
        slash(25+x,195,271,6,7,PINK);
        slash(191+x,266,238,6,7,BLUE);
        logo(x+239,208,4,GOLD,"三色爆发");
    }
}

static void hud(void){
    rect(0,0,480,58,BLACK);
    for(int j=0;j<R.life;j++)heart(18+22*j,14,j<R.hp?PINK:DIM);
    aster_snprintf(s,sizeof s,"%s  /  0%d    %s",city[R.d].name,R.room+1,levels[R.d][R.room].name);
    text(10,34,1,IVORY,s);
    if(chief(&R)){
        int hp=R.u[0].hp,cap=R.u[0].cap;
        rect(209,31,118,8,DIM);
        rect(209,31,hp*118/cap,8,IVORY);
        rect(209,31,max(0,hp-F.hit[0])*118/cap,8,PINK);
        aster_snprintf(s,sizeof s,"%s   %d/%d",city[R.d].boss,hp,cap);
        text(212,11,1,GOLD,s);
    }else{
        const char *names[]={"青","红","黄"};
        for(int j=0;j<3;j++){
            int x=214+41*j;
            if((L.mask>>j)&1){ball(x,25,17,dye[j]);mid(x,19,1,BLACK,names[j]);}
            else mid(x,13,2,dye[j],names[j]);
            if(j!=2)mid(x+21,19,1,IVORY,">");
        }
    }
    int left=limit(&R)-R.turn;
    slash(341,8,64,39,6,left>0?DEEP:RED);
    aster_snprintf(s,sizeof s,left>0?"余 %d 笔":"每笔 -1",left);
    mid(376,21,1,left>0?IVORY:BLACK,s);
    rect(423,0,57,56,DEEP);
    rect(442,17,6,22,IVORY);rect(454,17,6,22,IVORY);
    rect(0,55,480,3,dye[R.d]);
    rect(0,417,480,63,BLACK);
    int budget=ink(&R),cost=L.spent;
    if(L.n&&!L.boost)cost+=distance(L.end,R.u[L.ids[L.n-1]].p);
    int leftInk=max(0,budget-cost);
    rect(0,417,480,4,DIM);
    rect(0,417,min(480,480*leftInk/budget),4,L.boost?GOLD:BLUE);
    if(v.drag&&v.finger.y>=420){
        mid(241,438,2,RED,"松手取消");return;
    }
    if(v.drag&&L.mask){
        aster_snprintf(s,sizeof s,"%d 连   %d 击破   %s",L.n,F.kills,F.shock?"三色爆发":"");
        text(14,430,1,F.shock?GOLD:IVORY,s);
        if(F.damage)aster_snprintf(s,sizeof s,"落点危险  -%d",F.damage);
        else aster_snprintf(s,sizeof s,"%s    /    余墨 %d",F.win?"清场":F.block?"护盾抵挡":"落点安全",leftInk);
        text(14,454,1,F.damage?RED:MINT,s);
        right(319,438,2,F.damage?RED:GOLD,"取消");
    }else if(v.phase==RETALIATE){
        aster_snprintf(s,sizeof s,"反击  /  生命 -%d",F.damage);
        text(17,437,2,RED,s);
    }else{
        aster_snprintf(s,sizeof s,"墨 %d    /    %06d    /    %d 笔",budget,R.score,R.turns);
        text(16,431,1,BLUE,s);
        const char *msg="点此看玩法    /    红纹外松手躲避";
        if(!R.d&&!R.room)msg="按住青色，划过红、黄再松手";
        else if(!R.d&&R.room==1)msg="红纹是反击区，击破来源可以消除";
        else if(!R.d&&R.room==2)msg="途中划过白色墨罐可以补墨";
        else if(chief(&R))msg=R.u[0].hp*2<=R.u[0].cap?"第二阶段  /  攻击扩大，每笔补充两名援军":"击破首领即过关    /    三色可重创首领";
        else if(R.d==4)msg="白律的蛛网已加固，优先处理十字红纹";
        else if(R.energy==POWER)msg="右侧爆彩已就绪，开启后无限墨量";
        text(16,455,1,IVORY,msg);
    }
    slash(346,425,123,49,8,R.energy==POWER?GOLD:DEEP);
    mid(411,430,2,R.energy==POWER?BLACK:IVORY,L.boost?"已开启":"爆彩");
    for(int j=0;j<8;j++)rect(363+j*12,460,9,6,j>=R.energy?DIM:R.energy==POWER?BLACK:BLUE);
}
void arena(void){
    beat=save.still?0:(v.clock/100)%12;
    if(v.phase==REVEAL){
        page(-1-min(480,v.elapsed*480/360));
        slash(53,190,352,91,18,BLACK);
        logo(239,199,4,IVORY,chief(&R)?"首领击破":"街灯点亮");
        aster_snprintf(s,sizeof s,"+%d   /   %s",F.points,levels[R.d][R.room].name);
        mid(239,257,1,GOLD,s);
        return;
    }
    page(-1);
    warnings();
    bool tutor=!save.cleared&&!R.d&&!R.room&&!R.turn&&!v.phase&&!v.drag;
    if(tutor){
        path(R.p,R.u[2].p,BLUE,5);
        path(R.u[2].p,R.u[0].p,PINK,5);
        path(R.u[0].p,R.u[1].p,GOLD,5);
    }
    Point p=trail();
    for(int i=0;i<N;i++)unit(i);
    player(p);
    if(tutor){
        int m=save.still?0:v.age%2400;
        int x=150+clamp((m-950)/7,0,90),y=279-clamp((m-300)/7,0,88);
        ring(x,y,19,3,BLACK);ring(x,y,16,3,IVORY);
        ball(x,y,5,IVORY);
        slash(285,215,154,64,10,BLACK);
        mid(366,224,2,IVORY,"一笔连三色");
        mid(366,255,1,GOLD,"从青色圆点开始");
    }
    if(v.drag&&L.n){
        Ink c=F.damage?RED:MINT;
        ring(L.end.x,L.end.y,38,3,c);
        if(d2(v.finger,L.end)>sq(44))stroke(v.finger,L.end,2,RED);
    }
    if(v.phase==BLAST)burst();
    if(L.boost&&v.phase==RUSH&&v.step<2){
        int y=L.end.y<240?308:63;
        slash(-4,y-4,493,108,9,GOLD);
        rect(0,y,480,97,BLACK);
        mug(R.hero,0,y,76,97);
        slash(210,y,59,97,34,BLACK);
        logo(352,y+7,5,IVORY,"爆彩");
        mid(348,y+73,1,dye[R.hero],heroes[R.hero].name);
    }
    if(v.phase==RETALIATE){
        rect(0,58,6,360,RED);rect(474,58,6,360,RED);
        aster_snprintf(s,sizeof s,"-%d",F.damage);
        mid(L.end.x,clamp(L.end.y-69,59,352),3,RED,s);
    }
    hud();
}
