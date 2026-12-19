#ifndef CN_ILLUS_H
#define CN_ILLUS_H

#include <stdint.h>

#ifndef CN_ILLUS_PORTRAIT_SLOTS
#define CN_ILLUS_PORTRAIT_SLOTS 2
#endif

enum { CN_ILLUS_PORTRAIT_W = 240, CN_ILLUS_PORTRAIT_H = 320, CN_ILLUS_CG_H = 320 };

/* The lifetime of returned pixels is documented in art.h. */
const uint16_t *cn_illus_bg(int id, int *w, int *h);
/* Same backdrop, pre-darkened by `amount` (0..31) when it is decoded, so the
 * per-frame cost is a plain copy. A different amount for the same image costs
 * one more decode. */
const uint16_t *cn_illus_bg_dim(int id, int amount, int *w, int *h);
const uint16_t *cn_illus_portrait(int id, int *w, int *h);
const uint16_t *cn_illus_cg(int id, int *w, int *h);

#ifdef CN_VERIFY_AUTOPLAY
uint32_t cn_illus_decode_count(void);
#endif

#endif
