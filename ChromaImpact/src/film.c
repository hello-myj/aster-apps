// All poses and effects derive from a millisecond clock. Drawing a reel
// does not mutate combat state or require file access.
#include "season.h"
int film_length(void){
    if(R.phase==105)return 4720;
    return R.phase==103?3880:((const int[]){4060,4090,3860,4280,4080,4440})[clamp(R.d,0,5)];
}

#ifndef IMPACT_LOGIC_ONLY
#include "ink.h"
#include "script.h"

static int t,shift;
static int ramp(int a,int b,int l,int h){
    return l+(h-l)*clamp(t-a,0,b-a)/(b-a);
}
static int ease(int a,int b,int l,int h){
    int p=ramp(a,b,0,256);
    return l+(h-l)*(p*p*(768-p*2)>>16)/256;
}
static int leap(int a,int b,int size){
    int p=ramp(a,b,0,256);
    return size*p*(256-p)/16384;
}
static int wave(int a,int r){
    static const signed char sine[32]={0,6,12,18,23,27,30,31,32,31,30,27,23,18,12,6,
                                     0,-6,-12,-18,-23,-27,-30,-31,-32,-31,-30,-27,-23,-18,-12,-6};
    return sine[(unsigned)a&31]*r/32;
}
static void line(int x,int y,int a,int b,int w,Ink c){
    stroke((Point){x,y},(Point){a,b},w,c);
}
static void gleam(int x,int y,int n,Ink c){
    if(n<1)return;
    line(x-n,y,x+n,y,2,c);rect(x-1,y-n,3,n*2,c);ball(x,y,max(1,n/4),IVORY);
}
static void sparks(int x,int y,Ink c,int birth){
    int a=(t-birth)/10;
    if(t<birth||a>=60)return;
    if(a<24)ring(x,y,9+a*4,max(1,7-a/3),a<5?IVORY:c);
    for(int j=0;j<22;j++){
        int dx=wave(j*9,21+j%6*5),dy=wave(j*9+8,20+j%5*4)-11;
        int px=x+dx*a/7,py=y+dy*a/7+a*a/20;
        line(px,py,px+dx*(60-a)/120,py+(dy+a/2)*(60-a)/120,1+j%3,j%3?c:IVORY);
    }
}
static void cel(int k,int x,int foot,int dir,Ink edge){
    sprite(k,x-dir*3,foot+2,dir,BLACK);
    sprite(k,x+dir*2,foot-2,dir,edge);
    sprite(k,x,foot,dir,0);
}
static void trail(int x,int y,int d,Ink c){
    for(int j=0;j<16;j++){
        int u=(j*29+t/5)%141;
        rect(x-d*u-(d>0?60:0),y+(j*37%95)-45,15+j*3,1+j%2,j%4?c:IVORY);
    }
}
// A diagonal moving gutter holds an action close-up beside the original print.
static int gutter(int side,Ink c){
    int x=side*(ease(550,1100,283,0)+ease(2860,3490,0,283));
    int left=side>0?243:-40;
    slash(x+left-5*side,80,276,320,39*side,c);
    slash(x+left,80,276,320,39*side,BLACK);
    int origin=x+(side>0?323:5);
    dots(origin,123,147,82,DEEP);
    for(int i=0;i<8;i++)slash(origin-33*side,359+i*5,158-i*11,2,1,i?DEEP:c);
    return x;
}
static void storm(void){
    for(int i=0;i<52;i++){
        int p=(i*173+t*(2+i%3)/3)%359;
        int x=(i*47+603-p*2/5)%507;
        line(x,p+59,x-5-i%8,p+74+i%17,i%7?1:2,i%5?GRAY:IVORY);
    }
    for(int j=0;j<15;j++){
        int y=348+(j*27)%50;
        int x=(j*181+t/7)%515-27;
        rect(x,y,8+wave(t/48+j,6),2,j%4?BLUE:PINK);
    }
}
static void beacon(void){
    int a=gutter(1,BLUE),x=a+426,y=258+wave(t/47,4);
    rect(x-24,y+20,48,120,DEEP);
    for(int i=0;i<4;i++)slash(x-21,y+31+21*i,24,17,12,GOLD);
    ball(x,y,36,DIM);ball(x,y,30,BLACK);ball(x,y,24,t<2010?DEEP:BLUE);
    ring(x,y,36,3,IVORY);
    int u=260+ease(1080,1900,-42,96)+a;
    int f=358-leap(1420,2290,52);
    if(t<2350){
        if(t>1300)trail(u-17,f-44,1,BLUE);
        int id=t<1440?2+t/94%2:t<1740?12:t<1940?10:9;
        cel(id,u,f,1,BLUE);
    }else cel(t<2550?15:0,u-18,358,1,BLUE);
    if(t>=2010){
        int rise=wave((t-2010)/29,65);
        for(int i=-2;i<=2;i++)line(x,y,0,y+rise+i*13,2,i?BLUE:IVORY);
        ball(x,y,17,IVORY);gleam(x,y,43,IVORY);
        sparks(x,y,BLUE,2010);
        gleam(404+shift,161,10+wave(t/31,7),GOLD);
        for(int i=0;i<8;i++)rect(291+i*12,338+i*6,8+wave(i+t/24,6),2,IVORY);
    }
}
static void hoist(void){
    int down=ramp(1020,2010,0,256);
    int y=77+down*down*218/65536-leap(2010,2360,26)-leap(2360,2590,8);
    int x=282+shift+wave(t/45,12);
    for(int s=-1;s<=1;s+=2){
        int u=x+62*s;
        rect(u-3,80,7,y-79,BLACK);
        for(int j=y;j>78;j-=14)ring(u,j,5,2,GRAY);
    }
    rect(x-84,y-16,168,29,BLACK);
    for(int i=-4;i<4;i++)slash(x+i*18,y-13,11,23,14,GOLD);
    rect(x-6,y+13,13,20,BLACK);
    ring(x+9,y+35,16,7,GOLD);
    rect(x+13,y+16,19,18,BLACK);
    if(t>=2010){
        sparks(x+9,344,GOLD,2010);
        int r=ramp(2010,3000,0,420);
        for(int j=0;j<3;j++)rect(x-r,352+j*8,r*2,4-j,j?BLUE:IVORY);
    }
    gleam(284+shift,185,t<1800?10+wave(t/24,6):22+wave(t/20,4),GOLD);
    int u=ease(1430,2220,533,96)-ease(2660,3210,0,201);
    if(t>1400&&t<2220)trail(u+28,310,-1,BLUE);
    if(t>1400&&t<3210)cel(t<2180?14:t<2480?15:0,u,384-leap(1560,2230,91),t<2180?-1:1,BLUE);
}
static void shoe(int x,int y,int dir){
    int l=x-24;
    rect(l-3,y-22,53,25,BLACK);
    ball(x+dir*18,y-11,13,BLACK);
    ball(x+dir*18,y-11,10,IVORY);
    rect(l,y-19,44,17,RED);
    rect(x-dir*11-11,y-30,22,20,PINK);
    rect(x-dir*11-11,y-30,22,4,IVORY);
    rect(l,y-5,50,5,IVORY);
    for(int i=0;i<3;i++)line(x+dir*(3*i-4),y-21+i*4,x+dir*(3*i+4),y-24+i*4,2,IVORY);
}
static void shoes(void){
    for(int j=0;j<4;j++){
        int x=shift+(int[]){75,60,441,311}[j],y=(int[]){123,194,317,217}[j];
        if(((t/196+j)&1)==0)gleam(x,y,12,GOLD);
    }
    int a=gutter(-1,PINK);
    // Lamp reflections travel over the empty dance floor in the glass.
    for(int j=0;j<3;j++){
        int x=a+22+j*51;
        ball(x+12,143,8,j%2?GOLD:PINK);
        line(x+12,154,x+23+wave(t/61+j*9,20),216,2,j%2?GOLD:PINK);
        for(int i=0;i<7;i++)
            rect(x+wave(t/48+i,7),346+i*4,16+wave(t/38+i,12),1,j%2?GOLD:PINK);
    }
    for(int j=0;j<2;j++){
        int beat=t/20-6*j;
        int h=max(0,wave(beat,30));
        int x=a+63+j*74+wave(beat+4,10);
        int y=318+10*j-h-leap(1850,2360,22);
        if(!h)rect(x-32,y+5,64,2,PINK);
        shoe(x,y,j?-1:1);
        if(h>22)gleam(x+13,y-24,7,GOLD);
    }
    if(t>=2010){
        int dist=ramp(2010,2360,0,480);
        slash(0,342,dist,5,8,RED);rect(0,350,dist,2,IVORY);
        sparks(a+112,338,PINK,2010);
    }
    for(int j=0;j<8;j++)rect(a+27+j*20,229,8,8+wave(t/29+j*3,7),j%3?PINK:GOLD);
}
static void marquee(void){
    for(int j=0;j<7;j++){
        int x=(j*79+t/3)%565-54;
        int h=66+wave(t/40+5*j,47);
        slash(x,400-h,16,h,41,j%2?PINK:GOLD);
    }
    int x=ease(380,1620,584,359)+ease(2110,2810,0,232);
    int foot=351+wave(t/67,8)-leap(2010,2790,60);
    if(t<3200)cel(33,x,foot,-1,PINK);
    int p=ease(1170,1950,-83,194);
    if(t>=1180&&t<1960)trail(p,321,1,PINK);
    if(t>1100&&t<3020){
        int pose=t<1570?40+t/77%2:t<1780?46:t<1960?144:146;
        cel(pose,p+ease(2320,3030,0,-296),374,1,GOLD);
    }
    if(t>=1870&&t<2560){
        for(int i=0;i<5;i++)line(281,302,480,171+i*57,12-i*2,i%2?GOLD:PINK);
    }
    sparks(279,305,GOLD,2010);
    if(t>2500)gleam(101+shift+(t-2500)%725/3,276+(t-2500)%725/9,16,IVORY);
}
static void rails(void){
    for(int k=0;k<20;k++){
        int x=(k*157+1980-t*3/4%650)%650-100;
        int y=123+13*k;
        line(x,y,x+43+11*(k%4),y-19-(k%4)*5,1+k%2,k%3?GOLD:IVORY);
    }
}
static void last_train(void){
    int x=ease(515,1800,561,293)-ease(2150,3340,0,651),y=275;
    if(x< -310)return;
    int a=x-278;
    rect(a,y,516,117,BLACK);rect(a,y+5,511,103,DEEP);
    rect(a,y+12,511,6,BLUE);rect(a,y+87,511,8,PINK);
    for(int j=0;j<5;j++){
        int k=x+(j-2)*105;
        rect(k-42,y+27,84,44,BLACK);
        rect(k-39,y+30,78,38,j==2?GOLD:DIM);
        slash(k+8,y+31,11,36,14,IVORY);
        rect(k-4,y+28,6,42,DEEP);
        ball(k,389,10,BLACK);
    }
    int u=x-4,v=y+30;
    for(int i=0;i<11;i++){
        int dy=wave(t/32-i,9);
        rect(u+i*7,v-11+dy,10,9,i%3?RED:PINK);
    }
    if(t>1520&&t<2130)gleam(u,v,18,GOLD);
    int px=ease(745,2000,-80,228)+min(0,x-293);
    int bottom=355-leap(1250,2180,38);
    if(t<2050)line(px+24,bottom-99,364+shift,99,2,IVORY);
    cel(t<1250?56+t/86%2:t<1810?61:63,px,bottom,1,GOLD);
    sparks(u,v,GOLD,2010);
}
static void engine(void){
    int x=271+shift;
    for(int j=-1;j<=1;j++){
        int u=x+77*j,y=223+(j?25:0)+j*10;
        gleam(u,y,11+wave(t/23+j,8),BLUE);
        if(t>1080&&t<2100)line(u,y,u+162*j,395,4,IVORY);
    }
    int a=ease(715,2260,565,127)-ease(2260,2800,0,309);
    if(t>680&&t<2860){
        trail(a,318,-1,PINK);
        cel(34,a,386,-1,BLUE);
    }
    int s=ease(1410,2630,-58,562);
    if(t>1380&&t<2650)cel(t<1660?64:t<2080?61:67,s,374-leap(1590,2510,155),1,GOLD);
    sparks(159,342,GOLD,2010);
    for(int i=0;i<15;i++){
        int u=(i*379+t*(2+i%3))%601-70;
        rect(u,351+i*3,22+i*3,1+i%2,i%2?GOLD:IVORY);
    }
}

static void tide(int level,Ink c){
    for(int j=0;j<60;j++){
        int h=level+wave(j+t/33,7)+wave(2*j-t/20,3);
        rect(j*8,h,8,400-h,DEEP);
        rect(j*8,h,8,5,c);
        if(j%3)rect(j*8,h+6,8,2,IVORY);
        if(j%4==0&&h<378)rect(j*8,h+14+wave(j+t/42,6),16,2,c);
    }
    for(int j=0;j<26;j++){
        int x=(j*137+t*(1+j%3)/8)%539-58,y=level+19+j*53%117;
        if(y<399)rect(x,y,26+wave(t/29+j,21),1+j%2,j%5?DIM:c);
    }
}
static void print_hand(int x,int y,int scale,Ink c){
    ball(x,y,14*scale,c);
    for(int i=0;i<4;i++){
        int u=x+(i*7-10)*scale;
        int h=(i==1?28:i==3?18:24)*scale;
        line(u,y-scale*8,u+scale*(i-2),y-h,5*scale,c);
        ball(u+scale*(i-2),y-h,2*scale,c);
    }
    line(x-scale*8,y,x-scale*19,y-scale*12,7*scale,c);
    ball(x-scale*19,y-scale*12,3*scale,c);
    for(int i=0;i<5;i++)ball(x-11*scale+i*6*scale,y+scale*(i%2?16:14),scale,c);
}
static void handprints(void){
    int a=gutter(-1,MINT);
    for(int i=0;i<10;i++)rect(a+5,140+i*19,i%3?12:24,2,IVORY);
    for(int i=0;i<3;i++){
        if(t>750+i*255)print_hand(a+61+54*i,169+i*34,1,DIM);
    }
    int y=359-ease(650,3060,0,71);
    if(t>1580){
        print_hand(a+98,290-ramp(1660,2010,0,14),2,t<2010?DIM:MINT);
        if(t>=2010){
            ball(a+153,266,11,GOLD);
            line(a+149,259,a+155,272,6,IVORY);
            sparks(a+153,266,MINT,2010);
        }
    }
    tide(y+ease(3120,3890,0,140),MINT);
}
static void flood(void){
    int y=381-ease(300,2010,0,115)+ease(2050,3240,0,122);
    int x=ease(693,1990,551,291)+ease(2180,3130,0,324);
    if(t>650&&t<3190)cel(35,x,y+37+wave(t/43,8),-1,MINT);
    tide(y,MINT);
    int u=ease(1200,1985,-61,151)-ease(2430,3280,0,274);
    if(t>1150&&t<3300){
        cel(t<1650?110+t/88%2:t<2090?121:t<2380?122:123,u,384-leap(1620,2480,118),1,GOLD);
    }
    sparks(218,242,IVORY,2010);
    if(t>=2010){
        for(int i=0;i<33;i++){
            int p=(t-2010)/10;
            int dx=(i*13)%79-39,dy=-(i*31%70);
            int sx=218+dx*p/9,sy=248+dy*p/8+p*p/10;
            if(sy>395)continue;
            slash(sx,sy,4+i%4,9+i%17,dx/3,i%3?IVORY:MINT);
        }
    }
}
static void pages(int from){
    int age=max(0,t-from);
    for(int i=0;i<15;i++){
        int x=(i*107+age/7)%551-42,y=(i*241+age*(1+i%2)/5)%378+43;
        int u=wave(age/43+7*i,11);
        slash(x,y,21,13,u,DIM);slash(x,y,19,11,u,IVORY);
        rect(x+5+u/2,y+5,9,1,DIM);
    }
}
static void file_card(int x,int y,bool redacted){
    // A punched time card. Row seven is the only shift without a name.
    slash(x-11,y-6,162,189,12,BLACK);
    rect(x,y,148,175,IVORY);
    for(int i=0;i<8;i++)ball(x+11+i*18,y+5,3,DIM);
    rect(x+7,y+14,134,25,BLACK);mid(x+74,y+20,1,IVORY,"夜班交接单");
    for(int i=0;i<7;i++){
        int yy=y+46+i*17;
        text(x+11,yy,1,DIM,(const char *[]){"01","02","03","04","05","06","07"}[i]);
        rect(x+33,yy+12,104,1,GRAY);
        if(i<6){
            rect(x+35,yy+2,24+i%3*5,5,DIM);
            rect(x+92,yy+2,39,5,GRAY);
        }else if(redacted)rect(x+29,yy-2,110,13,BLACK);
        else rect(x+31,yy+10,102,2,PINK);
    }
}
static void tower(void){
    int a=ease(320,1130,-201,37)-ease(2830,3420,0,259);
    pages(0);
    if(t>215&&t<3460){
        file_card(a,158,false);
        if(t>=1300){
            int u=ramp(1300,2010,0,104);
            rect(a+31,305,u,7,GRAY);
            if(t>=2010){
                rect(a+31,304,ramp(2010,2250,0,105),10,IVORY);
                sparks(a+81,307,PINK,2010);
            }
        }
    }
    int x=ease(1120,2350,572,324)+ease(2570,3200,0,247);
    if(t>1000&&t<3200)cel(t<1840?2+t/82%2:t<2020?10:1,x,382,-1,BLUE);
    if(t>=2790){
        int w=leap(2790,3910,197);
        for(int d=0;d<2;d++){
            int left=d?480-w:0;
            rect(left,80,w,320,DEEP);
            rect(d?left:left+w-3,80,3,320,IVORY);
            rect(d?left+3:left+w-6,80,3,320,RED);
        }
    }
}
static void tribunal(void){
    int x=ease(460,1350,557,328)+ease(2670,3310,0,251);
    file_card(x-48,170,t>=2010);
    if(t>1210&&t<=2890){
        int y=ease(1260,2010,50,282)-ease(2110,2490,0,282);
        rect(x+24,y-75,14,96,BLACK);rect(x-33,y+14,125,20,RED);
        rect(x-35,y+33,129,5,BLACK);
    }
    if(t>2010&&t<3270){
        slash(x-48,227,154,36,8,RED);mid(x+33,232,2,IVORY,"永久封存");
        pages(2010);
    }
    sparks(x+24,322,RED,2010);
    int p=ease(778,1960,-70,181)-ease(2610,3320,0,290);
    if(t>725&&t<3340)cel(t<1800?2+t/72%2:t<2010?9:t<2250?11:15,p,380,1,BLUE);
}
static void minute(void){
    int y=ease(534,1050,-27,215)-ease(3160,3730,0,274);
    if(t<510||t>3750)return;
    int x=240;
    ball(x,y,98,BLACK);ring(x,y,98,3,BLUE);ring(x,y,93,2,PINK);
    for(int i=0;i<32;i++){
        int n=i%4?2:4;
        ball(x+wave(i,83),y-wave(i+8,83),n,i%4?GRAY:GOLD);
    }
    int k=t<2010?ramp(750,2010,-5,0):ramp(2010,2410,0,-27);
    line(x,y,x+wave(k,79),y-wave(k+8,79),3,RED);
    line(x,y,x-22,y+53,5,IVORY);ball(x,y,6,GOLD);
    rect(x-56,y-23,112,39,DEEP);
    mid(x,y-16,2,IVORY,t>=2010&&t<2136?"06:00:00":t<1510?"05:59:58":"05:59:59");
    sparks(x,y,BLUE,2010);
    if(t>=2010&&t<2450){
        for(int i=0;i<9;i++)rect((i*79+t/3)%359,151+i*19,40+i*9,2,i%2?PINK:BLUE);
    }
}
static void mirror(void){
    int x=240,y=246;
    for(int j=-1;j<=1;j+=2){
        int p=ease(465,1920,322,76)+ease(2220,2920,0,284);
        int id=t<1370?94+t/81%2:t<1820?102:t<2010?126:128;
        if(t>=1100&&t<2170)trail(x+j*p,315,-j,j<0?BLUE:PINK);
        if(p<317){
            if(j>0&&t<2010)sprite(id,x+j*p,369,-j,PINK);
            else cel(id,x+j*p,369,-j,j<0?BLUE:PINK);
        }
    }
    if(t<2010){
        rect(x-2,80,5,320,BLACK);rect(x-1,80,2,320,IVORY);
    }else{
        for(int i=0;i<9;i++){
            int k=i*7;
            int r=ramp(2010,2250,0,249);
            int u=x+wave(k,r/3),v0=y-wave(k+8,r/3);
            line(x,y,u,v0,3,IVORY);
            line(u,v0,x+wave(k+1,r),y-wave(k+9,r),1,i%2?BLUE:PINK);
        }
        int foot=ease(2010,2430,30,301)-ease(2950,3560,0,361);
        cel(37,x,foot,-1,PINK);
        sparks(x,y,BLUE,2010);
    }
}
static void daybreak(void){
    // Six figures hold their places for the seventh. A shutter closes, then
    // the image is still for a beat. Seven points of light settle over it.
    int a=ease(210,1380,274,0);
    for(int j=0;j<7;j++){
        int k=(const int[]){54,108,92,90,0,38,87}[j];
        int d=j<3?1:-1;
        int x=45+j*65-d*a,y=376-(j%3)*10;
        if(j==3){x=240;y=337-ease(620,1840,283,0);}
        else if(t<1220&&j<6)k+=2+(t/93+j)%2;
        if(j==3&&t<1800)sprite(k,x,y,d,IVORY);
        else cel(k,x,y,d,j==3?GOLD:BLACK);
    }
    for(int j=0;j<4;j++){
        int x=(j&1)?439:41,y=(j&2)?378:106;
        rect(x-(j&1?23:0),y,26,3,IVORY);
        rect(x,y-(j&2?23:0),3,26,IVORY);
    }
    if(t>1680&&t<2020){
        int h=ease(1680,2020,0,159);
        rect(0,80,480,h,BLACK);rect(0,400-h,480,h,BLACK);
    }
    if(t>=2010&&t<2130){
        int h=ramp(2010,2130,160,0);
        rect(0,240-h,480,2*h,IVORY);
    }
    if(t>2200){
        int y=ease(2250,2750,7,110);
        slash(132,y,204,42,10,BLACK);mid(237,y+8,2,GOLD,"灰港  06:15");
        for(int j=0;j<7;j++){
            int n=9+wave(t/36+j*4,6);
            gleam(39+j*67,218+wave(j*7,16),n,IVORY);
        }
    }
}

static void matting(int d,int phase,int len,Ink c){
    // The same skip and back hit areas as the surrounding dialogue.
    rect(0,0,480,80,BLACK);
    rect(0,400,480,80,BLACK);
    slash(-12,0,77,56,12,c);text(18,15,2,BLACK,"<<");
    text(89,15,2,IVORY,phase==105?"天亮以后":phase==100?chapter_title(d):zones[d].boss);
    slash(378,8,85,37,8,DEEP);mid(424,15,2,GOLD,"跳过");
    rect(0,77,480,3,c);rect(0,400,480,3,c);
    const char *place=phase==105?"灰港":zones[d].name;
    text(21,421,2,c,place);
    right(458,427,1,IVORY,"轻触进入对白  >>");
    rect(22,457,436,3,DIM);
    rect(22,457,436*t/len,3,c);
    for(int i=1;i<4;i++)rect(22+109*i,455,3,7,IVORY);
}
void film_draw(void){
    int d=clamp(R.d,0,5),phase=R.phase,len=film_length();
    t=clamp(v.filmAge,0,len);
    Ink c=phase==105?GOLD:dye[d];
    shift=save.still?0:ease(0,690,-12,0);
    if(!save.still&&t>=2010&&t<2180)shift=wave(t/18*11,(2180-t)/14);
    film_page(shift);
    if(shift)rect(shift<0?480+shift:0,80,mag(shift),320,BLACK);
    if(phase==105)daybreak();
    else if(phase==103){
        switch(d){
        case 0:hoist();storm();break;
        case 1:marquee();break;
        case 2:engine();rails();break;
        case 3:flood();break;
        case 4:tribunal();break;
        case 5:mirror();break;
        }
    }else{
        switch(d){
        case 0:beacon();storm();break;
        case 1:shoes();break;
        case 2:last_train();rails();break;
        case 3:handprints();break;
        case 4:tower();break;
        case 5:minute();break;
        }
    }
    // The leading stripe sweeps across the glass at the rush cue.
    if(t<440){
        int p=ramp(0,440,-83,510);
        slash(p,80,16,320,58,c);
        slash(p+23,80,3,320,58,IVORY);
    }
    matting(d,phase,len,c);
}
#endif
