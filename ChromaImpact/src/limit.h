// 300-point choreography. The cast is one bounded simulation, not a video.
// World coordinates here are also the renderer's anchors. Preserve the
// normal move set and allow no slot reuse until the last impact has passed.
#pragma once
#include "encore.h"
static int curve(int a,int b,int time,int span){
    int t=clamp(time,0,span);
    return a+(b-a)*t*(2*span-t)/(span*span);
}
static int climax_hit(void){
    return ((const int[]){144,132,151,174,182})[R.fighter];
}
static void limit_begin(void){
    int who=R.fighter;
    Enemy *victim=nearest();
    int main=victim?(int)(victim-g.e):0;
    g.cut.mask=0;g.cut.first=main;
    g.cut.cam=g.cam;g.cut.hit=climax_hit();g.cut.age=-g.cut.hit;
    int center=((int[]){276,348,268,257,291})[who];
    g.cut.origin=clamp(g.aimX-center,0,WORLD-480);
    // Hina's barrage can paint the entire visible field. The other four
    // gather a group into the throw, pressure wave or draw-cut.
    g.cut.focus=g.cut.origin+center;
    int k=0;
    for(int n=0;n<g.count;n++){
        int i=(main+n)%g.count;
        Enemy *e=g.e+i;
        if(!living(e)|| (n && (e->x<g.cam-30||e->x>g.cam+510)))continue;
        g.cut.mask|=1<<i;
        g.cut.start[i]=e->x;g.cut.z[i]=e->z;
        int dx=who==HINA?((int[]){0,95,-93,43})[k]:((int[]){0,48,-36,84})[k];
        g.cut.anchor[i]=clamp(g.cut.focus+dx,g.cut.origin+52,g.cut.origin+426);
        k++;
        e->vx=e->vz=0;e->flash=0;
    }
    g.cinema=who==RYO?122:48;
    P.span=g.cut.hit+57;
    P.inv=P.span+8;P.vx=P.vz=P.z=P.hold=P.ready=P.link=P.buffer=P.runDir=0;
    g.slow=g.tag=g.flash=g.stop=g.shake=g.sx=g.sy=0;
    g.blade.n=0;
    for(int i=0;i<10;i++)g.rays[i].time=0;
    for(int i=0;i<MAX_BALL;i++)g.orbs[i].ttl=0;
    for(int i=0;i<MAX_FX;i++)g.fx[i].time=0;
}
static void limit_sound(int h,int t){
    // Two different non-verbal recordings. Neither waits for the other,
    // and neither shares a handle with the attack's contact transient.
    if(t==((int[]){27,53,49,40,37})[h])cue(REI_HOLD+2*h,65536);
    if(t==((int[]){131,121,134,53,166})[h])cue(REI_RELEASE+2*h,65536);
    switch(h){
    case RYO:
        if(t==57)cue(OVERCHARGE_FX,65536);
        if(t==132)cue(KNOCKOUT_FX,65536);
        if(t==149)cue(AFTER_FX,65536);
        break;
    case REI:
        if(t==48)cue(VACUUM_FX,57344);
        if(t==144)cue(INVERT_FX,65536);
        break;
    case SAKU:
        if(t==39||t==93)cue(WHIRL_FX,t==39?62400:70200);
        if(t==151)cue(HEEL_FX,65536);
        break;
    case SHION:
        if(t==DRAW_CROSS)cue(EDGE2_FX,60100);
        if(t==DRAW_LOCK)cue(LOCK_FX,65536);
        for(int j=0;j<CUTS;j++)
            if(t==slash_tick[j])cue(j&1?EDGE2_FX:EDGE1_FX,59500+2200*j);
        if(t==174)cue(SLICE_FX,65536);
        break;
    case HINA:
        if(t==62||t==84||t==106||t==128||t==174)cue(FALL_FX,65536);
        for(int j=0;j<BEATS;j++)if(t==strike_tick[j])
            cue(THUNDER_FX,((int[]){60300,67900,62700,65536})[j%4]);
        if(t==182)cue(LASER_FX,65536);
        break;
    }
}
static void limit_motion(int h,int t,int age){
    int left=g.cut.origin,focus=g.cut.focus;
    g.cam=curve(g.cut.cam,left,t,21);
    int root=left+((int[]){149,81,110,80,79})[h];
    P.x=curve(P.originX,root,t,18);P.dir=1;
    P.z=t<18?2*t*(18-t)/5:0;
    if(t<18)return;
    switch(h){
    case RYO:
        if(t<122)P.x-=min(10,(t-18)/5);
        else if(t<=132){
            int p=max(0,t-124);
            P.x=root-10+(focus-84-root+10)*p*p/64;
            P.z=p*(8-p);
        }else P.x=focus-84+curve(0,21,age,23);
        break;
    case REI:
        P.x=root+curve(0,51,t-80,56);
        P.z=climb(t,66,144,47);
        if(t>126&&age<0)P.z+=climb(t,126,144,21);
        break;
    case SAKU:
        if(t>=39){
            int through=curve(0,208,t-39,32);
            P.x=root+through-curve(0,137,t-72,32)+curve(0,47,t-112,39);
            P.z=climb(t,39,83,83)+climb(t,78,124,119)+climb(t,111,151,144);
            if((t>=67&&t<98)||(t>=120&&t<130))P.dir=-1;
        }
        break;
    case SHION:{
        int n=clamp(t-DRAW_BEGIN,0,DRAW_END-DRAW_BEGIN);
        P.x=left+80+309*n/(DRAW_END-DRAW_BEGIN);
        P.z=n*(10-n)/4;
        break;
    }
    case HINA:
        P.z=climb(t,27,175,81);
        P.x+=curve(0,22,t-30,35)-curve(0,58,t-76,44)+curve(0,71,t-140,32);
        if(t>=55&&t<160)P.z+=mag(t%24-12)/2;
        break;
    }
}
// Strike captured slots once per authored contact, with no actor updates
// between pulses. Reinforcements and other hazards resume after recovery.
static void limit_tick(void){
    int h=R.fighter,t=++P.time,age=t-g.cut.hit;
    g.cut.age=age;
    g.cinema=dec(g.cinema);g.step++;
    g.press=g.release=0;
    g.comboFlash=dec(g.comboFlash);
    if(t>=P.span){
        P.z=P.vz=P.air=P.jumped=P.buffer=P.hold=P.techBuf=0;
        P.inv=16;g.super=g.cinema=0;P.rushcd=0;act(IDLE,0);
        for(int i=0;i<g.count;i++){
            Enemy *e=&g.e[i];if(!(g.cut.mask>>i&1))continue;
            e->flash=0;e->z=e->vz=e->vx=0;
            if(e->hp){e->act=STUN;e->time=0;e->span=21;e->reload=13;}
            else {e->act=DEAD;e->time=e->span;}
        }
        if(g.kills>=g.totalFoes&&R.mode!=TRAIN&&R.mode!=TRIAL&&(!mission()||objective_done())){
            g.finish=1;set_notice(5,38);
        }
        return;
    }
    limit_sound(h,t);
    limit_motion(h,t,age);
    int damage=0;
    if(h==HINA&&beat_at(strike_tick,BEATS,t)>=0)damage=32;
    if(h==SHION&&beat_at(slash_tick,CUTS,t)>=0)damage=38;
    if(h==SAKU&&(t==61||t==98))damage=68;
    if(h==REI&&t==114)damage=92;
    if(age==0)damage=((int[]){708,920,724,614,536})[h];
    for(int i=0;i<g.count;i++){
        if(!(g.cut.mask>>i&1))continue;
        Enemy *e=g.e+i;
        int mark=g.cut.anchor[i];
        e->dir=h==SHION&&P.x>e->x?1:-1;
        e->flash=dec(e->flash);
        if(t<36){
            e->x=curve(g.cut.start[i],mark,t,35);
            e->z=curve(g.cut.z[i],0,t,19);
        }else if(age<=0){
            e->x=mark;e->z=0;
            if(h==REI){
                e->x=curve(mark,g.cut.focus+(mark-g.cut.focus)/7,t-48,73);
                e->z=climb(t,51,144,68);
                if(t>=61&&t<125)e->x+=((i&1)?-1:1)*(mag(t%32-16)-8)*(125-t)/16;
            }else if(h==SAKU&&t>=51){
                e->z=climb(t,51,92,50)+climb(t,87,151,103);
                e->x=mark+(mag((t*5+i*17)%56-28)-14);
            }else if(h==HINA&&t>=70){
                for(int j=0;j<BEATS;j++)e->z=max(e->z,climb(t,strike_tick[j],strike_tick[j]+6,12));
            }else if(h==SHION&&t>=slash_tick[0]){
                int cut=blade_pass(t),u=t-slash_tick[cut];
                e->x=mark+(cut&1?-1:1)*climb(u,0,8,13);
                e->z=climb(u,0,8,16)+climb(t,124,174,29);
            }
        }else{
            int n=min(age,39);
            int side=h==SHION?-1:(h==REI&&mark<g.cut.focus?-1:1);
            int dist=(int[]){106,158,91,78,61}[h];
            e->x=clamp(mark+side*curve(0,dist,n,39),26,WORLD-26);
            int height=(int[]){97,65,127,48,82}[h];
            e->z=height*n*(39-n)/380;
        }
        if(damage&&e->hp){
            strike(e,ULT,damage);
            e->flash=age?2:5;
            if(e->hp){e->act=STUN;e->time=0;e->span=24;}
            else e->time=0;
        }
    }
    // Keep the final launch independent of an early KO on a light enemy.
    if(damage){
        g.meter=0;g.slow=0;g.stop=0;g.tag=0;
        if(age==0){
            g.stop=h==RYO?10:h==SHION?7:5;
            if(!save.still)g.shake=h==RYO?10:7;
        }else if(!save.still)g.shake=2;
    }
    if(g.burstAge)g.burstAge--;
    g.meter=0;
}
