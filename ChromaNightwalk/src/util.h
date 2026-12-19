/* ChromaNightwalk - small shared helpers. */
#ifndef CN_UTIL_H
#define CN_UTIL_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Minimal printf: supports %d %i %u %x %X %s %c %% with l/ll length modifiers.
 * Always NUL-terminates when cap > 0. Returns the number of bytes written. */
int cn_format(char *buf, int cap, const char *fmt, ...);

static inline int cn_min(int a, int b) { return a < b ? a : b; }
static inline int cn_max(int a, int b) { return a > b ? a : b; }
static inline int cn_clamp(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}
static inline int cn_abs(int v) { return v < 0 ? -v : v; }

uint32_t cn_crc32(const uint8_t *data, size_t size);

/* Deterministic RNG (xorshift32). */
typedef struct {
    uint32_t state;
} CnRng;

void cn_rng_seed(CnRng *rng, uint32_t seed);
uint32_t cn_rng_next(CnRng *rng);
int cn_rng_range(CnRng *rng, int lo, int hi); /* inclusive */

#endif
