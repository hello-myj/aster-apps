// Hero actions live with the combat simulation, independent of the renderer.
// Substep units match the existing contact windows. A pulse starts a fresh
// hit mask, whereas the tail of one swing can only connect once per target.
#pragma once
#include "ports.h"
static void pulse_hit(int move,int radius,int points){
    P.hitmask=0;
    contact(move,radius,points);
}
static void fire_star(int x,int z,int dx,int dz,int type){
    interaction();
    for(int i=0;i<10;i++){
        if(g.rays[i].time)continue;
        g.rays[i].age=0;
        g.rays[i].fromX=g.rays[i].x=x;g.rays[i].fromZ=g.rays[i].z=z;g.rays[i].vx=dx;g.rays[i].vz=dz;
        g.rays[i].mode=type;g.rays[i].time=type==3?45:28;g.rays[i].hit=0;
        return;
    }
}
// Defer firing until after recoil, gravity and boundary clamping. The
// displayed pose and the simulation share the same per-hand attachment.
static void shoot(int pose,int hand,int speed,int lift,int kind){
    P.pending=1;P.emitPose=pose;P.emitHand=hand;P.emitAct=P.act;
    P.emitVx=P.dir*speed;P.emitVz=lift;P.emitKind=kind;
}
static void emit_star(void){
    if(!P.pending)return;
    if(P.pending==2){
        Edge b=blade_frame(P.act,P.time);
        P.pending=0;
        if(b.id)fire_star(P.x+P.dir*b.tx-(P.dir<0),P.z+b.tz,P.emitVx,P.emitVz,P.emitKind);
        return;
    }
    P.pending=0;P.emitTicks=4;
    Port p=hina_ports[P.emitPose][P.emitHand];
    int x=P.x+P.dir*p.x-(P.dir<0);
    fire_star(x,P.z+p.z,P.emitVx,P.emitVz,P.emitKind);
}
static void projectile_tick(void){
    for(int i=0;i<10;i++){
        if(!g.rays[i].time)continue;
        int type=g.rays[i].mode;
        bool born=!g.rays[i].age++&&(R.fighter==HINA||R.fighter==SHION);
        if(!born){g.rays[i].x+=g.rays[i].vx;g.rays[i].z+=g.rays[i].vz;}
        int x=g.rays[i].x,z=g.rays[i].z;
        if(type==2&&z<14){g.rays[i].vz=5;g.rays[i].z=14;}
        if(type==3&&g.rays[i].time==28)g.rays[i].vx=-sign(g.rays[i].vx)*12;
        if(!born&&(x<0||x>WORLD||z<0||z>275)){g.rays[i].time=0;continue;}
        --g.rays[i].time;
        for(int n=0;n<g.count;n++){
            Enemy *e=g.e+n;
            if(!living(e)||(g.rays[i].hit>>n&1))continue;
            // A close target can stand between the sprite pivot and the
            // extended hand. Resolve the overlap without drawing a trail
            // through the shooter, including at the edge of the world.
            int gap=mag(x-e->x);
            if(born&&R.fighter==HINA&&e->x>=min(x,P.x)&&e->x<=max(x,P.x))gap=0;
            if(gap>(e->kind==BOSS?61:35)||mag(z-e->z-56)>65)continue;
            g.rays[i].hit|=1<<n;
            strike(e,type==4?ULT:VOLLEY,((int[]){12,24,14,25,18})[type]);
            if(!type||type==2){g.rays[i].time=0;break;}
        }
    }
}
// Orb return changes the projectile's allegiance; it can hit armored enemies.
static void repel(int range){
    for(int i=0;i<MAX_BALL;i++){
        Orb *o=g.orbs+i;
        if(!o->ttl||mag(o->x-P.x)>range||mag(o->z-P.z-52)>96)continue;
        int dir=o->vx?-sign(o->vx):P.dir;
        o->ttl=0;
        fire_star(o->x,max(30,o->z),dir*13,0,1);
        fx(o->x,o->z,BLOCK,dir,3,0);cue(SNAP_FX,84000);
        meter(10);
    }
}
static void start_tech(void){
    const int span[5][3]={{31,21,23},{34,28,27},{25,26,27},{30,19,25},{25,25,32}};
    int mode=P.z>6?2:axis()?1:0;
    int id=ART+mode;
    if(mode==1)P.dir=axis();else aim();
    P.techDir=P.dir;P.originX=P.x;P.originZ=P.z;
    act(id,span[R.fighter][mode]);++g.attackSerial;
    P.techBuf=P.buffer=P.charge=P.charged=P.hold=P.stage=P.link=P.guard=0;
    int cd=((int[]){98,114,82,100,94})[R.fighter];
    P.cooldown=(R.mode==TRAIN?46:cd)*(equipped(QUICK)||R.stash==4?2:3)/3;
    if(mode==2)P.vz=0;
    if(R.fighter==SHION&&mode==0)P.guard=21;
    else P.inv=max(P.inv,mode==1?11:6);
    if(R.fighter==SAKU&&!mode){P.vz=12;P.jumped=1;P.air=0;}
    if(R.fighter==HINA&&mode==1){P.dir=-P.dir;P.vz=7;P.jumped=1;}
    cue(RUSH,((int[]){86500,48000,98200,75400,108000})[R.fighter]);
}
// Each new edge window can hit once. Hold frames keep the gate open
// without replaying the cue, spawning duplicates or resetting the mask.
static void shion_cut(int m,int t){
    Edge b=blade_frame(m,t);
    if(!b.hit)return;
    bool first=!t||blade_frame(m,t-1).hit!=b.hit;
    if(first){
        P.hitmask=0;
        int pitch=m==HEAVY?48800:m==RISE?85000:m==CROSS?79000:60200+3800*b.hit;
        cue(MOONCUT_FX,pitch);
    }
    static const int power[]={
        [JAB]=13,[CROSS]=16,[KICK]=22,[RISE]=29,[AIR]=29,[DIVE]=32,
        [HEAVY]=39,[COUNTER]=39,[RUSH_HIT]=29,[ART]=26,
        [DESCENT]=29,[RIPOSTE]=50,[SHIFT]=25
    };
    int damage=power[m];
    if(b.hit==2&&m==KICK)damage=14;
    if(b.hit==3&&m==SHIFT)damage=22;
    contact(m,blade_reach(b),damage);
    if(first&&(m==HEAVY||m==DESCENT)){
        // Launch from the displayed tip after landing/arena clamping.
        P.pending=2;P.emitVx=P.dir*12;P.emitVz=m==HEAVY?0:-4;
        P.emitKind=m==HEAVY?3:2;
    }
}
static void tech_motion(int m,int t){
    int d=P.dir;
    if(m==RIPOSTE){
        if(t<=7)P.x+=d*16;
        return;
    }
    switch(R.fighter){
    case REI:
        if(m==ART){
            if(t<26)repel(122);
            if(t==3||t==14)pulse_hit(ART,129,21);
        }else if(m==SHIFT){
            if(t<8)P.x+=d*12;
            if(t>=2&&t<13)contact(m,116,37);
            if(t==13){P.vz=7;pulse_hit(RISE,85,22);}
        }else{
            if(t==6)P.vz=-14;
            if(t>=6&&t<13)P.x+=d*8;
            if(t==12){fx(P.x,20,RING,d,4,0);pulse_hit(m,163,52);}
        }
        break;
    case RYO:
        if(m==ART){
            if(t<=10)P.inv=max(P.inv,3);
            if(t==12){
                fx(P.x,6,DUST,d,5,0);freeze(3,6);
                fire_star(P.x,22,12,0,1);fire_star(P.x,22,-12,0,1);
                pulse_hit(m,117,48);
            }
        }else if(m==SHIFT){
            if(t<13)P.x+=d*10;
            if(t>=3&&t<15)contact(m,94,38);
            if(t==17)pulse_hit(HEAVY,135,42);
        }else{
            if(t==4)P.vz=-18;
            if(t==11||t==17){fx(P.x,6,SHOCK,d,5,0);pulse_hit(m,162,35);}
        }
        break;
    case SAKU:
        if(m==ART){
            if(t<7)move_toward(158,6);
            if(t==1||t==8)pulse_hit(m,112,26);
        }else if(m==SHIFT){
            if(t<9)P.x+=d*17;
            if(t==3)pulse_hit(m,115,25);
            if(t==11){P.dir=-P.dir;P.inv=max(P.inv,5);}
            if(t==15)pulse_hit(m,159,36);
        }else{
            if(t%6==0&&t<20)pulse_hit(m,121,16);
            if(t<17)move_toward(260,9);
            if(t==17)P.vz=-12;
        }
        break;
    case SHION:
        if(m==ART&&t==21)P.guard=0;
        if(m==SHIFT){
            if(t<8)P.x+=d*20;
            if(t==11){
                Enemy *target=nearest();
                P.dir=target&&mag(target->x-P.x)>4?sign(target->x-P.x):-P.techDir;
            }
        }
        break;
    case HINA:
        if(m==ART){
            if(t==2||t==10||t==18){
                shoot(t==10?5:4,0,15,0,1);cue(STRIKE,99400-t*700);
            }
        }else if(m==SHIFT){
            if(t<14)P.x-=d*7;
            if(t==3||t==9||t==15)shoot(13,(t/6)&1,16,-2,2);
        }else if(t%4==1&&t<24){
            shoot(14,(t/4)&1,7+t/3,-9,2);
            cue(STRIKE,90000+t*800);
        }
        break;
    }
}
static bool variant_attack(int m,int t){
    int d=P.dir;
    if(m==IDLE||m==CHARGE||m==HURT||m==LAND||m==DASH)return false;
    if(R.fighter==HINA){
        if(m==HEAVY||m==COUNTER){
            if(t==4||t==9){shoot(9,t==9,18,0,1);cue(STRIKE,53800);}
            if(t==4)P.x-=d*9;
        }else if(m==AIR||m==DIVE){
            if(t==2||t==6)shoot(m==DIVE?14:13,t==6,12,m==DIVE?-10:-3,2);
        }else{
            if(t==2||(m==CROSS&&t==6)||(m==RISE&&t%5==1&&t<18)){
                int pose=m==JAB?4:m==CROSS?5:m==KICK?6:m==RISE?7:9;
                shoot(pose,m==KICK||(m==CROSS&&t==6),16,m==RISE?2:0,m==KICK?2:0);
                cue(STRIKE,89000+t*900);
            }
            if(t>=5&&axis())P.x+=2*axis();
        }
        return true;
    }
    if(R.fighter==SHION){
        if(t<6)move_toward(m==AIR?220:184,m==RUSH_HIT||m==COUNTER?17:m==AIR?10:6);
        if(m==AIR&&t==3){
            Enemy *target=nearest();
            if(target&&P.z-target->z>54)P.vz=-7;
        }
        return true;
    }
    if(R.fighter==RYO){
        if(m==RISE){
            if(t==6){fx(P.x,8,RING,d,5,0);pulse_hit(HEAVY,142,42);}
            return true;
        }
        if(m==JAB||m==CROSS){
            if(t<5)move_toward(154,7);
            if(t>=3&&t<=9)contact(m,98,m==JAB?21:27);
            return true;
        }
        if(m==HEAVY&&t==6)fire_star(P.x,32,d*12,0,1);
    }
    if(R.fighter==SAKU){
        if(m==KICK){if(t==3||t==9)pulse_hit(m,113,17);return true;}
        if(m==AIR){if(t==2||t==7)pulse_hit(m,120,18);if(t<9)move_toward(200,7);return true;}
        if(m==RUSH_HIT&&t==5)P.vz=7;
    }
    return false;
}
static void ultimate(int t){
    int d=P.dir;
    switch(R.fighter){
    case REI:
        if(t==2||t==9||t==16||t==26){
            fx(P.x,60,RING,d,5,0);pulse_hit(ULT,275,t==26?53:23);
        }
        break;
    case RYO:
        if(t==22)cue(HORIZON_FX,65536);
        if(t>=23&&t<=58&&(t-23)%5==0){
            pulse_hit(ULT,WORLD,t==58?55:17);
            if(!save.still)g.shake=max(3,g.shake);
        }
        break;
    case SAKU:
        if(t==2)cue(CYCLONE_FX,62200);
        if(t==2||t==11||t==21||t==31||t==41){
            P.x=clamp(g.aimX+((t/10)%2?95:-95),36,WORLD-36);
            aim();P.z=t==41?0:32+mag(t-21)*3;
            pulse_hit(ULT,240,t==41?58:26);
        }
        break;
    case SHION:{
        if(t==2||t==10||t==18){
            P.x=clamp(g.aimX+(t==10?96:-96),33,WORLD-33);
            P.dir=t==10?-1:1;
            P.z=P.vz=0;P.air=P.jumped=0;
        }
        Edge b=blade_frame(ULT,t);
        if(b.hit&&b.hit!=blade_frame(ULT,t-1).hit){
            if(b.hit==4){
                fx(g.aimX,60,SHOCK,d,5,0);cue(SHATTER,54000);pulse_hit(ULT,204,98);
            }else{
                cue(MOONCUT_FX,59000+960*t);pulse_hit(ULT,blade_reach(b),26);
            }
        }
        break;
    }
    case HINA:
        if(t==3||t==29)cue(STARLIGHT_FX,t==3?64000:72000);
        if(t>=3&&t<51&&(t%4)==3){
            Enemy *e=nearest();
            if(e&&mag(e->x-P.x)>6)P.dir=sign(e->x-P.x);
            int k=(t-3)/4;
            shoot(k%4<2?5:6,k%2,17,k%3-1,4);
            cue(STRIKE,93500+t*350);
        }
        if(t==51)pulse_hit(ULT,340,50);
        break;
    }
}
