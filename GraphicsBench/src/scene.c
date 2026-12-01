/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "scene.h"
#include <aster_imports.h>
#include "workshop.h"

enum {
    MAX_SIDE = 8,
    MAX_FACE_VERTICES = 8,
    MAX_FACES = MAX_SIDE * MAX_SIDE * 6 + 32,
    MAX_POINTS = MAX_FACES * MAX_FACE_VERTICES,
    TILE_ROWS = 21,
    TEXTURE_SHIFT = 3,
    TEXTURE_EDGE = 1 << TEXTURE_SHIFT,
    FIXED_ONE = 65536,
};

typedef struct {
    uint8_t count;
    uint8_t vertex[MAX_FACE_VERTICES];
    uint8_t uv[MAX_FACE_VERTICES][2];
    uint8_t material;
} MeshFace;
typedef struct {
    const Point3 *vertices;
    const MeshFace *faces;
    unsigned vertex_count;
    unsigned face_count;
} Mesh;

typedef struct { int32_t x, y, depth; } Projected;
typedef struct { int32_t x, y, origin; } Plane;
typedef struct { int32_t min_x, max_x, min_y, max_y; } Bounds;

static const Point3 cube_vertices[] = {
    {-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
    {-1, -1,  1}, {1, -1,  1}, {1, 1,  1}, {-1, 1,  1},
};

#define QUAD(a, b, c, d, mat) {4, {a, b, c, d}, {{0, 0}, {7, 0}, {7, 7}, {0, 7}}, mat}
static const MeshFace cube_faces[] = {
    QUAD(0, 3, 2, 1, 0), QUAD(4, 5, 6, 7, 1), QUAD(0, 4, 7, 3, 2),
    QUAD(1, 2, 6, 5, 3), QUAD(0, 1, 5, 4, 4), QUAD(3, 7, 6, 2, 5),
};
#undef QUAD

static const Mesh cube = {cube_vertices, cube_faces, 8, 6};
static const int16_t quarter_sine[] = {
    0, 402, 804, 1205, 1606, 2006, 2404, 2801, 3196, 3590,
    3981, 4370, 4756, 5139, 5520, 5897, 6270, 6639, 7005, 7366,
    7723, 8076, 8423, 8765, 9102, 9434, 9760, 10080, 10394, 10702,
    11003, 11297, 11585, 11866, 12140, 12406, 12665, 12916, 13160, 13395,
    13623, 13842, 14053, 14256, 14449, 14635, 14811, 14978, 15137, 15286,
    15426, 15557, 15679, 15791, 15893, 15986, 16069, 16143, 16207, 16261,
    16305, 16340, 16364, 16379, 16384,
};

static aster_gfx_accel_info_t accel;
static uint16_t textures[3][6][TEXTURE_EDGE * TEXTURE_EDGE];
static uint16_t workshop_textures[ROOM_MATERIALS][6][TEXTURE_EDGE * TEXTURE_EDGE];
static aster_raster_point_t points[MAX_POINTS];
static aster_raster_polygon_t polygons[MAX_FACES];
static Bounds bounds[MAX_FACES];
static uint32_t active_tiles[ASTER_RASTER_PAIR_TILES][MAX_FACES];
static uint16_t software_depth[MAX_VIEW_EXTENT * TILE_ROWS];
static unsigned view_width, view_height, tile_rows;
static unsigned point_count, face_count, max_face_points;

static int32_t low(int32_t a, int32_t b) { return a < b ? a : b; }
static int32_t high(int32_t a, int32_t b) { return a > b ? a : b; }

static int32_t sine(uint32_t phase)
{
    unsigned p = phase & 63u;
    int32_t value = quarter_sine[(phase & 64u) ? 64u - p : p];
    return (phase & 128u) ? -value : value;
}

static uint16_t rgb565(unsigned r, unsigned g, unsigned b)
{
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

static uint16_t workshop_texel(RoomMaterial material, unsigned face, unsigned x, unsigned y)
{
    static const uint8_t palette[ROOM_MATERIALS][3] = {
        {46, 56, 71}, {53, 83, 109}, {71, 68, 75}, {178, 116, 70},
        {233, 180, 94}, {73, 162, 166}, {93, 181, 240}, {243, 221, 165},
        {15, 39, 77}, {169, 71, 61}, {112, 145, 95}, {65, 77, 93},
    };
    static const unsigned light[6] = {92, 73, 76, 85, 62, 100};

    if (material == ROOM_SKY) {
        if (((x == 5 || x == 6) && y == 6) || (x == 5 && y == 5))
            return rgb565(251, 231, 176);
        if ((x == 2 && y == 6) || (x == 3 && y == 3) || (x == 7 && y == 4))
            return rgb565(170, 209, 239);
        if (y == 0 || (y == 1 && ((x ^ (x >> 1)) & 1)))
            return rgb565(39, 55, 78);
        return rgb565(20 + y, 53 - y * 3, 99 - y * 5);
    }
    if (material == ROOM_PAPER && y != 0 && y != 7 && (x == 2 || ((x + y) % 5 == 0)))
        return rgb565(135, 147, 161);

    unsigned pattern = 100;
    if (material == ROOM_STONE || material == ROOM_STONE_LIGHT || material == ROOM_GLASS)
        return rgb565(palette[material][0], palette[material][1], palette[material][2]);
    if (material == ROOM_WALL) {
        pattern = y == 0 ? 87 : 93 + y;
    } else if (material == ROOM_WOOD) {
        pattern = y == 0 || y == 4 ? 83 : 100;
    } else if (material == ROOM_BRASS) {
        pattern = x == 2 || x == 3 ? 100 : 83;
    } else if (x == 0 || y == 0) {
        pattern = 78;
    }
    const unsigned shade = light[face] * pattern;
    return rgb565(palette[material][0] * shade / 10000, palette[material][1] * shade / 10000,
                  palette[material][2] * shade / 10000);
}

void scene_init(unsigned width, unsigned height)
{
    const unsigned palette[3][3] = {{72, 174, 249}, {123, 114, 238}, {247, 169, 80}};
    const unsigned light[6] = {89, 68, 78, 96, 62, 100};
    for (unsigned variant = 0; variant < 3; variant++) {
        for (unsigned face = 0; face < 6; face++) {
            for (unsigned y = 0; y < TEXTURE_EDGE; y++) {
                for (unsigned x = 0; x < TEXTURE_EDGE; x++) {
                    unsigned shade = light[face] * (((x ^ y) & 2u) ? 82u : 100u);
                    if (x == 0 || y == 0)
                        shade = light[face] * 54u;
                    textures[variant][face][y * TEXTURE_EDGE + x] = rgb565(
                        palette[variant][0] * shade / 10000,
                        palette[variant][1] * shade / 10000,
                        palette[variant][2] * shade / 10000);
                }
            }
        }
    }

    for (unsigned material = 0; material < ROOM_MATERIALS; material++) {
        for (unsigned face = 0; face < 6; face++) {
            for (unsigned y = 0; y < TEXTURE_EDGE; y++) {
                for (unsigned x = 0; x < TEXTURE_EDGE; x++) {
                    workshop_textures[material][face][y * TEXTURE_EDGE + x] =
                        workshop_texel((RoomMaterial)material, face, x, y);
                }
            }
        }
    }

    accel = (aster_gfx_accel_info_t){.size = sizeof(accel), .version = ASTER_GFX_ACCEL_VERSION};
    if (aster_system_has_feature(ASTER_FEATURE_GRAPHICS_ACCEL) &&
        aster_gfx_accel_get_info(&accel, sizeof(accel)) != ASTER_OK)
        accel.profiles = 0;
    scene_set_view(width, height);
}

void scene_set_view(unsigned width, unsigned height)
{
    view_width = width;
    view_height = height;
    tile_rows = TILE_ROWS;
    const unsigned native_rows = accel.max_tile_pixels / view_width;
    if (native_rows && native_rows < tile_rows)
        tile_rows = native_rows;
}

bool scene_has_accel(void)
{
    return (accel.profiles & ASTER_GFX_ACCEL_RASTER565) && accel.max_width >= view_width &&
           accel.max_height >= view_height && accel.max_tile_pixels >= tile_rows * view_width &&
           accel.max_polygon_vertices >= 4;
}

static int32_t edge_at(Projected a, Projected b, Projected p)
{
    return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
}

static Plane make_plane(const Projected *p, int32_t a, int32_t b, int32_t c, int32_t area)
{
    const int32_t x = ((b - a) * (p[2].y - p[0].y) - (c - a) * (p[1].y - p[0].y)) / area;
    const int32_t y = ((p[1].x - p[0].x) * (c - a) - (p[2].x - p[0].x) * (b - a)) / area;
    return (Plane){x, y, a - x * p[0].x - y * p[0].y};
}

static Plane texture_plane(const Projected *p, const MeshFace *face, unsigned axis, int32_t area)
{
    // Convert UV times reciprocal depth to the SDK perspective rasterizer's precision.
    return make_plane(p, p[0].depth * face->uv[0][axis] / 256,
                         p[1].depth * face->uv[1][axis] / 256,
                         p[2].depth * face->uv[2][axis] / 256, area);
}

static void emit_face(const Projected *vertices, const MeshFace *face, const uint16_t *texture)
{
    if (face->count < 3 || face->count > MAX_FACE_VERTICES || face_count >= MAX_FACES ||
        face->count > MAX_POINTS - point_count)
        return;

    Projected p[MAX_FACE_VERTICES];
    for (unsigned i = 0; i < face->count; i++)
        p[i] = vertices[face->vertex[i]];

    const int32_t area = edge_at(p[0], p[1], p[2]);
    if (area <= 0)
        return;
    // Integer projection can collapse a nearly edge-on face.
    for (unsigned i = 0; i < face->count; i++) {
        unsigned next = (i + 1) % face->count;
        for (unsigned v = 0; v < face->count; v++) {
            if (v != i && v != next && edge_at(p[i], p[next], p[v]) <= 0)
                return;
        }
    }

    Bounds box = {p[0].x, p[0].x, p[0].y, p[0].y};
    for (unsigned i = 1; i < face->count; i++) {
        box.min_x = low(box.min_x, p[i].x);
        box.max_x = high(box.max_x, p[i].x);
        box.min_y = low(box.min_y, p[i].y);
        box.max_y = high(box.max_y, p[i].y);
    }
    if (box.max_x < 0 || box.max_y < 0 || box.min_x >= (int32_t)view_width || box.min_y >= (int32_t)view_height)
        return;

    const Plane depth = make_plane(p, p[0].depth, p[1].depth, p[2].depth, area);
    const Plane u = texture_plane(p, face, 0, area);
    const Plane v = texture_plane(p, face, 1, area);
    polygons[face_count] = (aster_raster_polygon_t){
        .material = {
            .texels = (uint32_t)(uintptr_t)texture,
            .texel_count = TEXTURE_EDGE * TEXTURE_EDGE,
            .width_shift = TEXTURE_SHIFT,
            .material = ASTER_RASTER_BOUNDED_TEXTURE,
            .depth_x = depth.x,
            .ray_ux = u.x, .ray_vx = v.x,
            .max_u = TEXTURE_EDGE * FIXED_ONE - 1,
            .max_v = TEXTURE_EDGE * FIXED_ONE - 1,
        },
        .first_point = point_count, .point_count = face->count,
        .depth_y = depth.y, .depth_base = depth.origin,
        .ray_uy = u.y, .ray_uz = u.origin,
        .ray_vy = v.y, .ray_vz = v.origin,
    };
    for (unsigned i = 0; i < face->count; i++)
        points[point_count++] = (aster_raster_point_t){p[i].x * FIXED_ONE, p[i].y * FIXED_ONE};
    bounds[face_count++] = box;
    if (face->count > max_face_points)
        max_face_points = face->count;
}

static void build_benchmark(unsigned side, uint32_t elapsed_ms)
{
    const int32_t focal = low(269 * view_width / MIN_VIEW_WIDTH, 269 * view_height / MIN_VIEW_HEIGHT);
    const uint32_t yaw = elapsed_ms / 22;
    const uint32_t pitch = elapsed_ms / 33;
    for (unsigned row = 0; row < side; row++) {
        for (unsigned col = 0; col < side; col++) {
            const uint32_t phase = row * 13 + col * 9;
            const int32_t sx = sine(pitch + phase), cx = sine(pitch + phase + 64);
            const int32_t sy = sine(yaw + phase), cy = sine(yaw + phase + 64);
            const int32_t origin_x = (2 * (int32_t)col - (int32_t)side + 1) * 25;
            const int32_t origin_y = ((int32_t)side - 1 - 2 * (int32_t)row) * 22;
            const int32_t origin_z = 756 + sine(yaw + phase * 2) / 310
                                      + ((int32_t)col - (int32_t)row) * 6;

            Projected projected[8];
            for (unsigned i = 0; i < cube.vertex_count; i++) {
                const Point3 corner = cube.vertices[i];
                const int32_t x = corner.x * 23;
                const int32_t y = (corner.y * cx - corner.z * sx) * 23 / 16384;
                const int32_t z = (corner.y * sx + corner.z * cx) * 23 / 16384;
                const int32_t view_x = origin_x + (x * cy + z * sy) / 16384;
                const int32_t view_y = origin_y + y;
                const int32_t view_z = origin_z + (z * cy - x * sy) / 16384;
                projected[i] = (Projected){
                    (int32_t)view_width / 2 + view_x * focal / view_z,
                    (int32_t)view_height / 2 - view_y * focal / view_z,
                    (1 << 28) / view_z,
                };
            }
            const unsigned variant = (row * 2 + col) % 3;
            for (unsigned i = 0; i < cube.face_count; i++) {
                const MeshFace *face = &cube.faces[i];
                emit_face(projected, face, textures[variant][face->material]);
            }
        }
    }
}

enum { CAMERA_FRACTION = 256, ROTATION_ONE = 16384 };

typedef struct {
    int32_t yaw_sin, yaw_cos, pitch_sin, pitch_cos, distance_q8, focal;
} Camera;

static int32_t interpolated_sine(uint32_t phase_q8)
{
    const uint32_t index = phase_q8 >> 8;
    const int32_t fraction = (int32_t)(phase_q8 & 255u);
    const int32_t first = sine(index);
    return first + (sine(index + 1) - first) * fraction / CAMERA_FRACTION;
}

static uint32_t camera_phase(uint32_t elapsed_ms, unsigned ms_per_step, unsigned offset)
{
    const uint32_t wrapped = elapsed_ms % (ms_per_step * 256u);
    return wrapped * CAMERA_FRACTION / ms_per_step + offset * CAMERA_FRACTION;
}

static bool project_workshop(const Camera *camera, const Point3 *world,
                             Projected *screen, unsigned count)
{
    for (unsigned i = 0; i < count; i++) {
        const int32_t y = world[i].y - 69;
        const int32_t z = world[i].z - 6;
        const int32_t fraction_divisor = ROTATION_ONE / CAMERA_FRACTION;
        const int32_t x_view = (world[i].x * camera->yaw_cos + z * camera->yaw_sin) / fraction_divisor;
        const int32_t rotated_z = (z * camera->yaw_cos - world[i].x * camera->yaw_sin) / fraction_divisor;
        const int32_t y_q8 = y * CAMERA_FRACTION;
        const int32_t y_view = (y_q8 * camera->pitch_cos - rotated_z * camera->pitch_sin) / ROTATION_ONE;
        const int32_t depth = camera->distance_q8 +
            (y_q8 * camera->pitch_sin + rotated_z * camera->pitch_cos) / ROTATION_ONE;
        if (depth < 80 * CAMERA_FRACTION)
            return false;
        screen[i] = (Projected){
            (int32_t)view_width / 2 + x_view * camera->focal / depth,
            (int32_t)view_height / 2 - y_view * camera->focal / depth,
            // Q4 depth is enough here and leaves the reciprocal in 32-bit range.
            (1 << 30) / (depth / 16),
        };
    }
    return true;
}

static void workshop_box(const Camera *camera, const RoomBox *box)
{
    Point3 points3[8];
    Projected projected[8];
    for (unsigned i = 0; i < cube.vertex_count; i++) {
        const Point3 direction = cube.vertices[i];
        points3[i] = (Point3){direction.x < 0 ? box->low.x : box->high.x,
                            direction.y < 0 ? box->low.y : box->high.y,
                            direction.z < 0 ? box->low.z : box->high.z};
    }
    if (!project_workshop(camera, points3, projected, cube.vertex_count))
        return;
    for (unsigned face = 0; face < cube.face_count; face++)
        emit_face(projected, &cube.faces[face], workshop_textures[box->material][face]);
}

enum { TUBE_SIDES = 8 };

static void workshop_tube(const Camera *camera, const RoomTube *tube)
{
    Point3 rings[2 * TUBE_SIDES + 2];
    Projected projected[2 * TUBE_SIDES + 2];
    for (unsigned ring = 0; ring < 2; ring++) {
        const Point3 origin = ring ? tube->end : tube->start;
        rings[2 * TUBE_SIDES + ring] = origin;
        for (unsigned i = 0; i < TUBE_SIDES; i++) {
            const int32_t u = tube->radius * sine(i * 32 + 64) / 16384;
            const int32_t v = tube->radius * sine(i * 32) / 16384;
            // The tube axis rises 2 units for each 5 units along X.
            rings[ring * TUBE_SIDES + i] = (Point3){origin.x - 2 * u / 5, origin.y + u, origin.z + v};
        }
    }
    if (!project_workshop(camera, rings, projected, 2 * TUBE_SIDES + 2))
        return;

    for (unsigned i = 0; i < TUBE_SIDES; i++) {
        const unsigned next = (i + 1) % TUBE_SIDES;
        const MeshFace side = {4, {i, next, next + TUBE_SIDES, i + TUBE_SIDES},
                               {{0, 0}, {7, 0}, {7, 7}, {0, 7}}, 0};
        emit_face(projected, &side, workshop_textures[tube->side][i * 6 / TUBE_SIDES]);
        // An edge-on sector can collapse without dropping the rest of the cap.
        const MeshFace rear = {3, {2 * TUBE_SIDES, next, i}, {{3, 3}, {0, 0}, {7, 0}}, 0};
        const MeshFace front = {3, {2 * TUBE_SIDES + 1, i + TUBE_SIDES, next + TUBE_SIDES},
                                {{3, 3}, {0, 0}, {7, 0}}, 0};
        emit_face(projected, &rear, workshop_textures[tube->cap][5]);
        emit_face(projected, &front, workshop_textures[tube->cap][5]);
    }
}

enum { FLOOR_COLUMNS = 8, FLOOR_ROWS = 7 };

static void workshop_floor(const Camera *camera, const MeshFace *quad)
{
    // Shared world-space corners keep the checker pattern attached to the floor.
    Projected grid[FLOOR_ROWS + 1][FLOOR_COLUMNS + 1];
    for (unsigned y = 0; y <= FLOOR_ROWS; y++) {
        for (unsigned x = 0; x <= FLOOR_COLUMNS; x++) {
            const Point3 world = {-244 + (int32_t)(x * 488 / FLOOR_COLUMNS), 0,
                                  -205 + (int32_t)(y * 416 / FLOOR_ROWS)};
            if (!project_workshop(camera, &world, &grid[y][x], 1))
                return;
        }
    }
    for (unsigned y = 0; y < FLOOR_ROWS; y++) {
        for (unsigned x = 0; x < FLOOR_COLUMNS; x++) {
            const Projected corners[] = {
                grid[y][x], grid[y + 1][x], grid[y + 1][x + 1], grid[y][x + 1],
            };
            const RoomMaterial color = ((x ^ y) & 1) ? ROOM_STONE_LIGHT : ROOM_STONE;
            emit_face(corners, quad, workshop_textures[color][5]);
        }
    }
}

static SceneStats build_workshop(uint32_t elapsed_ms)
{
    const uint32_t yaw = camera_phase(elapsed_ms, 60, 23);
    const int32_t pitch_motion = interpolated_sine(camera_phase(elapsed_ms, 61, 0));
    const int32_t zoom_motion = interpolated_sine(camera_phase(elapsed_ms, 49, 42));
    const uint32_t pitch = (uint32_t)(-17 * CAMERA_FRACTION +
                           pitch_motion * 3 * CAMERA_FRACTION / ROTATION_ONE);
    const Camera camera = {
        .yaw_sin = interpolated_sine(yaw),
        .yaw_cos = interpolated_sine(yaw + 64 * CAMERA_FRACTION),
        .pitch_sin = interpolated_sine(pitch),
        .pitch_cos = interpolated_sine(pitch + 64 * CAMERA_FRACTION),
        .distance_q8 = 448 * CAMERA_FRACTION + zoom_motion * 26 * CAMERA_FRACTION / ROTATION_ONE,
        .focal = low(264 * view_width / MIN_VIEW_WIDTH, 264 * view_height / MIN_VIEW_HEIGHT),
    };

    const MeshFace quad = {4, {0, 1, 2, 3}, {{0, 0}, {7, 0}, {7, 7}, {0, 7}}, 0};
    const unsigned surfaces = sizeof(workshop_surfaces) / sizeof(workshop_surfaces[0]);
    const unsigned boxes = sizeof(workshop_boxes) / sizeof(workshop_boxes[0]);
    const unsigned window_parts = sizeof(workshop_window_trim) / sizeof(workshop_window_trim[0]);
    const unsigned tubes = sizeof(workshop_telescope) / sizeof(workshop_telescope[0]);
    // The rear wall is a one-sided cutaway, so hide its trim when the camera passes behind it.
    const int32_t forward_z = camera.pitch_cos * camera.yaw_cos / ROTATION_ONE;
    const int32_t eye_z = 6 - camera.distance_q8 * forward_z / (ROTATION_ONE * CAMERA_FRACTION);
    for (unsigned i = 0; i < tubes; i++)
        workshop_tube(&camera, &workshop_telescope[i]);
    for (unsigned i = 0; i < boxes; i++)
        workshop_box(&camera, &workshop_boxes[i]);
    if (eye_z < 201) {
        for (unsigned i = 0; i < window_parts; i++)
            workshop_box(&camera, &workshop_window_trim[i]);
    }
    // Let the depth buffer reject already covered pixels on the large room surfaces.
    for (unsigned i = surfaces; i > 0; i--) {
        const RoomQuad *surface = &workshop_surfaces[i - 1];
        Projected projected[4];
        if (project_workshop(&camera, surface->points, projected, 4))
            emit_face(projected, &quad, workshop_textures[surface->material][5]);
    }

    workshop_floor(&camera, &quad);

    return (SceneStats){
        .vertices = surfaces * 4 + (boxes + window_parts) * cube.vertex_count + tubes * (2 * TUBE_SIDES + 2) +
                    (FLOOR_COLUMNS + 1) * (FLOOR_ROWS + 1),
        .mesh_faces = surfaces + (boxes + window_parts) * cube.face_count + tubes * (3 * TUBE_SIDES) +
                      FLOOR_COLUMNS * FLOOR_ROWS,
    };
}

static aster_gfx_accel_tile_t make_tile(uint16_t *color, unsigned first, unsigned lane)
{
    const unsigned end = (unsigned)low(first + tile_rows, view_height);
    uint32_t *active = active_tiles[lane];
    unsigned count = 0;
    for (unsigned i = 0; i < face_count; i++) {
        if (bounds[i].min_y < (int)end && bounds[i].max_y >= (int)first)
            active[count++] = i;
    }
    return (aster_gfx_accel_tile_t){
        .size = sizeof(aster_gfx_accel_tile_t), .version = ASTER_GFX_ACCEL_VERSION,
        .width = view_width, .height = view_height, .first_row = first, .end_row = end,
        .color = (uint32_t)(uintptr_t)(color + first * view_width),
        .polygons = (uint32_t)(uintptr_t)polygons, .polygon_count = face_count,
        .points = (uint32_t)(uintptr_t)points, .point_count = point_count,
        .active = (uint32_t)(uintptr_t)active, .active_count = count,
    };
}

typedef struct { int32_t at_left, dx, dy; } Edge;

static bool clip_edge(Edge edge, int32_t *first, int32_t *last)
{
    if (edge.dx == 0)
        return edge.at_left >= 0;
    if (edge.dx > 0) {
        if (edge.at_left + edge.dx * *first >= 0)
            return true;
        if (edge.at_left + edge.dx * *last < 0)
            return false;
        *first = (-edge.at_left + edge.dx - 1) / edge.dx;
    } else if (edge.at_left + edge.dx * *last < 0) {
        if (edge.at_left + edge.dx * *first < 0)
            return false;
        *last = edge.at_left / -edge.dx;
    }
    return true;
}

static unsigned texture_coordinate(uint32_t perspective, int32_t ray)
{
    const int32_t position = (int32_t)(((int64_t)(int32_t)perspective * ray) >> 16);
    return (unsigned)low(high(position, 0), TEXTURE_EDGE * FIXED_ONE - 1) >> 16;
}

static void draw_texture_span(uint16_t *dst, uint16_t *zbuffer, const uint16_t *texture,
                              const aster_raster_polygon_t *p, int32_t x, int32_t y, int32_t count)
{
    int32_t depth = p->depth_base + p->depth_y * y + p->material.depth_x * x;
    int32_t u = p->ray_uz + p->ray_uy * y + p->material.ray_ux * x;
    int32_t v = p->ray_vz + p->ray_vy * y + p->material.ray_vx * x;
    for (int32_t i = 0; i < count; i++, depth += p->material.depth_x,
         u += p->material.ray_ux, v += p->material.ray_vx) {
        if (depth <= 0)
            continue;
        const uint16_t z = (uint16_t)((uint32_t)depth >> 8);
        if (z <= zbuffer[i] && (zbuffer[i] || depth >= 256))
            continue;
        const uint32_t index = ((uint32_t)depth >> 7) & 0xffffu;
        const uint32_t perspective = (index ? 0x40000000u / index : 0x7fffffffu) << 3;
        dst[i] = texture[texture_coordinate(perspective, v) * TEXTURE_EDGE +
                         texture_coordinate(perspective, u)];
        zbuffer[i] = z;
    }
}

static void software_tile(uint16_t *color, const aster_gfx_accel_tile_t *tile, unsigned lane)
{
    uint16_t *tile_color = color + tile->first_row * view_width;
    size_t bytes = view_width * (tile->end_row - tile->first_row) * sizeof(*tile_color);
    memset(tile_color, 0, bytes);
    memset(software_depth, 0, bytes);

    for (unsigned i = 0; i < tile->active_count; i++) {
        const unsigned id = active_tiles[lane][i];
        const aster_raster_polygon_t *p = &polygons[id];
        const uint16_t *texture = (const uint16_t *)(uintptr_t)p->material.texels;
        const int32_t min_x = high(0, bounds[id].min_x);
        const int32_t max_x = low((int32_t)view_width - 1, bounds[id].max_x);
        const int32_t min_y = high((int32_t)tile->first_row, bounds[id].min_y);
        const int32_t max_y = low((int32_t)tile->end_row - 1, bounds[id].max_y);
        Edge edges[MAX_FACE_VERTICES];
        for (unsigned j = 0; j < p->point_count; j++) {
            const aster_raster_point_t *a = &points[p->first_point + j];
            const aster_raster_point_t *b = &points[p->first_point + (j + 1) % p->point_count];
            const int32_t x = a->x / FIXED_ONE, y = a->y / FIXED_ONE;
            const int32_t dy = b->x / FIXED_ONE - x, dx = y - b->y / FIXED_ONE;
            edges[j] = (Edge){dx * (min_x - x) + dy * (min_y - y), dx, dy};
        }
        for (int32_t y = min_y; y <= max_y; y++) {
            int32_t first = 0, last = max_x - min_x;
            bool visible = first <= last;
            for (unsigned j = 0; j < p->point_count; j++) {
                if (visible)
                    visible = clip_edge(edges[j], &first, &last);
                edges[j].at_left += edges[j].dy;
            }
            if (visible && first <= last) {
                unsigned offset = (y - tile->first_row) * view_width + min_x + first;
                draw_texture_span(tile_color + offset, software_depth + offset, texture,
                                  p, min_x + first, y, last - first + 1);
            }
        }
    }
}

SceneStats scene_render(uint16_t *color, unsigned side, uint32_t elapsed_ms,
                        bool software_only, bool animate_camera)
{
    if (side < 1 || side > MAX_SIDE)
        return (SceneStats){0};
    point_count = face_count = max_face_points = 0;
    SceneStats stats = {
        .vertices = side * side * cube.vertex_count,
        .mesh_faces = side * side * cube.face_count,
    };
    if (animate_camera)
        stats = build_workshop(elapsed_ms);
    else
        build_benchmark(side, elapsed_ms);
    const bool supports_native = !software_only && scene_has_accel() &&
        accel.max_vertices >= point_count && accel.max_polygons >= face_count &&
        accel.max_polygon_vertices >= max_face_points;
    unsigned paths = 0;
    for (unsigned row = 0; row < view_height; row += tile_rows * ASTER_RASTER_PAIR_TILES) {
        const unsigned count = row + tile_rows < view_height ? ASTER_RASTER_PAIR_TILES : 1;
        aster_gfx_accel_tile_t tiles[ASTER_RASTER_PAIR_TILES];
        for (unsigned lane = 0; lane < count; lane++)
            tiles[lane] = make_tile(color, row + lane * tile_rows, lane);
        if (supports_native && count == ASTER_RASTER_PAIR_TILES &&
            (accel.profiles & ASTER_GFX_ACCEL_RASTER565_PAIR) &&
            aster_gfx_accel_render_batch(tiles, count) == ASTER_OK) {
            paths |= RASTER_BATCH;
            continue;
        }
        for (unsigned lane = 0; lane < count; lane++) {
            if (supports_native && aster_gfx_accel_render(&tiles[lane], sizeof(tiles[lane])) == ASTER_OK) {
                paths |= RASTER_SINGLE;
            } else {
                software_tile(color, &tiles[lane], lane);
                paths |= RASTER_SOFTWARE;
            }
        }
    }
    stats.submitted_faces = face_count;
    stats.paths = paths;
    return stats;
}
