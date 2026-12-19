#include "ui.h"

enum Screen screen;
int clockMs,anim,showHint,page,pressed,noticeTime,waiting,radioPaused,viewing;
const char *notice="";
static uint32_t last;
static int finger=-1,fromX,fromY,lastX,lastY,drag,boardTouch,confirm,dirty,refresh;
static void cancel(void){
    finger=-1;pressed=drag=boardTouch=confirm=0;
    chain=(Path){0};dirty=1;
}
static void say(const char *s){notice=s;noticeTime=1850;dirty=1;}
static void go(enum Screen next){
    if(radioPaused&&screen==RADIO){aster_audio_resume();radioPaused=0;}
    if(screen==COMPOSE)beat=-1;
    cancel();
    screen=next;noticeTime=0;clockMs=0;viewing=0;
    if(next!=PLAY)freePlay=0;
    listen(next==RADIO||next==COMPOSE||freePlay);
    if(next==HOME)music(0);
    if(next==RADIO)music(deck);
    if(next==COMPOSE)music(-1);
}
static void start(int i,int restart){
    start_board(i,restart);
    user.recent=i;
    save();
    anim=waiting=0;
    go(PLAY);music(i/3+1);
    showHint=!i&&!board->moves?15000:0;
}
static void outcome(void){
    waiting=anim=0;
    go(WIN);
    if(level%3==2)music(level==17?8:7);
}
static void toRadio(void){
    deck=unlocked()/3;
    go(RADIO);
    if(!deck)say("每完成三关收录一张唱片");
}
static void back(void){
    if(viewing){viewing=0;dirty=1;return;}
    switch(screen){
        case HOME:aster_app_exit(0);return;
        case PLAY:if(freePlay)go(RADIO);else if(waiting)outcome();else go(PAUSE);break;
        case PAUSE:go(PLAY);break;
        case GUIDE:go(PAUSE);break;
        case BOOK:go(ALBUM);break;
        case COMPOSE:go(RADIO);break;
        default:go(HOME);break;
    }
}
static void action(int id){
    dirty=1;
    if(id!=A_TOGGLE&&id!=A_LOOP)cue(2,76000);
    if(id>=A_ISLE){
        page=3*(id-A_ISLE);
        if(page<=unlocked()){go(BOOK);music(1+page/3);}
        return;
    }
    switch(id){
        case A_START:{
            int n=unlocked();
            if(user.runs[user.recent].rng)start(user.recent,0);
            else if(n==18)go(ALBUM);
            else start(n,0);
            break;
        }
        case A_BOOK:go(ALBUM);break;
        case A_VIEW:viewing=!viewing;break;
        case A_FREE:
            start_free(aster_time_now_ms());
            anim=waiting=showHint=0;go(PLAY);music(deck);
            say("自由采音，不限步数");
            break;
        case A_MUSIC:toRadio();break;
        case A_PAUSE:case A_BACK:back();break;
        case A_HOME:go(HOME);break;
        case A_HINT:chain=(Path){0};showHint=6600;noticeTime=0;break;
        case A_MIX:reshuffle();showHint=0;anim=360;save();say("已洗牌，使用一步");break;
        case A_REPLAY:case A_RESTART:start(level,1);break;
        case A_HELP:go(GUIDE);break;
        case A_TUNE:user.musicOff^=1;music(1+level/3);save();break;
        case A_SOUND:user.fxOff^=1;save();break;
        case A_NEXT:
            if(level==17){deck=6;go(COMPOSE);}
            else start(level+1,0);
            break;
        case A_PREV:case A_FORWARD:{
            int d=id==A_FORWARD?1:-1;
            if(screen==BOOK){page=min2(min2(17,unlocked()),max2(0,page+d));music(1+page/3);}
            else{
                int n=1+unlocked()/3;
                if(radioPaused){aster_audio_resume();radioPaused=0;}
                if(n==1)say("完成前三关，收录新曲");
                deck=(deck+n+d)%n; music(deck);
            }
            break;
        }
        case A_TOGGLE:
            if(radioPaused)aster_audio_resume();else aster_audio_pause();
            radioPaused=!radioPaused;
            break;
        case A_RECORD:go(COMPOSE);break;
        case A_LOOP:toggle_loop();break;
        case A_SPEED:user.tempo=(user.tempo+1)%3;save();break;
        case A_RESET:beat=-1;memset(user.melody,0,8);save();break;
        case A_GO:start(page,0);break;
    }
}
static int cell(int x,int y,int radius){
    if(x<62||x>=398||y<78||y>=414)return -1;
    int i=(x-62)/56+(y-78)/56*6;
    int a=x-cx(i),b=y-cy(i);
    return radius==0||a*a+b*b<=radius*radius?i:-1;
}
static void advance(int i){
    int added=extend(&chain,i);
    if(added){
        note(board->tile[i]+chain.n-1);
        showHint=0;dirty=1;
    }
}
static void commit(void){
    int n=chain.n,loop=chain.ring;
    waiting=clear_path();
    if(!freePlay)save();
    anim=360;showHint=0;
    if(waiting||loop||n>=6)cue(3,loop?73562:65536);
    else cue(2,65536);
    if(fall.remix)say("潮水送来了新伙伴");
    else if(fall.records)say("捞到黑胶唱片！");
    else if(loop)say("闭环！清空同类");
    else if(n>=6)say("浪花带走了四周的伙伴");
    else if(!freePlay&&board->moves==(uint32_t)stages[level].par&&!waiting)say("可以继续，不限步数");
    else noticeTime=0;
}
static void touch(int slot,int op,int x,int y){
    if(op==ASTER_TOUCH_DOWN){
        if(finger!=-1||(screen==PLAY&&anim))return;
        finger=slot;pressed=hit(x,y);dirty=1;
        fromX=lastX=x;fromY=lastY=y;
        confirm=drag=boardTouch=0;
        if(pressed||screen!=PLAY)return;
        int i=cell(x,y,0);
        if(i<0){chain=(Path){0};return;}
        if(board->tile[i]==DISC){say("消除下方伙伴，让黑胶沉底");return;}
        boardTouch=1;
        if(chain.n&&i==chain.at[chain.n-1]){confirm=1;return;}
        if(chain.n&&(!adjacent(i,chain.at[chain.n-1])||board->tile[i]!=board->tile[chain.at[0]]))
            chain=(Path){0};
        advance(i);
        return;
    }
    if(slot!=finger)return;
    if(mag(x-fromX)>14||mag(y-fromY)>14)drag=1;
    if(boardTouch&&drag){
        // Sample the segment between sparse hardware events. Circular gates avoid
        // visiting the two orthogonal neighbors when moving on a diagonal.
        int dx=x-lastX,dy=y-lastY,steps=max2(mag(dx),mag(dy))/9+1;
        FOR(j,steps)advance(cell(lastX+dx*(j+1)/steps,lastY+dy*(j+1)/steps,22));
        lastX=x;lastY=y;
    }
    if(op!=ASTER_TOUCH_UP)return;
    int id=pressed;
    pressed=0;finger=-1;dirty=1;
    if(id){
        if(id==hit(x,y))action(id);
        return;
    }
    if(boardTouch){
        boardTouch=0;
        if(chain.ring||((drag||confirm)&&chain.n>=3))commit();
        else if(confirm||drag){chain=(Path){0};say("至少连起 3 个相邻同类");}
        else if(chain.n>=3)say("再点末尾确认");
    }else if(screen==COMPOSE&&!drag&&x>=48&&x<440&&y>=105&&y<355){
        int col=(x-48)/49,n=5-(y-105)/50;
        if(user.melody[col]==n)user.melody[col]=0;
        else{user.melody[col]=n;note(n-1);}
        save();
    }
}
static void frame(void){
    uint32_t now=aster_time_now_ms();
    int dt=min2(120,now-last);last=now;
    clockMs=(clockMs+dt)%3600000;refresh+=dt;
    clock_audio((screen==RADIO&&!radioPaused)||freePlay,screen==COMPOSE,dt);
    if(noticeTime>0){noticeTime-=dt;if(noticeTime<=0)dirty=1;}
    if(screen==PLAY){
        if(anim){
            anim=max2(0,anim-dt);dirty=1;
            if(!anim&&waiting){waiting=0;outcome();}
        }
        if(showHint>0){showHint-=dt;if(showHint<=0)dirty=1;}
    }
    int animated=screen==HOME||screen==PLAY||screen==WIN||
        (screen==RADIO&&!radioPaused)||(screen==COMPOSE&&beat>=0);
    if(dirty||(animated&&refresh>=65)){
        refresh=dirty=0;
        draw();
    }
}
ASTER_APP_EXPORT int aster_app_init(void){
    int r=paint_init();
    if(r<0)return r;
    r=aster_app_set_framerate(30);
    if(r<0){destroy();return r;}
    restore();sound_init();go(HOME);last=aster_time_now_ms();
    return ASTER_OK;
}
ASTER_APP_EXPORT void aster_app_event(const aster_event_t *e){
    if(!e)return;
    if(e->type==ASTER_EVENT_FRAME)frame();
    else if(e->type==ASTER_EVENT_TOUCH)touch(e->u.touch.slot,e->u.touch.action,(int)e->u.touch.x-edge,(int)e->u.touch.y-edge);
    else if(e->type==ASTER_EVENT_KEY&&e->u.key.pressed){
        if(e->u.key.code==1){back();return;}
        if(e->u.key.code==28&&screen==HOME)action(A_START);
    }
}
ASTER_APP_EXPORT void aster_app_pause(void){
    cancel();
    if(screen==PLAY)back();
    if(playing>=0&&!radioPaused)aster_audio_pause();
}
ASTER_APP_EXPORT void aster_app_resume(void){
    cancel();last=aster_time_now_ms();
    if(playing>=0&&!radioPaused)aster_audio_resume();
}
ASTER_APP_EXPORT void aster_app_stop(void){sound_stop();destroy();}
ASTER_APP_EXPORT void aster_app_destroy(void){sound_stop();destroy();}
