/* ChromaNightwalk - device verification: paced framebuffer snapshots.
 *
 * The board's firmware has no working `aster ui screenshot`, so the verify
 * build streams one frozen frame out through the log channel instead. The
 * scene is frozen while a snapshot streams, so every redraw produces the same
 * pixels and no scratch buffer is needed. Host side: tools/device_frame.py. */
#ifndef CN_VERIFY_DUMP_H
#define CN_VERIFY_DUMP_H

#include <stdbool.h>
#include <stdint.h>

#ifdef CN_VERIFY_CAPTURE
#include "scenes.h"

void cn_verify_capture_reset(void);
/* After draw, before present; scene_frame is one-based within this visit. */
void cn_verify_capture_step(CnScene scene, uint32_t scene_frame);
#elif defined(CN_VERIFY_AUTOPLAY)

/* True while a snapshot is streaming; the shell then holds the scene still. */
bool cn_verify_dump_active(void);
void cn_verify_dump_reset(void);
/* Call once per frame right after the scene drew, with the real clock. */
void cn_verify_dump_step(uint32_t now_ms);

#endif

#endif
