/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef GRAPHICS_BENCH_WORKSHOP_H
#define GRAPHICS_BENCH_WORKSHOP_H

#include <stdint.h>

typedef struct { int32_t x, y, z; } Point3;

typedef enum {
    ROOM_STONE, ROOM_WALL, ROOM_TRIM, ROOM_WOOD, ROOM_BRASS, ROOM_TEAL,
    ROOM_GLASS, ROOM_PAPER, ROOM_SKY, ROOM_RED, ROOM_GREEN, ROOM_STONE_LIGHT, ROOM_MATERIALS,
} RoomMaterial;

typedef struct {
    Point3 low, high;
    RoomMaterial material;
} RoomBox;

typedef struct {
    Point3 points[4];
    RoomMaterial material;
} RoomQuad;

typedef struct {
    Point3 start, end;
    int32_t radius;
    RoomMaterial side, cap;
} RoomTube;

static const RoomQuad workshop_surfaces[] = {
    {{{-244, 0, -205}, {-244, 211, -205}, {-244, 211, 211}, {-244, 0, 211}}, ROOM_WALL},
    {{{244, 0, -205}, {244, 0, 211}, {244, 211, 211}, {244, 211, -205}}, ROOM_WALL},
    {{{-244, 0, -205}, {244, 0, -205}, {244, 211, -205}, {-244, 211, -205}}, ROOM_WALL},
    {{{-244, 0, 211}, {-244, 211, 211}, {244, 211, 211}, {244, 0, 211}}, ROOM_WALL},
    // Keep the sky panel, the window trim and the rear wall on separate depth planes.
    {{{-78, 106, 201}, {-78, 175, 201}, {77, 175, 201}, {77, 106, 201}}, ROOM_SKY},
};

#define BOX(x0, y0, z0, x1, y1, z1, mat) {{x0, y0, z0}, {x1, y1, z1}, mat}
static const RoomBox workshop_boxes[] = {
    BOX(-244, 0, 204, 244, 7, 211, ROOM_TRIM),
    BOX(-244, 0, -205, -237, 7, 201, ROOM_TRIM),
    BOX(237, 0, -205, 244, 7, 201, ROOM_TRIM),


    // Workbench, telescope stand and notes.
    BOX(-84, 54, -47, 84, 64, 44, ROOM_WOOD),
    BOX(-74, 0, -38, -65, 54, -29, ROOM_TRIM),
    BOX(65, 0, -38, 74, 54, -29, ROOM_TRIM),
    BOX(-74, 0, 28, -65, 54, 37, ROOM_TRIM),
    BOX(65, 0, 28, 74, 54, 37, ROOM_TRIM),
    BOX(-33, 64, -12, -4, 68, 18, ROOM_TRIM),
    BOX(-22, 68, -4, -14, 95, 9, ROOM_BRASS),
    BOX(9, 64, -39, 56, 66, -13, ROOM_PAPER),
    BOX(42, 64, 21, 69, 73, 36, ROOM_GREEN),
    BOX(-69, 64, -31, -47, 68, -10, ROOM_TRIM),
    BOX(-60, 68, -25, -56, 102, -21, ROOM_BRASS),
    BOX(-65, 102, -30, -52, 109, -16, ROOM_BRASS),
    BOX(-63, 99, -28, -54, 102, -18, ROOM_PAPER),

    // Bookcase against the rear wall.
    BOX(-198, 0, 143, -192, 126, 202, ROOM_WOOD),
    BOX(-121, 0, 143, -115, 126, 202, ROOM_WOOD),
    BOX(-192, 6, 142, -121, 12, 201, ROOM_WOOD),
    BOX(-192, 46, 142, -121, 52, 201, ROOM_WOOD),
    BOX(-192, 86, 142, -121, 92, 201, ROOM_WOOD),
    BOX(-198, 120, 141, -115, 126, 202, ROOM_WOOD),
    BOX(-186, 52, 151, -175, 76, 182, ROOM_TEAL),
    BOX(-174, 52, 152, -164, 80, 183, ROOM_RED),
    BOX(-163, 52, 148, -153, 73, 181, ROOM_GREEN),
    BOX(-150, 52, 153, -131, 58, 182, ROOM_PAPER),
    BOX(-188, 92, 152, -176, 114, 186, ROOM_RED),
    BOX(-174, 92, 154, -162, 111, 184, ROOM_TEAL),
    BOX(-157, 92, 153, -133, 99, 185, ROOM_PAPER),

    // Storage crates and stool.
    BOX(126, 0, 132, 183, 30, 180, ROOM_WOOD),
    BOX(130, 30, 138, 171, 45, 175, ROOM_TRIM),
    BOX(179, 0, 106, 213, 24, 142, ROOM_GREEN),
    BOX(30, 32, -99, 66, 39, -71, ROOM_WOOD),
    BOX(34, 0, -95, 39, 32, -90, ROOM_TRIM),
    BOX(57, 0, -95, 62, 32, -90, ROOM_TRIM),
    BOX(34, 0, -80, 39, 32, -75, ROOM_TRIM),
    BOX(57, 0, -80, 62, 32, -75, ROOM_TRIM),
};

static const RoomBox workshop_window_trim[] = {
    BOX(-82, 101, 193, 81, 108, 202, ROOM_TRIM),
    BOX(-82, 173, 193, 81, 180, 202, ROOM_TRIM),
    BOX(-82, 106, 193, -75, 175, 202, ROOM_TRIM),
    BOX(74, 106, 193, 81, 175, 202, ROOM_TRIM),
    BOX(-2, 106, 192, 2, 175, 202, ROOM_TRIM),
    BOX(-78, 136, 192, 77, 139, 202, ROOM_TRIM),
};
#undef BOX

// Tubes share a 5:2 rising axis in the XY plane.
static const RoomTube workshop_telescope[] = {
    {{-46, 82, 3}, {-31, 88, 3}, 6, ROOM_TRIM, ROOM_GLASS},
    {{-34, 87, 3}, {36, 115, 3}, 10, ROOM_TEAL, ROOM_TRIM},
    {{30, 113, 3}, {50, 121, 3}, 14, ROOM_BRASS, ROOM_GLASS},
};

#endif
