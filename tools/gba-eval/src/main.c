/* Fixed synthetic workloads. No guest architecture, input files or display I/O. */
#include <stdint.h>
#ifdef __wasm32__
#include <aster/aster.h>
#include "aster_libc.h"
#include "aster_printf.h"
#define now_ms aster_time_now_ms
#else
#include <stdio.h>
#include <string.h>
static uint32_t now_ms(void) { return 0; }  /* Native run checks results only. */
#endif

enum { WIDTH = 240, HEIGHT = 160, PIXELS = WIDTH * HEIGHT,
       WORDS = 16384, PROGRAM = 4096, CHUNK = 16384 };
enum { CPU, COPY, PIXEL, TILED, MIX, CASES };
static const char *const names[] = { "cpu", "copy", "pixel", "tiled", "mix" };

typedef struct {
    unsigned steps, copies, rounds;
    uint32_t expected[CASES];
} profile_t;
static const profile_t profiles[] = {
    { 131072, 16, 31, { 0x2a133326, 0xaafd0d35, 0xcb45a603, 0xcb45a603, 0xd9321205 } },
    {  32768,  4,  9, { 0xc50a63bc, 0xf059a649, 0xcb45a603, 0xcb45a603, 0x8e563d45 } }
};

static uint32_t regs[16], ram[WORDS], program[PROGRAM], pc;
static uint8_t maps[2][32][32], tiles[256][8][8];
static uint16_t palette[256], image[2][PIXELS];

static uint32_t next(uint32_t *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

static void init_tables(void)
{
    uint32_t seed = 0x6d37af19u;
    for (unsigned i = 0; i < PROGRAM; ++i)
        program[i] = next(&seed);
    for (unsigned layer = 0; layer < 2; ++layer)
        for (unsigned y = 0; y < 32; ++y)
            for (unsigned x = 0; x < 32; ++x)
                maps[layer][y][x] = (uint8_t)next(&seed);
    for (unsigned t = 0; t < 256; ++t) {
        palette[t] = (uint16_t)next(&seed);
        for (unsigned y = 0; y < 8; ++y)
            for (unsigned x = 0; x < 8; ++x) {
                uint32_t v = next(&seed);
                tiles[t][y][x] = (v & 256) ? (uint8_t)v : 0;
            }
    }
}

static void prepare(unsigned test)
{
    uint32_t seed = 0xd825ea31u;
    if (test == CPU || test == MIX) {
        pc = 0;
        for (unsigned i = 0; i < 16; ++i)
            regs[i] = next(&seed);
        for (unsigned i = 0; i < WORDS; ++i)
            ram[i] = next(&seed);
    }
    if (test == COPY)
        for (unsigned i = 0; i < PIXELS; ++i)
            image[0][i] = (uint16_t)next(&seed);
}

/* One step = one dispatch. The branch skips 1..16 entries in a ring. */
static void dispatch(void)
{
    for (unsigned n = 0; n < CHUNK; ++n) {
        uint32_t w = program[pc];
        pc = (pc + 1) & (PROGRAM - 1);
        unsigned d = (w >> 3) & 15;
        uint32_t a = regs[(w >> 7) & 15], b = regs[(w >> 11) & 15];
        uint32_t k = w >> 16;
        switch (w & 7) {
        case 0: regs[d] = a + b + k; break;
        case 1: regs[d] = (a ^ b) - k; break;
        case 2: regs[d] = (a << (k & 31)) | (a >> ((0u - k) & 31)); break;
        case 3: regs[d] = a * (b | 1u) + k; break;
        case 4: regs[d] = ram[(a + k) & (WORDS - 1)]; break;
        case 5: ram[(b + k) & (WORDS - 1)] = a; break;
        case 6: if ((a ^ b) & 1) pc = (pc + 1 + (k & 15)) & (PROGRAM - 1); break;
        case 7: if (a < b) regs[d] += k; break;
        }
    }
}

static const uint8_t *row(unsigned layer, unsigned tx, unsigned y)
{
    unsigned t = maps[layer][(y >> 3) & 31][tx & 31];
    return tiles[t][y & 7];
}

/* Same two 8-bit indexed layers, zero transparent in front. The x offsets
 * are deliberately tile-aligned. Output is a memory buffer of RGB565 words. */
static void render(unsigned tiled, unsigned scroll)
{
    for (unsigned y = 0; y < HEIGHT; ++y) {
        uint16_t *out = &image[0][y * WIDTH];
        if (!tiled) {
            for (unsigned x = 0; x < WIDTH; ++x) {
                unsigned tx = (x >> 3) + scroll;
                unsigned top = row(1, tx + 3, y + 13)[x & 7];
                out[x] = palette[top ? top : row(0, tx, y)[x & 7]];
            }
        } else {
            for (unsigned x = 0; x < WIDTH; x += 8) {
                unsigned tx = (x >> 3) + scroll;
                const uint8_t *fg = row(1, tx + 3, y + 13);
                const uint8_t *bg = row(0, tx, y);
                for (unsigned i = 0; i < 8; ++i)
                    out[x + i] = palette[fg[i] ? fg[i] : bg[i]];
            }
        }
    }
}

/* Each copy supplies the next input. Touch one word before every copy. */
static void copy_frames(unsigned copies)
{
    for (unsigned i = 0; i < copies; ++i) {
        image[i & 1][i * 173] ^= (uint16_t)(i + 1);
        memcpy(image[(i & 1) ^ 1], image[i & 1], sizeof image[0]);
    }
}

static int run(unsigned test, const profile_t *p, uint32_t start)
{
    if (test == CPU || test == MIX) {
        for (unsigned i = 0; i < p->steps; i += CHUNK) {
            dispatch();
            if (now_ms() - start >= 220)
                return 0;
        }
    }
    if (test == COPY)
        copy_frames(p->copies);
    if (test == TILED || test == PIXEL)
        render(test == TILED, 9);
    if (test == MIX) {
        render(1, regs[3] & 31);
        memcpy(image[1], image[0], sizeof image[0]);
    }
    return 1;
}

static uint32_t fold(uint32_t h, uint32_t value)
{
    return (h ^ value) * 16777619u;
}

static uint32_t digest(unsigned test, const profile_t *p)
{
    uint32_t h = 2166136261u;
    if (test == CPU || test == MIX) {
        h = fold(h, pc);
        for (unsigned i = 0; i < 16; ++i)
            h = fold(h, regs[i]);
        for (unsigned i = 0; i < WORDS; ++i)
            h = fold(h, ram[i]);
    }
    if (test != CPU) {
        unsigned dest = test == COPY ? (p->copies & 1) : (test == MIX);
        for (unsigned i = 0; i < PIXELS; ++i)
            h = fold(h, image[dest][i]);
    }
    return h;
}

#ifndef __wasm32__
int main(void)
{
    init_tables();
    int failed = 0;
    for (unsigned light = 0; light < 2; ++light) {
        const profile_t *p = &profiles[light];
        for (unsigned t = 0; t < CASES; ++t) {
            prepare(t);
            if (!run(t, p, 0))
                return 1;
            uint32_t h = digest(t, p);
            printf("GBAE ref light=%u test=%s hash=%08x\n", light, names[t], h);
            failed |= h != p->expected[t];
        }
    }
    for (unsigned x = 0; x < 32; ++x) {
        render(0, x);
        memcpy(image[1], image[0], sizeof image[0]);
        render(1, x);
        if (memcmp(image[0], image[1], sizeof image[0])) {
            fprintf(stderr, "render mismatch at tile offset %u\n", x);
            return 1;
        }
    }
    puts(failed ? "GBAE ref FAIL" : "GBAE ref PASS");
    return failed;
}
#else
static unsigned light, test, round_idx;
static uint32_t start_ms, callback_max, hashes[CASES], times[CASES][31];

static void finish(const char *reason, int error)
{
    unsigned n = round_idx ? round_idx - 1 : 0;
    if (n) {
        for (unsigned t = 0; t < CASES; ++t) {
            uint32_t total = 0;
            uint32_t *a = times[t];
            for (unsigned i = 0; i < n; ++i) {
                uint32_t v = a[i];
                total += v;
                unsigned j = i;
                while (j && a[j - 1] > v) {
                    a[j] = a[j - 1];
                    --j;
                }
                a[j] = v;
            }
            aster_printf("GBAE test=%s n=%u total_ms=%u min_ms=%u p50_ms=%u max_ms=%u hash=%08x",
                         names[t], n, total, a[0], a[(n - 1) / 2], a[n - 1], hashes[t]);
        }
    }
    aster_printf("GBAE end status=%s light=%u rounds=%u wall_ms=%u cb_max_ms=%u",
                 reason, light, n, now_ms() - start_ms, callback_max);
    aster_app_exit(error);
}

static void announce(void)
{
    const profile_t *p = &profiles[light];
    aster_printf("GBAE synthetic light=%u steps=%u copies=%u bytes=76800 warm=1 rounds=%u",
                 light, p->steps, p->copies, p->rounds);
}

ASTER_APP_EXPORT int aster_app_init(void)
{
    start_ms = now_ms();
    light = EVAL_LIGHT ? 1 : 0;
    test = round_idx = callback_max = 0;
    init_tables();
    announce();
    return aster_app_set_framerate(20);
}

ASTER_APP_EXPORT void aster_app_event(const aster_event_t *event)
{
    if (event->type != ASTER_EVENT_FRAME)
        return;
    uint32_t callback = now_ms();
    if (callback - start_ms >= 9000) {
        finish("LIMIT", 1);
        return;
    }

    const profile_t *p = &profiles[light];
    prepare(test);
    uint32_t t0 = now_ms();
    int complete = run(test, p, t0);
    uint32_t elapsed = now_ms() - t0;
    if (complete)
        hashes[test] = digest(test, p);
    uint32_t duration = now_ms() - callback;
    if (duration > callback_max)
        callback_max = duration;
    if (complete && hashes[test] != p->expected[test]) {
        aster_errfmt("GBAE mismatch test=%s round=%u actual=%08x expected=%08x",
                     names[test], round_idx, hashes[test], p->expected[test]);
        finish("MISMATCH", 1);
        return;
    }
    if (round_idx == 0 && !light && (!complete || duration >= 100)) {
        aster_printf("GBAE reduce test=%s duration_ms=%u", names[test], duration);
        light = 1;
        test = 0;
        announce();
        return;
    }
    if (!complete) {
        finish("SLOW", 1);
        return;
    }
    if (round_idx)
        times[test][round_idx - 1] = elapsed;
    if (++test == CASES) {
        test = 0;
        if (++round_idx > p->rounds)
            finish("PASS", 0);
    }
}
#endif
