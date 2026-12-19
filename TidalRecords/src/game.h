#pragma once
#include <aster_imports.h>
enum { N=36, SIDE=6, DISC=5, ANY, FOAM, LONG, RING, EMPTY, LEVELS=18 };
typedef struct { int colors, par, type[2], amount[2]; } Stage;
typedef struct {
    uint32_t rng, moves;
    uint8_t tile[N], foam[N], left[2];
} Board;
typedef struct {
    uint32_t magic, serial, checksum;
    uint8_t stars[LEVELS], musicOff, fxOff, melody[8], tempo, recent;
    Board runs[LEVELS];
} Profile;
typedef struct {
    int n, ring;
    uint8_t at[N];
} Path;
typedef struct {
    int count, records, remix;
    uint8_t gone[N], old[N], drop[N], cracked[N];
} Fall;
extern const Stage stages[LEVELS];
extern Profile user;
extern Board *board;
extern int level,freePlay,catchCount;
void start_free(uint32_t seed);
extern Path chain, hint;
extern Fall fall;
int adjacent(int a, int b);
int extend(Path *p,int i);
void start_board(int index,int restart);
int clear_path(void);
void reshuffle(void);
void find_hint(void);
int unlocked(void);
int grade(void);
#define FOR(i,n) for (int i=0;i<(n);++i)
static inline int mag(int x){return x<0?-x:x;}
static inline int max2(int x,int y){return x>y?x:y;}
static inline int min2(int x,int y){return x<y?x:y;}
