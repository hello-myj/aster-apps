/* ChromaNightwalk - art access.
 *
 * Exposes packed art and illustrations by the generated id enums
 * (CnSpriteId, CnIconId, CnTileId, CnPropId, CnBgId, CnPortraitId, CnCgId).
 * Every accessor tolerates a missing pack or image and returns NULL, so the
 * game still runs (with primitive fallbacks) before the art is built.
 */
#ifndef CN_ART_H
#define CN_ART_H

#include <stdbool.h>
#include <stdint.h>

#include "assets.h"
#include "data/data_gen.h"

/* Opens the small packs. False if any pack fails to load. */
bool cn_art_init(void);
bool cn_art_has(int pack); /* CN_ART_PACK_* */

enum {
    CN_ART_PACK_SPRITES = 0,
    CN_ART_PACK_ICONS,
    CN_ART_PACK_TILES,
    CN_ART_PACK_PROPS,
    CN_ART_PACK_COUNT,
};

/* Draw or copy packed pixels before requesting another packed image. */
const uint16_t *cn_art_sprite(int id, int *w, int *h);
const uint16_t *cn_art_icon(int id, int *w, int *h);
const uint16_t *cn_art_tile(int id, int *w, int *h);
const uint16_t *cn_art_prop(int id, int *w, int *h);

/* Background and CG pixels are valid until the next cn_art_bg or cn_art_cg
 * call. Portrait pixels are valid until the next cn_art_portrait call (LRU
 * cache). Draw or copy the pixels immediately. */
const uint16_t *cn_art_bg(int id, int *w, int *h);
/* Backdrop already darkened by `amount` (0..31); see cn_illus_bg_dim. */
const uint16_t *cn_art_bg_dim(int id, int amount, int *w, int *h);
const uint16_t *cn_art_portrait(int id, int *w, int *h);
const uint16_t *cn_art_cg(int id, int *w, int *h);

/* Drawing helpers. `tint` != 0 draws a flat silhouette in that colour. */
void cn_art_draw_sprite(int id, int cx, int bottom_y, bool flip, uint16_t tint);
void cn_art_draw_icon(int id, int x, int y, int scale);
void cn_art_draw_icon_centered(int id, int cx, int cy, int scale);
void cn_art_draw_prop(int id, int cx, int bottom_y, uint16_t tint);
void cn_art_draw_tile(int id, int x, int y);
void cn_art_draw_image(const uint16_t *pixels, int w, int h, int x, int y);

#endif
