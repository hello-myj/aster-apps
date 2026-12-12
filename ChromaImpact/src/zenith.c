#include "season.h"
#include "campaign.h"
#include "ink.h"
#include "palms.h"

const char *const finisher[CREW_COUNT]={"负片归零","破晓一拳","飓风落踵","无声居合","天幕星阵"};
#define FLAME RGB(255,109,22)
#define VIOLET RGB(196,146,255)
#define ICE RGB(188,255,255)
static int screen(int x){return x-g.cam+g.sx;}
static void line(int x,int y,int a,int b,int w,Ink c){
    stroke((Point){x,y},(Point){a,b},w,c);
}
static void gleam(int x,int y,int r,Ink c){
    if(r<1)return;
    for(int i=-r;i<=r;i++){
        int s=sq(r-mag(i))/(r*4);
        rect(x-s,y+i,1+2*s,1,c);
        rect(x+i,y-s,1,1+2*s,c);
    }
    ball(x,y,1+r/7,IVORY);
}
static void bolt(int x,int y,int u,int v,int seed,Ink c){
    int a=x,b=y;
    for(int i=1;i<=6;i++){
        int k=i==6?0:((seed*23+i*49+i*i*7)%23)-11;
        int next=x+(u-x)*i/6+(mag(v-y)>12?k:0),h=y+(v-y)*i/6+k/2;
        line(a,b,next,h,2,c);a=next;b=h;
    }
}
void zenith_button(void){
    int x=234,y=84;
    int t=save.still?10:g.step%48,p=mag(24-t)/6;
    for(int i=-36;i<=36;i++){
        int w=37-mag(i)*3/5;
        rect(x-w,y+i,2*w,1,BLACK);
        if(mag(i)<33)rect(x-w+4,y+i,2*w-8,1,i<28?GOLD:FLAME);
        if(mag(i)<28)rect(x-w+8,y+i,2*w-16,1,i<0?RGB(53,26,64):BLACK);
    }
    for(int d=-1;d<=1;d+=2){
        for(int j=0;j<2;j++)for(int q=-8;q<=8;q++)
            rect(x+d*(41+p+j*7+mag(q)/2),y+q,3,1,j?PINK:GOLD);
    }
    mid(x+1,y-16,3,PINK,"极");mid(x-1,y-19,3,GOLD,"极");
    gleam(x+21,y-25,6+p,IVORY);
}
static int ryo_pose(int t){
    if(t<22)return t<5?0:t<13?1:t<17?2:3;
    if(t>=63)return 7;
    return t<25?4:t<30?5:6;
}
int palm_cel(int t){return palms[ryo_pose(t)].cell;}
int zenith_cel(void){return palm_cel(max(0,P.time-1));}
static void rush(int x,int y,int d,int spread,int t,Ink c){
    for(int n=0;n<16;n++){
        int pos=(n*37+t*21)%371;
        int a=x+d*pos,b=y+((n&1)?1:-1)*(spread+(n*11+t*3)%41);
        line(a,b,a+d*(16+n*3),b,1+n%3,n%3?c:IVORY);
    }
}
static void sun(int x,int y,int r,int t){
    if(r<2)return;
    ring(x,y,r+4,2,FLAME);ball(x,y,r,FLAME);
    ball(x,y,r*4/5,GOLD);ball(x,y,r/2,IVORY);
    gleam(x,y,r+7,IVORY);
    for(int i=-1;i<=1;i+=2){
        int k=(i+2)*13+t*7;
        bolt(x,y,x+i*(r+15+k%16),y+i*(k%35-17),k,GOLD);
    }
}
// The measured hand pivot belongs to the pose, independent of the caster.
void palm_beam(int root,int foot,int d,int t){
    int k=ryo_pose(t);
    int x=root+d*palms[k].x-(d<0),y=foot-palms[k].z;
    if(t<23){
        if(t>1)ring(x,y,9+(22-t)*2,2,BLUE);
        sun(x,y,3+t/2,t);
        return;
    }
    // The narrow throat originates in the gap between the two hands.
    // The wave opens out beyond the fingers. Never paint across the arms.
    if(t>=63)return;
    int width=t>=59?max(2,(63-t)*10):42+t%6;
    int end=d>0?480-x:x;
    for(int i=0;i<end;i++){
        int h=min(width,6+i*2/3);
        int a=x+d*i,jitter=(i/7+t*9)%4;
        rect(a,y-h-jitter,1,h*2+2*jitter,PINK);
        rect(a,y-h*5/6,1,1+h*5/3,FLAME);
        rect(a,y-h*3/5,1,1+h*6/5,GOLD);
        rect(a,y-h/3,1,1+h*2/3,IVORY);
    }
    if(width>12){
        for(int i=0;i<5;i++){
            int pos=(t*19+i*89)%460;
            if(pos<42||pos>=end)continue;
            for(int j=-width;j<=width;j++){
                int u=x+d*(pos+(width*width-j*j)/max(1,4*width));
                rect(u,y+j,3,1,i%2?IVORY:BLUE);
            }
        }
        for(int n=-1;n<=1;n+=2)
            bolt(x+30*d,y+n*34,x+d*end,y+n*width,t+7+n,IVORY);
        rush(x+d*34,y,d,width,t,FLAME);
    }
    sun(x+6*d,y,10+t%4,t);
}
void ryo_beam(void){
    palm_beam(screen(P.x),FLOOR+g.sy,P.dir,max(0,P.time-1));
}
