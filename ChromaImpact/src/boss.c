// Chroma Impact - district encounter art. Only the selected bank lives in PSRAM.
#include "ink.h"
#include "unpack.h"

enum { BANK_BYTES=110592, POSES=4, DISTRICTS=6 };
static Ink bank[BANK_BYTES/2];
static unsigned pose_at[POSES];
static Ink *output;
static int stride,loaded=-1;

void boss_target(Ink *dst,int pitch){
    output=dst;
    stride=pitch;
}

void boss_load(int d){
    static const char file[]="/assets/res/encore.bin";
    if(d==loaded)return;
    loaded=-1;
    if((unsigned)d>=DISTRICTS)return;
    int bytes=unpack_length(file,d);
    if(bytes<8||(unsigned)bytes>sizeof bank||(bytes&1))return;
    if(!unpack_asset(file,d,bank,bytes))return;
    unsigned p=0,count=(unsigned)bytes/2;
    for(int i=0;i<POSES;i++){
        pose_at[i]=p;
        if(p+2>count||bank[p]>220||bank[p+1]<32||bank[p+1]>172)return;
        int h=bank[p+1];
        p+=2;
        for(int y=0;y<h;y++){
            int edge=0;
            for(;;){
                if(p>=count)return;
                unsigned run=bank[p++];
                if(run==65535u)break;
                int a=run>>8,n=run&255;
                if(n==0||a<edge||a+n>220)return;
                edge=a+n;
                p+=n;
            }
        }
    }
    if(p==count)loaded=d;
}

static void pose(int id,int x,int bottom,int dir,Ink tint){
    const Ink *p=bank+pose_at[id];
    const int origin=*p++,height=*p++;
    const bool mirror=dir>0;
    for(int y=bottom-height;y<bottom&&y<375;y++,p++){
        while(*p!=65535u){
            int n=*p&255,a=(*p>>8)-origin;
            p++;
            int left=x+(mirror?-a-n:a);
            int lo=max(0,-left),hi=min(n,480-left);
            if(y>=45&&lo<hi){
                Ink *dst=output+y*stride;
                if(tint)rect(left+lo,y,hi-lo,1,tint);
                else if(!mirror)__builtin_memcpy(dst+left+lo,p+lo,(hi-lo)*2);
                else for(int i=lo;i<hi;i++)dst[left+i]=p[n-i-1];
            }
            p+=n;
        }
    }
}

static const Ink trim[]={GOLD,PINK,RGB(201,106,255),MINT,IVORY,BLUE};
static void line(int x,int y,int a,int b,int w,Ink c){
    stroke((Point){x,y},(Point){a,b},w,c);
}
static void glint(int x,int y,int r,Ink c){
    rect(x-r,y,2*r+1,1,c);
    rect(x,y-r,1,2*r+1,c);
    rect(x-1,y-1,3,3,IVORY);
}
static void shard(int x,int y,int h,int s,Ink c){
    line(x,y,x+s,y-h,3,c);
    line(x-3,y-h/3,x+s,y-h,1,IVORY);
    line(x+3,y-h/3,x+s,y-h,1,c);
}

// The shoulder, crown, locomotive stack, crystal fins, double lapels and
// fractured mirror each have their own independent secondary motion.
static void ambient(int k,int x,int y,int dir,int clock,bool furious){
    Ink c=furious?PINK:trim[k];
    switch(k){
    case 0:
        for(int i=0;i<4;i++){
            int age=(clock+9*i)%34;
            int u=x-dir*(48+age),v=y-33-age*2;
            slash(u,v,3,6,dir*2,age>19?RED:GOLD);
        }
        break;
    case 1:
        for(int i=0;i<7;i++){
            int t=(clock+i*19)%54,s=i%2?1:-1;
            int u=x+s*(49+t/2),v=y-15-t*2;
            glint(u,v,3+t%6,i%3?GOLD:c);
        }
        break;
    case 2:
        for(int i=0;i<5;i++){
            int t=(clock+i*8)%40;
            int u=x-dir*(t*2-5),v=y-93-3*t/2;
            int r=4+(20-mag(t-20))/2;
            Ink steam=t>31?DIM:RGB(133,48,202);
            ball(u,v,r+2,BLACK);
            ball(u,v,r,steam);
            ball(u+dir*4,v-4,r/2,steam);
            ball(u+r/4,v-r/2,max(1,r/4),c);
        }
        for(int i=0;i<3;i++)rect(x-dir*48-i*dir*12,y+1,10,2,BLUE);
        break;
    case 3:
        for(int i=-3;i<=3;i++){
            int t=(clock+13*i+52)%29;
            int h=(15+mag(i)*2)*(29-t)/24;
            shard(x+23*i,y+1,h,5*i,c);
        }
        break;
    case 4:
        for(int i=0;i<4;i++){
            int t=(clock+i*13)%51,s=i%2?1:-1;
            int u=x+s*(52+t/4),v=y-13-2*t;
            rect(u,v,9,2,c);
            rect(u+(s>0?8:0),v,1,9,c);
            rect(u+1,v+3,6,1,PINK);
        }
        break;
    case 5:
        for(int i=0;i<6;i++){
            int t=(clock+8*i)%48;
            int u=x+(i%2?1:-1)*(53+mag(24-t)),v=y-18-t*2;
            shard(u,v,11,t%9-4,trim[i]);
        }
        break;
    }
}

static void charge(const Enemy *e,int x,int y,Ink c){
    const int t=e->time,total=max(1,e->span),end=total-t;
    int d=e->dir,r=18+49*end/total,px=x,py=y-72;
    if(e->move==MARK||e->move==HAIL){
        px=clamp(e->mark-g.cam+g.sx,18,462);py=89;
        if(e->move==HAIL){
            glint(px-132,py,9+t/4,c);
            glint(px+132,py,9+t/4,c);
        }
    }else if(e->move==PULSE||e->move==SWEEP||e->move==HOOK){
        px+=d*58;py=y-54;
    }else if(e->move==STOMP||e->move==JUMP_CRASH)py=y-15;
    else if(e->move==TRAIN_RUSH)px+=d*52;
    const Ink hot=end<=8?IVORY:c;
    // Coalescing diamonds mark the exact transition into the attack.
    for(int i=-1;i<=1;i+=2){
        line(px+i*r,py,px+i*(r-9),py-9,3,hot);
        line(px+i*r,py,px+i*(r-9),py+9,3,hot);
        line(px,py+i*r/2,px-7,py+i*(r/2-6),2,hot);
        line(px,py+i*r/2,px+7,py+i*(r/2-6),2,hot);
    }
    if(end<=8)glint(px,py,25,IVORY);
}

static void skid(int x,int bottom,int d,int t,Ink c){
    for(int j=0;j<8;j++){
        int len=18+(j*27+t*7)%59;
        int u=x-d*(44+(j*17+t*9)%36);
        int y=bottom-13-j*14;
        rect(d>0?u-len:u,y,len,j%2?1:3,j%3?c:IVORY);
    }
}
static void impact(int x,int y,int t,Ink c){
    if(t>15)return;
    for(int s=-1;s<=1;s+=2){
        int a=x+s*(35+6*t);
        line(a,y,a+s*22,y-10,4,c);
        line(a-s*8,y,a+s*9,y-22,2,IVORY);
        for(int i=0;i<4;i++){
            int off=9*i+5*t;
            int h=(24-i*3)*t/3-t*t/2;
            shard(x+s*off,y-max(0,h),12-i,s*6,c);
        }
    }
    if(t<8)rect(x-37-8*t,y-3,74+16*t,4,IVORY);
}
static void attack(const Enemy *e,int x,int y,Ink c){
    int t=e->time,d=e->dir;
    switch(e->move){
    case STOMP:impact(x,FLOOR+g.sy,t,c);break;
    case JUMP_CRASH:
        if(t>=14)impact(x,FLOOR+g.sy,t-14,c);
        else for(int i=-2;i<=2;i++){
            int offset=t<7?32:-156;
            int len=10+mag(i)*6;
            line(x+i*18,y+offset,x+i*18,y+offset+len,2,i%2?c:IVORY);
        }
        break;
    case HOOK:
        for(int j=0;j<6;j++){
            int z=j*13-97+t*3;
            int u=x+d*(83-sq(3-j)*3);
            line(u,y+z,u+d*(15-6*j),y+z+13,j==3?6:3,c);
            line(u-d*6,y+z,u+d*(9-6*j),y+z+13,1,IVORY);
        }
        break;
    case PULSE:case SWEEP:
        for(int i=0;i<1+(e->move==SWEEP);i++){
            int u=x+d*(44+t),v=y-(i?118:23);
            ring(u,v,8+t,3,c);
            line(u-d*17,v,u+d*21,v,3,IVORY);
            glint(u,v,9,c);
        }
        break;
    case HAIL:case MARK:{
        int u=e->mark-g.cam+g.sx,n=e->move==HAIL;
        for(int i=-n;i<=n;i++){
            int v=u+i*132;
            int z=FLOOR+g.sy-270+max(0,t-1)*(i?11:13);
            line(v-4,z-27,v,z,3,c);
            line(v+4,z-39,v,z,2,IVORY);
            if(t<10)ring(v,60,6+t*2,2,c);
        }
        break;
    }
    case TRAIN_RUSH:case FLY:
        skid(x,y,d,t,c);
        for(int i=0;i<3;i++){
            int a=x-d*(58+i*30);
            line(a,y-4,a-d*14,y-15,3,GOLD);
        }
        break;
    }
}

void boss_draw(const Enemy *e,int x,int foot){
    const int k=R.d;
    if((unsigned)k>=DISTRICTS)return;
    if(loaded!=k||!output||stride<480){
        sprite(32+k,x,foot,e->dir,0);
        return;
    }
    int d=e->dir,t=e->time;
    int id=0,px=x,y=foot;
    Ink c=e->focus?PINK:trim[k];
    bool cast=e->act==TELL,active=e->act==SWING,dead=e->act==DEAD;
    bool transition=e->act==RECOVER&&e->span==14&&e->focus;
    if(dead||e->act==STUN)id=3;
    else if(cast){
        int w=max(1,e->span);
        id=t*5>=w?1:0;
        px-=d*(8*t/w);
        if(e->span-t<=8&&!save.still)px+=(t&2)?2:-2;
    }else if(active){
        id=2;
        if(e->move==JUMP_CRASH&&t<7)id=1;
        if(e->move!=TRAIN_RUSH)px+=d*max(0,10-t);
    }else if(e->act==RECOVER){
        if(transition)id=t<7?3:1;
        else id=t<4?2:t<e->span/2?3:0;
    }else if(k==2)px+=(g.step%6<3)?1:-1;
    // Reactions are independent of the combat state, including armored hits.
    if(e->flash){
        px-=d*e->flash;
        if(e->flash>=3&&!cast&&!active)id=3;
    }
    if(!dead&&!save.still)ambient(k,px,y,d,g.step,e->focus);
    if(!save.still&&transition)skid(px,y,-d,t,c);
    if(transition){
        ring(px,y-66,38+t*6,3,trim[k]);
        ring(px,y-66,32+t*6,2,PINK);
    }
    if(cast&&e->span-t<=8)pose(id,px-d*4,y-2,d,RED);
    else if(e->flash>0)pose(id,px-d*4,y-1,d,e->flash>2?IVORY:PINK);
    pose(id,px,y,d,e->flash==4?IVORY:0);
    if(cast)charge(e,px,y,c);
    if(active)attack(e,px,y,c);
    if(e->broken&&!dead){
        for(int i=0;i<3;i++){
            int a=(g.step+10*i)%30;
            glint(px+3*a-44,y-130+mag(15-a)/2,4+mag(15-a)/3,GOLD);
        }
    }
    if(dead&&!save.still){
        for(int j=0;j<10;j++){
            int s=(j&1)?1:-1;
            int u=px+s*((j+5)*t/4);
            int z=y-57-j*6-4*t+t*t/8;
            shard(u,z,13-j,s*5,(j&2)?c:IVORY);
        }
    }
}
