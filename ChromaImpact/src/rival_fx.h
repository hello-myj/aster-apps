// Draw-only half of rival_ai.h, included in trials.c. The combatant's
// current facing e->dir may change within a pass; the lane never does.
#pragma once

// Same measured palms, full-body cels and effect passes as the player.
int palm_cel(int t);
void palm_beam(int root,int foot,int d,int t);
int finisher_pose(int id,int t);
void daybreak_fist(int x,int y,int dir,int target,int clock,int age,bool flash);
void cyclone_layer(int x,int t,int front);
void impact_crater(int x,int y,int age,Ink c);
void impact_glint(int x,int y,int r,Ink c);
void impact_target(int x,int y,int radius,int t,Ink c);
void impact_column(int x,int y,int age,int width,Ink c);
void impact_sparks(int x,int y,int age,Ink c);
void impact_petals(int t,int age);

#define RIVAL_LIME RGB(184,255,48)
#define RIVAL_INDIGO RGB(65,32,123)
#define RIVAL_FIRE RGB(255,104,20)

// A striped floor and two tall outer brackets identify the exact range.
// Only the final eight ticks are white. Avoid a full-screen flash: both
// actors and, for Hina, the safe lanes should stay visible throughout.
static void danger_band(int a,int b0,int ground,int high,int left,int dir){
    int lo=max(0,min(a,b0)),hi=min(479,max(a,b0));
    if(lo>hi)return;
    Ink c=left>0&&left<=8?IVORY:RED;
    int w=hi-lo+1;
    rect(lo,ground+3,w,12,BLACK);
    rect(lo,ground+4,w,2,c);
    rect(lo,ground+12,w,2,c);
    for(int j=lo+3;j+9<hi;j+=13)slash(j,ground+6,5,6,dir*4,c);
    for(int side=0;side<2;side++){
        int x=side?hi:lo,k=side?-1:1;
        for(int h=0;h<high;h+=16)rect(x-1,ground-h-9,3,8,c);
        line(x,ground-high,x+k*min(w/2,13),ground-high,3,c);
        if(!dir)line(x,ground-high,x,ground-high+18,3,c);
    }
    if(dir){
        for(int x=lo+13;x+8<hi;x+=22)rect(x,ground-high,9,1,c);
        arrow(dir>0?hi-12:lo+12,ground-high+19,dir,c);
    }else{
        int x=(lo+hi)/2,top=ground-high+min(15,left)/2;
        line(x-8,top,x,top+8,3,c);line(x+8,top,x,top+8,3,c);
    }
}

static void rival_focus(const Enemy *e,int x,int y){
    int t=e->time,left=e->span-t,d=challenge.dir,origin=sx(challenge.start);
    bool hard=challenge.special==RIVAL_LIMIT;
    Ink c=left<=8?IVORY:rival_ink[b.rival];
    if(b.rival==RYO||(!hard&&b.rival==HINA)){
        int reach=hard?max(0,mag(e->mark-challenge.start)-66)+105:WORLD;
        int start=hard?-12:b.rival==RYO?18:25;
        int height=hard?118:b.rival==RYO?126:95;
        danger_band(origin+d*start,origin+d*reach,y,height,left,d);
        // The stars travel on two trajectories, horizontal or falling.
        if(b.rival==HINA){
            for(int i=0;i<360;i+=18){
                int u=origin+d*(60+i);
                rect(u-4,y-89,9,2,c);rect(u-4,y-89+i/5,9,2,c);
            }
        }else{
            int r=hard?88:82;
            for(int i=0;i<3;i++)arrow(origin+d*(51+(t*6+i*23)%158),y-r,d,c);
        }
    }else if(b.rival!=HINA){
        int radius=b.rival==SAKU?(hard?78:80):(hard?90:84);
        danger_band(x-radius,x+radius,y,181,left,0);
        impact_target(x,y-65,21+left,t/2,c);
    }
    // Track the challenger even when a dash has carried them past the camera.
    int u=clamp(sx(e->x),19,461),v=clamp(y-e->z-144,121,268);
    ball(u,v,15,BLACK);ball(u,v,12,left<=8?IVORY:RED);
    mid(u,v-11,2,BLACK,"!");
}

static void rival_sky(int x,int y,int t){
    // World order is always left, centre, right, even when Hina faces left.
    for(int j=0;j<3;j++){
        int u=x+(j-1)*132;
        if(u< -60||u>540)continue;
        Ink c=j==1?PINK:BLUE;
        if(t<=40)danger_band(u-34,u+34,y,203,max(0,-t),0);
        int first=j*3;
        if(t<0){
            int h=y-204-clamp(-t-8,0,30);
            omen(3,u,h,clamp(51+t,15,45),0,100,0);
            impact_target(u,y-36,clamp(17-t,17,34),t,t>=-8?IVORY:c);
        }
        // Only the two neighbouring hits can still have visible tails.
        for(int i=first;i<=33;i+=9){
            int age=t-i;
            if(age>=-5&&age<=10)impact_column(u,y,age,19,c);
        }
        if(t>=33&&t<40)impact_target(u,y-52,17+6*(40-t),t,GOLD);
        if(t>=34){
            impact_column(u,y,t-40,31,GOLD);
            impact_sparks(u,y-42,t-40,c);
        }
    }
}

static void rival_cuts(int x,int y,int t,int dir,bool hard){
    // Trace only the committed zone. Each line grows from its leading
    // tip, leaves a thin afterimage, and flares at the last split.
    static const int slope[]={-56,63,8,-80,47,79,-21};
    int count=hard?7:3,w=hard?90:84,final=hard?28:25;
    for(int i=0;i<count;i++){
        int age=t-(hard?4*i:4+8*i);
        if(age<0)break;
        int d=dir*((i&1)?-1:1),end=clamp((age+1)*60,0,2*w)-w;
        int z=hard?slope[i]:((int[]){-66,63,5})[i];
        int u=x-d*w,h=y-72-z;
        int s=x+d*end,v=y-72+z*end/w;
        Ink c=i%3==0?PINK:i%3==1?rival_ink[SHION]:BLUE;
        int k=age<4?7-age:t>=final?max(1,5-(t-final)):1;
        if(t<final||t-final<7){
            line(u,h,s,v,k+2,RIVAL_INDIGO);
            line(u,h,s,v,k,c);
            if(k>1)line(u,h,s,v,max(1,k-3),IVORY);
        }
        if(age<4)impact_glint(s,v,16-2*age,IVORY);
    }
    int age=t-final;
    if(age>=0){
        if(age<6){
            int r=hard?90:84;
            line(x-dir*r,y-20,x+dir*r,y-152,16-age*2,rival_ink[SHION]);
            line(x-dir*r,y-20,x+dir*r,y-152,8-age,IVORY);
        }
        impact_glint(x,y-70,49-5*age,IVORY);
        impact_sparks(x,y-70,age,rival_ink[SHION]);
    }
}

static void rival_power_fx(const Enemy *e,int groundY){
    int t=e->act==TELL?e->time-e->span:e->time;
    int u=sx(e->mark),x=sx(e->x),y=groundY,d=challenge.dir;
    bool hard=challenge.special==RIVAL_LIMIT;
    if(b.rival==HINA&&hard)rival_sky(u,y,t);
    if(b.rival==SAKU&&hard){
        int z=clamp(t+18,0,32);
        if(t>=-18&&t<46){
            int size=t<37?min(136,z*6):max(0,136-17*(t-37));
            omen(2,u-36*d,y-140-clamp(t*2,0,56),size,0,100,0);
            cyclone_layer(u,t+45,0);
        }
        if(t>=40)impact_crater(u,y,t-40,RIVAL_LIME);
    }else if(b.rival==SHION&&hard){
        if(t<34){
            int r=min(132,(t+65)*6);
            omen(1,u,y-157,r,0,100,save.still?0:max(0,t-28)*4);
        }
        impact_petals(t+110,t-28);
    }else if(b.rival==RYO&&hard&&t>=0){
        daybreak_fist(x,y,d,u,t+124,t-8,false);
        if(t>=8){
            impact_crater(u,y,t-8,GOLD);
            impact_sparks(u,y-64,t-8,RIVAL_FIRE);
        }
    }
    if(t<0)rival_focus(e,u,y);
    else if(b.rival==SHION||b.rival==SAKU){
        int half=b.rival==SAKU?(hard?78:80):(hard?90:84);
        int last=b.rival==SAKU?(hard?40:36):(hard?28:25);
        if(t<=last)danger_band(u-half,u+half,y,46,0,0);
        if(b.rival==SHION)rival_cuts(u,y,t,d,hard);
    }
}

static void power_sprite(const Enemy *e,int id,int x,int y){
    int d=e->dir;
    Ink c=rival_ink[b.rival];
    bool blink=e->act==TELL&&e->span-e->time<=8;
    sprite(id,x-4*d,y+1,d,blink?IVORY:c);
    if(blink)sprite(id,x+3*d,y-1,d,IVORY);
    sprite(id,x,y,d,e->flash>2?IVORY:e->flash?c:0);
}

static void rival_sun(const Enemy *e,int x,int y,int t,bool hard){
    int d=challenge.dir;
    if(!hard){
        int f=t<0?23*e->time/e->span:t<24?23+t*36/24:59+t-24;
        power_sprite(e,palm_cel(f),x,y);
        palm_beam(x,y,d,f);
        return;
    }
    int clock=t<0?e->time*122/e->span:124+t;
    if(t>=0&&t<=10){
        for(int i=1;i<=3;i++){
            int u=mix_x(x,sx(challenge.start),i,4);
            sprite(i<3?155:154,u,y-2*i,d,i%2?RIVAL_FIRE:RED);
        }
    }
    int pose=t>=21?(t<27?158:159):finisher_pose(RYO,clock);
    power_sprite(e,pose,x,y);
    if(t<0)daybreak_fist(x,y,d,sx(e->mark),clock,t-8,false);
    else if(t>=8)impact_glint(x+d*69,y-64,38-(t-8)*3,IVORY);
}

static void rival_typhoon(const Enemy *e,int x,int y,int t,bool hard){
    int d=e->dir,u=sx(e->mark),floor=floor_y();
    int pose;
    if(t<0)pose=t< -21?54:t< -8?62:164;
    else if(hard){
        int f=t<28?39+72*t/28:t<40?111+(t-28)*40/12:151+(t-40)*3;
        pose=finisher_pose(SAKU,f);
    }else pose=t>=32?(t<37?167:69):((int[]){67,60,67,60})[t/8];
    if(t>=0&&t<(hard?40:36)){
        sprite(pose,x-28*d,y-4,d,RIVAL_INDIGO);
        sprite(pose,x-13*d,y-1,d,hard?RIVAL_LIME:BLUE);
        if(!hard){
            int side=(t/8)&1?-challenge.dir:challenge.dir;
            int v=floor-28-(t%8)*6;
            sprite((t/8)%2?67:60,u+side*119,v,-side,RIVAL_FIRE);
            line(u+side*102,v-53,u,v-47,3,GOLD);
        }
    }
    power_sprite(e,pose,x,y);
    if(hard){
        cyclone_layer(u,t+45,1);
        if(t>=33&&t<40)for(int j=0;j<5;j++)
            line(x+d*(39-j*7),y-10,x-d*(17+j*9),y-98+5*j,2+j%2,j%2?IVORY:RIVAL_FIRE);
    }
    if(t>=0){
        int hit=hard?(t<22?7:t<40?22:40):4+t/8*8;
        int age=t-hit;
        if(age>=0)impact_sparks(u,hit>=36?floor-18:floor-71,age,hard?RIVAL_LIME:GOLD);
        if(!hard&&t>=36)impact_crater(u,floor,t-36,GOLD);
    }
}

static void rival_blade(const Enemy *e,int x,int y,int t,bool hard){
    int d=e->dir;
    if(!hard){
        if(t<0){power_sprite(e,t< -10?92:100,x,y);return;}
        // The same keyed blade tips as the player's three passes.
        Edge p=blade_frame(ULT,t<24?t+1:t+9);
        if(t<24){
            sprite(p.id,x-d*27,y,d,RIVAL_INDIGO);
            sprite(p.id,x-d*12,y,d,PINK);
        }
        power_sprite(e,p.id,x+d*p.dx,y-p.dz);
        int u=x+d*p.tx-(d<0),h=y-p.tz;
        line(x+d*p.hx-(d<0),y-p.hz,u,h,2,IVORY);
        if(p.hit)impact_glint(u,h,13,rival_ink[SHION]);
        return;
    }
    int clock=t< -40?(t+64)*57/24:t< -32?57+(t+40)*12/8:
              t< -8?69+(t+32)*41/24:110+t+8;
    int pose=finisher_pose(SHION,clock);
    if(t>=-40&&t< -29){
        for(int i=1;i<=3;i++)sprite(170,mix_x(x,sx(challenge.start),i,4),y,d,i==1?PINK:RIVAL_INDIGO);
    }
    power_sprite(e,pose,x,y);
    if(t>=-9&&t< -3)impact_glint(x+d*3,y-62,19-3*(t+9),IVORY);
}

static void rival_stars(const Enemy *e,int x,int y,int t,bool hard){
    int d=e->dir;
    if(hard){
        int f=t<0?(e->time*51/e->span):t<40?51+114*t/40:166+(t-40)*2;
        power_sprite(e,finisher_pose(HINA,f),x,y);
        if(t>=-20&&t<39)for(int n=-1;n<=1;n+=2)
            impact_glint(x+n*21,y-110,6+(e->time&7),n==1?GOLD:BLUE);
        return;
    }
    int shot=t>=29?5:max(0,t)/6;
    int pose=4+(shot&1),age=t-(shot==5?29:shot*6);
    if(t< -9)pose=0;
    power_sprite(e,108+pose,x,y);
    if(t< -9||age>4)return;
    Port hand=hina_ports[pose][0];
    int u=x+hand.x*d-(d<0),v=y-hand.z;
    Ink c=shot&1?BLUE:GOLD;
    int r=t<0?max(2,12+t):19-age*4;
    line(u,v,u+d*r*2,v-r,3,c);line(u,v,u+d*r*2,v+r,3,c);
    impact_glint(u,v,r,IVORY);
}

static void rival_power_actor(const Enemy *e,int x,int y){
    int t=e->act==TELL?e->time-e->span:e->time;
    bool hard=challenge.special==RIVAL_LIMIT;
    switch(b.rival){
    case RYO:rival_sun(e,x,y,t,hard);break;
    case SAKU:rival_typhoon(e,x,y,t,hard);break;
    case SHION:rival_blade(e,x,y,t,hard);break;
    case HINA:rival_stars(e,x,y,t,hard);break;
    default:break;
    }
}
