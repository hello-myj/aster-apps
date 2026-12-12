#include "app.h"
#include "campaign.h"
#include "season.h"
#include "trials.h"
View v;
// ST7123 keeps its five slot numbers even after earlier contacts lift.
static int fingers[TOUCH_SLOTS],held;
static Run checkpoint;
static bool extra;
int showcase;
static bool title_touched;
static void persist(void){
    if(extra){
        Run current=R;R=checkpoint;store();R=current;
    }else store();
}
static void reset_extra(void){
    if(extra){R=checkpoint;extra=false;}
}
void clear_keys(void){
    for(int i=0;i<TOUCH_SLOTS;i++)fingers[i]=-1;
    held=g.press=g.buttons=g.release=0;
    P.buffer=P.hold=P.charged=0;
    P.runDir=P.runDist=0;
    if(P.act==CHARGE){P.act=IDLE;P.charge=0;}
}
static void sync_input(void){
    int mask=held;
    for(int i=0;i<TOUCH_SLOTS;i++)if(fingers[i]>=0)mask|=1<<fingers[i];
    g.press|=mask&~g.buttons;
    g.release|=g.buttons&~mask;
    g.buttons=mask;
}
void controls(int button,bool active){
    if(active)held|=1<<button;else held&=~(1<<button);
    sync_input();
}
int theme(void){
    // Keep the current district's instrumental going through conversations,
    // loot, and short transitions. Vocals are an explicit story option.
    if(showcase)return 0;
    if(R.mode==TRIAL)return 26;
    if(R.room==2&&!R.freewalk)return 19+R.d;
    if(save.vocals&&R.mode==STORY){
        if(R.d==5&&(R.room!=0||R.freewalk))return 18;
        if(R.d==4)return 17;
        if((R.d==1||R.d==2)&&R.room!=2&&(R.freewalk||R.room==1||R.d==2))return R.d+14;
    }
    if(R.room==2)return 8;
    if(R.room==ROAD)return 9;
    if(mission()&&R.leg==3)return R.path?12:11;
    return R.d==5?25:R.d+2;
}
void radio_select(int id){
    v.track=(id+MUSIC_COUNT)%MUSIC_COUNT;
    v.dirty=true;v.age=0;music(v.track);
}
void show(Scene next){
    Scene old=v.scene;
    v.scene=next;v.dirty=true;v.age=v.toast=0;
    if(next!=SETTINGS&&next!=GUIDE)v.parent=TITLE;
    clear_keys();
    int song=1;
    switch(next){
    case TITLE:
        reset_extra();v.testHero=0;backdrop(0);song=0;break;
    case MAP:
        reset_extra();backdrop(2+v.d);break;
    case INTRO:backdrop(9+2*R.d+(R.room==2));song=theme();break;
    case CHRONICLE:
        v.frame=0;v.filmAge=0;
        v.film=R.phase==100||R.phase==103||R.phase==105;
        if(R.phase==105)backdrop(8);
        else if(R.phase==102)path_art(R.d);
        else backdrop(9+2*R.d+(R.phase>=103));
        song=R.phase>=104?(save.vocals&&R.d==5?18:8):theme();break;
    case FORK:path_art(R.d);song=theme();break;
    case SHOP:backdrop(1);song=10;break;
    case DRAFT:backdrop(1);song=theme();break;
    case RADIO:backdrop(1);song=v.track;break;
    case CREW:v.selection=save.choice;backdrop(1);song=1;break;
    case ALBUM:backdrop(1);song=1;break;
    case CHALLENGE:backdrop(2+v.trial);song=26;break;
    case SWAP:backdrop(2+R.d);song=1;break;
    case TRIALS:
        reset_extra();v.chapter=stage_open(v.trial);backdrop(2+v.trial);song=26;break;
    case BRIEF:path_art(v.trial);song=26;break;
    case PRIZE:backdrop(2+v.trial);song=R.side==1?8:26;break;
    case MEMORY:road_art(v.photo,true);song=14;break;
    case ARENA:
        if(old!=PAUSE){
            prep_stage();
            if(R.freewalk)walk_begin();else fight_begin();
        }
        song=theme();
        break;
    case PAUSE:song=theme();break;
    case GUIDE:case SETTINGS:song=v.parent==PAUSE?theme():0;break;
    case VICTORY:backdrop(10+2*R.d);song=save.vocals&&R.d==5?18:8;break;
    case LOST:backdrop(2+R.d);song=R.mode==TRIAL?26:1;break;
    case ENDING:backdrop(8);song=save.vocals?18:8;break;
    }
    music(song);
}
int medals(void){
    return !R.hurt&&R.perfect>=1&&R.best>=10?3:R.best>=7?2:1;
}
static void begin(int mode){
    reset_extra();
    if(mode!=STORY){checkpoint=R;extra=true;}
    int pick=recruited(save.choice)?save.choice:REI;
    if(mode==TRAIN&&v.testHero)pick=v.testHero-1;
    R=(Run){.d=mode==STORY?v.d:0,.mode=mode,.hard=mode==STORY?v.hard:0,
        .hp=120,.meter=mode==TRAIN?MAX_METER:25,.fighter=pick};
    if(mode==STORY)story_begin();
    else show(ARENA);
}
// A duel borrows the ring for one round. A suspended story is always
// serialized from checkpoint and remains independent of the borrowed run.
static bool can_duel(int d,Scene source){
    return (unsigned)d<4&&(challenge_open(d)||(source==CREW&&recruited(d+1)));
}
void challenge_opening(int d,Scene source){
    if(!can_duel(d,source))return;
    reset_extra();
    v.trial=d;v.chapter=2;v.offerFrom=source;
    show(CHALLENGE);
}
static void return_from_duel(void){
    int hero=v.trial+1;
    reset_extra();
    if(v.offerFrom==VICTORY)show(VICTORY);
    else {show(CREW);v.selection=hero;}
}
static void challenge_launch(void){
    if(!can_duel(v.trial,v.offerFrom))return;
    reset_extra();
    checkpoint=R;extra=true;
    int hero=recruited(save.choice)?save.choice:REI;
    R=(Run){.mode=TRIAL,.side=1,.d=v.trial,.leg=2,.hp=120,
            .meter=0,.fighter=hero,.hard=checkpoint.hard&&v.offerFrom==VICTORY};
    show(ARENA);
}
// Committing the new character and clearing the old encounter are a
// single save operation. Even a later switch back must start at leg 0.
static void commit_swap(void){
    int pick=v.selection;
    if(!save.active||R.mode!=STORY||!recruited(pick)||pick==R.fighter)return;
    int previous=save.choice;Run original=R;
    save.choice=pick;
    R=(Run){.d=original.d,.hard=original.hard,.mode=STORY,
            .hp=120,.meter=25,.fighter=pick,.coins=2,
            .seed=(int)((save.serial*2654435761u+original.d*17u+pick)%9923u)};
    v.d=R.d;v.hard=R.hard;
    store();
    if(v.failed){R=original;save.choice=previous;v.dirty=true;return;}
    show(TITLE);
}
static void trial_launch(void){
    if(!frequency(v.trial)||v.chapter>stage_open(v.trial))return;
    reset_extra();
    checkpoint=R;extra=true;
    R=(Run){.mode=TRIAL,.d=v.trial,.leg=v.chapter,.hp=120,.meter=35,
        .fighter=recruited(save.choice)?save.choice:REI};
    show(ARENA);
}
void outcome(bool won){
    if(R.mode==TRIAL&&R.side==1&&recruited(R.d+1)){
        v.recruited=0;
        show(won?PRIZE:LOST);cue(won?WIN:LOSE,65536);
        return;
    }
    save.combo=max(save.combo,g.peak);
    if(!won){
        if(R.mode==ARCADE)save.endless=max(save.endless,g.score);
        persist();show(LOST);cue(LOSE,65536);return;
    }
    if(R.mode==TRIAL){
        v.recruited=R.side==1&&R.leg==2&&challenge_open(R.d);
        if(v.recruited)save.roster|=1u<<R.d;
        else if(!R.side)save.trials|=1u<<(R.d*3+R.leg);
        persist();show(PRIZE);
        cue(v.recruited?CHIME_FX:WIN,65536);return;
    }
    if(g.revived)R.kit&=~(1<<REVIVE);
    R.score=g.score;R.hp=min(120,P.hp+(R.mode==ARCADE?12:R.hard?2:5));R.meter=g.meter;
    R.total=g.total;R.best=g.peak;R.perfect=g.perfect;
    R.seconds+=g.age/1000;R.hurt+=g.damage;
    if(R.mode==ARCADE){
        ++R.level;R.d=(R.level/3)%6;R.room=R.level%3;
        if(!R.room)R.hp=min(120,R.hp+20);
        save.endless=max(save.endless,R.score);
        persist();show(ARENA);return;
    }
    // Keep the exact camera, location, weather and character after a KO.
    R.coins+=2+equipped(COIN)*2+(g.peak>=10||!g.damage);
    R.stash=0;R.freewalk=1;R.where=P.x;R.crate=0;
    clear_keys();
    walk_begin();store();music(theme());cue(CACHE_FX,61000);
}
void save_walk(void){
    if(R.mode!=STORY||!R.freewalk)return;
    R.where=P.x;R.hp=P.hp;R.meter=g.meter;R.score=g.score;
    store();
}
void depart(void){
    R.hp=P.hp;R.score=g.score;R.meter=g.meter;
    R.freewalk=0;R.where=0;
    if(R.room==2){
        R.score+=R.hp*25+R.perfect*200;
        save.cleared=max(save.cleared,R.d+1);
        int *high=&save.high[R.hard][R.d],*rank=&save.rank[R.hard][R.d];
        *high=max(*high,R.score);*rank=max(*rank,medals());
        save.clear120|=1u<<R.d;save.encore|=1u<<R.d;
        checkpoint_scene(104);
    }else if(!R.room){
        R.room=ROAD;R.freewalk=1;R.where=70;R.crate=0;
        store();show(ARENA);
    }else if(R.room==ROAD){
        if(R.favor)save.allies|=1u<<R.d;
        checkpoint_scene(101);
    }else if(R.leg==1)checkpoint_scene(SHOP);
    else if(R.leg==2)checkpoint_scene(102);
    else if(R.leg==3)play_part(4);
    else {
        R.leg=5;R.room=2;R.crate=0;
        checkpoint_scene(DRAFT);
    }
    cue(GATE_FX,65536);
}
static void resume(void){
    v.d=R.d;v.hard=R.hard;
    // The stored run is authoritative. Only commit_swap changes its hero.
    if(R.phase){show(R.phase>=100?CHRONICLE:(Scene)R.phase);return;}
    show(R.room==2&&!R.mod?DRAFT:ARENA);
}
void back(void){
    switch(v.scene){
    case MEMORY:show(ALBUM);break;
    case CREW:show(TITLE);break;
    case SWAP:show(CREW);break;
    case CHALLENGE:return_from_duel();break;
    case BRIEF:show(TRIALS);break;
    case PRIZE:case LOST:
        if(R.mode==TRIAL&&R.side==1)return_from_duel();
        else show(R.mode==TRIAL?TRIALS:TITLE);
        break;
    case TITLE:aster_app_exit(0);break;
    case GUIDE:case SETTINGS:show(v.parent);break;
    case PAUSE:show(ARENA);break;
    case ARENA:
        if(g.talk||g.rhythm){g.talk=g.rhythm=0;clear_keys();music(theme());return;}
        save_walk();show(PAUSE);break;
    default:show(TITLE);break;
    }
}
static void menu(int x,int y){
    if(v.age<115)return;
    if(v.scene!=TITLE&&x<77&&y<62){back();return;}
    switch(v.scene){
    case TITLE:
        if(y>=238&&y<300&&x>=8&&x<472){
            if(x<123)show(CREW);
            else if(x<239){
                v.trial=0;while(v.trial<5&&badges(v.trial)==7)v.trial++;
                show(TRIALS);
            }
            else if(x<356)show(ALBUM);
            else {v.track=save.vocals?15:0;v.radioMute=save.mute;show(RADIO);}
        }else if(y>305&&y<389){
            if(save.active)resume();
            else {
                v.d=0;if((save.encore&63u)!=63u)while(v.d<5&&(save.encore&(1u<<v.d)))v.d++;
                v.hard=0;begin(STORY);
            }
        }else if(y>=396){
            if(x<120){v.d=min(save.cleared,5);v.hard=0;show(MAP);}
            else if(x<240)begin(TRAIN);
            else if(x<360)begin(ARCADE);
            else {v.parent=TITLE;v.page=0;show(GUIDE);}
        }else if(y<74&&x>398){v.parent=TITLE;show(SETTINGS);}
        else return;
        break;
    case RADIO:
        if(y<362)return;
        if(x<165)radio_select(v.track-1);
        else if(x>=315)radio_select(v.track+1);
        else {v.radioMute^=1;radio_select(v.track);}
        return;
    case CREW:
        if(y>=395){
            bool rematch=v.selection>0&&recruited(v.selection);
            if(x<(rematch?123:159)){v.testHero=v.selection+1;begin(TRAIN);return;}
            if(rematch&&x<241){challenge_opening(v.selection-1,CREW);return;}
            if(!recruited(v.selection)){
                if(challenge_open(v.selection-1))challenge_opening(v.selection-1,CREW);
                else {v.toast=1250;v.dirty=true;cue(ERROR_TONE,65536);}
                return;
            }
            if(save.active&&v.selection!=R.fighter){show(SWAP);return;}
            if(save.choice!=v.selection){save.choice=v.selection;store();}
            show(TITLE);
        }else if(y>=65&&y<270){v.selection=clamp(x/96,0,4);v.dirty=true;}
        break;
    case SWAP:
        if(y>=382){if(x<207)show(CREW);else commit_swap();}
        return;
    case CHALLENGE:
        if(y>=382){if(x<207)return_from_duel();else challenge_launch();}
        return;
    case TRIALS:
        if(y>=61&&y<131){
            v.trial=clamp(x/80,0,5);show(TRIALS);
        }else if(y>=189&&y<397){
            int k=(y-189)/69;
            if(k>stage_open(v.trial)||!frequency(v.trial)){cue(ERROR_TONE,65536);return;}
            v.chapter=k;v.dirty=true;
        }else if(y>=402&&frequency(v.trial))show(BRIEF);
        break;
    case BRIEF:if(y>=380)trial_launch();return;
    case PRIZE:
        if(y<381)return;
        if(R.side==1){
            if(!v.recruited&&x<190)challenge_launch();
            else return_from_duel();
            return;
        }
        if(x<177){show(TRIALS);return;}
        if(v.chapter<2){v.chapter++;show(BRIEF);}
        else if(v.trial<5){v.trial++;show(TRIALS);}
        else show(TITLE);
        break;
    case ALBUM:
        if(y<72||y>444)return;
        v.photo=clamp(x/160,0,2)+(y>=256?3:0);
        if(save.album&(1<<v.photo))show(MEMORY);
        else {v.toast=1600;v.dirty=true;}
        break;
    case MEMORY:show(ALBUM);break;
    case INTRO:show(ARENA);return;
    case CHRONICLE:
        if(v.film&&!(x>371&&y<64)){v.film=0;v.age=0;v.dirty=true;return;}
        story_advance(x>371&&y<64);return;
    case FORK:if(y>=190&&y<=448)handle_path(y>=321);return;
    case SHOP:
        if(y>=97&&y<376)buy_item((y-97)/93);
        else if(y>=389)buy_item(-1);
        return;
    case MAP:
        if(y>=389){
            if(x<178){if(save.cleared>v.d)v.hard^=1;else v.toast=1000;v.dirty=true;}
            else if(v.d<=save.cleared){
                if(save.active&&R.d==v.d&&R.hard==v.hard)resume();
                else if(save.active&&!v.toast){v.toast=1800;v.dirty=true;return;}
                else begin(STORY);
            }
        }else if(y>310){v.d=clamp((x-12)/76,0,5);v.hard=0;show(MAP);}
        else if(y>62){v.d=(v.d+(x<240?5:1))%6;v.hard=0;show(MAP);}
        break;
    case PAUSE:
        if(y<119)return;
        if(y<183)show(ARENA);
        else if(y<250){
            if(R.mode==TRAIN){g.practice=!g.practice;show(ARENA);}
            else {v.parent=PAUSE;v.page=0;show(GUIDE);}
        }else if(y<317){v.parent=PAUSE;show(SETTINGS);}
        else if(y<383){
            show(ARENA);
            if(R.freewalk){R.where=72;walk_begin();}else fight_begin();
        }
        else show(TITLE);
        break;
    case DRAFT:
        if(y<108||y>440)return;
        R.mod=1+(R.d+(y-108)/112)%5;
        if(R.mod==DRAIN)R.hp=min(120,R.hp+45);
        checkpoint_scene(103);
        break;
    case LOST:
        if(y<373)return;
        if(R.mode==TRIAL&&R.side==1){
            if(x<195)return_from_duel();else challenge_launch();
        }else if(x<195)show(R.mode==TRIAL?TRIALS:TITLE);
        else if(R.mode==TRIAL)trial_launch();
        else if(R.mode==STORY){
            if(!R.hard)R.hp=max(R.hp,45);
            show(ARENA);
        }
        else begin(ARCADE);
        break;
    case VICTORY:
        if(y<373)return;
        if(x<113)show(TITLE);
        else if(x<240){
            if(challenge_open(R.d))challenge_opening(R.d,VICTORY);
            else {v.trial=R.d;show(TRIALS);}
        }
        else if(R.d==5){save.active=1;checkpoint_scene(105);}
        else {v.d=R.d+1;v.hard=0;begin(STORY);}
        break;
    case ENDING:show(TITLE);break;
    case SETTINGS:
        if(y>=74&&y<334){
            if(y>=139&&y<204&&x>=241){
                save.quiet^=MUTE_ACTORS;
                persist();show(SETTINGS);return;
            }
            int *options[]={&save.mute,&save.quiet,&save.still,&save.vocals};
            *options[(y-74)/65]^=1;
            persist();show(SETTINGS);
        }else if(y<385&&y>=334){
            save.pace=(save.pace+1)%3;persist();show(SETTINGS);
        }else if(y>388)back();
        break;
    case GUIDE:
        if(y<386)return;
        if(x<155&&v.page)v.page--;
        else if(v.page<5)++v.page;
        else back();
        v.dirty=true;
        break;
    default:break;
    }
    if(v.scene!=ARENA&&v.scene!=PAUSE&&v.parent!=PAUSE)cue(SELECT,65536);
}

static int pad(int x,int y){
    if(y>=361){
        if(x<198)return x<101?LEFT:RIGHT;
        if(x<282)return DODGE;
        if(x<360)return JUMP;
        return ATTACK;
    }
    if(zenith_ready()&&x>=191&&x<=278&&y>=45&&y<=127)return ZENITH;
    if(y>=292&&x>=363&&y<=356)return SPECIAL;
    if(!R.freewalk&&y>=286&&x<=112)return TECH;
    // The fight area is also a one-thumb attack pad.
    return y>=63?ATTACK:-1;
}
void touch(int slot,int phase,Point pos){
    if((unsigned)slot>=TOUCH_SLOTS)return;
    if(phase==ASTER_TOUCH_DOWN)title_touched=true;
    int x=pos.x,y=pos.y;
    if(v.scene!=ARENA){
        if(phase==ASTER_TOUCH_DOWN)menu(x,y);
        return;
    }
    if(phase==ASTER_TOUCH_DOWN){
        if(y<61&&x>404){back();return;}
        if(g.talk){walk_action();return;}
        fingers[slot]=pad(x,y);
    }else if(phase==ASTER_TOUCH_MOVE){
        if(fingers[slot]==LEFT||fingers[slot]==RIGHT){
            fingers[slot]=x<101?LEFT:RIGHT;
        }
    }else fingers[slot]=-1;
    sync_input();
}
void key(int code,bool active){
    if(active)title_touched=true;
    if(active&&code==1){back();return;}
    if(v.scene==RADIO&&active&&(code==105||code==106||code==30||code==32)){
        radio_select(v.track+((code==105||code==30)?-1:1));return;
    }
    if(v.scene==ARENA&&active&&g.talk&&(code==28||code==36)){walk_action();return;}
    if(v.scene==ARENA&&R.freewalk&&code==28){controls(ATTACK,active);return;}
    if(v.scene!=ARENA){if(active&&code==28)menu(250,v.scene==TITLE?344:417);return;}
    int b=-1;
    if(code==30||code==105)b=LEFT;
    if(code==32||code==106)b=RIGHT;
    if(code==36)b=ATTACK;
    if(code==37)b=DODGE;
    if(code==38)b=SPECIAL;
    if(code==22)b=TECH;
    if(code==23)b=ZENITH;
    if(code==57||code==17||code==103)b=JUMP;
    if(b>=0)controls(b,active);
}
// An untouched title on a new or migrated profile teaches the controls without
// writing saves or rankings. Use the same touch path as ordinary play.
void leave_showcase(void){
    if(!showcase)return;
    showcase=0;
    show(TITLE);
}
static void play_excerpt(int n){
    if(!showcase){checkpoint=R;extra=true;}
    showcase=n;
    R=(Run){.d=n==1?2:0,.room=n==1?1:2,.meter=65,.hp=120};
    show(ARENA);
    R.mode=TRAIN;
    g.practice=true;
}
static void lesson(int dt){
    if(g.age>=8500){
        if(showcase==1)play_excerpt(2);else leave_showcase();
        return;
    }
    // Show both halves of the run before the attack sequence.
    if(showcase==1&&g.age<1260){
        if(!g.age)touch(0,ASTER_TOUCH_DOWN,(Point){54,421});
        if(g.age<540&&g.age+dt>=540)touch(0,ASTER_TOUCH_MOVE,(Point){154,421});
        if(g.age+dt>=1260)touch(0,ASTER_TOUCH_UP,(Point){154,421});
        fight_update(dt);return;
    }
    int at=(g.age+dt)/210;
    if(at!=g.age/210){
        int n=at%16;
        int x=n==5||n==13?240:n==8?320:413;
        int y=g.meter>=100?321:420;
        if(y==321)x=405;
        if(n==1||n==9)touch(0,ASTER_TOUCH_DOWN,(Point){n==1?154:54,421});
        if(n==3||n==11)touch(0,ASTER_TOUCH_UP,(Point){54,421});
        touch(1,ASTER_TOUCH_DOWN,(Point){x,y});
    }else if(g.age%210<80&&(g.age%210)+dt>=80){
        touch(1,ASTER_TOUCH_UP,(Point){413,420});
    }
    fight_update(dt);
}
void update(int dt){
    int prev=v.clock;
    v.banner=max(0,v.banner-dt);
    v.age=min(60000,v.age+dt);
    v.clock=(v.clock+dt)%600000;
    if(v.toast&&(v.toast=max(0,v.toast-dt))==0)v.dirty=true;
    if(v.scene==CHRONICLE&&v.film){
        int was=v.filmAge;
        v.filmAge+=dt;
        if(was<210&&v.filmAge>=210)cue(RUSH,45200);
        if(was<2010&&v.filmAge>=2010)cue(R.phase==103?CRUSH:SNAP_FX,57300);
        if(v.filmAge>=film_length()){v.film=0;v.age=0;}
        v.dirty=true;return;
    }
    if(showcase)lesson(dt);
    else if(v.scene==TITLE&&!title_touched&&(!save.serial||v.upgraded)&&v.age>=12000){
        title_touched=true;
        play_excerpt(1);
    }else if(v.scene==ARENA)fight_update(dt);
    else if(v.scene==RADIO&&!save.still&&!v.radioMute&&prev/100!=v.clock/100)v.dirty=true;
    else if(v.scene==TITLE&&!save.still&&prev/160!=v.clock/160)v.dirty=true;
}
