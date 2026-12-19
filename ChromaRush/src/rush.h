#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { N=14, COLORS=3, DISTRICTS=6, STAGES=5, POWER=8, MAX_INK=470 };
enum { DRONE, HOUND, TV, SPIDER, BOSS, REFILL };
enum { REI, RYO, HINA, SAKU, SUI, SHION };
enum { TANK, KNIFE, COIL, FUSE, GUARD, CHARGE, DELAY, RIPPLE, VITAL, HEAL, CHIPS };
typedef struct { int x,y; } Point;
typedef struct { int x,y,w,h; } Box;
typedef struct { Point p; int kind,hue,hp,cap,wait; } Unit;
typedef struct {
    int d,room,hero,hard,hp,life,energy,score,turns,best,bursts,hurt;
    unsigned chips,seed;
    int turn,guard;
    Point p;
    Unit u[N];
    // Replay only this room's brush strokes when restoring a suspended run.
    int marks;
    struct { int16_t x,y,u,v; } strokes[72];
} Run;
typedef struct {
    int ids[N],n,spent,mask;
    Point end;
    bool boost;
} Line;
typedef struct {
    int hit[N],shock,kills,damage,gain,points,block,win;
} Forecast;
typedef struct {
    const char *name,*boss,*code,*open[2],*challenge,*close;
} District;
typedef struct { const char *name,*code,*skill; } Hero;
typedef struct { const char *title,*detail; } Chip;
typedef struct { const char *name,*pattern; } Level;
extern const District city[DISTRICTS];
extern const Level levels[DISTRICTS][STAGES];
extern const Hero heroes[6];
extern const Chip perks[CHIPS];
static inline int min(int a,int b){return a<b?a:b;}
static inline int max(int a,int b){return a>b?a:b;}
static inline int clamp(int a,int l,int h){return min(max(a,l),h);}
static inline int mag(int v){return v<0?-v:v;}
static inline int sq(int v){return v*v;}
static inline bool inside(Point p,Box b){return p.x>=b.x&&p.y>=b.y&&p.x<b.x+b.w&&p.y<b.y+b.h;}
static inline int d2(Point a,Point b){return sq(a.x-b.x)+sq(a.y-b.y);}
static inline int has(const Run *r,int bit){return (r->chips>>bit)&1;}
static inline int ink(const Run *r){return MAX_INK+65*(r->hero==REI)+100*has(r,TANK)-35*r->hard;}
static inline bool chief(const Run *r){return r->room==STAGES-1;}
static inline int limit(const Run *r){return (chief(r)?6+r->d/2:3+(r->room+r->d>=3)+(r->d>=4))+has(r,DELAY)-r->hard;}
int distance(Point,Point);
void setup(Run *);
void choose(Run *,int);
void deal(const Run *,int cards[3]);
bool append(const Run *,Line *,int);
void rebuild(const Run *,Line *,int);
int zones(const Run *,int,Box out[4]);
Forecast predict(const Run *,const Line *);
void resolve(Run *,const Line *,const Forecast *);
