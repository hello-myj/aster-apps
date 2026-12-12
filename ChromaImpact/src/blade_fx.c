#include "ink.h"
#include "blade.h"
#define VIOLET RGB(137,68,246)
#define ORCHID RGB(229,128,255)
#define FROST RGB(235,252,255)

static int sx(int world){return world-g.cam+g.sx;}
static int sy(int z){return FLOOR+g.sy-z;}
static void shine(int x,int y,int r,Ink c){
    for(int n=-r;n<=r;n++){
        int w=1+(r-mag(n))*(r-mag(n))/max(1,r*3);
        rect(x-w,y+n,2*w+1,1,c);
        rect(x+n,y-w,1,2*w+1,c);
    }
    ball(x,y,2,FROST);
}
// Sample one short ribbon between actual blade tips. The tangent rotates
// with the swing. Endpoints do not move with the camera or actor afterwards.
static void arc(Point a,Point b,int bend,int age){
    int dx=b.x-a.x,dy=b.y-a.y;
    int dist=mag(dx)+mag(dy);
    if(dist<5)return;
    int n=clamp(dist/7,4,24);
    int cx=(a.x+b.x)/2+dy*bend/10,cy=(a.y+b.y)/2-dx*bend/10;
    Point prev=a;
    for(int j=1;j<=n;j++){
        int i=n-j;
        Point cur={(i*i*a.x+2*i*j*cx+j*j*b.x)/(n*n),
                   (i*i*a.y+2*i*j*cy+j*j*b.y)/(n*n)};
        int width=clamp((7-age)*(j+n)/(2*n),1,7);
        int ox=sign(cur.y-prev.y),oy=-sign(cur.x-prev.x);
        if(bend<0){ox=-ox;oy=-oy;}
        if(age<5){
            stroke(prev,cur,width+2,VIOLET);
            stroke(prev,cur,width,ORCHID);
            if(age<3)stroke(prev,cur,max(1,width-2),FROST);
            if(width>=3&&j>n/4){
                int r=width+2;
                stroke((Point){prev.x-ox*r,prev.y-oy*r},(Point){cur.x-ox*r,cur.y-oy*r},1,PINK);
            }
        }else if(j%3)stroke(prev,cur,1,age==5?ORCHID:VIOLET);
        prev=cur;
    }
}

void blade_draw(void){
    if(g.blade.act!=P.act||g.blade.serial!=g.attackSerial)return;
    for(int k=g.blade.n-2;k>=0;k--){
        int bend=g.blade.trail[k].bend;
        if(!bend)continue;
        Point a={sx(g.blade.trail[k+1].x),sy(g.blade.trail[k+1].z)};
        Point b={sx(g.blade.trail[k].x),sy(g.blade.trail[k].z)};
        arc(a,b,bend,k);
    }
}
// Crossing marks are left at the target of the first two teleport cuts.
// They only grow when the corresponding hits have actually taken place.
static void eclipse(int tick){
    int x=sx(g.aimX),y=sy(60);
    for(int i=0;i<2;i++){
        int time=tick-(i?13:5);
        if(time<0)continue;
        int r=tick<34?min(47,12+time*10):min(138,62+6*(tick-34));
        int span=tick<34?2:max(1,44-tick);
        int d=i?-1:1;
        for(int j=-r;j<=r;j++){
            int yy=y+d*j*4/5,w=max(1,span*(r-mag(j))/r);
            rect(x+j,yy-w-2,1,2*w+5,VIOLET);
            rect(x+j,yy-w,1,2*w+1,FROST);
        }
    }
    if(tick>=34&&tick<45){
        shine(x,y,4+(45-tick)*3,ORCHID);
        ring(x,y,(tick-32)*9,2,PINK);
    }
}
void blade_glint(void){
    if(g.blade.act!=P.act||!g.blade.n)return;
    Edge p=blade_frame(P.act,max(0,P.time-1));
    int x=sx(g.blade.trail[0].x),y=sy(g.blade.trail[0].z);
    if(p.hit||p.bend)shine(x,y,p.hit?6:3,ORCHID);
    if(P.guard){
        int j=mag(P.guard%16-8);
        int hx=sx(P.x+p.hx*P.dir-(P.dir<0)),hy=sy(P.z+p.hz);
        shine(hx+(x-hx)*j/8,hy+(y-hy)*j/8,6,BLUE);
        ring(hx,hy,9+j,2,BLUE);
    }
    if(P.act==ULT)eclipse(P.time-1);
}
void blade_crescent(int x,int y,int dir,int age){
    int radius=min(30,age*6);
    for(int i=-radius;i<=radius;i++){
        int w=1+(radius-mag(i))/5;
        int u=x-dir*i*i/max(1,radius);
        rect(u-w,y+i,2*w+2,1,VIOLET);
        rect(u-w/2,y+i,w+1,1,FROST);
    }
    shine(x,y,6,ORCHID);
}
void blade_impact(const Fx *f){
    int t=f->time,x=sx(f->x),y=sy(f->z);
    if(t>11)return;
    // Keep the steel legible at impact. Small, directional chips replace
    // the large fist-shaped burst that used to obscure the entire stroke.
    if(t<6)shine(x,y,(6-t)*(f->force>=4?3:2),GOLD);
    for(int j=0;j<7;j++){
        int dx=((int[]){4,3,-2,5,3,-3,1})[j]*f->dir;
        int dy=((int[]){-4,-1,-3,1,4,3,-5})[j];
        int u=x+dx*t,v=y+dy*t+t*t/8;
        stroke((Point){u,v},(Point){u+dx*2,v+dy},t<6?2:1,j%2?ORCHID:IVORY);
    }
}
