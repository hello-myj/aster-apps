#pragma once
#include <aster_imports.h>
#include <stdbool.h>
#include <stdint.h>
typedef struct {int x,y;} Point;
static inline int min(int a,int b){return a<b?a:b;}
static inline int max(int a,int b){return a>b?a:b;}
static inline int clamp(int a,int l,int h){return min(max(a,l),h);}
static inline int mag(int a){return a<0?-a:a;}
static inline int sq(int a){return a*a;}
static inline int sign(int a){return (a>0)-(a<0);}
static inline int dec(int a){return a>0?a-1:0;}
typedef enum { TITLE, MAP, INTRO, ARENA, PAUSE, SETTINGS, GUIDE, DRAFT, VICTORY, LOST, ENDING, RADIO, CREW, ALBUM, MEMORY, FORK, SHOP, CHRONICLE, TRIALS, BRIEF, PRIZE, CHALLENGE, SWAP } Scene;
enum { SELECT, ERROR_TONE, RUSH, STRIKE, SHATTER, CRUSH, WIN, LOSE,
       JAB_FX, BOOT_FX, SLAM_FX, SLIP_FX, GUARD_FX, SNAP_FX, BURST_FX, BRUISE_FX,
       STEP_FX, CACHE_FX, TALK_FX, GATE_FX, CYCLONE_FX, MOONCUT_FX, STARLIGHT_FX, HORIZON_FX, CHIME_FX,
       EDGE1_FX, EDGE2_FX, SLICE_FX, LOCK_FX, OVERCHARGE_FX, KNOCKOUT_FX, AFTER_FX,
       THUNDER_FX, FALL_FX, LASER_FX, VACUUM_FX, INVERT_FX, WHIRL_FX, HEEL_FX,
       REI_HOLD, REI_RELEASE, RYO_HOLD, RYO_RELEASE, SAKU_HOLD, SAKU_RELEASE,
       SHION_HOLD, SHION_RELEASE, HINA_HOLD, HINA_RELEASE, CUE_COUNT };
enum { MUTE_FX=1, MUTE_ACTORS=2 };
enum { REI, RYO, SAKU, SHION, HINA, CREW_COUNT };
enum { MAX_METER=300, MUSIC_COUNT=27, ROAD=3, ROAD_WIDTH=1440 };
enum { STORY, ARCADE, TRAIN, TRIAL };
enum { LEFT, RIGHT, ATTACK, DODGE, JUMP, SPECIAL, TECH, ZENITH, BUTTONS };
enum { IDLE, JAB, CROSS, KICK, RISE, AIR, DIVE, DASH, RUSH_HIT, CHARGE, HEAVY, COUNTER, ULT, HURT, LAND, ART, SHIFT, DESCENT, RIPOSTE, VOLLEY };
enum { WALK, TELL, SWING, RECOVER, STUN, DEAD };
enum { THUG, TANK, DANCER, DJ, BOSS, SKATER, FROG, MAGE, WARDEN };
enum { HOOK, STOMP, FLY, PULSE, TRAIN_RUSH, MARK, HAIL, SWEEP, JUMP_CRASH, SLIDE, LEAP, SPELL, RAM };
enum { FLASH, CRIT, BLOCK, SMOKE, RING, SHOCK, DUST, CUT_FX };
enum { NORMAL, FURY, TURBO, REBOUND, DRAIN, MIRROR };
enum { MAX_ENEMY=4, MAX_FX=18, MAX_BALL=10, WORLD=864, FLOOR=324, TOUCH_SLOTS=5 };
typedef struct {
    int x,z,vx,vz,dir,hp,cap,kind,act,time,span,move,reload,flash;
    int focus,mark,sequence,armor,broken,inv,wall,delay;
    int evade,elite,pattern,readMove,repeats,seenSerial,commit;
} Enemy;
typedef struct {
    int x,z,vx,vz,dir,hp,act,time,span,stage,link,inv,hitmask,buffer,hold,charge,charged;
    int rushcd,jumped,air,ready,lock,grace,evaded,edge;
    int runDir,runDist;
    int cooldown,techBuf,guard,chargeHits,techDir,originX,originZ;
    int emitPose,emitHand,emitTicks,emitAct,emitVx,emitVz,emitKind,pending;
} Player;
typedef struct {int x,z,kind,time,force,dir,damage;} Fx;
typedef struct {int x,z,vx,vz,ttl,type;} Orb;
typedef struct {
    int d,room,mode,hard,hp,meter,mod,total,best,score,perfect,seconds,level,hurt;
    int fighter,freewalk,where,notes,spoken,crate,rest;
    int favor,path,quest[12];
    int leg,coins,kit,goods,cacheStage,phase,side,stash,seed;
} Run;
typedef struct {
    uint32_t magic,serial;
    int cleared,high[2][6],rank[2][6],endless,combo,mute,quiet,still,active;
    Run run;
    unsigned roster;
    int pace,album,choice;
    int vocals;
    unsigned allies,paths,clear120;
    unsigned trials,encore;
    uint32_t crc;
} Save;
typedef struct {
    Scene scene,parent;
    int d,hard,page,age,clock,hint,toast;
    bool dirty,failed,upgraded;
    int track,photo;
    int nowPlaying,banner,playback;
    int radioMute;
    int frame,panel,selection,menuTime;
    int testHero,trial,chapter,recruited,film,filmAge,offerFrom;
} View;
typedef struct {
    Player p;
    Enemy e[MAX_ENEMY];
    Orb orbs[MAX_BALL];
    Fx fx[MAX_FX];
    struct {
        int act,dir,serial,n;
        struct {int x,z,bend;} trail[8];
    } blade;
    // A locked cast owns its camera and target list until recovery.
    struct {int mask,first,cam,focus,origin,hit,age,anchor[MAX_ENEMY],z[MAX_ENEMY],start[MAX_ENEMY];} cut;
    int fraction,buttons,press,release,step,acc,cam,stop,slow,shake,sx,sy,cinema,super;
    int combo,decay,comboFlash,score,peak,perfect,total,meter,wait,cleared,damage,age;
    int burstDamage,burstAge,burstX,burstZ;
    int kills,count,spawn,flash,notice,tag,fxpos,finish,lag,gravity;
    bool practice;
    int talk,local,footstep,burstTime,gate,walkAge,advice;
    int rhythm,beatIndex,hits,beatFlash;
    unsigned runFrames;
    int questLive[14];
    int plan[16],totalFoes,nextFoe,seal,captured[3],objective,alarm,warning,trophy,reward;
    int streak,revived,armed,aimX,aimZ,pierce,attackSerial,stashX;
    int hazardTime,hazardX,hazardKind,ward,shieldTicks;
    struct {int x,z,vx,vz,time,hit,mode,age,fromX,fromZ;} rays[10];
} Fight;
typedef struct {const char *name,*boss,*en,*line,*warn,*end;} District;
extern const District zones[6];
extern const char *const modName[6],*const modInfo[6];
extern Save save;
extern View v;
extern Fight g;
extern int showcase;
void leave_showcase(void);
#define R (save.run)
#define P (g.p)
void store(void);
bool read_file(const char *,int,void *,int);
void music(int);
void cue(int,int);
void show(Scene);
void touch(int,int,Point);
void key(int,bool);
void update(int);
void back(void);
void clear_keys(void);
bool init_graphics(void);
void backdrop(int);
void road_art(int k,bool memory);
void path_art(int d);
void prep_stage(void);
void render(uint16_t *,int);
void stage_init(int,int,const uint16_t *);
void stage_draw(uint16_t *,int,int,int,int,int);
void fight_begin(void);
void fight_update(int);
void step_animation(int from_x);
void outcome(bool);
int medals(void);
void set_notice(int,int);
void controls(int,bool);
void walk_step(void);
void walk_begin(void);
void depart(void);
void save_walk(void);
void walk_action(void);
void beat_start(void);
void beat_step(void);
void machine_draw(void);
void beat_draw(void);
void radio_select(int);
const char *lyric(int track,int ms);
int theme(void);
int gate_x(void);
const char *destination(void);
static inline int story_pace(void){return save.pace==2?100:save.pace==1?85:70;}
static inline int hero_face(void){return ((const int[]){0,1,3,5,2})[R.fighter];}
static inline int hero_sprite(int pose){return ((const int[]){0,38,54,92,108})[R.fighter]+pose;}
static inline bool vocal_track(int id){return id>=15&&id<=18;}
void hazard_hit(int damage,int dir);
extern const char *const places[6][4];
extern const char *const tracks_zh[MUSIC_COUNT];
extern const char *const residents[6];
extern const char *const treasures[6];
