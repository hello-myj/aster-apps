#include "illus.h"

#include "data/data_gen.h"
#include "gfx.h"
#include "platform.h"

static const char *const k_bg[] = {
    [CN_BG_TITLE] = "illus/title.png",
    [CN_BG_HUB] = "illus/bg_hub.png",
    [CN_BG_DISTRICT1] = "illus/bg_district1.png",
    [CN_BG_DISTRICT2] = "illus/bg_district2.png",
    [CN_BG_DISTRICT3] = "illus/bg_district3.png",
    [CN_BG_DISTRICT4] = "illus/bg_district4.png",
    [CN_BG_DISTRICT5] = "illus/bg_district5.png",
    [CN_BG_BOSS] = "illus/bg_boss.png",
    [CN_BG_ENDING] = "illus/bg_ending.png",
};

static const char *const k_portrait[] = {
    [CN_PORTRAIT_REI] = "illus/portrait_rei.png",
    [CN_PORTRAIT_RYO] = "illus/portrait_ryo.png",
    [CN_PORTRAIT_HINA] = "illus/portrait_hina.png",
    [CN_PORTRAIT_SAKU] = "illus/portrait_saku.png",
    [CN_PORTRAIT_SUI] = "illus/portrait_sui.png",
    [CN_PORTRAIT_SHION] = "illus/portrait_shion.png",
};

static const char *const k_cg[] = {
    [CN_CG_01] = "illus/cg_01.png",
    [CN_CG_02] = "illus/cg_02.png",
    [CN_CG_03] = "illus/cg_03.png",
    [CN_CG_04] = "illus/cg_04.png",
    [CN_CG_05] = "illus/cg_05.png",
    [CN_CG_06] = "illus/cg_06.png",
    [CN_CG_07] = "illus/cg_07.png",
    [CN_CG_08] = "illus/cg_08.png",
    [CN_CG_09] = "illus/cg_09.png",
    [CN_CG_10] = "illus/cg_10.png",
    [CN_CG_11] = "illus/cg_11.png",
    [CN_CG_12] = "illus/cg_12.png",
};

_Static_assert(sizeof(k_bg) / sizeof(k_bg[0]) == CnBgId_COUNT, "background names");
_Static_assert(sizeof(k_portrait) / sizeof(k_portrait[0]) == CnPortraitId_COUNT, "portrait names");
_Static_assert(sizeof(k_cg) / sizeof(k_cg[0]) == CnCgId_COUNT, "CG names");
_Static_assert(CN_ILLUS_PORTRAIT_SLOTS > 0, "at least one portrait slot is required");

typedef struct {
    const char *path;
    uint64_t last_use;
} PortraitSlot;

static uint16_t g_screen[CN_SCREEN_W * CN_SCREEN_H];
static uint16_t g_portraits[CN_ILLUS_PORTRAIT_SLOTS][CN_ILLUS_PORTRAIT_W * CN_ILLUS_PORTRAIT_H];
static const char *g_screen_path;
static int g_screen_dim;
static PortraitSlot g_portrait_slots[CN_ILLUS_PORTRAIT_SLOTS];
static uint64_t g_portrait_clock;
static bool g_bg_failed[CnBgId_COUNT];
static bool g_portrait_failed[CnPortraitId_COUNT];
static bool g_cg_failed[CnCgId_COUNT];

#ifdef CN_VERIFY_AUTOPLAY
static uint32_t g_decode_count;

uint32_t cn_illus_decode_count(void)
{
    return g_decode_count;
}
#endif

static bool decode(const char *path, uint16_t *pixels, int width, int height, bool *failed)
{
    int out_w = 0, out_h = 0;
#ifdef CN_VERIFY_AUTOPLAY
    ++g_decode_count;
#endif
    if (cn_pl_image_decode(path, pixels, width, height, &out_w, &out_h) &&
        out_w == width && out_h == height)
        return true;
    *failed = true;
    cn_pl_log("illus: failed to decode %s at %dx%d", path, width, height);
    return false;
}

static const uint16_t *screen_image(const char *path, bool *failed, int height, int dim,
                                    int *w, int *h)
{
    if (*failed)
        return NULL;
    if (g_screen_path != path || g_screen_dim != dim) {
        g_screen_path = NULL;
        g_screen_dim = 0;
        if (!decode(path, g_screen, CN_SCREEN_W, height, failed))
            return NULL;
        /* Darken once, here. Every frame afterwards copies the cached pixels
         * instead of scaling them, which is what the device's PSRAM bandwidth
         * actually allows. Changing `dim` costs one more decode. */
        cn_gfx_dim_pixels(g_screen, (size_t)CN_SCREEN_W * (size_t)height, dim);
        g_screen_path = path;
        g_screen_dim = dim;
    }
    if (w)
        *w = CN_SCREEN_W;
    if (h)
        *h = height;
    return g_screen;
}

const uint16_t *cn_illus_bg(int id, int *w, int *h)
{
    if (id < 0 || id >= CnBgId_COUNT)
        return NULL;
    return screen_image(k_bg[id], &g_bg_failed[id], CN_SCREEN_H, 0, w, h);
}

const uint16_t *cn_illus_bg_dim(int id, int amount, int *w, int *h)
{
    if (id < 0 || id >= CnBgId_COUNT)
        return NULL;
    return screen_image(k_bg[id], &g_bg_failed[id], CN_SCREEN_H, amount, w, h);
}

const uint16_t *cn_illus_portrait(int id, int *w, int *h)
{
    if (id < 0 || id >= CnPortraitId_COUNT || g_portrait_failed[id])
        return NULL;

    const char *path = k_portrait[id];
    int slot = 0;
    for (int i = 0; i < CN_ILLUS_PORTRAIT_SLOTS; ++i) {
        if (g_portrait_slots[i].path == path) {
            slot = i;
            break;
        }
        if (g_portrait_slots[i].last_use < g_portrait_slots[slot].last_use)
            slot = i;
    }
    PortraitSlot *chosen = &g_portrait_slots[slot];
    if (chosen->path != path) {
        *chosen = (PortraitSlot){0};
        if (!decode(path, g_portraits[slot], CN_ILLUS_PORTRAIT_W, CN_ILLUS_PORTRAIT_H,
                    &g_portrait_failed[id]))
            return NULL;
        chosen->path = path;
    }
    chosen->last_use = ++g_portrait_clock;
    if (w)
        *w = CN_ILLUS_PORTRAIT_W;
    if (h)
        *h = CN_ILLUS_PORTRAIT_H;
    return g_portraits[slot];
}

const uint16_t *cn_illus_cg(int id, int *w, int *h)
{
    if (id < 0 || id >= CnCgId_COUNT)
        return NULL;
    return screen_image(k_cg[id], &g_cg_failed[id], CN_ILLUS_CG_H, 0, w, h);
}
