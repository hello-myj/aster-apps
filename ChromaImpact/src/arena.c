#include "ink.h"
#include "campaign.h"
#include "duel.h"
#include "blade.h"
#include "season.h"
#include "trials.h"
static int screen(int x){return x-g.cam+g.sx;}
static int floor_y(void){return FLOOR+g.sy;}
static char tmp[96];

static void shadow(int x,int width,int z){
    width=max(width/3,width-z/6);
    for(int i=-5;i<=5;i++){
        int w=width*(36-i*i)/36;
        rect(x-w,floor_y()+i,2*w,1,BLACK);
    }
}
static void speedline(int x,int y,int dir,int time,Ink c){
    for(int j=0;j<8;j++){
        int k=(j*31+time*13)%79;
        int a=x-dir*(14+k/2),b=y+((j*17)%51)-26;
        rect(dir>0?a-k:a,b,k+8,j%3==0?3:1,j%3?c:IVORY);
    }
}
static void effect(const Fx *f){
    static const int vec[12][2]={{10,0},{9,5},{5,9},{0,10},{-5,9},{-9,5},{-10,0},{-9,-5},{-5,-9},{0,-10},{5,-9},{9,-5}};
    int t=f->time,x=screen(f->x),y=floor_y()-f->z;
    if(!t||x<-188||x>668)return;
    Ink c=f->kind==CRIT?GOLD:f->kind==BLOCK?BLUE:f->kind==DUST?GRAY:f->damage<0?RED:PINK;
    if(f->kind==RING||f->kind==SHOCK){
        if(t<15){
            ring(x,y,t*10,16-t,BLUE);
            ring(x,y,t*8,5,PINK);
        }
        return;
    }
    if(f->kind==DUST){
        if(t>11)return;
        for(int j=0;j<6;j++){
            int dx=(j-3)*t*2;
            int dy=(1+j%3)*t/2;
            slash(x+dx,y-dy,13-t,4,dx/4,j%2?GRAY:IVORY);
        }
        return;
    }
    if(f->kind==CUT_FX)blade_impact(f);
    else if(t<=11){
        int r=(f->force+3)*4;
        if(t<=5){
            // Offset starburst: long shards travel in the strike direction.
            const int dir=f->dir;
            int len=r+11-t*3;
            for(int j=0;j<9;j++){
                int dx=dir*(int[]){18,-5,14,-10,1,7,-2,13,5}[j]*len/10;
                int dy=(int[]){-5,-9,6,3,13,-12,7,-1,10}[j]*len/10;
                for(int a=1;a<=5;a++){
                    Point u={x+dx*(a-1)/5,y+dy*(a-1)/5};
                    Point b={x+dx*a/5,y+dy*a/5};
                    stroke(u,b,12-a*2,j%2?IVORY:c);
                }
            }
            ball(x,y,len/3,IVORY);
            stroke((Point){x-dir*len,y+len/3},(Point){x+dir*len*2,y-len/2},3,IVORY);
        }
        if(t>=4&&t<=8)ring(x,y,r+t*3,9-t,c);
        for(int j=0;j<12;j++){
            int dx=vec[j][0]*((j%3)+4)/7,dy=vec[j][1]*(j%2+4)/6;
            Point a={x+dx*(t+1),y+dy*(t+1)+t*t/6};
            stroke(a,(Point){a.x+dx*2,a.y+dy*2},3,j%3?c:IVORY);
        }
    }
    if(f->damage){
        int z=f->force>=4?3:2;
        int lane=(int)(f-g.fx)%3-1;
        int ty=clamp(y-63-3*t+lane*10,68,310),tx=clamp(x+f->dir*(29+t)+lane*35,24,456);
        aster_snprintf(tmp,sizeof tmp,"%d",f->damage);
        mid(tx-2,ty-1,z,BLACK,tmp);mid(tx+2,ty+2,z,BLACK,tmp);
        mid(tx,ty,z,f->damage<0?RED:z==3?GOLD:IVORY,tmp);
    }
}
static void warning(const Enemy *e){
    int x=screen(e->x),y=floor_y(),d=e->dir;
    int remain=e->span-e->time;
    Ink c=remain<=8?IVORY:RED;
    if(e->move==LEAP){
        // The frog's apex is 90 pixels high. Leave an opening in the
        // landing ring until the last eight ticks of anticipation.
        int u=screen(e->mark),r=72;
        for(int i=1;i<18;i+=2){
            int px=x+(u-x)*i/18,py=y-i*(19-i);
            ball(px,py,2,c);
        }
        rect(u-r,y+3,r*2,4,RED);
        for(int s=-1;s<=1;s+=2){
            int at=u+s*(r+remain);
            stroke((Point){at,y-24},(Point){at,y+7},3,c);
            stroke((Point){at,y-24},(Point){at-s*12,y-24},3,c);
        }
    }else if(e->move==MARK||e->move==HAIL||e->move==JUMP_CRASH||e->move==SPELL){
        int l=e->move==HAIL?1:0;
        for(int j=-l;j<=l;j++){
            int m=screen(e->mark)+132*j,w=e->move==JUMP_CRASH?83:32;
            rect(m-w,y+2,w*2,5,RED);
            for(int z=0;z<12;z++){
                int h=y-8-z*20;
                rect(m-w,h,2,11,c);rect(m+w,h,2,11,c);
            }
            if(e->move==SPELL){
                for(int i=0;i<2;i++){
                    int h=92+23*i+e->time;
                    stroke((Point){m-10,h},(Point){m,h+10},3,c);
                    stroke((Point){m+10,h},(Point){m,h+10},3,c);
                }
            }
        }
    }else if(e->move==STOMP){
        for(int j=-144;j<144;j+=18)slash(x+j,y,9,8,4,c);
        rect(x-144,y+8,288,3,RED);
    }else{
        int range=(int[]){111,135,164,320,399,0,0,320,0,244,0,0,212}[e->move];
        int a=d==1?x:x-range;
        rect(a,y+3,range,3,RED);
        rect(a+(d>0?0:range*remain/e->span),y+6,range*e->time/e->span,3,c);
        for(int j=0;j<range;j+=24)slash(a+j,y-2,6,5,d*4,c);
        if(e->move==SLIDE||e->move==RAM){
            int high=e->move==SLIDE?33:82;
            int point=x+d*range;
            for(int i=0;i<range;i+=15)rect(a+i,y-high,7,2,c);
            rect(point,y-high,2,high,c);
            int arrow=x+d*(56+e->time*3);
            for(int i=-1;i<=1;i+=2)
                stroke((Point){arrow-d*11,y-high/2+i*8},(Point){arrow,y-high/2},3,c);
        }
    }
    int alert=clamp(x,18,462),top=y-(e->kind==BOSS?174:145);
    ball(alert,top,15,BLACK);ball(alert,top,12,c);mid(alert,top-11,2,BLACK,"!");
}
static void enemy(const Enemy *e){
    if(e->delay>0||!e->cap||(e->act==DEAD&&e->time>=e->span))return;
    int x=screen(e->x),y=floor_y()-e->z;
    if(x< -68||x>548){
        if(e->hp){
            int z=x<0?7:454;
            slash(z,219,18,24,4,RED);
            text(z+4,220,2,BLACK,x<0?"<":">");
        }
        return;
    }
    if(R.mode==TRIAL&&trials_sprite(e,x,y))return;
    if(!e->hp&&e->time>20&&e->time%3==0)return;
    int pose=e->act==WALK?(g.step/8)%2:e->act==SWING?2:e->act==STUN||e->act==DEAD?3:0;
    if(e->kind==BOSS){
        boss_draw(e,x,y-mag(g.step%40-20)/3);
        return;
    }
    int id=(e->kind>=SKATER?70+4*(e->kind-SKATER):16+4*e->kind)+pose;
    if(!g.super&&e->act==TELL){
        x-=e->dir*min(12,e->time);
        if(e->span-e->time<=9)sprite(id,x-e->dir*5,y,e->dir,RED);
    }
    if(e->act==SWING&&(e->move==TRAIN_RUSH||e->move==FLY||e->move==HOOK))
        speedline(x,y-68,e->dir,g.step,RED);
    if(e->flash)sprite(id,x-e->dir*4,y-2,e->dir,e->flash>=3?IVORY:PINK);
    sprite(id,x,y,e->dir,e->flash==4?IVORY:0);
    if(e->hp&&e->kind!=BOSS){
        int yy=max(49,y-(e->kind==TANK?135:130));
        rect(x-29,yy,58,8,BLACK);
        rect(x-27,yy+2,54,4,DIM);
        rect(x-27,yy+2,max(1,54*e->hp/e->cap),4,e->act==TELL?RED:GOLD);
    }
}
static int pose(void){
    int t=P.time;
    if(R.fighter==HINA){
        if(P.emitTicks&&(P.act==P.emitAct||P.act==LAND))return P.emitPose;
        if(P.act==DASH)return 12;
        if(P.act==RISE)return 7;
        if(P.act==RUSH_HIT)return 9;
        if(P.act==SHIFT)return 13;
        if(P.act==DESCENT)return 14;
        if(P.act==ULT)return t>=51?9:(t/8)%2?6:5;
    }
    if(R.fighter==SHION&&P.act==CHARGE)return 8;
    if(P.act>=ART||P.act==ULT)return move_pose();
    switch(P.act){
    case JAB:return t<2?1:t<10?4:0;
    case CROSS:return t<2?0:t<12?5:1;
    case KICK:return t<2?1:t<16?6:0;
    case RISE:return 7;
    case DASH:return 10;
    case RUSH_HIT:return t<3?10:9;
    case HEAVY:case COUNTER:return t<2?8:t<P.span-3?9:1;
    case AIR:return 13;
    case DIVE:return 14;
    case LAND:return 15;
    case HURT:return 11;
    case CHARGE:return 8;
    default:break;
    }
    if(P.z)return 12;
    if(R.fighter==SHION)return 0;
    return g.step/23%2;
}
static void player(void){
    int x=screen(P.x),y=floor_y()-P.z,d=P.dir;
    Edge b={0};
    if(R.fighter==SHION&&!R.freewalk)b=blade_frame(P.act,max(0,P.time-1));
    int id=b.id?b.id:P.act==ULT&&R.fighter==RYO?zenith_cel():hero_sprite(pose());
    if(b.id){
        x+=b.dx*d;y-=b.dz;
        blade_draw();
    }
    if(P.runDir&&P.act==IDLE&&!P.z){
        ++g.runFrames;
        if(P.inv)run_sprite(x-2*d,y-2,d,P.runDist,P.ready?GOLD:BLUE);
        run_sprite(x,y,d,P.runDist,0);
        return;
    }
    if(!b.id&&(P.act==DASH||P.act==RUSH_HIT||P.act==COUNTER||(P.act==ULT&&R.fighter!=RYO&&R.fighter!=HINA)||(P.act==HEAVY&&P.time<12))){
        int travel=P.act==DASH&&R.fighter==HINA?-d:d;
        sprite(id,x-33*travel,y,d,PINK);
        sprite(id,x-15*travel,y,d,BLUE);
        speedline(x,y-47,travel,g.step,BLUE);
    }
    if(P.act==CHARGE){
        ring(x,y-49,36+P.hold%20,4,P.hold>=23?GOLD:BLUE);
        if(P.hold>=23)sprite(id,x-3*d,y-2,d,GOLD);
        rect(x-30,y+8,60,5,BLACK);
        rect(x-30,y+8,min(60,P.hold*60/23),5,GOLD);
    }
    if(P.act==RISE&&P.time<13&&R.fighter!=HINA){
        for(int j=0;j<6;j++)rect(x-32+13*j,y+2,3,24+7*j,j%2?PINK:BLUE);
    }
    if(P.act==IDLE&&!P.z)y-=mag(g.step%32-16)/7;
    if(!b.id&&P.inv>0&&P.act!=HURT)sprite(id,x-2*d,y-2,d,P.ready?GOLD:BLUE);
    sprite(id,x,y,d,P.act==HURT&&P.time<4?PINK:0);
    if(b.id)blade_glint();
    if(P.act==CHARGE&&P.hold>=23){
        slash(x-39,y-125,71,22,8,GOLD);
        mid(x,y-120,1,BLACK,"松开重击");
    }
}
static void header(void){
    rect(0,0,480,45,BLACK);
    text(11,4,1,IVORY,callSigns[R.fighter]);
    aster_snprintf(tmp,sizeof tmp,"%03d",P.hp);
    right(181,4,1,IVORY,tmp);
    rect(11,19,170,10,DIM);
    rect(11,19,P.hp*170/120,10,P.hp<34?RED:BLUE);
    for(int i=0;i<3;i++){
        int start=11+i*58;
        rect(start,33,54,7,DIM);
        rect(start,33,54*clamp(g.meter-100*i,0,100)/100,7,g.meter==MAX_METER?GOLD:i?PINK:BLUE);
    }
    for(int i=1;i<5;i++)rect(11+i*34,19,2,10,BLACK);
    aster_snprintf(tmp,sizeof tmp,"%03d",g.meter);right(123,4,1,g.meter==MAX_METER?GOLD:PINK,tmp);
    slash(195,0,69,44,8,GOLD);
    if(R.mode==TRIAL&&R.side)aster_snprintf(tmp,sizeof tmp,"VS");
    else if(R.mode==TRIAL)aster_snprintf(tmp,sizeof tmp,"T%d%d",R.d+1,R.leg+1);
    else if(R.mode==ARCADE)aster_snprintf(tmp,sizeof tmp,"%02d",R.level+1);
    else if(R.mode==TRAIN)aster_snprintf(tmp,sizeof tmp,"LAB");
    else if(R.room==ROAD)aster_snprintf(tmp,sizeof tmp,"%d/3",((R.notes&1)>0)+((R.notes&2)>0)+((R.notes&4)>0));
    else aster_snprintf(tmp,sizeof tmp,"%d-%d",R.d+1,act_id()+1);
    mid(234,10,2,BLACK,tmp);
    if(R.room==2&&!R.freewalk){
        Enemy *e=g.e;
        text(281,4,1,IVORY,zones[R.d].boss);
        right(412,4,1,GOLD,e->broken?"破防":"首领");
        rect(281,19,131,10,DIM);
        rect(281,19,e->hp*131/e->cap,10,PINK);
        rect(281,33,131,5,DIM);
        rect(281,33,e->armor*131/150,5,GOLD);
    }else{
        text(282,5,1,IVORY,R.mode==TRIAL?(R.side?(recruited(R.d+1)?"伙伴再战":"招募对决"):trial_stage[R.d][R.leg]):R.mode==TRAIN&&!showcase?(g.practice?"陪练反击":"自由练习"):mission()?city_stops[R.d][R.leg]:places[R.d][R.room]);
        aster_snprintf(tmp,sizeof tmp,"%06d",g.score);
        right(411,17,2,GOLD,tmp);
    }
    rect(427,0,53,44,DEEP);rect(445,12,6,21,IVORY);rect(456,12,6,21,IVORY);
}
static void buttons(bool idle){
    if(idle)rect(0,375,480,105,BLACK);
    for(int i=0;i<2;i++){
        int x=10+i*94;
        int d=i?1:-1;
        bool held=!idle&&(g.buttons&(1<<i));
        if(!idle&&!held)continue;
        slash(x,386,81,79,5,held?IVORY:DEEP);
        int c=x+42;
        for(int j=-15;j<=15;j++)rect(c+(16-mag(j))*d-8,424+j,10,1,held?BLACK:BLUE);
        rect(c-13,421,26,7,held?BLACK:BLUE);
    }
    const char *label[]={"闪","跳","击"};
    const int centers[]={240,320,416};
    const int ids[]={DODGE,JUMP,ATTACK};
    for(int i=0;i<3;i++){
        int r=i<2?34:44,x=centers[i],y=i==2?422:425;
        bool hit=!idle&&(g.buttons&(1<<ids[i]));
        bool cooldown=!idle&&!i&&P.rushcd;
        if(!idle&&!hit&&!cooldown)continue;
        if(hit)rect(x-r,y-r,2*r+1,2*r+5,BLACK);
        Ink c=hit?IVORY:i==2?PINK:i==1?GOLD:cooldown?DIM:BLUE;
        ball(x,y+4,r,DIM);
        ball(x,y+(hit?4:0),r,c);
        mid(x,y+(hit?4:0)-(i==2?18:12),i==2?3:2,i==2&&!hit?IVORY:BLACK,label[i]);
        if(cooldown){
            int cd=R.fighter==SAKU?23:35;
            rect(x-31,y+22,(cd-P.rushcd)*62/cd,4,BLUE);
        }
    }
}
static void pad_idle(void){buttons(true);}
static void pad(void){
    deck_restore(pad_idle);
    buttons(false);
    if(g.super)return;
    if(R.freewalk){
        if(g.local&&!g.rhythm&&(g.local<4||g.local==7)){
            ball(416,422,44,GOLD);
            mid(416,408,2,BLACK,g.local==3?"进入":g.local==2?"交谈":g.local==7?"挑战":"打开");
        }
        return;
    }
    technique_pad();
    if(g.meter>=100){
        slash(366,296,101,47,8,BLACK);
        slash(370,300,93,39,8,g.step%26<13?GOLD:IVORY);
        mid(419,306,2,BLACK,"爆彩 L");
    }else{
        slash(382,312,84,30,8,BLACK);
        aster_snprintf(tmp,sizeof tmp,"爆彩 %d",g.meter);
        mid(429,320,1,IVORY,tmp);
        rect(386,339,80*g.meter/100,3,PINK);
    }
}
static void overlays(void){
    if(g.combo>=2){
        int z=g.comboFlash>6?4:3;
        slash(-12,59,113,53,12,BLACK);
        aster_snprintf(tmp,sizeof tmp,"%02d",g.combo);
        mid(36,85-6*z,z,g.combo>9?GOLD:IVORY,tmp);
        text(70,74,1,PINK,"HIT");text(70,91,1,BLUE,"连击");
        rect(0,112,96*g.decay/83,3,BLUE);
    }
    if(g.cinema){
        int x=clamp(17-g.cinema,0,5);
        rect(0,98,480,114,BLACK);
        mug(hero_face(),(x-5)*36,103,81,102);
        slash(216,100,226,107,35,BLACK);
        slash(0,95,480,6,3,PINK);
        slash(0,207,480,5,2,BLUE);
        logo(352,120,4,GOLD,specials[R.fighter][3]);
        mid(353,180,1,IVORY,"C H R O M A    B R E A K");
    }else if(g.tag&&P.z<80&&!zenith_ready()&&!(R.mode==TRIAL&&R.leg==2)){
        const char *notes[]={"","","极限闪避","破防","倒下","击破","能量不足","狂潮",""};
        const char *msg=notes[g.notice];
        if(g.notice==8)msg=zones[R.d].boss;
        if(g.notice==1)msg=R.mode==TRAIN?"连段练习":zones[R.d].name;
        if(g.notice==1&&mission())msg=city_stops[R.d][R.leg];
        slash(131,65,211,45,12,BLACK);
        logo(240,69,strlen(msg)>15?2:3,g.notice==4?RED:GOLD,msg);
    }
    if(!g.finish){
        const char *help=NULL;
        if(showcase)help="连招演练  /  轻触返回标题";
        else if(P.ready)help="现在按击  /  反击";
        else if(R.mode==TRAIN)help=zenith_ready()?"轻触上方极字或按 I    /    爆彩 L 消耗 100":"暂停可重置练习场    /    能量满 300 使出极技";
        else if(R.mode==STORY&&!R.d&&!R.room&&!save.cleared){
            if(g.age<3200)help="连按四次击  /  接专属技追打";
            else if(g.age<6300)help="按住击蓄力，松开打飞";
            else if(g.age<9200)help="红色预警变白时按闪，再按击";
        }
        if(help){
            slash(77,347,311,25,8,BLACK);
            mid(236,354,1,P.ready?GOLD:IVORY,help);
        }
    }
}
void arena(void){
    if(g.super)finish_back();
    else if(R.mode==TRIAL)trials_draw();
    else if(R.freewalk)walk_objects();
    else if(mission())objective_draw();
    else if(R.room==2)duel_draw();
    for(int i=0;i<g.count;i++){
        const Enemy *e=g.e+i;
        if(e->hp&&!e->delay){
            shadow(screen(e->x),e->kind==BOSS?71:48,e->z);
            if(!g.super&&e->act==TELL&&!(R.mode==TRIAL&&rival_cast(e)))warning(e);
        }
    }
    shadow(screen(P.x),49,P.z);
    for(int i=0;i<g.count;i++)enemy(g.e+i);
    if(g.super){
        if(R.fighter==SHION&&P.time>=44){zenith_draw();finish_actor();}
        else {finish_actor();zenith_draw();}
        header();pad();return;
    }
    player();
    if(!R.freewalk)technique_draw();
    for(int j=0;j<MAX_BALL;j++)if(g.orbs[j].ttl){
        Orb *o=g.orbs+j;
        int x=screen(o->x),y=floor_y()-o->z;
        stroke((Point){x,y},(Point){x-5*o->vx,y-5*o->vz},9,PINK);
        ball(x,y,15,BLACK);ball(x,y,13,PINK);ball(x,y,8,GOLD);ball(x,y,5,IVORY);
    }
    for(int i=0;i<MAX_FX;i++)effect(g.fx+i);
    if(g.burstAge&&!g.cinema){
        int x=clamp(screen(g.burstX),58,422);
        int y=clamp(floor_y()-g.burstZ-(34-g.burstAge)/2,89,211);
        slash(x-48,y-12,92,42,8,BLACK);
        aster_snprintf(tmp,sizeof tmp,"%d",g.burstDamage);
        mid(x,y-9,3,GOLD,tmp);
    }
    if(g.flash&&!save.still){
        rect(0,45,g.flash,330,RED);rect(480-g.flash,45,g.flash,330,RED);
    }
    if(!R.freewalk)overlays();
    header();
    pad();
    if(zenith_ready())zenith_button();
    if(R.freewalk)walk_hints();
    else if(!g.finish&&((!P.ready&&!g.cinema)||(R.mode==TRIAL&&R.side==1))){
        if(R.mode==TRIAL)trials_label();
        else if(mission())objective_label();
        else if(R.room==2)duel_hint();
    }
    if(v.banner&&!save.mute&&!g.talk&&!g.gate&&!g.rhythm&&vocal_track(v.nowPlaying)){
        int at=clamp(400+(4200-v.banner)/4,400,480)-480;
        slash(at-9,47,134,22,6,BLACK);
        text(at+6,52,1,BLUE,"♪");
        text(at+24,52,1,IVORY,tracks_zh[v.nowPlaying]);
    }
}
