#pragma once
#include "app.h"
enum { STRIKE_TEAM, REPAIR, ESCORT, DISRUPT, BATTERY, HUNT, RESONATE };
enum { VAMP, QUICK, INSULATE, BOUNCE, COIN, REVIVE, QUENCH, HOT, CAPACITOR, PARRY, SHARP, ARMOR, MODS };
static inline bool equipped(int k){return (R.kit & (1<<k))!=0;}
static inline bool mission(void){return R.mode==STORY&&R.room!=2&&R.room!=ROAD&&!showcase;}
static inline int act_id(void){return R.mode==STORY&&!showcase?R.leg:R.room;}
static inline int allies(void){
    int n=0;for(int i=0;i<6;i++)n+=(save.allies>>i)&1;return n;
}
typedef struct{const char *name,*info;int price;} Upgrade;
extern const Upgrade gear[MODS];
extern const char *const city_stops[6][6],*const branch_names[6][2],*const dueltips[6];
extern const char *const fighterName[CREW_COUNT], *const styleName[CREW_COUNT],
    *const specials[CREW_COUNT][4], *const moveHelp[CREW_COUNT][4];
extern const char *const callSigns[CREW_COUNT];
int stock(int index);
int stash_x(void);
void stash_get(void);
const char *stash_name(void);
const char *stash_tip(void);
void build_plan(void);
void objective_tick(void);
void objective_contact(void);
bool objective_done(void);
void checkpoint_scene(int scene);
void play_part(int act);
void story_advance(bool skip);
void buy_item(int index);
void handle_path(int index);
void story_begin(void);
int wrap_speech(const char *s,char rows[4][80]);
void chapter_screen(void);
void fork_screen(void);
void shop_screen(void);
void objective_draw(void);
void objective_label(void);
void technique_draw(void);
void technique_pad(void);
int move_pose(void);
void guide_screen(void);
