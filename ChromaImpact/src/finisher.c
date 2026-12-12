// Full-body performances on the same stage. The center of every large
// effect comes from the locked world positions in limit.h, not a cutaway.
#include "ink.h"
#include "campaign.h"
#include "season.h"
#include "encore.h"

#define FIRE RGB(255,104,20)
#define SKY RGB(136,247,255)
#define INDIGO RGB(65,32,123)
#define MAUVE RGB(205,132,255)
#define EMERALD RGB(184,255,48)
static const Ink accent[]={BLUE,GOLD,EMERALD,MAUVE,GOLD};
static const int8_t wheel[32]={0,20,38,56,71,83,92,98,100,98,92,83,71,56,38,20,
    0,-20,-38,-56,-71,-83,-92,-98,-100,-98,-92,-83,-71,-56,-38,-20};
static int sin32(int a){return wheel[a&31];}
static int cos32(int a){return wheel[(a+8)&31];}
static int sx(int a){return a-g.cam+g.sx;}
static int ground(void){return FLOOR+g.sy;}
static int focus(void){return sx(g.cut.focus);}
static void seg(int x,int y,int a,int b,int w,Ink c){
    stroke((Point){x,y},(Point){a,b},w,c);
}
static void spark(int x,int y,int r,Ink c){
    if(r<=0)return;
    for(int j=-r;j<=r;j++){
        int w=sq(r-mag(j))/(3*r);
        rect(x-w,y+j,w*2+1,1,c);rect(x+j,y-w,1,w*2+1,c);
    }
    ball(x,y,1+r/7,IVORY);
}
static void streaks(int u,int y,int age,int count,int speed,Ink c){
    if(age<0||age>28)return;
    for(int i=0;i<count;i++){
        int a=(i*7)&31,r=(speed+(i*23)%6)*age;
        int x=u+r*cos32(a)/100,v=y+r*sin32(a)/100;
        int k=clamp(18+3*(i%4)-age,1,24);
        seg(x,v,x+k*cos32(a)/100,v+k*sin32(a)/100,1+(i%3),i%3?c:IVORY);
    }
}
static void lightning(int x,int y,int u,int v,int seed,int n,Ink c){
    int ax=x,ay=y;
    for(int i=1;i<=n;i++){
        int j=i==n?0:((seed*13+i*i*29+3*i)%29)-14;
        int bx=x+(u-x)*i/n+(mag(v-y)>20?j:0);
        int by=y+(v-y)*i/n+(mag(u-x)>20?j:0);
        seg(ax,ay,bx,by,3,c);seg(ax,ay,bx,by,1,IVORY);
        ax=bx;ay=by;
    }
}
static void grit(int x,int y,int t,int speed,Ink c){
    for(int i=0;i<21;i++){
        int k=(t*speed+i*23)%98;
        int b=y-k*(3+i%5)/7;
        int a=x+((i&1)?1:-1)*(20+k/2+i%13);
        slash(a,b,3+(i%5),3,k%6-2,i%3?c:IVORY);
    }
}
// Split the wind around the actors using the same projected helix.
void cyclone_layer(int x,int t,int front){
    int age=t-36;
    if(age<0||age>55)return;
    int power=min(100,min(age*6,(56-age)*11));
    for(int r=0;r<6;r++){
        int h=(age*5+r*41)%246;
        int width=(46+h/3)*power/100;
        int y=ground()-h;
        for(int j=0;j<16;j++){
            int a=j+16*front,b=a+1,n=t*3+r*8;
            int k=1+((n-a)&31);
            if(k>24)continue;
            int x1=x+width*cos32(a)/100,x2=x+width*cos32(b)/100;
            int y1=y+(18*sin32(a)+19*cos32(a))/100;
            int y2=y+(18*sin32(b)+19*cos32(b))/100;
            int w=1+(24-k)/5;
            seg(x1,y1,x2,y2,w+1,front?FIRE:INDIGO);
            if(front||k<15)seg(x1,y1,x2,y2,w,k<8?IVORY:EMERALD);
        }
    }
}
static void scope(int x,int y,int r,int phase,Ink c){
    ring(x,y,r,2,c);
    for(int i=0;i<4;i++){
        int a=phase+8*i;
        seg(x+cos32(a)*(r-8)/100,y+sin32(a)*(r-8)/100,
            x+cos32(a)*(r+7)/100,y+sin32(a)*(r+7)/100,3,IVORY);
    }
    spark(x,y,5,c);
}
static void speed(int t,Ink c){
    for(int i=0;i<27;i++){
        int x=(i*107+t*37)%740-215,y=(i*17%269)+74;
        int l=33+(i*41)%161;
        slash(x,y,l,1+i%3,6,i%5?c:IVORY);
    }
}
static void split_line(int phase){
    int x2=clamp(phase*103,0,480);
    if(phase<0||phase>29)return;
    int w=phase<8?1:max(1,13-(phase-8));
    seg(0,303,x2,303-x2*106/480,w+3,INDIGO);
    seg(0,303,x2,303-x2*106/480,w+1,phase<19?MAUVE:IVORY);
    if(phase<8)spark(min(469,x2),303-x2*106/480,24,IVORY);
}
static void skyfall(int x,int y,int t,int w,Ink c){
    int a=t<0?max(0,6+t):max(0,14-2*t);
    if(!a)return;
    int r=1+w*a/14;
    int bottom=t<0?58+(y-58)*(t+6)/6:y;
    rect(x-r-2,48,r*2+5,bottom-48,c);
    rect(x-r/2,48,r+1,bottom-48,IVORY);
    for(int i=0;i<7;i++)rect(x-r-7+((i*47)%(r*2+15)),48+(t*7+i*174+320)%199,2,25,SKY);
    if(t<0)spark(x,bottom,max(4,r),c);
    else{
        spark(x,y-16,max(9,r+7),IVORY);
        ring(x,y-15,13+t*7,2,c);
        for(int i=-1;i<=1;i+=2)
            seg(x+i*r,y-8,x+i*(w*2-t*2),y-50-t*6,4,c);
    }
}
#include "spectacle.h"
// Shared small primitives for live duels. All inputs are screen coordinates
// and local ticks; these never borrow or advance the player's cutscene.
void impact_glint(int x,int y,int r,Ink c){spark(x,y,r,c);}
void impact_target(int x,int y,int radius,int t,Ink c){scope(x,y,radius,t,c);}
void impact_column(int x,int y,int age,int width,Ink c){
    skyfall(x,y-5,age,width,c);
    touchdown(x,y-7,age,width,c);
}
void impact_sparks(int x,int y,int age,Ink c){streaks(x,y,age,16,5,c);}
void impact_petals(int t,int age){petals(t,age);}
void daybreak_fist(int x,int y,int dir,int target,int clock,int age,bool flash);
static int fuse_time(int t){
    // Coil the fist through three new preparation beats and a short
    // overdrive, keeping the original explosive eight-tick dash.
    if(t<18)return t;
    if(t<56)return 18+(t-18)*16/38;
    if(t<95)return 34+(t-56)*18/39;
    if(t<122)return 52+(t-95)*12/27;
    return t-59;
}
void finish_back(void){
    int h=R.fighter,t=P.time,age=g.cut.age;
    int x=sx(P.x),y=ground(),m=focus();
    // Keep the street, ground plane and action readable throughout.
    if(t>=11&&age<23){
        int step=h==SHION?3:5;
        for(int i=54;i<354;i+=step)rect(0,i,480,1,BLACK);
    }
    if(h==RYO){
        int f=fuse_time(t);
        if(t>=21&&t<123){
            grit(x,y,t,4,GOLD);
            for(int j=-1;j<=1;j+=2){
                int u=x+j*(48+t%7);
                lightning(u,y,u-j*22,y-75-f,t/2+j,7,j>0?FIRE:GOLD);
                rect(x+j*34-4,y+4,10+f/3,2,GOLD);
            }
            if(t>=48){
                for(int j=0;j<4;j++){
                    int a=(t*5+23*j)%96;
                    int u=x+(j&1?1:-1)*(22+14*j);
                    slash(u,y-4-a,5+(t/5)%8,13+a,(j&1?1:-1)*a/3,j%2?FIRE:GOLD);
                }
            }
            if(t>95)ring(x-23,y-55,9+4*(122-t),3,IVORY);
        }else if(t>=124&&age<17)speed(t,age<0?GOLD:FIRE);
        if(f>=67)daybreak_fist(x,y,1,m,t,age,true);
    }else if(h==REI&&t>16&&age<0)event_horizon(m,y-72,t);
    else if(h==REI&&age>=0)negative_wave(m,y-60,age);
    else if(h==SAKU){
        if(t>=35&&t<113)cyclone_layer(m,36+(t-35)%49,0);
        else if(t>=113)cyclone_layer(m,55+t-113,0);
        if(t>=86&&age<16){
            int rise=clamp(142-t,0,30);
            int size=clamp((t-86)*5,0,184);
            if(age>=0)size=184-age*8;
            int px=m-60-rise+max(0,age)*8;
            int py=y-90-2*rise-max(0,136-t)+max(0,age)*2;
            omen(2,px,py,size,0,100,0);
        }
    }else if(h==SHION)lunar_back(t,age);
    else if(h==HINA){
        shower(t,y);
        satellites(t,age);
        if(t>=28&&t<58)for(int i=-1;i<=1;i+=2){
            int u=x+i*15,v=y-P.z-108,dy=(t-28)*13;
            seg(u,v,u+i*dy/4,v-dy,2,i>0?BLUE:GOLD);
            spark(u+i*dy/4,v-dy,12,IVORY);
        }
        for(int i=0;i<g.count;i++)if(g.cut.mask>>i&1){
            int u=sx(g.cut.anchor[i]);
            if(t>32&&age<3)scope(u,y-57,clamp(90-t,18,65),t/2,BLUE);
        }
    }
    rect(0,45,480,7,BLACK);rect(0,369,480,6,BLACK);
}
int finisher_pose(int id,int t){
    switch(id){
    case REI:
        return t<8?10:t<31?160:t<70?161:t<80?4:t<98?161:t<125?162:
               t<136?12:t<141?14:t<173?163:t<188?8:0;
    case RYO:
        t=fuse_time(t);
        return t<8?48:t<16?148:t<26?149:t<34?150:t<44?151:t<54?152:
               t<64?153:t<69?154:t<73?155:t<77?156:t<96?157:t<112?158:159;
    case SAKU:
        if(t<39)return t<11?64:t<25?54:62;
        if(t<111){
            int k=(t-39)%37;
            return k<7?164:k<13?61:k<18?165:k<24?67:k<30?166:167;
        }
        return t<121?164:t<127?165:t<136?66:t<144?166:t<152?167:t<176?69:t<192?62:54;
    case SHION:
        // The actor crosses once. Six new back-view cels carry the
        // blade from full extension to the exact click at DRAW_LOCK.
        return t<11?102:t<31?168:t<DRAW_BEGIN?169:t<61?170:t<64?126:
            t<69?170:t<79?179:t<89?180:t<98?181:t<105?182:
            t<DRAW_LOCK?183:t<213?184:168;
    default:
        if(t<=49)return t<12?118:t<25?172:t<31?116:173;
        if(t<=165)return t%26<7?173:174;
        return t<175?173:t<209?175:172;
    }
}
void finish_actor(void){
    int h=R.fighter,t=P.time,x=sx(P.x),y=ground()-P.z,d=P.dir;
    int k=finisher_pose(h,t);
    if(h==RYO)t=fuse_time(t);
    if(h==RYO&&t>=64&&t<=75){
        int start=g.cut.origin+71-g.cam,dx=x-start;
        for(int j=0;j<3;j++){
            int u=start+dx*j/4;
            sprite(j<2?154:155,u,y-(j<2?0:9),1,(Ink[]){INDIGO,PINK,FIRE}[j]);
        }
    }

    if(h==SAKU&&P.z>25)sprite(k,x-8*d,y-10,d,FIRE);
    if(h==RYO&&t>30&&t<64)sprite(k,x-3,y-2,1,t%7<3?FIRE:GOLD);
    sprite(k,x,y,d,0);
}
// Both sides use the same knuckles and spectral fists. Only a player
// finisher may substitute a full-frame flash for the stage.
void daybreak_fist(int x,int y,int d,int target,int clock,int a,bool flash){
    int t=fuse_time(clock);
    if(t>=16&&t<=63){
        // Sampled knuckle centers on cels 149–153.
        int n=clamp(finisher_pose(RYO,clock)-149,0,4);
        int u=x+d*((int[]){-30,-25,-35,-35,-22})[n]-(d<0);
        int v=y-((int[]){52,55,74,48,72})[n];
        int r=4+(t-16)/3;
        for(int i=0;i<10;i++){
            int angle=t*2+i*7;
            int off=10+(i*19+(68-t)*4)%54;
            int b=u+off*cos32(angle)/100,f=v+off*sin32(angle)/100;
            seg(b,f,(b+u*2)/3,(f+v*2)/3,1+i%2,i%3?GOLD:IVORY);
        }
        ring(u,v,r+3,3,FIRE);ring(u,v,r,2,GOLD);spark(u,v,r+3,GOLD);
        if(t>40)lightning(u,v,x+d*95,y-2,t,8,GOLD);
    }
    if(flash&&t>=64&&t<67&&!save.still){
        if(t==64||t==65)rect(0,51,480,316,IVORY);
        sprite(153,x,y,1,t==66?GOLD:BLACK);
        return;
    }
    if(t<67||a>28)return;
    int n=t<70?0:t<73?1:2;
    int size=((int[]){47,76,119})[n];
    // Palm-sized flare grows into a separate, massive golden afterimage.
    // Align its front with the enemy, then let the impact carry it forward.
    int center=a<0?x+d*(54+size/3):target+d*(-14+max(0,a-8)*13);
    int sy=y-(a<0?88+(t-67)*13:165+min(16,a));
    int edge=center+d*size;
    int base=sy+size*2/3;
    for(int i=0;i<12;i++){
        int height=sy+((t*13+i*27)%119)-59;
        int end=center-d*(36+i%3*12);
        rect(end+(d>0?-93-i*5:-i),height,94+i*6,2+i%3,i&1?FIRE:GOLD);
    }
    if(a>=0&&a<13){
        for(int i=0;i<9;i++){
            int w=(i*11+3)&31;
            seg(edge-d*35,sy,edge+d*(cos32(w)*2-35),sy+sin32(w)*2,4,i&1?IVORY:GOLD);
        }
    }
    sprite(176+n,center-5*d,base+3,d,FIRE);
    sprite(176+n,center,base,d,0);
    if(a>=0){
        streaks(edge-7*d,sy,a,26,6,GOLD);
        if(a<15){
            spark(edge-4*d,sy,48-3*a,IVORY);
            for(int i=-1;i<=1;i+=2)
                lightning(edge-5*d,sy,edge+d*(-37+i*43),sy+126*i,t+i,5,GOLD);
        }
        int r=28+a*7;
        for(int i=-89;i<90;i++){
            if(mag(i)>=r)continue;
            int u=x+d*(78+r-i*i/(2*r));
            rect(u,y-65+i,2,1,IVORY);
        }
    }
}
void impact_crater(int x,int y,int age,Ink c){
    if(age<0||age>36)return;
    for(int k=-1;k<=1;k+=2){
        int length=min(217,age*15+24);
        seg(x,y,x+k*length,y-4,6,c);
        for(int n=0;n<6;n++){
            int dx=length*(n+1)/6;
            int u=x+k*dx;
            int h=max(0,32-4*n-age);
            seg(u,y,u+k*14,y+h,3,BLACK);
            seg(u,y,u+k*10,y+h,1,IVORY);
            if(age>=20)continue;
            int fall=age*(20-age)*(2+n%3)/4;
            slash(u,y-fall,10,6,5*k,n%2?BLACK:c);
        }
    }
}
// A single angled sliver is visible for a fraction of the wind-up.
// No inset can overlap a standing actor or take over the battlefield.
static void insert(int h,int t){
    int first=h==RYO?20:11,stop=h==RYO?83:42;
    if(t<first||t>=stop)return;
    int phase=t-first;
    int w=h==RYO?227:184,hgt=h==RYO?56:50;
    int i=h==RYO?(t<56?0:1):-1;
    int l=min(6,min(phase,stop-t));
    int x=-w-28+(w+32)*l/6;
    int y=62;
    Ink c=accent[h];
    slash(x-3,y-6,w+9,hgt+12,26,BLACK);
    slash(x,y-3,w+2,hgt+6,24,c);
    flash_crop(i,x,y,w,hgt,-8+phase/2,h==SAKU?-1:1);
    for(int j=0;j<3;j++)slash(x+w+8+6*j,y+3,3,hgt-7,21,j==0?IVORY:c);
}
void zenith_draw(void){
    int h=R.fighter,t=P.time,age=g.cut.age;
    int y=ground(),x=sx(P.x),u=focus();Ink c=accent[h];
    if(h==RYO){
        if(fuse_time(t)<67)daybreak_fist(x,y,1,u,t,age,true);
        if(age>=0&&age<24){
            // The physical hit stays in front of the separate spectral fist.
            int px=x+75,py=y-69;
            streaks(px,py,age+1,20,5,GOLD);
            if(age<9){
                spark(px,py,33-3*age,IVORY);
                for(int j=0;j<8;j++){
                    int a=j*4+2;
                    seg(px+cos32(a)/9,py+sin32(a)/9,px+cos32(a)/2,py+sin32(a)/2,3,j%2?GOLD:IVORY);
                }
            }
        }
    }
    if(h==REI){
        if(t>=51&&age<0){
            int r=clamp(147-t,4,48);
            ring(u,y-62,r+5,3,IVORY);spark(u,y-62,10+r,PINK);
            lightning(x+42,y-P.z-60,u,y-62,t,4,BLUE);
            if(t>=94)lightning(x-24,y-P.z-69,u,y-62,t+13,5,PINK);
        }
        if(age>=0&&age<33){
            int r=18+age*14;
            if(r<338)ring(u,y-59,r,6,BLUE);
            int orbit=max(0,r-107);
            if(orbit>12)ring(u,y-59,orbit,4,PINK);
            for(int n=0;n<22;n++){
                int b=n*11,dist=(n*31)%103+max(3,r-97);
                int dx=cos32(b),dy=sin32(b);
                int ox=u+dx*dist/100,oy=y-59+dy*dist/100;
                seg(ox,oy,ox+dx/4,oy+dy/4,2+n%5,dye[n%6]);
            }
            if(age<11)spark(u,y-59,97-age*7,IVORY);
            streaks(u,y-58,age,30,8,SKY);
            impact_crater(x+25,y,age,BLUE);
        }
    }
    if(h==SAKU){
        if(t>=35&&t<113)cyclone_layer(u,36+(t-35)%49,1);
        else if(t>=113)cyclone_layer(u,55+t-113,1);
        if(t>=141&&age<1){
            int foot=y-P.z;
            for(int j=0;j<8;j++){
                int ox=x+44-j*4;
                seg(ox,foot-12,ox-74+j,foot-131,j%2?3:1,j%2?FIRE:IVORY);
            }
        }
        if(age>=0&&age<34){
            impact_crater(u,y,age,EMERALD);
            streaks(u,y-17,age,22,6,FIRE);
            if(age<15)for(int j=-2;j<=2;j++)
                seg(u,y-5,u+j*66,y-142+age*9,5,j%2?IVORY:EMERALD);
        }
    }
    if(h==SHION)shion_front(t,age);
    if(h==HINA){
        if(t>=31&&t<51)for(int i=-1;i<=1;i+=2)spark(x+i*15,y-P.z-106,9,GOLD);
        lock_on(t,age,y);
    }
    if(h==RYO&&age>=2&&age<38){
        impact_crater(x+63,y,age-2,GOLD);
        if(age>8)streaks(focus(),y-12,age-8,19,5,FIRE);
    }
    if(h==SAKU&&t>=60&&t<110){
        int stage=t>=98?98:61;
        streaks(u,y-81,t-stage,12,5,EMERALD);
    }
    insert(h,t);
    rect(0,45,480,7,BLACK);rect(0,368,480,7,BLACK);
    if(t>=4&&age<0){
        int left=max(0,13-t)*25;
        slash(295+left,58,183,39,12,BLACK);
        slash(309+left,61,5,32,9,c);
        text(329+left,65,2,c,finisher[h]);
        rect(297+left,97,179*min(t,g.cut.hit)/g.cut.hit,3,c);
    }else if(age>=0&&age<46&&g.burstDamage){
        char total[24];
        int a=age>33?(age-33)*17:0;
        int left=h==RYO?-11-a:281+a;
        slash(left,59,200,56,11,BLACK);
        text(left+29,66,1,c,"极技  /  总伤害");
        aster_snprintf(total,sizeof total,"%d",g.burstDamage);
        right(left+173,78,3,IVORY,total);
        rect(left+8,114,187,3,c);
    }
}
