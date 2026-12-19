#include "art.h"

#include "game.h"
#include "gfx.h"
#include "illus.h"
#include "platform.h"

static CnPack g_packs[CN_ART_PACK_COUNT];
static bool g_open[CN_ART_PACK_COUNT];

static const char *const k_pack_files[CN_ART_PACK_COUNT] = {
    "packs/sprites.pak",
    "packs/icons.pak",
    "packs/tiles.pak",
    "packs/props.pak",
};

bool cn_art_init(void)
{
    bool all = true;
    for (int i = 0; i < CN_ART_PACK_COUNT; ++i) {
        g_open[i] = cn_pack_open(&g_packs[i], k_pack_files[i]);
        if (!g_open[i]) {
            cn_pl_log("art: pack %s missing", k_pack_files[i]);
            all = false;
            continue;
        }
    }
    cn_pl_log("art: pool %u/%u bytes", cn_assets_used(), cn_assets_capacity());
    return all;
}

bool cn_art_has(int pack)
{
    return pack >= 0 && pack < CN_ART_PACK_COUNT && g_open[pack];
}

static const uint16_t *cached(int pack, int id, int *w, int *h)
{
    if (!cn_art_has(pack))
        return NULL;
    return cn_pack_image(&g_packs[pack], id, w, h);
}

const uint16_t *cn_art_sprite(int id, int *w, int *h)
{
    return cached(CN_ART_PACK_SPRITES, id, w, h);
}

const uint16_t *cn_art_icon(int id, int *w, int *h)
{
    return cached(CN_ART_PACK_ICONS, id, w, h);
}

const uint16_t *cn_art_tile(int id, int *w, int *h)
{
    return cached(CN_ART_PACK_TILES, id, w, h);
}

const uint16_t *cn_art_prop(int id, int *w, int *h)
{
    return cached(CN_ART_PACK_PROPS, id, w, h);
}

const uint16_t *cn_art_bg(int id, int *w, int *h)
{
    return cn_illus_bg(id, w, h);
}

const uint16_t *cn_art_bg_dim(int id, int amount, int *w, int *h)
{
    return cn_illus_bg_dim(id, amount, w, h);
}

const uint16_t *cn_art_portrait(int id, int *w, int *h)
{
    return cn_illus_portrait(id, w, h);
}

const uint16_t *cn_art_cg(int id, int *w, int *h)
{
    return cn_illus_cg(id, w, h);
}

void cn_art_draw_sprite(int id, int cx, int bottom_y, bool flip, uint16_t tint)
{
    int w = 0, h = 0;
    const uint16_t *px = cn_art_sprite(id, &w, &h);
    if (!px) {
        /* placeholder: a dark box with a lighter core */
        cn_gfx_rect(cx - 10, bottom_y - 20, 20, 20, CN_C_INK);
        cn_gfx_rect(cx - 8, bottom_y - 18, 16, 16, tint ? tint : CN_C_SLATE);
        return;
    }
    int dx = cx - w / 2;
    int dy = bottom_y - h;
    if (tint) {
        if (flip)
            cn_gfx_blit_flip_tint(px, w, h, dx, dy, tint);
        else
            cn_gfx_blit_tint(px, w, h, dx, dy, tint);
    } else {
        if (flip)
            cn_gfx_blit_flip(px, w, h, dx, dy);
        else
            cn_gfx_blit(px, w, h, dx, dy);
    }
}

void cn_art_draw_icon(int id, int x, int y, int scale)
{
    int w = 0, h = 0;
    const uint16_t *px = cn_art_icon(id, &w, &h);
    if (!px) {
        cn_gfx_rect(x, y, 8 * scale, 8 * scale, CN_C_SLATE);
        return;
    }
    if (scale <= 1)
        cn_gfx_blit(px, w, h, x, y);
    else
        cn_gfx_blit_scaled(px, w, h, x, y, scale);
}

void cn_art_draw_icon_centered(int id, int cx, int cy, int scale)
{
    int w = 0, h = 0;
    const uint16_t *px = cn_art_icon(id, &w, &h);
    if (!px) {
        cn_gfx_rect(cx - 4 * scale, cy - 4 * scale, 8 * scale, 8 * scale, CN_C_SLATE);
        return;
    }
    if (scale <= 1)
        cn_gfx_blit(px, w, h, cx - w / 2, cy - h / 2);
    else
        cn_gfx_blit_scaled(px, w, h, cx - w * scale / 2, cy - h * scale / 2, scale);
}

void cn_art_draw_prop(int id, int cx, int bottom_y, uint16_t tint)
{
    int w = 0, h = 0;
    const uint16_t *px = cn_art_prop(id, &w, &h);
    if (!px) {
        cn_gfx_rect(cx - 10, bottom_y - 20, 20, 20, tint ? tint : CN_C_VIOLET);
        return;
    }
    if (tint)
        cn_gfx_blit_tint(px, w, h, cx - w / 2, bottom_y - h, tint);
    else
        cn_gfx_blit(px, w, h, cx - w / 2, bottom_y - h);
}

void cn_art_draw_tile(int id, int x, int y)
{
    int w = 0, h = 0;
    const uint16_t *px = cn_art_tile(id, &w, &h);
    if (!px) {
        cn_gfx_rect(x, y, CN_TILE, CN_TILE, CN_C_DEEP);
        cn_gfx_frame(x, y, CN_TILE, CN_TILE, CN_C_VIOLET);
        return;
    }
    cn_gfx_blit(px, w, h, x, y);
}

void cn_art_draw_image(const uint16_t *pixels, int w, int h, int x, int y)
{
    if (!pixels || w <= 0 || h <= 0)
        return;
    cn_gfx_blit(pixels, w, h, x, y);
}
