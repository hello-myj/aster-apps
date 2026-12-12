#include "campaign.h"
#include "ink.h"
#include "ports.h"
#include "blade.h"
#include "season.h"

const char *const fighterName[]={"苍崎零","燎","朔夜","紫苑","比奈"};
const char *const callSigns[]={"REI","RYO","SAKU","SHION","HINA"};
const char *const styleName[]={"反弹拳套","重装光炮","空战分身","长刀反斩","双星连射"};
const char *const specials[][4]={
    {"回音拳","穿云","坠星","极彩重击"},
    {"地鸣","撞城","震地","双掌日冕"},
    {"风轮","折返","追风","千影流星"},
    {"镜返","瞬切","落月","月蚀十字"},
    {"贯星","退火","星雨","银河齐射"}
};
const char *const moveHelp[][4]={
    {"两次出拳，弹回飞来的光球","突进后挑空，可接空中击","俯冲，落地震退前方敌人","四次冲击，敌人在身后也会中招"},
    {"短暂无敌，向两侧打出地波","冲撞后追加一记重击","落地后震击两次","双手聚光，向面前轰出八段光束"},
    {"腾空连踢，可再跳追击","穿身后回头再踢一次","空中向对手追击三次","交替换边，五次追打同一目标"},
    {"等对手出招，招架成功自动反斩","穿身后转向，追加一刀","挥出两道触地反弹的月光","三次瞬斩后引爆交叉刀痕"},
    {"三发贯穿星弹，可击中多名敌人","朝移动的反方向连射","向下发射弹地的扇形星雨","双手交替追射，最后引爆"}
};
#define LILAC RGB(186,111,255)
#define SUN RGB(255,135,33)
static const Ink tint[]={BLUE,PINK,SUN,LILAC,GOLD};
static int sx(int x){return x-g.cam+g.sx;}
static void ray(int x,int y,int u,int v,int w,Ink color){
    stroke((Point){x,y},(Point){u,v},w,color);
}
static void star(int x,int y,int r,Ink c){
    for(int i=0;i<r;i++){
        int w=(r-i)*(r-i)/(r*3);
        rect(x-w,y-i,2*w+1,1,c);rect(x-w,y+i,2*w+1,1,c);
        rect(x-i,y-w,1,2*w+1,c);rect(x+i,y-w,1,2*w+1,c);
    }
    ball(x,y,r/5,IVORY);
}
// A tapered edge follows the leading fist, foot or blade.
static void sweep(int x,int y,int d,int reach,int lift,int size,Ink c){
    for(int i=-18;i<=18;i++){
        int u=reach*(350-i*i)/350;
        int h=size*(19-mag(i))/19+1;
        int k=y+i*3+lift*u/reach;
        rect(x+d*u-2*h,k,4*h,3,c);
        rect(x+d*u-h,k,2*h,3,IVORY);
    }
}
int move_pose(void){
    int t=P.time,m=P.act;
    if(m==ULT){
        switch(R.fighter){
        case REI:return t<7?4:t<14?5:t<21?6:t<26?8:9;
        case RYO:return t<10?8:t>49?15:9;
        case SAKU:return t>=41?14:(t/10)%2?6:13;
        default:return t>=51?9:(t/4)%2?4:5;
        }
    }
    if(m==DESCENT)return R.fighter==HINA?13:R.fighter==SAKU?6:!P.z?15:t<6?12:14;
    if(m==SHIFT){
        if(R.fighter==HINA)return t%6<3?4:5;
        if(R.fighter==REI&&t>12)return 7;
        return t<6?10:R.fighter==SAKU?6:9;
    }
    switch(R.fighter){
    case SAKU:return t<8?7:13;
    case RYO:return t<12?8:15;
    case HINA:return (t/4)%2?5:4;
    default:return t<12?4:5;
    }
}
static void show_rays(void){
    for(int i=0;i<10;i++){
        if(!g.rays[i].time)continue;
        int u=sx(g.rays[i].x),v=FLOOR+g.sy-g.rays[i].z;
        int dx=g.rays[i].vx,dy=g.rays[i].vz,m=g.rays[i].mode;
        if(u<-74||u>554)continue;
        if(R.fighter==SHION){blade_crescent(u,v,sign(dx),g.rays[i].age);continue;}
        Ink c=m==1?BLUE:m==2?PINK:GOLD;
        int n=m==4?5:3,h=m==0?4:7;
        if(R.fighter==HINA){
            if(g.rays[i].age<=1)continue;
            n=min(n,g.rays[i].age-1);
        }
        for(int j=1;j<=n;j++){
            ray(u-dx*j,v+dy*j,u-dx*(j-1),v+dy*(j-1),h+1-j,c);
        }
        ball(u,v,h+2,BLACK);
        if(m==4||m==1)star(u,v,h+8,c);else ball(u,v,h,c);
        ball(u,v,h-2,IVORY);
    }
}
void technique_draw(void){
    int x=sx(P.x),y=FLOOR+g.sy-P.z-58,d=P.dir,t=P.time,m=P.act;
    int id=R.fighter,u=sx(g.aimX),v=FLOOR+g.sy-65;
    Ink c=tint[id];
    show_rays();
    if(id==SHION||(m==ULT&&g.super))return;
    if(id==HINA&&P.emitTicks&&(P.act==P.emitAct||P.act==LAND)){
        Port p=hina_ports[P.emitPose][P.emitHand];
        int a=x+d*p.x-(d<0),b=y+58-p.z;
        int radius=P.emitTicks*2+1;
        Ink glow=P.emitHand?PINK:GOLD;
        // The star flashes even on point-blank contact. The short flares
        // never start behind the hand or draw a tail across the torso.
        for(int s=-1;s<=1;s+=2)
            ray(a,b,a+d*radius,b+s*radius/2,2,glow);
        star(a+d*(radius/2),b,radius,IVORY);
    }
    if(m==ULT){
        if(id==RYO)ryo_beam();
        if(id==SAKU){
            for(int j=1;j<=2;j++){
                int k=(t/10+j)%2?1:-1;
                int a=u+k*(83+19*j),b=v+40-37*j;
                sprite(hero_sprite(j==1?13:6),a+k*5,b,-k,j==1?SUN:BLUE);
                sprite(hero_sprite(j==1?13:6),a,b,-k,0);
                ray(a,b-46,u,v+18*j,3,j==1?SUN:BLUE);
            }
            if(t>40)star(u,v,(52-t)*6,GOLD);
        }
        if(id==HINA){
            if(t<51){
                int r=19+(t*2)%22;
                ring(u,v,r,2,(t/4)%2?GOLD:BLUE);
                for(int j=-1;j<=1;j+=2)star(u+j*(r+4),v,7,PINK);
            }
            if(t>=51){
                star(u,v,14+(62-t)*6,GOLD);
                ring(u,v,(t-49)*11,5,BLUE);
                ring(u,v,(t-49)*8,2,PINK);
            }
        }
    }else if(m>=ART){
        if(id==RYO&&(m==ART||m==DESCENT)){
            if(t>=11)for(int j=-1;j<=1;j+=2){
                for(int i=0;i<5;i++){
                    int h=max(0,43+i*5-(t-11)*3);
                    slash(x+j*((t-11)*7+i*13),y+58-h,5,h,j*h/3,i%2?PINK:GOLD);
                }
            }
        }else if(id!=HINA&&t<P.span-5){
            int range=95;
            sweep(x,y,d,range,-12+t%8*3,6,c);
            if(id==REI&&m==ART)ring(x,y,74+(t*4)%40,2,BLUE);
            if(m==SHIFT||m==RIPOSTE)
                for(int j=-2;j<3;j++)ray(sx(P.originX),y+j*12,x,y+j*9,2,j%2?c:IVORY);
        }
    }
}
void technique_pad(void){
    int id=R.fighter,k=P.z>6?2:(g.buttons&3)?1:0;
    Ink c=P.cooldown?DIM:g.buttons&(1<<TECH)?IVORY:tint[id];
    slash(1,298,104,45,7,BLACK);
    slash(5,302,95,37,7,c);
    mid(55,306,1,P.cooldown?IVORY:BLACK,specials[id][k]);
    if(P.cooldown){
        int ms=(16*P.cooldown*100+(R.mode==STORY?story_pace():100)-1)/(R.mode==STORY?story_pace():100);
        char b[32];
        aster_snprintf(b,sizeof b,"冷却 %d.%d",(ms+99)/1000,(ms+99)/100%10);
        mid(55,322,1,IVORY,b);
    }else mid(55,322,1,BLACK,k==2?"空中技 U":k?"方向技 U":"专属技 U");
}
