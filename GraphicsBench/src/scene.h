/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef GRAPHICS_BENCH_SCENE_H
#define GRAPHICS_BENCH_SCENE_H

#include <aster/aster.h>
#include <stdbool.h>

enum {
    MIN_VIEW_WIDTH = 224,
    MIN_VIEW_HEIGHT = 168,
    MAX_VIEW_EXTENT = 1024,
};

typedef enum {
    RASTER_BATCH = 1u << 0,
    RASTER_SINGLE = 1u << 1,
    RASTER_SOFTWARE = 1u << 2,
} RasterPath;

typedef struct {
    unsigned vertices;
    unsigned mesh_faces;
    unsigned submitted_faces;
    unsigned paths;
} SceneStats;

void scene_init(unsigned width, unsigned height);
void scene_set_view(unsigned width, unsigned height);
bool scene_has_accel(void);
SceneStats scene_render(uint16_t *color, unsigned side, uint32_t elapsed_ms,
                        bool software_only, bool animate_camera);

#endif
