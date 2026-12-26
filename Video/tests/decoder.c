/* SPDX-License-Identifier: GPL-3.0-or-later
 * Standalone decoder probe. The only source is an in-memory byte string. */
#include "aster_video.h"
#include <aster_libc.h>

static uint8_t bytes[140000];
static uint32_t left, at, part;
static int fault;

static int32_t read_chunk(void *ctx, void *dst, uint32_t cap)
{
    if (fault == 1) return ASTER_EIO;
    if (fault == 2) return cap + 1;
    if (part < cap) cap = part;
    if (left < cap) cap = left;
    memcpy(dst, (uint8_t *)ctx + at, cap);
    left -= cap;
    at += cap;
    return cap;
}

uint8_t *test_buffer(void) { return bytes; }

/* Return the number of frames or the decoder error. Verify the public
 * lifetime contract, bounded callback work, and constant pool use across
 * multiple keyframes without relying on any simulator implementation. */
int test_decode(uint32_t size, uint32_t chunk, int failure)
{
    if (!chunk || size > sizeof(bytes)) return ASTER_EINVAL;
    left = size;
    at = 0;
    part = chunk;
    fault = failure;
    aster_video_frame_t f;
    if (aster_h264_pool_used() || aster_h264_next(&f) != ASTER_ESTATE ||
        aster_h264_open(NULL, NULL, 15) != ASTER_EINVAL ||
        aster_h264_open(read_chunk, bytes, 0) != ASTER_EINVAL ||
        aster_h264_open(read_chunk, bytes, 15) ||
        aster_h264_open(read_chunk, bytes, 15) != ASTER_EBUSY) return -100;
    uint32_t count = 0, pts = 0, peak = 0;
    for (int i = 0; i < 10000; i++) {
        uint32_t before = at;
        int rc = aster_h264_next(&f);
        if (at - before > chunk * 32 || aster_h264_pool_used() > ASTER_H264_POOL_BYTES)
            return -101;
        if (rc == ASTER_VIDEO_WAIT) continue;
        if (rc == ASTER_VIDEO_FRAME) {
            if (!f.pixels || f.index != count++ || f.pts_ms != pts ||
                !f.duration_ms || f.width > ASTER_H264_MAX_WIDTH ||
                f.height > ASTER_H264_MAX_HEIGHT) return -102;
            pts += f.duration_ms;
            if (!peak) peak = aster_h264_pool_used();
            if (peak != aster_h264_pool_used()) return -103;
            continue;
        }
        if (aster_h264_next(&f) != rc) return -104;
        aster_h264_close();
        aster_h264_close();
        if (aster_h264_pool_used()) return -105;
        return rc < 0 ? rc : (int)count;
    }
    return -106;
}
