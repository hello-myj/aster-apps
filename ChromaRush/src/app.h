#pragma once
#include "rush.h"
#include <aster_imports.h>

typedef enum { TITLE, MAP, CAST, INTRO, ARENA, PAUSE, QUIT, GUIDE, SETTINGS, GALLERY,
               PERK, RESULT, CHOICE, ENDING } Scene;
enum { SELECT, ERROR_TONE, DASH, PICKUP, BREAK, HIT, WIN, LOSE };
enum { READY, RUSH, BLAST, RETALIATE, REVEAL };
typedef struct {
    uint32_t magic,serial;
    int cleared,high[2][6],medal[2][6],last,mute,quiet,still,ending;
    int active;
    Run run;
    uint32_t crc;
} Save;
typedef struct {
    Scene scene,parent;
    int d,hero,hard,page,ending,cards[3],phase,elapsed,age,clock,step;
    int hint,hintMs;
    bool dirty,drag,failed,won,record;
    Point finger;
    Line l;
    Forecast f;
} View;
extern Save save;
extern View v;
#define R (save.run)
#define L (v.l)
#define F (v.f)
void store(void);
bool read_file(const char *,int,void *,int);
void music(int);
void cue(int,int);
void show(Scene);
void touch(int,Point);
void update(int);
void back(void);
bool init_graphics(void);
void backdrop(int);
void paint(Point,Point);
void render(uint16_t *,int);
void reset_canvas(void);
int award(void);
