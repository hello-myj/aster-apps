#pragma once
#include "paint.h"
#include "studio.h"
enum Screen {HOME,PLAY,PAUSE,GUIDE,WIN,ALBUM,BOOK,RADIO,COMPOSE};
enum Action {
    A_START=1,A_BOOK,A_MUSIC,A_PAUSE,A_BACK,A_HOME,A_HINT,A_MIX,A_RESTART,
    A_HELP,A_TUNE,A_SOUND,A_NEXT,A_REPLAY,A_PREV,A_FORWARD,A_TOGGLE,A_RECORD,A_LOOP,
    A_SPEED,A_RESET,A_GO,A_FREE,A_VIEW,A_ISLE=40
};
extern enum Screen screen;
extern int clockMs,anim,showHint,page,pressed,noticeTime,waiting,radioPaused,viewing;
extern const char *notice;
static inline int cx(int i){return 90+(i%6)*56;}
static inline int cy(int i){return 106+(i/6)*56;}
void draw(void);
int hit(int x,int y);
