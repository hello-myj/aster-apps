#ifndef ASTER_NES_H
#define ASTER_NES_H

#include <stdint.h>
#include <stddef.h>

enum {
    NES_WIDTH = 256, NES_HEIGHT = 240, NES_RATE = 24000, NES_SAMPLES = 400,
    NES_DEMO_SIZE = 16 + 16384 + 8192, NES_MAX_SIZE = 16 + 512 + 32768 + 8192
};

enum {
    NES_A = 1, NES_B = 2, NES_SELECT = 4, NES_START = 8,
    NES_UP = 16, NES_DOWN = 32, NES_LEFT = 64, NES_RIGHT = 128
};

enum {
    NES_OK = 0, NES_INVALID = -1, NES_UNSUPPORTED = -2, NES_SHORT = -3,
    NES_OPCODE = -4
};

/* Plain data, no pointers or allocation. Keep off small embedded stacks. */
typedef struct {
    uint16_t pc;
    uint8_t a, x, y, s, p, fault, nmi, irq;
    uint32_t cycles;
    int dots;
    uint8_t ram[2048], save[8192], prg[32768];
    uint8_t pad, shift, strobe;

    uint16_t v, t, nt[4], rgb[32];
    uint8_t ctrl, mask, status, second, fine_x, buffered, latch, oam_addr;
    uint8_t oam[256], chr_ram, chr[8192], nametable[4096], palette[32];
    uint16_t spread[256];
    uint16_t pairs_dirty;
    uint32_t pairs[64];

    uint8_t apu[24], length[4], level[4], divider[4], linear, reload, step;
    uint16_t noise;
    uint32_t phase[4], apu_clocks;
    int16_t samples[NES_SAMPLES];
    uint16_t pixels[NES_WIDTH * NES_HEIGHT];

    /* Only sprite-free backgrounds can be reused in the output buffer. */
    uint32_t row_key[NES_HEIGHT];
    uint8_t rows_dirty, sprite_height, sprite_rows[256 + 16];
} nes_t;

/* The ROM is copied. Invalid headers leave the previous machine intact.
 * On NES_OPCODE the unimplemented opcode is in fault, pc points to that byte. */
int nes_load(nes_t *n, const uint8_t *rom, size_t length);
/* pixels and samples are core-owned. Treat them as read-only between frames. */
int nes_frame(nes_t *n, uint8_t buttons);
uint32_t nes_hash(const nes_t *n);
void nes_demo(uint8_t rom[NES_DEMO_SIZE]);

#endif
