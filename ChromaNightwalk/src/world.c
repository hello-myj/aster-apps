/* The run sets cn_world_hazard_pct (0..100) before generating a room. */
#include "world.h"

#include "art.h"
#include "gfx.h"

#include <string.h>

uint8_t cn_room[CN_ROOM_ROWS][CN_ROOM_COLS];
uint8_t cn_room_var[CN_ROOM_ROWS][CN_ROOM_COLS];
uint8_t cn_room_deco[CN_ROOM_ROWS][CN_ROOM_COLS];
int cn_room_tileset;
int cn_world_hazard_pct;
CnProp cn_props[CN_MAX_PROPS];
int cn_prop_count;

_Alignas(4) static uint16_t g_static[CN_SCREEN_W * CN_SCREEN_H];
_Alignas(4) static uint16_t g_static_dim[CN_SCREEN_W * CN_SCREEN_H];
static uint8_t g_static_dim_amount;
static bool g_static_valid;

enum {
    LAST_FLOOR_COL = CN_ROOM_COLS - 2,
    LAST_FLOOR_ROW = CN_ROOM_ROWS - 3,
    CENTER_COL = CN_ROOM_COLS / 2,
    CENTER_ROW = CN_ROOM_ROWS / 2,
};

static bool can_place_pillar(int col, int row)
{
    if (col <= 1 || col >= LAST_FLOOR_COL || row <= 1 || row >= LAST_FLOOR_ROW)
        return false;
    if (col >= CENTER_COL - 3 && col < CENTER_COL + 3 &&
        row >= CENTER_ROW - 3 && row < CENTER_ROW + 3)
        return false;

    /* Leave a walkable gap between distinct obstacles. */
    for (int y = row - 1; y <= row + 1; ++y) {
        for (int x = col - 1; x <= col + 1; ++x) {
            if (cn_room[y][x] == CN_T_PILLAR)
                return false;
        }
    }
    return true;
}

static void set_pillar(int col, int row)
{
    cn_room[row][col] = CN_T_PILLAR;
    cn_room_deco[row][col] = 0;
}

static int place_obstacle(CnRng *rng)
{
    static const int step_x[] = {1, 0, -1, 0};
    static const int step_y[] = {0, 1, 0, -1};
    int size = cn_rng_range(rng, 1, 3);
    int dir = cn_rng_range(rng, 0, 3);
    int turn = (dir + cn_rng_range(rng, 0, 1)) % 4;
    int offset_x[] = {0, step_x[dir], step_x[dir] + step_x[turn]};
    int offset_y[] = {0, step_y[dir], step_y[dir] + step_y[turn]};
    int cells = CN_ROOM_COLS * CN_ROOM_ROWS;
    int start = cn_rng_range(rng, 0, cells - 1);
    int single = -1;

    for (int i = 0; i < cells; ++i) {
        int cell = (start + i) % cells;
        int col = cell % CN_ROOM_COLS;
        int row = cell / CN_ROOM_COLS;
        if (!can_place_pillar(col, row))
            continue;
        if (single < 0)
            single = cell;

        int n = 1;
        while (n < size && can_place_pillar(col + offset_x[n], row + offset_y[n]))
            ++n;
        if (n == size) {
            for (int j = 0; j < size; ++j)
                set_pillar(col + offset_x[j], row + offset_y[j]);
            return size;
        }
    }

    if (single >= 0) {
        set_pillar(single % CN_ROOM_COLS, single / CN_ROOM_COLS);
        return 1;
    }
    return 0;
}

static void place_hazards(CnRng *rng, int floor_count)
{
    int hazards = floor_count * cn_clamp(cn_world_hazard_pct, 0, 100) / 100;

    /* Sample the requested number of tiles without replacement. */
    for (int row = 1; row <= LAST_FLOOR_ROW && hazards > 0; ++row) {
        for (int col = 1; col <= LAST_FLOOR_COL && hazards > 0; ++col) {
            if (cn_room[row][col] != CN_T_FLOOR)
                continue;
            if (cn_rng_range(rng, 1, floor_count) <= hazards) {
                cn_room[row][col] = CN_T_HAZARD;
                cn_room_deco[row][col] = 0;
                --hazards;
            }
            --floor_count;
        }
    }
}

void cn_world_generate(int tileset, uint32_t seed, int room_type)
{
    bool battle = room_type == CN_RT_BATTLE || room_type == CN_RT_ELITE;
    int deco_pct = battle ? 8 : 10;
    CnRng rng;
    cn_rng_seed(&rng, seed);
    cn_room_tileset = tileset;
    g_static_valid = false;
    cn_world_clear_props();

    for (int row = 0; row < CN_ROOM_ROWS; ++row) {
        for (int col = 0; col < CN_ROOM_COLS; ++col) {
            bool wall = row == 0 || row > LAST_FLOOR_ROW ||
                        col == 0 || col > LAST_FLOOR_COL;
            cn_room[row][col] = wall ? CN_T_WALL : CN_T_FLOOR;
            cn_room_var[row][col] = cn_rng_range(&rng, 0, wall ? 1 : 3);
            cn_room_deco[row][col] = 0;
            if (!wall && cn_rng_range(&rng, 1, 100) <= deco_pct)
                cn_room_deco[row][col] = cn_rng_range(&rng, 1, 3);
        }
    }

    if (battle) {
        int count = cn_rng_range(&rng, 4, 8);
        int floor_count = LAST_FLOOR_ROW * LAST_FLOOR_COL;
        for (int i = 0; i < count; ++i)
            floor_count -= place_obstacle(&rng);
        place_hazards(&rng, floor_count);
    }
}

static void fill_static(int x, int y, int w, int h, uint16_t color)
{
    int right = cn_min(x + w, CN_SCREEN_W);
    int bottom = cn_min(y + h, CN_SCREEN_H);
    for (int py = cn_max(y, 0); py < bottom; ++py) {
        for (int px = cn_max(x, 0); px < right; ++px)
            g_static[py * CN_SCREEN_W + px] = color;
    }
}

static void blit_static(const uint16_t *pixels, int w, int h, int x, int y)
{
    int left = cn_max(x, 0);
    int right = cn_min(x + w, CN_SCREEN_W);
    int bottom = cn_min(y + h, CN_SCREEN_H);
    if (left >= right)
        return;

    for (int py = cn_max(y, 0); py < bottom; ++py) {
        const uint16_t *src = pixels + (py - y) * w + (left - x);
        uint16_t *dst = g_static + py * CN_SCREEN_W + left;
        for (int px = left; px < right; ++px, ++src, ++dst) {
            if (*src != CN_TRANSPARENT)
                *dst = *src;
        }
    }
}

static void cache_tile(int id, int x, int y, uint16_t fallback)
{
    int w, h;
    const uint16_t *pixels = cn_art_tile(id, &w, &h);
    if (pixels)
        blit_static(pixels, w, h, x, y);
    else if (fallback != CN_TRANSPARENT)
        fill_static(x, y, CN_TILE, CN_TILE, fallback);
}

static void cache_room_tile(int col, int row, int tile_offset)
{
    int var = cn_room_var[row][col];
    int id;
    uint16_t fallback;

    switch (cn_room[row][col]) {
    case CN_T_WALL: {
        int south = row + 1 < CN_ROOM_ROWS ? cn_room[row + 1][col] : CN_T_VOID;
        bool face = south == CN_T_FLOOR || south == CN_T_PILLAR || south == CN_T_HAZARD;
        id = (face ? CN_TILE_D1_WALL_FACE0 : CN_TILE_D1_WALL_TOP0) + var;
        fallback = face ? CN_C_SLATE : CN_C_VIOLET;
        break;
    }
    case CN_T_PILLAR:
        id = CN_TILE_D1_PILLAR;
        fallback = CN_C_STEEL;
        break;
    case CN_T_HAZARD:
        id = CN_TILE_D1_HAZARD;
        fallback = CN_C_RED;
        break;
    case CN_T_FLOOR:
        id = CN_TILE_D1_FLOOR0 + var;
        fallback = CN_C_DEEP;
        break;
    default:
        return;
    }

    cache_tile(id + tile_offset, col * CN_TILE, row * CN_TILE, fallback);
}

static bool animated_prop(int id)
{
    switch (id) {
    case CN_PROP_RIFT0:
    case CN_PROP_RIFT1:
    case CN_PROP_EXIT:
    case CN_PROP_CHEST_CLOSED:
    case CN_PROP_CHEST_OPEN:
    case CN_PROP_DOOR_CLOSED:
    case CN_PROP_DOOR_OPEN:
    case CN_PROP_DOOR_BOSS:
        return true;
    default:
        return false;
    }
}

static void cache_static_props(void)
{
    int order[CN_MAX_PROPS];
    int count = 0;
    for (int i = 0; i < cn_prop_count; ++i) {
        if (animated_prop(cn_props[i].id))
            continue;
        int j = count;
        while (j > 0 && cn_props[order[j - 1]].y > cn_props[i].y) {
            order[j] = order[j - 1];
            --j;
        }
        order[j] = i;
        ++count;
    }

    for (int i = 0; i < count; ++i) {
        const CnProp *prop = &cn_props[order[i]];
        int w, h;
        const uint16_t *pixels = cn_art_prop(prop->id, &w, &h);
        if (pixels)
            blit_static(pixels, w, h, prop->x - w / 2, prop->y - h);
        else
            fill_static(prop->x - 10, prop->y - 20, 20, 20, CN_C_VIOLET);
    }
}

static void cache_static_fog(bool bright_changed)
{
    int amount = 0;
    if (cn_room_tileset >= 1 && cn_room_tileset <= CN_DISTRICT_COUNT &&
        cn_districts[cn_room_tileset - 1].fog > 0)
        amount = CN_RUN_FOG_AMOUNT;
    if (amount && (bright_changed || g_static_dim_amount != amount))
        cn_gfx_dim_copy_pixels(g_static_dim, g_static, CN_SCREEN_W * CN_SCREEN_H, amount);
    g_static_dim_amount = (uint8_t)amount;
}

void cn_world_render_static(void)
{
    /* Tile IDs start with district 1, while cn_room_tileset is one-based. */
    int tile_offset = (cn_room_tileset - 1) * CN_TILE_COUNT_PER_SET;
    memset(g_static, 0, sizeof(g_static));
    for (int row = 0; row < CN_ROOM_ROWS; ++row) {
        for (int col = 0; col < CN_ROOM_COLS; ++col)
            cache_room_tile(col, row, tile_offset);
    }
    for (int row = 0; row < CN_ROOM_ROWS; ++row) {
        for (int col = 0; col < CN_ROOM_COLS; ++col) {
            int deco = cn_room_deco[row][col];
            if (cn_room[row][col] == CN_T_FLOOR && deco)
                cache_tile(tile_offset + CN_TILE_D1_DECO0 + deco - 1,
                           col * CN_TILE, row * CN_TILE, CN_TRANSPARENT);
        }
    }
    cache_static_props();
    g_static_valid = true;
    cache_static_fog(true);
}

void cn_world_draw(uint32_t now_ms)
{
    if (!cn_fb || cn_fb_w <= 0 || cn_fb_h <= 0)
        return;

    int w = cn_min(cn_fb_w, CN_SCREEN_W);
    int h = cn_min(cn_fb_h, CN_SCREEN_H);
    /* One sweep: copy the appropriate precomputed source for each fog band. */
#if CN_PROFILE_PIXELS
    CnPixelBucket previous = CN_PROFILE_BUCKET(STATIC);
#endif
    cn_gfx_copy_fog_cached(cn_fb, cn_fb_pitch, g_static, g_static_dim, g_static_dim_amount, w, h);

    CN_PROFILE_BUCKET(FLOOR_SCAN);
    bool pulse = (now_ms / 200u) % 2u != 0;
    if (pulse) {
        for (int row = 1; row <= LAST_FLOOR_ROW; ++row) {
            for (int col = 1; col <= LAST_FLOOR_COL; ++col) {
                if (cn_room[row][col] == CN_T_HAZARD) {
                    CN_PROFILE_BUCKET(HAZARDS);
                    cn_gfx_add_rect(col * CN_TILE, row * CN_TILE, CN_TILE, CN_TILE,
                                    CN_RGB(48, 8, 8));
                    CN_PROFILE_BUCKET(FLOOR_SCAN);
#if CN_PROFILE_PIXELS == 1
                } else {
                    cn_profile_no_store(1);
#endif
                }
            }
        }
    }

    CN_PROFILE_BUCKET(OTHER);
    for (int i = 0; i < cn_prop_count; ++i) {
        const CnProp *prop = &cn_props[i];
        int id = prop->id;
        if (id == CN_PROP_RIFT0 || id == CN_PROP_RIFT1)
            id = pulse ? CN_PROP_RIFT1 : CN_PROP_RIFT0;
        if (animated_prop(id))
            cn_art_draw_prop(id, prop->x, prop->y, 0);
    }
#if CN_PROFILE_PIXELS
    cn_profile_bucket(previous);
#endif
}

void cn_world_refresh(void)
{
    /* Animated-only changes (e.g. an opened chest) do not affect the backdrop. */
    if (!g_static_valid)
        cn_world_render_static();
    else
        cache_static_fog(false);
}

static bool solid_tile(int tile)
{
    return tile == CN_T_WALL || tile == CN_T_PILLAR || tile == CN_T_VOID;
}

static bool circle_hits_box(int x, int y, int r, int left, int top, int right, int bottom)
{
    int dx = cn_abs(x - cn_clamp(x, left, right));
    int dy = cn_abs(y - cn_clamp(y, top, bottom));
    return dx <= r && dy <= r && dx * dx + dy * dy <= r * r;
}

static bool solid_prop_at(int x, int y, int r)
{
    for (int i = 0; i < cn_prop_count; ++i) {
        const CnProp *prop = &cn_props[i];
        if (prop->solid &&
            circle_hits_box(x, y, r, prop->x - 10, prop->y - 16, prop->x + 10, prop->y))
            return true;
    }
    return false;
}

bool cn_world_solid(int px, int py)
{
    if (px < 0 || px >= CN_SCREEN_W || py < 0 || py >= CN_SCREEN_H)
        return true;
    return solid_tile(cn_room[py / CN_TILE][px / CN_TILE]) || solid_prop_at(px, py, 0);
}

bool cn_world_blocked(int x, int y, int r)
{
    if (r < 0 || x < r || x >= CN_SCREEN_W - r || y < r || y >= CN_SCREEN_H - r)
        return true;

    int first_col = (x - r) / CN_TILE;
    int last_col = (x + r) / CN_TILE;
    int first_row = (y - r) / CN_TILE;
    int last_row = (y + r) / CN_TILE;
    for (int row = first_row; row <= last_row; ++row) {
        for (int col = first_col; col <= last_col; ++col) {
            int left = col * CN_TILE;
            int top = row * CN_TILE;
            if (solid_tile(cn_room[row][col]) &&
                circle_hits_box(x, y, r, left, top, left + CN_TILE - 1, top + CN_TILE - 1))
                return true;
        }
    }
    return solid_prop_at(x, y, r);
}

void cn_world_move(int *x, int *y, int r, int dx, int dy)
{
    enum { MAX_STEP = 6 };
    int steps_x = cn_abs(dx / MAX_STEP) + (dx % MAX_STEP != 0);
    int steps_y = cn_abs(dy / MAX_STEP) + (dy % MAX_STEP != 0);
    int px = cn_clamp(*x, CN_PLAY_MIN_X, CN_PLAY_MAX_X);
    int py = cn_clamp(*y, CN_PLAY_MIN_Y, CN_PLAY_MAX_Y);

    for (int steps = cn_max(steps_x, steps_y); steps > 0; --steps) {
        int sx = dx / steps;
        int sy = dy / steps;
        dx -= sx;
        dy -= sy;

        int nx = cn_clamp(px + sx, CN_PLAY_MIN_X, CN_PLAY_MAX_X);
        if (nx != px && !cn_world_blocked(nx, py, r))
            px = nx;
        int ny = cn_clamp(py + sy, CN_PLAY_MIN_Y, CN_PLAY_MAX_Y);
        if (ny != py && !cn_world_blocked(px, ny, r))
            py = ny;
    }

    *x = px;
    *y = py;
}

static bool too_close(int x, int y, int cx, int cy, int distance)
{
    int dx = x - cx;
    int dy = y - cy;
    return cn_abs(dx) < distance && cn_abs(dy) < distance &&
           dx * dx + dy * dy < distance * distance;
}

bool cn_world_free_spot(CnRng *rng, int r, int *x, int *y)
{
    for (int i = 0; i < 80; ++i) {
        int col = cn_rng_range(rng, 1, LAST_FLOOR_COL);
        int row = cn_rng_range(rng, 1, LAST_FLOOR_ROW);
        if (cn_room[row][col] != CN_T_FLOOR)
            continue;
        int px = col * CN_TILE + CN_TILE / 2;
        int py = row * CN_TILE + CN_TILE / 2;
        if (too_close(px, py, CN_PLAY_CX, CN_PLAY_CY, 40) ||
            (cn_player.hp > 0 && too_close(px, py, cn_player.x, cn_player.y, 60)) ||
            cn_world_blocked(px, py, r))
            continue;
        *x = px;
        *y = py;
        return true;
    }
    return false;
}

int cn_world_add_prop(int id, int x, int y, bool solid)
{
    if (cn_prop_count >= CN_MAX_PROPS)
        return -1;
    int index = cn_prop_count++;
    cn_props[index] = (CnProp){.id = id, .solid = solid, .x = x, .y = y};
    if (!animated_prop(cn_props[index].id))
        g_static_valid = false;
    return index;
}

void cn_world_clear_props(void)
{
    for (int i = 0; g_static_valid && i < cn_prop_count; ++i) {
        if (!animated_prop(cn_props[i].id))
            g_static_valid = false;
    }
    cn_prop_count = 0;
}

int cn_world_find_prop(int id)
{
    for (int i = 0; i < cn_prop_count; ++i) {
        if (cn_props[i].id == id)
            return i;
    }
    return -1;
}

void cn_world_set_prop(int index, int id)
{
    if (index < 0 || index >= cn_prop_count || cn_props[index].id == (uint8_t)id)
        return;
    if (!animated_prop(cn_props[index].id) || !animated_prop((uint8_t)id))
        g_static_valid = false;
    cn_props[index].id = (uint8_t)id;
}
