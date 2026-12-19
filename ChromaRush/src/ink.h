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
void stamp(int,int,int);
void dots(int,int,int,int,Ink);
void page(int);
void mug(int,int,int,int,int);
void text(int,int,int,Ink,const char *);
void mid(int,int,int,Ink,const char *);
void right(int,int,int,Ink,const char *);
void logo(int,int,int,Ink,const char *);
void pill(int,int,int,int,Ink,const char *,int);
void arena(void);
void menus(void);
