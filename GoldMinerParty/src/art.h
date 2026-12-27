/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PARTY_ART_H
#define PARTY_ART_H
#include "game.h"
#include "state.h"

#define RGB(r,g,b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
#define INK     RGB(41,19,15)
#define DARK    RGB(55,27,20)
#define OAK     RGB(102,49,25)
#define GRAIN   RGB(143,71,30)
#define COPPER  RGB(198,119,49)
#define BRASS   RGB(245,172,63)
#define HONEY   RGB(255,217,77)
#define CREAM   RGB(255,240,188)
#define PAPER   RGB(255,252,225)
#define CORAL   RGB(255,109,65)
#define TEAL    RGB(89,236,207)
#define PINK    RGB(255,163,204)
#define RED     RGB(165,43,28)
#define MINT    RGB(40,126,101)
#define DIM     RGB(181,146,111)

typedef struct { int x, y, w, h; } box_t;
enum { WOOD, GOLD, EMERALD, SCARLET, COAL, LOCKED };
extern const uint16_t player_colors[SEATS];
extern const char *const ore_sprite[ORE_KINDS + 1], *const gear_sprite[GEAR_COUNT],
    *const gear_name[GEAR_COUNT], *const gear_note[GEAR_COUNT], *const mode_name[MODE_COUNT];
int inside(box_t a, int x, int y);
int width_of(const char *text);
void label(int x, int y, const char *text, uint16_t color);
void middle(int x, int y, const char *text, uint16_t color);
void shadow(int x, int y, const char *text, uint16_t color);
void headline(int x, int y, const char *text, uint16_t color);
void blit(const char *name, int frame, float x, float y, float angle, float ox, float oy);
void plain(const char *name, int x, int y);
void icon(const char *name, int x, int y, int size);
void slab(box_t a, uint16_t color);
void plaque(box_t a, int style);
void button(box_t a, const char *text, int style);
void ribbon(int x, int y, int width, const char *text);
void spark(int x, int y, int radius, uint16_t c);
void crown(int x, int y);
void backdrop(void);
void border_rails(const screen_t *s, const char *title, const char *tip);
#endif
