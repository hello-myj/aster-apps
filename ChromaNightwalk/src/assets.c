#include "assets.h"

#include <string.h>

#include "platform.h"

#ifndef CN_ASSET_POOL_BYTES
#define CN_ASSET_POOL_BYTES (240u * 1024u)
#endif

struct CnPackImage {
    uint64_t last_use;
    CnPackImage *next;
    uint8_t *pixels;
    uint32_t bytes;
    bool failed;
};

/* The font and pack indexes grow from the front. Cached pixels grow from
 * the end, with the linked list in increasing address order. */
static uint8_t g_pool[CN_ASSET_POOL_BYTES] __attribute__((aligned(8)));
static uint32_t g_pool_used;
static uint32_t g_image_bytes;
static CnPackImage *g_images;
static uint64_t g_image_clock;

void *cn_assets_alloc(uint32_t bytes)
{
    uint32_t available = CN_ASSET_POOL_BYTES - cn_assets_used();
    if (bytes > available)
        return NULL;
    uint32_t aligned = (bytes + 7u) & ~7u;
    if (aligned > available)
        return NULL;
    void *p = g_pool + g_pool_used;
    g_pool_used += aligned;
    return p;
}

uint32_t cn_assets_used(void)
{
    return g_pool_used + g_image_bytes;
}

uint32_t cn_assets_capacity(void)
{
    return CN_ASSET_POOL_BYTES;
}

static uint16_t read_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t read_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

bool cn_pack_open(CnPack *pack, const char *relative)
{
    if (!pack || !relative)
        return false;
    memset(pack, 0, sizeof(*pack));
    pack->relative = relative;

    uint8_t header[16];
    if (cn_pl_asset_read(relative, 0, header, sizeof(header)) != (int32_t)sizeof(header))
        return false;
    if (memcmp(header, "CNPK", 4) != 0 || read_u16(header + 4) != 1)
        return false;
    uint16_t count = read_u16(header + 6);
    uint32_t index_offset = read_u32(header + 8);
    uint32_t data_offset = read_u32(header + 12);

    int32_t file_size = cn_pl_asset_size(relative);
    if (file_size < 0 || count == 0)
        return false;
    if ((uint64_t)index_offset + (uint64_t)count * 16u > (uint64_t)file_size ||
        data_offset > (uint32_t)file_size)
        return false;

    uint32_t mark = g_pool_used;
    uint32_t index_bytes = (uint32_t)count * 16u;
    uint32_t image_bytes = (uint32_t)count * sizeof(CnPackImage);
    uint8_t *index = cn_assets_alloc(index_bytes);
    CnPackImage *images = cn_assets_alloc(image_bytes);
    if (!index || !images ||
        cn_pl_asset_read(relative, index_offset, index, index_bytes) != (int32_t)index_bytes) {
        g_pool_used = mark;
        return false;
    }

    memset(images, 0, image_bytes);
    pack->images = images;
    pack->index = (const CnPackEntry *)(const void *)index;
    pack->count = count;
    pack->file_size = (uint32_t)file_size;
    pack->data_offset = data_offset;
    return true;
}

static const CnPackEntry *pack_entry(const CnPack *pack, int id)
{
    if (!pack || !pack->index || id < 0 || id >= (int)pack->count)
        return NULL;
    const CnPackEntry *e = &pack->index[id];
    if (e->id != (uint16_t)id)
        return NULL;
    return e;
}

static void evict_oldest(void)
{
    CnPackImage **oldest = &g_images;
    for (CnPackImage **link = &g_images; *link; link = &(*link)->next) {
        if ((*link)->last_use < (*oldest)->last_use)
            oldest = link;
    }

    CnPackImage *entry = *oldest;
    uint8_t *first = g_images->pixels;
    memmove(first + entry->bytes, first, (size_t)(entry->pixels - first));
    for (CnPackImage *image = g_images; image != entry; image = image->next)
        image->pixels += entry->bytes;
    *oldest = entry->next;
    g_image_bytes -= entry->bytes;
    entry->pixels = NULL;
}

#ifdef CN_VERIFY_AUTOPLAY
static uint32_t g_decode_count;

uint32_t cn_assets_decode_count(void)
{
    return g_decode_count;
}
#endif

static bool pack_decode(const CnPack *pack, const CnPackEntry *e, uint16_t *dst,
                        uint8_t *scratch)
{
    uint32_t pixels = (uint32_t)e->width * e->height;
    uint64_t start = (uint64_t)pack->data_offset + e->offset;
    if (start + e->size > pack->file_size)
        return false;

    if (!(e->flags & CN_PACK_FLAG_RLE)) {
        uint32_t bytes = pixels * 2u;
        if (e->size < bytes ||
            cn_pl_asset_read(pack->relative, (size_t)start, dst, bytes) != (int32_t)bytes)
            return false;
        const uint8_t *src = (const uint8_t *)dst;
        for (uint32_t i = 0; i < pixels; ++i)
            dst[i] = read_u16(src + i * 2u);
        return true;
    }

    /* Stage the compressed payload in the free space before the pixel cache. */
    if (cn_pl_asset_read(pack->relative, (size_t)start, scratch, e->size) != (int32_t)e->size)
        return false;
    uint32_t written = 0;
    uint32_t pos = 0;
    while (e->size - pos >= 4 && written < pixels) {
        uint16_t n = read_u16(scratch + pos);
        uint16_t value = read_u16(scratch + pos + 2u);
        pos += 4;
        if (n == 0) {
            uint16_t count = value;
            if (count > pixels - written || count * 2u > e->size - pos)
                return false;
            for (uint32_t i = 0; i < count; ++i)
                dst[written++] = read_u16(scratch + pos + i * 2u);
            pos += count * 2u;
        } else {
            if (n > pixels - written)
                return false;
            for (uint32_t i = 0; i < n; ++i)
                dst[written++] = value;
        }
    }
    return written == pixels && pos == e->size;
}

const uint16_t *cn_pack_image(CnPack *pack, int id, int *width, int *height)
{
    const CnPackEntry *e = pack_entry(pack, id);
    if (!e || !pack->images)
        return NULL;
    CnPackImage *image = &pack->images[id];
    if (image->failed)
        return NULL;
    if (!image->pixels) {
        uint32_t pixels = (uint32_t)e->width * e->height;
        uint32_t available = CN_ASSET_POOL_BYTES - g_pool_used;
        uint32_t staging = e->flags & CN_PACK_FLAG_RLE ? e->size : 0;
        if (!pixels || pixels > available / 2u || staging > available - pixels * 2u)
            return NULL;
        uint32_t bytes = pixels * 2u;
        while (bytes + staging > available - g_image_bytes)
            evict_oldest();

        uint8_t *buffer = g_pool + CN_ASSET_POOL_BYTES - g_image_bytes - bytes;
#ifdef CN_VERIFY_AUTOPLAY
        ++g_decode_count;
#endif
        if (!pack_decode(pack, e, (uint16_t *)(void *)buffer, buffer - staging)) {
            image->failed = true;
            cn_pl_log("art: failed to decode %s image %d", pack->relative, id);
            return NULL;
        }
        image->bytes = bytes;
        image->pixels = buffer;
        image->next = g_images;
        g_images = image;
        g_image_bytes += bytes;
    }
    image->last_use = ++g_image_clock;
    if (width)
        *width = e->width;
    if (height)
        *height = e->height;
    return (const uint16_t *)(const void *)image->pixels;
}
