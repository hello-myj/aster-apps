#pragma once
#include "base.h"
typedef uint16_t Ink;
#define RGB(r, g, b) ((Ink)((((r) & 248) << 8) | (((g) & 252) << 3) | ((b) >> 3)))
#define HEX(n) RGB(((n) >> 16) & 255, ((n) >> 8) & 255, (n) & 255)
#define INK HEX(0x0b1b36)
#define NIGHT HEX(0x10294c)
#define NAVY HEX(0x164371)
#define BLUE HEX(0x196dd1)
#define PETROL HEX(0x057b85)
#define MINT HEX(0x50efd0)
#define RED HEX(0xf44032)
#define CORAL HEX(0xff7154)
#define SUN HEX(0xffcb39)
#define LEMON HEX(0xffe773)
#define PAPER HEX(0xfff5dc)
#define WHITE HEX(0xfffdf5)
#define CLOUD HEX(0xdae9e9)
#define MUTE HEX(0x93b1c9)
#define GREY HEX(0x416087)
#define BLACK HEX(0x060e21)
#define PINK HEX(0xff74b0)
enum { S, M, L };
extern Ink *screen;
extern int stride;
extern const Ink hue[7];
static inline Ink tone(Ink a, Ink b, int k) {
    uint32_t v = ((uint32_t)a | (uint32_t)a << 16) & 0x07e0f81f;
    uint32_t t = ((uint32_t)b | (uint32_t)b << 16) & 0x07e0f81f;
    unsigned z = ((v * (32 - k) + t * k) >> 5) & 0x07e0f81f;
    return z | z >> 16;
}
static inline Ink *pixel(int x, int y) {
    return screen + y * stride + x;
}
static inline void put(int x, int y, Ink c) {
    if ((unsigned)x < 480 && (unsigned)y < 480) *pixel(x, y) = c;
}
static inline void span(int x, int y, int w, Ink c) {
    int l = max(0, x), n = min(x + w, 480) - l;
    if ((unsigned)y >= 480 || n <= 0) return;
    Ink *p = pixel(l, y);
    while (n--) *p++ = c;
}
void box(int x, int y, int w, int h, Ink c);
void shade(int x, int y, int w, int h, Ink c, int a);
void gradient(int y, int h, Ink a, Ink b);
void line(int x, int y, int x1, int y1, int thick, Ink c);
void plate(int x, int y, int w, int h, int slant, Ink c);
void oval(int x, int y, int rx, int ry, Ink c);
void circle(int x, int y, int r, Ink c);
void sparkle(int x, int y, int r, Ink c);
void star(int x, int y, int r, Ink c);
void mail(int x, int y, int r, Ink paper, Ink seam);
void arrow(int x, int y, int dir, int r, int width, Ink c);
void shock(int x, int y, int r, Ink c);
void checkers(int x, int y, int w, int h, int q, Ink a, Ink b);
bool art_init(void);
int width(int size, const char *s);
void text(int x, int y, int size, Ink c, const char *s);
void center(int x, int y, int size, Ink c, const char *s);
void right(int x, int y, int size, Ink c, const char *s);
void fit(int x, int y, int w, int size, Ink c, const char *s);
int wrap(int x, int y, int w, int line_h, int size, Ink c, const char *s);
void numerals(int x, int y, int unit, Ink c, const char *s);
int numwidth(int unit, const char *s);

enum { PIC_COVER = 0, PIC_LAST = 13, PIC_TRUE = 14, PIC_GARAGE = 15, PIC_HUB = 16, PIC_ALBUM = 17 };
void print_at(int id, int x, int y, int w, int h);
void portrait(int who, int x, int y, int w);
bool world_load(int d);
bool car_load(int id, int bank);
bool rival_load(int id);
void horizon(int x, int y, int height);
void object(int id, int x, int y, int h, bool flip);
void vehicle(int x, int y, int pose, int size, int paint);
void opponent(int x, int y, int pose, int size);
bool shadow_load(int id);
void shadow_pose(int x, int y, int pose, int w, int opacity);
void traffic(int id, int x, int y, int size, int paint);
extern bool art_error;
void cut_in(int id, int x, int y, int w);
void postage(int d, int x, int y, int n);
