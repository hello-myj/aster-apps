#pragma once
#include "game.h"
typedef uint16_t Color;
#define RGB(v) (Color)((((v)>>8)&0xf800)|(((v)>>5)&0x07e0)|(((v)>>3)&31))
#define INK RGB(0x103456)
#define DEEP RGB(0x09253f)
#define MILK RGB(0xfff4d8)
#define GOLD RGB(0xffce4e)
#define SKY RGB(0x84e9eb)
#define TEAL RGB(0x126b81)
#define CORAL RGB(0xfa6846)
#define SEA RGB(0x135677)
extern int edge;
int readfile(const char *path,void *dst,int size,int offset);
int paint_init(void);
int begin(void);
int present(void);
void destroy(void);
void box(int x,int y,int w,int h,int r,Color c);
void dot(int x,int y,int r,Color c);
void stroke(int x,int y,int xx,int yy,int r,Color c);
void star(int x,int y,int r,Color c);
void art(int index);
void shade(int y,int h,Color c,int opacity);
void picture(int id,int x,int y,int size,int radius);
void sprite(int id,int x,int y,int size);
void txt(int x,int y,int px,Color c,const char *s);
void mid(int x,int y,int px,Color c,const char *s);
int width(int px,const char *s);
Color blend(Color a,Color b,int opacity);
