/* ChromaNightwalk - asset packs (CNPK).
 *
 * A pack keeps only its index in memory; payloads are streamed from the
 * package on cache misses. Sprites, icons, tiles and props share the decoded
 * image cache in the asset pool.
 */
#ifndef CN_ASSETS_H
#define CN_ASSETS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t id;
    uint16_t width;
    uint16_t height;
    uint16_t flags;
    uint32_t offset;
    uint32_t size;
} CnPackEntry;

#define CN_PACK_FLAG_RLE 1u

typedef struct CnPackImage CnPackImage;

typedef struct {
    const char *relative;      /* path inside the package */
    uint32_t file_size;
    uint32_t data_offset;
    uint16_t count;
    const CnPackEntry *index;
    CnPackImage *images;
} CnPack;

/* Bump allocator over the static asset pool; memory lives for the whole run. */
void *cn_assets_alloc(uint32_t bytes);
uint32_t cn_assets_used(void);
uint32_t cn_assets_capacity(void);

/* Read the pack header and index. Cheap; payloads stay on disk. */
bool cn_pack_open(CnPack *pack, const char *relative);

/* Draw or copy the pixels before requesting another packed image. */
const uint16_t *cn_pack_image(CnPack *pack, int id, int *width, int *height);

#ifdef CN_VERIFY_AUTOPLAY
uint32_t cn_assets_decode_count(void);
#endif

#endif
