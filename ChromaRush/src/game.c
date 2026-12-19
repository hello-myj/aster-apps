#include "app.h"

View v;
static int previous;
static bool cancel;

static void hint(int id){
    v.hint=id;v.hintMs=1450;v.dirty=true;
}

void show(Scene next){
    Scene from=v.scene;
    v.scene=next;
    v.drag=false;
    v.dirty=true;
    v.age=v.hintMs=0;
    if(next!=GUIDE&&next!=SETTINGS)v.parent=TITLE;
    int track=1;
    switch(next){
    case TITLE:backdrop(0);track=0;break;
    case MAP:backdrop(2+v.d);break;
    case CAST:backdrop(1);break;
    case GALLERY:backdrop(9+v.page);break;
    case INTRO:backdrop(9+2*R.d+chief(&R));track=chief(&R)?7:2+R.d;break;
    case ARENA:
        backdrop(2+R.d);
        if(from!=PAUSE&&from!=GUIDE)reset_canvas();
        L=(Line){.end=R.p};
        F=(Forecast){0};
        v.phase=READY;
        track=chief(&R)?7:2+R.d;
        break;
    case PAUSE:case QUIT:
        track=chief(&R)?7:2+R.d;break;
    case GUIDE:case SETTINGS:
        if(v.parent==PAUSE||v.parent==ARENA)track=chief(&R)?7:2+R.d;
        else track=0;
        break;
    case PERK:deal(&R,v.cards);track=2+R.d;break;
    case RESULT:backdrop(2+R.d);track=v.won?8:1;break;
    case CHOICE:backdrop(8);track=8;break;
    case ENDING:backdrop(19+v.ending);track=8;break;
    }
    music(track);
}
static void next_room(void){
    setup(&R);
    save.active=1;
    store();
    show(chief(&R)||!R.room?INTRO:ARENA);
}
static void start(void){
    R=(Run){.d=v.d,.hero=v.hero,.hard=v.hard,.hp=v.hard?5:7,.life=v.hard?5:7,
        .seed=save.serial*1597u+v.d*389+817,.energy=0};
    save.last=v.hero;
    v.won=v.record=false;
    next_room();
}

int award(void){
    if(!v.won)return 0;
    return R.hurt==0&&R.turns<=17+R.d*2?3:R.hurt<=3?2:1;
}
static void finish(bool win){
    v.won=win;
    save.active=0;
    if(win){
        R.score+=R.hp*150+max(0,36-R.turns)*80;
        save.cleared=max(save.cleared,R.d+1);
        v.record=R.score>save.high[R.hard][R.d];
        if(v.record)save.high[R.hard][R.d]=R.score;
        int *medal=&save.medal[R.hard][R.d];
        *medal=max(*medal,award());
    }
    store();
    show(RESULT);
    cue(win?WIN:LOSE,65536);
}

static void advance(void){
    if(chief(&R)){finish(true);return;}
    if(R.room==1||R.room==3){
        save.active=2;store();show(PERK);
    }else{++R.room;next_room();}
}
static void overlay(Scene page){
    v.parent=v.scene;
    v.page=0;
    show(page);
}
void back(void){
    switch(v.scene){
    case TITLE:aster_app_exit(0);break;
    case SETTINGS:case GUIDE:show(v.parent);break;
    case GALLERY:case MAP:show(TITLE);break;
    case CAST:show(MAP);break;
    case ARENA:if(!v.phase)show(PAUSE);break;
    case PAUSE:show(ARENA);break;
    case QUIT:show(PAUSE);break;
    case INTRO:case PERK:show(TITLE);break;
    case RESULT:if(v.won&&R.d==5)show(CHOICE);else show(MAP);break;
    case CHOICE:show(RESULT);break;
    case ENDING:show(TITLE);break;
    }
}

static void menu(Point p){
    int x=p.x,y=p.y;
    if(v.age<110)return;
    if(v.scene!=TITLE&&v.scene!=ARENA&&x<80&&y<59){back();return;}
    switch(v.scene){
    case TITLE:
        if(y>312&&y<393&&x>=78&&x<=402){
            if(!save.active)show(MAP);
            else {
                v.d=R.d;v.hero=R.hero;v.hard=R.hard;
                show(save.active==2?PERK:ARENA);
            }
        }else if(y>=402&&y<467){
            if(x<168)overlay(GUIDE);
            else if(x<318){
                if(!save.cleared){hint(4);return;}
                v.page=0;show(GALLERY);
            }else overlay(SETTINGS);
        }else return;
        break;
    case MAP:
        if(y>=392){
            if(x<174){
                if(v.d>=save.cleared){hint(5);return;}
                v.hard^=1;v.dirty=true;
            }else if(v.d<=save.cleared)show(CAST);
            else {hint(4);return;}
        }else if(y>=320){
            v.d=clamp((x-15)/75,0,5);v.hard=0;show(MAP);
        }else if(y>=60){
            v.d=(v.d+(x<240?5:1))%6;v.hard=0;show(MAP);
        }else return;
        break;
    case CAST:
        if(y>=394)start();
        else if(y>=312){
            int k=clamp((x-15)/75,0,5);
            if(k>save.cleared){hint(6);return;}
            v.hero=k;v.dirty=true;
        }else return;
        break;
    case INTRO:if(v.age>=230)show(ARENA);return;
    case PAUSE:
        if(y>=106&&y<168)show(ARENA);
        else if(y>=178&&y<238)overlay(GUIDE);
        else if(y>=246&&y<306)overlay(SETTINGS);
        else if(y>=314&&y<374)show(TITLE);
        else if(y>=383&&y<449)show(QUIT);
        else return;
        break;
    case QUIT:
        if(y<264||y>343)return;
        if(x<240)show(PAUSE);
        else {save.active=0;store();show(MAP);}
        break;
    case SETTINGS:
        if(y>=107&&y<338){
            int *fields[]={&save.mute,&save.quiet,&save.still};
            *fields[(y-107)/77]^=1;
            store();show(SETTINGS);
        }else if(y>372)back();
        else return;
        break;
    case GUIDE:
        if(y>=391){
            if(x<145&&v.page>0)--v.page;
            else if(v.page==2)back();
            else ++v.page;
            v.dirty=true;
        }else return;
        break;
    case GALLERY:
        v.page=(v.page+2*save.cleared+(x<240?-1:1))%(2*save.cleared);
        show(GALLERY);break;
    case PERK:
        if(y<126||y>=423||v.age<300)return;
        choose(&R,v.cards[(y-126)/99]);
        ++R.room;next_room();return;
    case RESULT:
        if(y<378||v.age<350)return;
        if(!v.won&&x>=216)start();
        else if(v.won&&R.d==5)show(CHOICE);
        else {if(v.won&&x>=216){v.d=min(5,R.d+1);v.hard=0;}show(MAP);}
        return;
    case CHOICE:
        if(y>=221&&y<=432){
            v.ending=y<328?0:1;
            save.ending|=1<<v.ending;
            store();show(ENDING);
        }else return;
        break;
    case ENDING:if(v.age>600)show(TITLE);return;
    default:return;
    }
    if(v.scene!=ARENA&&v.scene!=PAUSE&&v.scene!=QUIT&&v.parent!=PAUSE&&v.parent!=ARENA)cue(SELECT,65536);
}

// Process contacts in travel order even when a fast swipe skips touch samples.
static void trace(Point a,Point b){
    int dx=b.x-a.x,dy=b.y-a.y;
    int len=max(1,sq(dx)+sq(dy));
    int last=-1;
    for(int pass=0;pass<N;pass++){
        int k=-1,nearest=len+1;
        for(int i=0;i<N;i++){
            Unit *u=&R.u[i];
            if(!u->hp)continue;
            Point q=u->p;
            int t=clamp((q.x-a.x)*dx+(q.y-a.y)*dy,0,len);
            if(t<=last||t>=nearest)continue;
            Point foot={a.x+dx*t/len,a.y+dy*t/len};
            if(d2(foot,q)<=sq(u->kind==BOSS?45:32)){nearest=t;k=i;}
        }
        if(k<0)break;
        last=nearest;
        if(k==previous)continue;
        previous=k;
        if(L.n>1&&k==L.ids[L.n-2]){
            rebuild(&R,&L,L.n-1);
            cue(PICKUP,45000);
        }else if(append(&R,&L,k)){
            cue(PICKUP,min(126000,50000+L.n*9000));v.hintMs=0;
        }else if(!L.n||k!=L.ids[L.n-1])hint(1);
    }
    if(previous>=0&&d2(b,R.u[previous].p)>sq(53))previous=-1;
    if(L.n){
        Point q=R.u[L.ids[L.n-1]].p;
        int d=distance(q,b);
        int step=L.boost?d:min(d,max(0,ink(&R)-L.spent));
        L.end=q;
        if(d>39&&step>0){
            L.end.x=clamp(q.x+(b.x-q.x)*step/d,28,452);
            L.end.y=clamp(q.y+(b.y-q.y)*step/d,86,388);
        }
        F=predict(&R,&L);
    }
}

void touch(int action,Point p){
    if(v.scene!=ARENA){
        if(action==ASTER_TOUCH_DOWN)menu(p);
        return;
    }
    if(v.phase||v.age<110)return;
    v.dirty=true;
    if(action==ASTER_TOUCH_DOWN){
        if(p.y<65&&p.x>408){show(PAUSE);return;}
        if(p.y>=420){
            if(p.x>=346){
                if(R.energy<POWER)hint(2);
                else {L.boost=!L.boost;cue(PICKUP,L.boost?92000:48000);}
            }else overlay(GUIDE);
            return;
        }
        previous=-1;cancel=false;
        v.drag=true;v.finger=p;
        L=(Line){.end=R.p,.boost=L.boost};
        F=(Forecast){0};
    }
    if(!v.drag)return;
    cancel=p.y>=420;
    if(!cancel)trace(v.finger,p);
    v.finger=p;
    if(action!=ASTER_TOUCH_UP)return;
    v.drag=false;
    if(!L.mask||cancel){
        L=(Line){.end=R.p,.boost=L.boost};
        F=(Forecast){0};
        if(!cancel)hint(3);
        return;
    }
    v.step=v.elapsed=0;
    v.phase=RUSH;
    cue(DASH,65536);
}

static void settle(void){
    resolve(&R,&L,&F);
    if(!R.hp){finish(false);return;}
    if(F.win){
        v.elapsed=0;v.phase=REVEAL;
        cue(BREAK,48000);
    }else{
        store();
        v.phase=READY;
        L=(Line){.end=R.p};
        F=(Forecast){0};
        v.hintMs=0;
    }
}

void update(int dt){
    int prev=v.clock;
    v.clock=(v.clock+dt)%360000;
    v.age=min(60000,v.age+dt);
    if(v.hintMs&&(v.hintMs=max(0,v.hintMs-dt))==0)v.dirty=true;
    if(v.scene==TITLE&&!save.still&&prev/100!=v.clock/100)v.dirty=true;
    if(v.scene!=ARENA)return;
    if(v.phase==READY){
        if(!save.still&&prev/100!=v.clock/100)v.dirty=true;
        return;
    }
    v.elapsed+=dt;v.dirty=true;
    if(v.phase==RUSH&&v.elapsed>=110){
        v.elapsed-=110;
        int j=v.step++;
        Point a=j?R.u[L.ids[j-1]].p:R.p;
        Point b=j==L.n?L.end:R.u[L.ids[j]].p;
        paint(a,b);
        if(j<L.n)cue(PICKUP,60000+min(6,j)*10500);
        if(v.step>L.n||(v.step==L.n&&d2(b,L.end)<100)){
            v.phase=BLAST;v.elapsed=0;
            cue(BREAK,F.shock?58000:82000);
        }
    }else if(v.phase==BLAST&&v.elapsed>=(F.shock?405:262)){
        if(F.damage){v.phase=RETALIATE;v.elapsed=0;cue(HIT,58000);}
        else settle();
    }else if(v.phase==RETALIATE&&v.elapsed>=345)settle();
    else if(v.phase==REVEAL&&v.elapsed>=860)advance();
}
