/* ChromaNightwalk - the room: tiles, props, collision. */
#ifndef CN_WORLD_H
#define CN_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "game.h"

enum {
    CN_T_FLOOR = 0,
    CN_T_WALL,    /* solid block: roof on top, face when the tile below is open */
    CN_T_PILLAR,  /* solid block drawn with the district's pillar tile */
    CN_T_HAZARD,  /* walkable but hurts */
    CN_T_VOID,    /* outside the room */
};

#define CN_MAX_PROPS 24
#define CN_RUN_FOG_AMOUNT 22

typedef struct {
    uint8_t id;     /* CnPropId */
    uint8_t solid;  /* blocks movement */
    int16_t x, y;   /* bottom centre */
} CnProp;

extern uint8_t cn_room[CN_ROOM_ROWS][CN_ROOM_COLS];
extern uint8_t cn_room_var[CN_ROOM_ROWS][CN_ROOM_COLS];   /* floor 0..3, wall 0..1 */
extern uint8_t cn_room_deco[CN_ROOM_ROWS][CN_ROOM_COLS];  /* 0 none, 1..3 overlay */
extern int cn_room_tileset;                               /* 1..6 */
extern int cn_world_hazard_pct;                          /* district hazard tile chance */
extern CnProp cn_props[CN_MAX_PROPS];
extern int cn_prop_count;

/* Build a room for `tileset` (1..6) from a seed. Battle rooms get pillars,
 * hazards and floor variety; special rooms get a clean floor and a few props
 * (the caller adds the room's own props with cn_world_add_prop). Rows 0, 18 and
 * 19 and columns 0 and 19 are always wall. */
void cn_world_generate(int tileset, uint32_t seed, int room_type);

/* Render the static room into the cached buffer (call after generate / prop
 * changes), then draw it every frame with cn_world_draw. */
void cn_world_render_static(void);
void cn_world_draw(uint32_t now_ms);

bool cn_world_solid(int px, int py);
bool cn_world_blocked(int x, int y, int r);
/* Move a circle by (dx, dy) with wall sliding; writes the new position. */
void cn_world_move(int *x, int *y, int r, int dx, int dy);
/* Random open spot for a circle of radius r, at least 40 px from the centre. */
bool cn_world_free_spot(CnRng *rng, int r, int *x, int *y);

/* Props. Returns the index or -1. */
int cn_world_add_prop(int id, int x, int y, bool solid);
void cn_world_clear_props(void);
int cn_world_find_prop(int id);
void cn_world_set_prop(int index, int id);
/* Redraw the cached room (after adding or changing props). */
void cn_world_refresh(void);

#endif
