// Recruitment opponents only. Their moves run on the same clock as the
// player. Never enter the player's cutscene or seize control of the target.
enum { NORMAL_STRING, SIGNATURE, RIVAL_BURST, RIVAL_LIMIT };

bool rival_cast(const Enemy *e){
    return invitation()&&e==g.e&&e->hp&&challenge.special>=RIVAL_BURST&&
        (e->act==TELL||e->act==SWING);
}
// The cue, perfect dodge test, and damage all use the committed lane.
// In particular, Shion is already BEHIND the target by the white flash.
bool rival_threat(const Enemy *e){
    int off=mag(P.x-e->mark),forward=(P.x-challenge.start)*challenge.dir;
    bool limit=challenge.special==RIVAL_LIMIT;
    switch(b.rival){
    case RYO:return limit?(forward>=-12&&forward<=max(0,mag(e->mark-challenge.start)-66)+105&&P.z<118)
                         :(forward>=18&&P.z<126);
    case SAKU:return off<=(limit?78:80);
    case SHION:return off<=(limit?90:84);
    default:return limit?(off<=34||mag(off-132)<=34):forward>=25;
    }
}
static void earn(int points){
    challenge.charge=min(MAX_METER,challenge.charge+points);
}
// Aiming an ordinary bolt and a burst use the very same hand anchors as
// the player. The trajectory is fixed at emission; later turns can't home it.
static void rival_star(Enemy *e,int pose,int speed,int vz){
    Port port=hina_ports[pose][0];
    int x=e->x+port.x*e->dir-(e->dir<0),z=e->z+port.z;
    for(int j=0;j<MAX_BALL;j++)if(!g.orbs[j].ttl){
        g.orbs[j]=(Orb){x,z,e->dir*speed,vz,66,0};
        effect(x,z,FLASH,e->dir,1);cue(STARLIGHT_FX,60700+3000*(pose-4));
        break;
    }
}
static int mix_x(int from,int to,int t,int n){
    return from+(to-from)*clamp(t,0,n)/n;
}
static int ring_x(int x){return clamp(x,32,WORLD-32);}
static void wind_up(Enemy *e,int move);
static void power_action(Enemy *e);
static void power_start(Enemy *e,int tier){
    Challenge *q=&challenge;
    bool limit=tier==RIVAL_LIMIT;
    q->special=tier;q->stage=q->guard=0;q->follow=-1;
    q->charge-=limit?MAX_METER:100;
    q->bank=!limit;
    q->wait=limit?168:112;
    q->hp=P.hp;q->start=e->x;q->dir=aim(e->x,P.x);
    e->act=TELL;e->mark=P.x;e->dir=q->dir;e->time=e->z=0;
    e->move=((int[]){TRAIN_RUSH,LEAP,RAM,limit?HAIL:PULSE})[R.d];
    e->span=limit?((int[]){64,44,64,46})[R.d]:((int[]){32,28,30,30})[R.d];
    b.hit=0;
    if(limit)cue(CHIME_FX,57700);
    else cue(BURST_FX,((int[]){47800,78600,84700,68700})[R.d]);
}
static void power_wind(Enemy *e){
    Challenge *q=&challenge;
    int t=++e->time,left=e->span-t,d=q->dir;
    bool limit=q->special==RIVAL_LIMIT;
    // Retreat in the first third of the charge so point-blank opponents
    // don't start behind the palms or muzzle. Never track after the flash.
    if(!limit&&t<=10&&(b.rival==RYO||b.rival==HINA)){
        int back=clamp(102-(e->mark-e->x)*d,0,11);
        e->x=ring_x(e->x-back*d);q->start=e->x;
        if(back&&t==1)effect(e->x,8,DUST,-d,2);
    }
    if(limit){
        if(t==6)cue(REI_HOLD+2*b.rival,65536);
        if(b.rival==RYO){
            if(t==12)cue(OVERCHARGE_FX,65536);
        }else if(b.rival==SAKU){
            if(t==16)cue(WHIRL_FX,62400);
        }else if(b.rival==SHION){
            int u=clamp(40-left,0,8);
            e->x=mix_x(q->start,ring_x(e->mark+112*d),u,8);e->z=u*(8-u)/3;
            if(left==39)cue(REI_RELEASE+2*b.rival,65536);
            if(left==36)cue(EDGE2_FX,60100);
            if(left==9)cue(LOCK_FX,65536);
        }else {
            e->z=clamp(t-7,0,28)*3;
            if(left==8)cue(FALL_FX,65536);
        }
        if(left==4&&b.rival==RYO)cue(RYO_RELEASE,65536);
    }else if(b.rival==RYO&&left==5)cue(HORIZON_FX,65536);
    if(left==8)cue(SNAP_FX,91000);
    if(left)return;
    e->act=SWING;e->time=0;
    e->span=limit?((int[]){30,52,36,54})[R.d]:((int[]){32,40,38,34})[R.d];
    power_action(e);
}
static void rival_rest(Enemy *e,int ticks){
    challenge.guard=0;
    e->z=e->time=0;e->act=RECOVER;e->span=ticks-2*R.hard;
}
// The player gets one escape opportunity per committed lane. Repeated
// visuals do not cause unavoidable damage while the player is in hitstun.
static void power_action(Enemy *e){
    Challenge *q=&challenge;
    int t=e->time,d=q->dir,m=e->mark,from=q->start;
    bool limit=q->special==RIVAL_LIMIT;
    if(t>=e->span){
        rival_rest(e,limit?41:31);
        return;
    }
    if(b.rival==RYO){
        if(limit){
            int u=min(8,t),stop=from+d*max(0,mag(m-from)-66);
            e->x=mix_x(from,stop,u*u,64);e->z=u*(8-u);
            if(t==8){
                cue(KNOCKOUT_FX,65536);effect(e->x+65*d,68,SHOCK,d,4);
                if(!save.still)g.shake=7;
            }
            if(t==21)cue(AFTER_FX,65536);
            if(t>=4&&t<=10&&rival_threat(e)&&(P.x-e->x)*d<=105)punish(e,39);
        }else{
            if(t%4==0&&t<24)cue(CRUSH,57000+700*t);
            if(t<24&&rival_threat(e))punish(e,25);
        }
    }else if(b.rival==SAKU&&!limit){
        int part=t/8,dir=part%2?-d:d;
        int a=part?ring_x(m-76*dir):from;
        e->x=mix_x(a,part==4?m:ring_x(m+76*dir),t%8+1,8);
        e->dir=dir;e->z=part==4?7*(7-t%8):(t%8)*(8-t%8)*2+part*14;
        if(!(t%8))cue(CYCLONE_FX,58000+part*3200);
        if(t%8==4&&rival_threat(e))punish(e,23);
    }else if(b.rival==SAKU){
        int up=min(40,t);
        e->x=mix_x(from,m,up,15)+d*up*(40-up)*(20-up)/680;
        e->z=up*(40-up)*3/8;
        e->dir=up>13&&up<26?-d:d;
        if(!t||t==21)cue(WHIRL_FX,t?70700:62700);
        if(t==30)cue(SAKU_RELEASE,65536);
        if(t==40){
            cue(HEEL_FX,65536);effect(m,9,SHOCK,d,4);
            if(!save.still)g.shake=6;
        }
        if(t==7||t==22||t==40){
            if(rival_threat(e))punish(e,t==40?39:31);
        }
    }else if(b.rival==SHION){
        if(!limit&&t<24){
            int part=t/8,dir=part%2?-d:d;
            int a=part?ring_x(m-91*dir):from;
            e->x=mix_x(a,ring_x(m+91*dir),t%8+1,8);e->dir=dir;
            if(!(t%8))cue(MOONCUT_FX,60000+4000*part);
            if(t%8==4&&rival_threat(e))punish(e,24);
        }
        if(limit&&t<=24&&!(t%4)){
            cue((t/4)%2?EDGE2_FX:EDGE1_FX,59500+550*t);
            if(rival_threat(e))punish(e,34);
        }
        if(t==(limit?28:25)){
            cue(SLICE_FX,65536);effect(m,62,CUT_FX,d,4);
            if(!save.still)g.shake=5;
            if(rival_threat(e))punish(e,limit?40:27);
        }
    }else if(limit){
        e->z=t<40?84+min(t,40-t)/2:max(0,84-(t-40)*7);
        if(t==29)cue(HINA_RELEASE,65536);
        if(t<34&&t%3==0){
            int lane=t/3%3-1;
            cue(THUNDER_FX,62500+lane*3300);
            if(mag(P.x-m-132*lane)<=34)punish(e,30);
        }
        if(t==36)cue(FALL_FX,65536);
        if(t==40){
            cue(LASER_FX,65536);
            if(!save.still)g.shake=6;
            if(rival_threat(e))punish(e,38);
        }
    }else{
        bool fire=(t<=24&&!(t%6))||t==29;
        if(fire){
            int i=t==29?5:t/6;
            e->x=ring_x(e->x-8*d);
            rival_star(e,4+i%2,10+i%2,i%3==1?0:-2);
        }
    }
    e->x=ring_x(e->x);
}

// Decide from the current spacing at each link. No input inspection and
// no homing after the tell: crossing the rival can bait a whiff.
static int opener(int gap,bool skill){
    Challenge *q=&challenge;
    int last=q->previous,k=q->skill%3;
    bool near=gap<103,high=P.z>31;
    switch(b.rival){
    case RYO:
        if(skill)return k==1?TRAIN_RUSH:k==2?LEAP:STOMP;
        if(high&&last!=FLY)return FLY;
        if(near)return last==HOOK?STOMP:HOOK;
        return last==RAM?LEAP:RAM;
    case SAKU:
        if(skill)return k==1?FLY:k==2?SLIDE:LEAP;
        if(high)return last==FLY?LEAP:FLY;
        if(gap>164)return last==LEAP?SLIDE:LEAP;
        return last==SLIDE?FLY:SLIDE;
    case SHION:
        if(skill)return k==1?RAM:k==2?SWEEP:LEAP;
        if(high)return last==LEAP?RAM:LEAP;
        if(near)return last==HOOK?RAM:HOOK;
        return last==RAM?SWEEP:RAM;
    default:
        if(skill)return k==1?HAIL:k==2?SWEEP:PULSE;
        if(near)return last==SLIDE?PULSE:SLIDE;
        return last==PULSE?HAIL:PULSE;
    }
}
static int follow_move(const Enemy *e,int m){
    Challenge *q=&challenge;
    if(q->stage+1>=q->chain)return -1;
    int gap=mag(P.x-e->x);
    if(b.rival==RYO){
        if(m==STOMP)return gap<96?HOOK:RAM;
        if(m==HOOK)return gap>124?RAM:STOMP;
        return gap<96?HOOK:gap<152?STOMP:LEAP;
    }
    if(b.rival==SAKU)return m==FLY?(gap<143?SLIDE:LEAP):m==SLIDE?FLY:SLIDE;
    if(b.rival==SHION)return m==RAM?(gap<99?HOOK:SWEEP):m==HOOK?SWEEP:RAM;
    return m==HAIL?SWEEP:m==SLIDE?PULSE:gap<123?SLIDE:HAIL;
}
static void wind_up(Enemy *e,int move){
    Challenge *q=&challenge;
    int gap=mag(P.x-e->x);
    if(move==HOOK&&gap>125)move=RAM;
    if(move==FLY&&gap>185&&b.rival==SAKU)move=LEAP;
    if(move==STOMP&&gap>163)move=LEAP;
    if(move==PULSE&&gap<70)move=SLIDE;
    int wind=move==HOOK?16:move==STOMP?24:move==LEAP?28:move==HAIL?30:move==SWEEP?24:20;
    if(q->stage)wind=move==LEAP||move==HAIL?21:move==STOMP?17:14;
    else if(q->special)wind+=5;
    q->follow=follow_move(e,move);
    e->act=TELL;e->time=0;e->move=move;e->mark=P.x;
    e->dir=aim(e->x,P.x);e->span=wind-R.hard-b.rage;
    b.hit=0;b.first=e->x;
    if(q->special&&!q->stage)cue(((int[]){RUSH,WHIRL_FX,LOCK_FX,STARLIGHT_FX})[R.d],62400);
    else cue(RUSH,56400+3600*q->stage);
}
static void select_attack(Enemy *e){
    Challenge *q=&challenge;
    int gap=mag(P.x-e->x);
    e->dir=aim(e->x,P.x);
    e->reload=dec(e->reload);
    bool saving=q->bank;
    int tier=!q->wait&&!saving&&q->charge>=100&&q->turn?RIVAL_BURST:
        !q->wait&&q->charge==MAX_METER?RIVAL_LIMIT:0;
    bool skill=q->turn%2==1;
    int m=opener(gap,skill);
    if(m==q->previous&&skill){
        m=((int[]){TRAIN_RUSH,FLY,SWEEP,HAIL})[R.d];
        if(m==q->previous)m=b.rival==HINA?PULSE:LEAP;
    }
    int range=tier?242:m==TRAIN_RUSH?286:m==HOOK?108:m==FLY?168:m==STOMP?143:
              m==RAM?199:m==SLIDE?221:259;
    bool outside=e->x<g.cam+20||e->x>g.cam+460;
    if(outside||gap>range||e->reload){
        int speed=b.rival==RYO?6:b.rival==SAKU?9:7;
        int stride=outside||gap>range?speed:gap<(b.rival==HINA?131:55)?-4:0;
        e->x=ring_x(e->x+e->dir*stride);return;
    }
    // Don't start an expensive cast inside an invulnerable player attack.
    if(tier&&(P.act==ULT||q->guard==11)){e->reload=2;return;}
    if(tier==RIVAL_BURST&&(b.rival==RYO||b.rival==HINA)&&gap<87&&
       mag(ring_x(e->x-100*e->dir)-e->x)+gap<87){
        b.escape=10;b.flip=e->dir;
        cue(SLIP_FX,64000);
        return;
    }
    if(tier){power_start(e,tier);return;}
    q->special=skill?SIGNATURE:NORMAL_STRING;
    q->stage=0;q->hp=P.hp;
    q->chain=skill&&b.rage?3:skill||q->turn%3!=2?2:1;
    q->turn++;q->previous=m;
    if(skill)q->skill++;
    wind_up(e,m);
}

static void release_attack(Enemy *e){
    int m=e->move;
    e->time=0;e->act=SWING;
    e->span=m==TRAIN_RUSH?16:m==SLIDE?14:m==RAM?13:m==PULSE?15:m==FLY?14:10;
    b.first=e->x;
    int sound=m==TRAIN_RUSH?CRUSH:m==LEAP?HEEL_FX:m==STOMP?SLAM_FX:
        m==HAIL?THUNDER_FX:m==SWEEP?(b.rival==HINA?LASER_FX:SLICE_FX):
        b.rival==SHION?(challenge.stage?EDGE2_FX:EDGE1_FX):
        b.rival==SAKU?CYCLONE_FX:b.rival==HINA?RUSH:m==HOOK?JAB_FX:CRUSH;
    cue(sound,65536);
}
static void challenge_swing(Enemy *e){
    Challenge *q=&challenge;
    int m=e->move,t=e->time,d=e->dir,was=P.hp;
    int bonus=2*b.rage+(q->special?2:0)-(q->follow>=0?5:0);
    if(m==LEAP||m==STOMP){
        int radius=m==LEAP?72:144;
        if(!t)effect(e->x,10,SHOCK,d,4);
        if(t<4&&mag(P.x-e->x)<radius&&P.z<(m==LEAP?59:38))punish(e,17+bonus);
    }else if(m==HAIL){
        for(int i=-1;i<=1;i++){
            int x=e->mark+132*i;
            if(!t)effect(x,21,RING,1,3);
            if(t<6&&mag(P.x-x)<32)punish(e,16+bonus);
        }
    }else if(m==SWEEP){
        int dx=(P.x-e->x)*d;
        if(t<8&&dx>=-10&&dx<320&&P.z<40)punish(e,16+bonus);
    }else if(m==PULSE){
        if(t==0||t==8)rival_star(e,t?5:4,t?10:8,t?0:-2);
        if(t<6)e->x-=d*3;
    }else{
        int speed=m==TRAIN_RUSH?22:m==RAM?15:m==FLY?10:m==SLIDE?14:5;
        int active=m==TRAIN_RUSH||m==SLIDE?13:m==RAM||m==FLY?10:4;
        if(t<active)e->x+=speed*d;
        if(m==FLY)e->z=t*(13-t);
        e->x=ring_x(e->x);
        int dx=(P.x-e->x)*d;
        int reach=m==HOOK?91:m==TRAIN_RUSH?110:62;
        int high=m==SLIDE?33:m==RAM?82:m==HOOK?90:113;
        if(t<active&&dx>=-21&&dx<=reach&&P.z<high)
            punish(e,(m==TRAIN_RUSH?21:m==RAM?17:15)+bonus);
        if(t<active&&!(t%5))effect(e->x,e->z+8,DUST,d,2);
    }
    if(P.hp<was){
        earn(13);
        // Light confirms leave the player actionable before a second hit.
        // Never shorten a dodge, successful parry or other existing i-frames.
        if(q->follow>=0&&P.act==HURT)P.inv=21;
    }
    e->x=ring_x(e->x);
    if(++e->time<e->span)return;
    e->z=0;earn(17);
    // Confirm a connected string into a burst instead of returning to
    // idle first. The new cast still commits to a fresh, dodgeable lane.
    if(P.hp<q->hp&&P.hp&&!q->bank&&!q->wait&&q->charge>=100&&
       mag(P.x-e->x)<=221&&(q->stage||q->special)){
        q->follow=-1;q->special=q->stage=0;
        e->act=WALK;e->reload=e->time=0;
        return;
    }
    if(q->follow>=0){
        ++q->stage;
        q->previous=q->follow;
        wind_up(e,q->follow);
    }else rival_rest(e,P.hp<q->hp?11:q->special?28:q->stage?23:19);
}

static bool challenge_enemy(Enemy *e){
    Challenge *q=&challenge;
    q->guard=dec(q->guard);
    q->wait=dec(q->wait);
    if(!rival_cast(e)){
        earn((q->life-e->hp+1)/2+(e->act!=WALK&&g.step%2==0));
        if(!b.rage&&e->hp*20<=e->cap*11){
            b.rage=1;b.spawnGlow=37;earn(52);
            effect(e->x,e->z+64,SHOCK,e->dir,4);cue(CHIME_FX,79900);
        }
    }
    q->life=e->hp;
    if(e->act==STUN){
        ++q->stun;
        if(P.act==ULT||e->z>12||e->time<5||(!q->guard&&b.hpAt-e->hp<110&&q->stun<44))return false;
        b.escape=10;b.flip=e->x<176?1:e->x>688?-1:aim(P.x,e->x);
        e->act=WALK;e->time=e->reload=e->vx=e->vz=e->wall=0;
        effect(e->x,42,BLOCK,b.flip,2);cue(SLIP_FX,63400);
    }
    e->flash=dec(e->flash);
    if(b.escape){
        --b.escape;e->dir=aim(e->x,P.x);
        e->x=ring_x(e->x+b.flip*12);e->z=b.escape*(10-b.escape);
    }else if(e->act==TELL){
        if(rival_cast(e)){power_wind(e);return true;}
        int left=e->span-++e->time;
        if(e->move==LEAP){
            int u=clamp(18-left,0,18);
            e->x=mix_x(b.first,e->mark,u,18);e->z=u*(18-u)*3/2;
        }else if(left>8){
            int gap=mag(P.x-e->x);
            int shift=b.rival==HINA?(gap<150?-3:0):
                e->move==HOOK&&gap>78?3:e->move==STOMP?-1:gap>100?2:0;
            e->x=ring_x(e->x+shift*e->dir);
        }
        if(left==8)cue(SNAP_FX,91000);
        if(!left)release_attack(e);
    }else if(e->act==SWING){
        if(rival_cast(e)){++e->time;power_action(e);}
        else challenge_swing(e);
    }else if(e->act==RECOVER){
        if(e->time<7&&q->special<RIVAL_BURST&&mag(P.x-e->x)<84)
            e->x=ring_x(e->x-aim(e->x,P.x)*3);
        if(++e->time>=e->span){
            e->act=WALK;e->time=0;e->reload=3;q->special=q->stage=0;
        }
    }else select_attack(e);
    return true;
}
