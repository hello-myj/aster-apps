/* ChromaNightwalk - platform abstraction.
 *
 * The game core only talks to this header. Two backends implement it:
 *   src/platform_aster.c  - Aster SDK (device, RISC-V AOT)
 *   host/host_main.c      - desktop host build (framebuffer + replay + snapshots)
 */
#ifndef CN_PLATFORM_H
#define CN_PLATFORM_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "util.h"

#define CN_SCREEN_W 480
#define CN_SCREEN_H 480

typedef enum {
    CN_TOUCH_DOWN,
    CN_TOUCH_MOVE,
    CN_TOUCH_UP,
} CnTouch;

/* Framebuffer. Returns a RGB565 surface, pitch in bytes. Valid until the next
 * cn_pl_present(). */
uint16_t *cn_pl_framebuffer(int *w, int *h, int *pitch_bytes);
void cn_pl_present(void);

uint32_t cn_pl_now_ms(void);

#ifdef CN_VERIFY_CAPTURE
/* One verification PPM stream at a time. Opening truncates the previous file. */
bool cn_pl_capture_open(void);
bool cn_pl_capture_write(const void *src, size_t size);
bool cn_pl_capture_close(void);
#endif

/* Host-only test hooks. The device backend returns the neutral values below,
 * so shipping builds never jump. */
int      cn_pl_debug_scene(void);     /* scene to enter at startup, or -1 */
int      cn_pl_debug_district(void);  /* district for the run scene, or -1 */
uint32_t cn_pl_debug_seed(void);      /* run seed, or 0 for the default */

/* Assets are read from the package (device) or from the project assets dir (host). */
int32_t cn_pl_asset_size(const char *relative);
int32_t cn_pl_asset_read(const char *relative, size_t offset, void *dst, size_t capacity);

/* Decode an illustration into dst. Returns false when the image is missing or
 * cannot be decoded; *out_w / *out_h receive the raster actually written. */
bool cn_pl_image_decode(const char *relative, uint16_t *dst, int cap_w, int cap_h,
                        int *out_w, int *out_h);

/* Save slots: the game rotates two checksummed slots itself. */
size_t cn_pl_slot_read(int slot, void *dst, size_t capacity);
bool cn_pl_slot_write(int slot, const void *src, size_t size);

void cn_pl_sfx(int cue);
void cn_pl_music(int track); /* -1 stops */

void cn_pl_log_raw(const char *message);
void cn_pl_exit(int code);

#define cn_pl_log(...)                                                        \
    do {                                                                      \
        char cn_log_buf_[192];                                                \
        cn_format(cn_log_buf_, (int)sizeof(cn_log_buf_), __VA_ARGS__);        \
        cn_pl_log_raw(cn_log_buf_);                                            \
    } while (0)

#endif
