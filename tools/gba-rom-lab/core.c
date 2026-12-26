/* SPDX-License-Identifier: GPL-3.0-or-later
 * Single-cartridge offline experiment with the external mGBA core. */
#include <mgba/core/cheats.h>
#include <mgba/core/blip_buf.h>
#include <mgba/internal/arm/arm.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/gba/input.h>
#include <mgba/internal/gba/renderers/video-software.h>
#include <mgba-util/memory.h>
#include <mgba-util/crc32.h>

enum { POOL_SIZE = 1024 * 1024 };
static _Alignas(16) uint8_t pool[POOL_SIZE];
static uint32_t used;
static struct ARMCore cpu;
static struct GBA board;
static struct GBAVideoSoftwareRenderer video;
static struct mCPUComponent *components[CPU_COMPONENT_MAX];
static uint16_t pixels[240 * 160];
_Alignas(16) uint32_t cartridge[262144];
static int fatal;

/* The guest lives for one run. Keep all core memory separate from the
 * app runtime's heap. A failed estimate stops this lab run immediately. */
void *malloc(size_t n)
{
    if (n > sizeof(pool) - used || sizeof(pool) - used - n < 16) __builtin_trap();
    uint32_t *allocation = (uint32_t *)(pool + used);
    allocation[0] = n;
    used += (n + 31) & ~15u;
    return allocation + 4;
}
void *calloc(size_t n, size_t size)
{
    if (n && size > POOL_SIZE / n) __builtin_trap();
    return malloc(n * size); /* The arena is zeroed once and never reused. */
}
void *realloc(void *p, size_t n)
{
    void *next = malloc(n);
    if (p) {
        size_t old = ((uint32_t *)p)[-4];
        memcpy(next, p, old < n ? old : n);
    }
    return next;
}
void free(void *p) { (void)p; }
void *anonymousMemoryMap(size_t n) { return malloc(n); }
void mappedMemoryFree(void *p, size_t n) { (void)p; (void)n; }
unsigned lab_pool(void) { return used; }

/* A fixed RTC and a null audio sink keep this visual probe deterministic.
 * Register timing still runs. No resampler or sound device is present. */
time_t time(time_t *out)
{
    const time_t epoch = 1704067200;
    if (out) *out = epoch;
    return epoch;
}
blip_t *blip_new(int count) { (void)count; return NULL; }
void blip_delete(blip_t *b) { (void)b; }
void blip_clear(blip_t *b) { (void)b; }
void blip_set_rates(blip_t *b, double r, double s) { (void)b; (void)r; (void)s; }
void blip_add_delta(blip_t *b, unsigned t, int d) { (void)b; (void)t; (void)d; }
void blip_end_frame(blip_t *b, unsigned t) { (void)b; (void)t; }
int blip_samples_avail(const blip_t *b) { (void)b; return 0; }

int mLogGenerateCategory(const char *name, const char *id) { (void)name; (void)id; return 0; }
void mLog(int category, enum mLogLevel level, const char *fmt, ...)
{
    (void)category; (void)fmt;
    if (level == mLOG_FATAL) fatal = 1;
}
void mCheatRefresh(struct mCheatDevice *device, struct mCheatSet *set)
{
    (void)device; (void)set;
    __builtin_trap(); /* No such device is installed. */
}
DEFINE_VECTOR(mCheatSets, struct mCheatSet*);

int lab_init(unsigned bytes)
{
    if (bytes != 827676 || doCrc32(cartridge, bytes) != 0x941c1fe0u) return -1;
    GBACreate(&board);
    ARMSetComponents(&cpu, &board.d, CPU_COMPONENT_MAX, components);
    ARMInit(&cpu);
    GBAVideoSoftwareRendererCreate(&video);
    video.outputBuffer = pixels;
    video.outputBufferStride = 240;
    GBAVideoAssociateRenderer(&board.video, &video.d);

    /* The default loader expands odd-sized cartridges to 32 MiB. This
     * single fixture fits a zero-padded, writable 1 MiB address window. */
    board.memory.rom = cartridge;
    board.memory.romSize = sizeof(cartridge);
    board.memory.romMask = sizeof(cartridge) - 1;
    board.pristineRomSize = bytes;
    board.romCrc32 = 0x941c1fe0u;
    GBAHardwareInit(&board.memory.hw, (uint16_t *)cartridge + GPIO_REG_DATA / 2);
    ARMReset(&cpu);
    GBASkipBIOS(&board);
    board.audio.masterVolume = 0;
    board.audio.forceDisableChA = board.audio.forceDisableChB = true;
    for (int i = 0; i < 4; ++i) board.audio.psg.forceDisableCh[i] = true;
    mTimingInterrupt(&board.timing);
    return fatal ? -2 : 0;
}

const uint16_t *lab_frame(unsigned keys)
{
    board.keysActive = keys;
    GBATestKeypadIRQ(&board);
    uint32_t frame = board.video.frameCounter;
    for (unsigned i = 0; i < 65536 && !fatal; ++i) {
        ARMRunLoop(&cpu);
        if (board.video.frameCounter != frame) return pixels;
    }
    return NULL;
}

void lab_stop(void)
{
    ARMDeinit(&cpu);
    GBADestroy(&board);
}
