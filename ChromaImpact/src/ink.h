#pragma once
#include "app.h"
typedef uint16_t Ink;
#define RGB(r,g,b) ((Ink)(((r)>>3)<<11|((g)>>2)<<5|((b)>>3)))
#define BLACK RGB(12,9,27)
#define DEEP RGB(29,22,56)
#define IVORY RGB(255,249,224)
#define BLUE RGB(10,235,255)
#define PINK RGB(255,21,128)
#define GOLD RGB(255,224,28)
#define RED RGB(255,65,79)
#define GRAY RGB(175,177,209)
#define MINT RGB(86,255,167)
#define DIM RGB(67,57,100)
extern const Ink dye[7];
void rect(int,int,int,int,Ink);
void stroke(Point,Point,int,Ink);
void ball(int,int,int,Ink);
void ring(int,int,int,int,Ink);
void slash(int,int,int,int,int,Ink);
void sprite(int,int,int,int,Ink);
void run_sprite(int x,int foot,int dir,int distance,Ink tint);
void portrait_ready(int);
void dots(int,int,int,int,Ink);
void page(int);
void deck_restore(void (*draw_idle)(void));
void mug(int,int,int,int,int);
void text(int,int,int,Ink,const char *);
void mid(int,int,int,Ink,const char *);
void right(int,int,int,Ink,const char *);
void logo(int,int,int,Ink,const char *);
void pill(int,int,int,int,Ink,const char *,int);
void arena(void);
void menus(void);
void boss_target(Ink *,int);
void boss_load(int);
void boss_draw(const Enemy *,int,int);
void walk_objects(void);
void walk_hints(void);
void radio_screen(void);
void crew_screen(void);
void album_screen(void);
void memory_screen(void);
void path_art(int d);
