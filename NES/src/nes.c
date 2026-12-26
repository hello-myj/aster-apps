#include "nes.h"
#if defined(__wasm__)
#include <aster_libc.h>
#else
#include <string.h>
#endif

/* Approximate NTSC colours, expressed in host RGB565. */
#define RGB(x) (((0x##x >> 8) & 0xf800) | ((0x##x >> 5) & 0x7e0) | ((0x##x >> 3) & 31))
static const uint16_t colors[64] = {
    RGB(585858),RGB(002080),RGB(180ea0),RGB(3a008f),RGB(580064),RGB(6e002c),RGB(690900),RGB(502100),
    RGB(333200),RGB(0d4000),RGB(004805),RGB(004633),RGB(003458),0,0,0,
    RGB(a6a6a6),RGB(0d55cc),RGB(4333f8),RGB(7623df),RGB(a710ad),RGB(c01658),RGB(b7321c),RGB(994c00),
    RGB(726600),RGB(3c7b00),RGB(098526),RGB(00805e),RGB(006c94),0,0,0,
    RGB(fdfbf5),RGB(62afff),RGB(8a89ff),RGB(b675ff),RGB(e567ff),RGB(ff68af),RGB(ff8163),RGB(f5992c),
    RGB(c6b813),RGB(8cd025),RGB(58da60),RGB(2fd29c),RGB(34c3e3),RGB(454545),0,0,
    RGB(ffffff),RGB(bde3ff),RGB(cecfff),RGB(e1c4ff),RGB(f4beff),RGB(ffc0df),RGB(ffc7c0),RGB(ffdaa6),
    RGB(efe69a),RGB(d4f1a1),RGB(bcf7bc),RGB(a4f5d9),RGB(a6ebff),RGB(b8b8b8),0,0
};
#undef RGB

enum { C = 1, Z = 2, I = 4, D = 8, B = 16, U = 32, V = 64, N = 128 };

static unsigned palette_index(unsigned a)
{
    return a & ((a & 3) ? 31 : 15);
}

static void update_colors(nes_t *n)
{
    for (int i = 0; i < 32; ++i)
        n->rgb[i] = colors[n->palette[i] & ((n->mask & 1) ? 0x30 : 0x3f)];
    n->pairs_dirty = 1;
    n->rows_dirty = 1;
}

static uint8_t *nt_byte(nes_t *n, unsigned a)
{
    return n->nametable + n->nt[(a >> 10) & 3] + (a & 1023);
}

static uint8_t ppu_read(nes_t *n, unsigned a)
{
    if (a < 0x2000) return n->chr[a];
    if (a < 0x3f00) return *nt_byte(n, a);
    return n->palette[palette_index(a)];
}

static void ppu_write(nes_t *n, unsigned a, uint8_t data)
{
    if (a < 0x2000) {
        if (n->chr_ram && n->chr[a] != data) {
            n->chr[a] = data;
            n->rows_dirty = 1;
        }
    } else if (a < 0x3f00) {
        uint8_t *p = nt_byte(n, a);
        if (*p != data) {
            *p = data;
            n->rows_dirty = 1;
        }
    } else {
        unsigned i = palette_index(a);
        n->palette[i] = data & 63;
        uint16_t color = colors[data & ((n->mask & 1) ? 0x30 : 0x3f)];
        if (i < 16 && n->rgb[i] != color) n->pairs_dirty = n->rows_dirty = 1;
        n->rgb[i] = color;
    }
}

static void ppu_advance(nes_t *n)
{
    n->v = (n->v + ((n->ctrl & 4) ? 32 : 1)) & 0x7fff;
}

static uint8_t ppu_port(nes_t *n, unsigned reg)
{
    if (reg == 2) {
        n->latch = n->status | (n->latch & 31);
        n->status &= ~0x80;
        n->second = 0;
    } else if (reg == 4) {
        n->latch = n->oam[n->oam_addr];
    } else if (reg == 7) {
        unsigned a = n->v & 0x3fff;
        n->latch = a >= 0x3f00 ? ppu_read(n, a) : n->buffered;
        n->buffered = ppu_read(n, a >= 0x3f00 ? a - 0x1000 : a);
        ppu_advance(n);
    }
    return n->latch;
}

static void ppu_control(nes_t *n, unsigned reg, uint8_t value)
{
    n->latch = value;
    switch (reg) {
    case 0:
        if (value & ~n->ctrl & n->status & 0x80) n->nmi = 1;
        n->ctrl = value;
        n->t = (n->t & ~0xc00) | ((value & 3) << 10);
        break;
    case 1: {
        int grayscale_changed = (n->mask ^ value) & 1;
        n->mask = value;
        if (grayscale_changed) update_colors(n);
        break;
    }
    case 3: n->oam_addr = value; break;
    case 4: n->oam[n->oam_addr++] = value; n->sprite_height = 0; break;
    case 5:
        if (n->second)
            n->t = (n->t & 0xc1f) | ((value & 0xf8) << 2) | ((value & 7) << 12);
        else {
            n->t = (n->t & ~31) | (value >> 3);
            n->fine_x = value & 7;
        }
        n->second ^= 1;
        break;
    case 6:
        if (n->second)
            n->v = n->t = (n->t & 0x7f00) | value;
        else
            n->t = (n->t & 0xff) | ((value & 63) << 8);
        n->second ^= 1;
        break;
    case 7: ppu_write(n, n->v & 0x3fff, value); ppu_advance(n); break;
    }
}

/* Convert two 1bpp bitplanes to eight adjacent 2-bit indices. */
static inline unsigned pattern(nes_t *n, unsigned a)
{
    return n->spread[n->chr[a]] | (n->spread[n->chr[a + 8]] << 1);
}

/* Each pattern nibble selects two adjacent RGB565 pixels. Rebuild the
 * four palettes lazily, once after a burst of $2007 writes. Index zero
 * in every background palette always selects the universal backdrop. */
static void rebuild_pairs(nes_t *n)
{
    for (unsigned pal = 0; pal < 4; ++pal) {
        for (unsigned i = 0; i < 16; ++i) {
            unsigned lo = i & 3, hi = i >> 2;
            uint16_t pair[2] = {
                n->rgb[lo ? 4 * pal + lo : 0],
                n->rgb[hi ? 4 * pal + hi : 0]
            };
            __builtin_memcpy(n->pairs + pal * 16 + i, pair, sizeof pair);
        }
    }
    n->pairs_dirty = 0;
}

/* A fine scroll may put the destination on a two-byte boundary. Constant
 * size memcpy lets the compiler select a legal store without type punning. */
static inline void put_pair(uint16_t *dst, uint32_t pair)
{
    __builtin_memcpy(dst, &pair, sizeof pair);
}

static void background(nes_t *n, uint16_t *dst, uint8_t *opaque)
{
    if (n->pairs_dirty) rebuild_pairs(n);
    unsigned v = n->v;
    unsigned base = ((n->ctrl & 16) << 8) | ((v >> 12) & 7);
    unsigned attr_row = 960 + ((v >> 4) & 56), attr_shift = (v >> 4) & 4;
    for (int x = -n->fine_x, index = 0; x < 256; x += 8, ++index) {
        const uint8_t *table = n->nametable + n->nt[(v >> 10) & 3];
        unsigned a = base + table[v & 1023] * 16;
        unsigned low = n->chr[a], high = n->chr[a + 8];
        opaque[index] = low | high;
        if (!(low | high) && (unsigned)x <= 248) {
            uint32_t fill = n->pairs[0];
            for (int i = 0; i < 8; i += 2) put_pair(dst + x + i, fill);
        } else {
            unsigned attr = table[attr_row + ((v >> 2) & 7)];
            unsigned pal = (attr >> (attr_shift | (v & 2))) & 3;
            unsigned bits = n->spread[low] | (n->spread[high] << 1);
            if ((unsigned)x <= 248) {
                const uint32_t *pairs = n->pairs + pal * 16;
                for (int i = 0; i < 8; i += 2, bits >>= 4)
                    put_pair(dst + x + i, pairs[bits & 15]);
            } else {
                /* Only a horizontally scrolled screen has clipped tiles. */
                for (int i = 0; i < 8; ++i, bits >>= 2)
                    if ((unsigned)(x + i) < 256)
                        dst[x + i] = n->rgb[(bits & 3) ? pal * 4 + (bits & 3) : 0];
            }
        }
        if ((v & 31) == 31) v ^= 0x41f;
        else ++v;
    }
    if (!(n->mask & 2))
        for (int i = 0; i < 8; i += 2) put_pair(dst + i, n->pairs[0]);
}

static void sprites(nes_t *n, int y, uint16_t *dst, const uint8_t *opaque)
{
    uint32_t occupied[8] = {0};
    int height = n->ctrl & 32 ? 16 : 8;
    int count = 0, left = n->mask & 4 ? 0 : 8;
    int bg_left = !(n->mask & 8) ? 256 : (n->mask & 2) ? 0 : 8;
    for (int i = 0; i < 256; i += 4) {
        int dy = y - n->oam[i] - 1;
        if (dy < 0 || dy >= height) continue;
        if (++count > 8) {
            n->status |= 32;
            break;
        }
        unsigned tile = n->oam[i + 1], flags = n->oam[i + 2];
        if (flags & 128) dy = height - 1 - dy;
        unsigned base = height == 16
            ? ((tile & 1) << 12) + (tile & 254) * 16 + ((dy & 8) << 1)
            : ((n->ctrl & 8) << 9) + tile * 16;
        unsigned bits = pattern(n, base + (dy & 7));
        for (int k = 0; k < 8; ++k, bits >>= 2) {
            if (!(bits & 3)) continue;
            int x = n->oam[i + 3] + ((flags & 64) ? 7 - k : k);
            if (x < left || x >= 256) continue;
            unsigned bit = 1u << (x & 31);
            if (occupied[x >> 5] & bit) continue;
            occupied[x >> 5] |= bit; /* Even a hidden sprite blocks later ones. */
            unsigned p = x + n->fine_x;
            if (x >= bg_left && (opaque[p >> 3] & (128 >> (p & 7)))) {
                if (i == 0 && x != 255) n->status |= 64;
                if (flags & 32) continue;
            }
            dst[x] = n->rgb[16 + ((flags & 3) << 2) + (bits & 3)];
        }
    }
}

static void draw_row(nes_t *n, int y)
{
    uint16_t *dst = n->pixels + 256 * y;
    uint8_t opaque[33];
    if (n->mask & 8) background(n, dst, opaque);
    else for (int i = 0; i < 256; ++i) dst[i] = n->rgb[0];
    if (n->mask & 16) sprites(n, y, dst, opaque);
}

/* Rebuild after OAM writes or a size change. Include even transparent and
 * clipped sprites: they count towards overflow before pixel selection. */
static void map_sprites(nes_t *n, unsigned height)
{
    memset(n->sprite_rows, 0, sizeof n->sprite_rows);
    for (int i = 0; i < 256; i += 4) {
        uint8_t *first = n->sprite_rows + n->oam[i] + 1;
        __builtin_memset(first, 1, 8);
        if (height == 16) __builtin_memset(first + 8, 1, 8);
    }
    n->sprite_height = height;
}

static void draw_scanline(nes_t *n, int y)
{
    if (n->rows_dirty) {
        /* Collapse a burst of VRAM or palette writes into one invalidation. */
        memset(n->row_key, 0, sizeof n->row_key);
        n->rows_dirty = 0;
    }
    if (n->mask & 16) {
        unsigned height = n->ctrl & 32 ? 16 : 8;
        if (n->sprite_height != height) map_sprites(n, height);
        if (n->sprite_rows[y]) {
            n->row_key[y] = 0;
            draw_row(n, y);
            return;
        }
    }
    /* Exact fields, no hash. With no sprite on the row there are no status
     * side effects. Cached pixels still go through the normal frame flush. */
    uint32_t key = 1u << 31;
    if (n->mask & 8)
        key |= n->v | ((n->ctrl & 16u) << 11) | ((n->mask & 10u) << 16) |
               ((unsigned)n->fine_x << 20);
    if (n->row_key[y] == key) return;
    n->row_key[y] = key;
    draw_row(n, y);
}

/* Increment fine/coarse Y and reload horizontal scroll once per scanline. */
static void next_row(nes_t *n)
{
    unsigned v = n->v + 0x1000;
    if (v & 0x8000) {
        v &= 0x0fff;
        unsigned coarse = (v >> 5) & 31;
        if (coarse == 29) v ^= 0xba0;
        else if (coarse == 31) v &= ~0x3e0;
        else v += 32;
    }
    n->v = (v & ~0x41f) | (n->t & 0x41f);
}

/* Approximate 2A03 APU. Timers advance at the audio sample granularity.
 * The envelope and length units are scheduled in scanline-sized blocks. */
static const uint8_t duration[32] = {
    10,254,20,2,40,4,80,6,160,8,60,10,14,12,26,14,
    12,16,24,18,48,20,96,22,192,24,72,26,16,28,32,30
};

static void apu_write(nes_t *n, unsigned r, uint8_t data)
{
    n->apu[r] = data;
    if (r == 0x15) {
        for (int i = 0; i < 4; ++i)
            if (!(data & (1 << i))) n->length[i] = 0;
    } else if (r == 0x17) {
        n->step = n->apu_clocks = 0;
        if (data & 64) n->irq = 0;
    } else if (r < 16 && (r & 3) == 3) {
        unsigned i = r >> 2;
        if (n->apu[0x15] & (1 << i)) n->length[i] = duration[data >> 3];
        n->level[i] = 15;
        n->divider[i] = n->apu[i * 4] & 15;
        if (i == 2) n->reload = 1;
        if (i < 2) n->phase[i] = 0;
    }
}

static void apu_tick(nes_t *n)
{
    n->apu_clocks += 341;
    if (n->apu_clocks < 22372) return;
    n->apu_clocks -= 22372;
    unsigned mode = n->apu[0x17];
    int quarter = ++n->step;
    if (mode & 128) {
        if (quarter == 4) return;
        if (quarter == 5) n->step = 0;
    } else if (quarter == 4) {
        n->step = 0;
        if (!(mode & 64)) n->irq = 1;
    }
    for (int i = 0; i < 4; ++i) {
        unsigned ctrl = n->apu[i * 4];
        if (i == 2) {
            if (n->reload) n->linear = ctrl & 127;
            else if (n->linear) --n->linear;
            if (!(ctrl & 128)) n->reload = 0;
        } else if (n->divider[i]) {
            --n->divider[i];
        } else {
            n->divider[i] = ctrl & 15;
            if (n->level[i] || (ctrl & 32)) n->level[i] = (n->level[i] - 1) & 15;
        }
        if ((quarter == 2 || !n->step) && !(ctrl & (i == 2 ? 128 : 32)) && n->length[i])
            --n->length[i];
    }
}

static int16_t audio_sample(nes_t *n)
{
    static const uint8_t duty[4] = { 1, 2, 4, 6 };
    static const uint16_t periods[16] = {
        4,8,16,32,64,96,128,160,202,254,380,508,762,1016,2034,4068
    };
    int sum = 0;
    for (int i = 0; i < 4; ++i) {
        if (!n->length[i]) continue;
        uint8_t *r = n->apu + 4 * i;
        int volume = (r[0] & 16) ? (r[0] & 15) : n->level[i];
        uint32_t period = 1 + r[2] + ((r[3] & 7) << 8);
        uint32_t phase = n->phase[i] + 1789773;
        if (i == 3) {
            uint32_t width = periods[r[2] & 15] * NES_RATE;
            int tap = r[2] & 128 ? 6 : 1;
            while (phase >= width) {
                phase -= width;
                unsigned bit = (n->noise ^ (n->noise >> tap)) & 1;
                n->noise = (n->noise >> 1) | (bit << 14);
            }
            sum += (n->noise & 1) ? -volume : volume;
        } else if (i == 2) {
            if (!n->linear || period < 3) continue;
            uint32_t width = period * NES_RATE;
            if (phase >= 32 * width) phase %= 32 * width;
            int position = phase / width;
            sum += 2 * (position < 16 ? position : 31 - position) - 15;
        } else {
            if (period < 9) continue;
            uint32_t width = period * 2 * NES_RATE;
            if (phase >= 8 * width) phase %= 8 * width;
            sum += phase < duty[r[0] >> 6] * width ? volume : -volume;
        }
        n->phase[i] = phase;
    }
    return (int16_t)(sum * 220);
}

static uint8_t read_port(nes_t *n, uint16_t a)
{
    if (a < 0x4000) return ppu_port(n, a & 7);
    if (a >= 0x6000) return n->save[a - 0x6000];
    if (a == 0x4016) {
        uint8_t bit = (n->strobe ? n->pad : n->shift) & 1;
        if (!n->strobe) n->shift = 128 | (n->shift >> 1);
        return 64 | bit;
    }
    if (a == 0x4017) return 64;
    if (a == 0x4015) {
        uint8_t status = n->irq << 6;
        n->irq = 0;
        for (int i = 0; i < 4; ++i)
            if (n->length[i]) status |= 1 << i;
        return status;
    }
    return 0;
}

/* Leave the MMIO paths out of the interpreter's hot RAM and PRG reads. */
static inline uint8_t read8(nes_t *n, uint16_t a)
{
    if (a < 0x2000) return n->ram[a & 2047];
    if (a >= 0x8000) return n->prg[a & 0x7fff];
    return read_port(n, a);
}

static void write_port(nes_t *n, uint16_t a, uint8_t data)
{
    if (a < 0x4000) ppu_control(n, a & 7, data);
    else if (a == 0x4014) {
        n->sprite_height = 0;
        if (data < 0x20 && !n->oam_addr) {
            memcpy(n->oam, n->ram + ((data & 7) << 8), sizeof n->oam);
        } else {
            for (int i = 0; i < 256; ++i)
                n->oam[n->oam_addr++] = read8(n, (data << 8) + i);
        }
        unsigned cost = 513 + (n->cycles & 1);
        n->cycles += cost;
    } else if (a == 0x4016) {
        if (n->strobe || (data & 1)) n->shift = n->pad;
        n->strobe = data & 1;
    } else if (a <= 0x4017) apu_write(n, a & 31, data);
    else if (a >= 0x6000 && a < 0x8000) n->save[a - 0x6000] = data;
}

static inline void write8(nes_t *n, uint16_t a, uint8_t data)
{
    if (a < 0x2000) n->ram[a & 2047] = data;
    else write_port(n, a, data);
}

/* NMOS 6502 on the 2A03: decimal flag is stored, arithmetic stays binary.
 * "extra" marks indexed reads that take an extra cycle across a page. */
enum operation {
    INVALID, ADC, AND, ASL, BIT, BRK,
    CLC, CLD, CLI, CLV, CMP, CPX, CPY, DEC, DEX, DEY, EOR, INC, INX, INY, JMP,
    JSR, LDA, LDX, LDY, LSR, NOP, ORA, PHA, PHP, PLA, PLP, ROL, ROR, RTI, RTS,
    SBC, SEC, SED, SEI, STA, STX, STY, TAX, TAY, TSX, TXA, TXS, TYA
};

enum mode { IMP, ACC, IMM, ZP, ZX, ZY, ABS, AX, AY, IND, IX, IY, REL };

/* One aligned load per opcode. Bits 0..3 mode, 4..6 cycles, 7 page penalty,
 * 8..15 operation. Keep the hot decoder small on the RISC-V instruction cache. */
#define OP(hex, op, mode, cost) [0x##hex] = ((op) << 8) | ((cost) << 4) | (mode)
#define RD(hex, op, mode, cost) OP(hex, op, mode, cost) | 128
/* REL stores the tested status flag in place of an operation. Opcode bit 5
 * selects the set/clear variant, so branches need no second dispatch. */
#define BR(hex, flag) OP(hex, flag, REL, 2)
static const uint16_t code[256] = {
    OP(00,BRK,IMP,7), OP(01,ORA,IX,6), OP(05,ORA,ZP,3), OP(06,ASL,ZP,5),
    OP(08,PHP,IMP,3), OP(09,ORA,IMM,2), OP(0a,ASL,ACC,2), OP(0d,ORA,ABS,4), OP(0e,ASL,ABS,6),
    BR(10,N), RD(11,ORA,IY,5), OP(15,ORA,ZX,4), OP(16,ASL,ZX,6),
    OP(18,CLC,IMP,2), RD(19,ORA,AY,4), RD(1d,ORA,AX,4), OP(1e,ASL,AX,7),
    OP(20,JSR,ABS,6), OP(21,AND,IX,6), OP(24,BIT,ZP,3), OP(25,AND,ZP,3), OP(26,ROL,ZP,5),
    OP(28,PLP,IMP,4), OP(29,AND,IMM,2), OP(2a,ROL,ACC,2), OP(2c,BIT,ABS,4), OP(2d,AND,ABS,4), OP(2e,ROL,ABS,6),
    BR(30,N), RD(31,AND,IY,5), OP(35,AND,ZX,4), OP(36,ROL,ZX,6),
    OP(38,SEC,IMP,2), RD(39,AND,AY,4), RD(3d,AND,AX,4), OP(3e,ROL,AX,7),
    OP(40,RTI,IMP,6), OP(41,EOR,IX,6), OP(45,EOR,ZP,3), OP(46,LSR,ZP,5),
    OP(48,PHA,IMP,3), OP(49,EOR,IMM,2), OP(4a,LSR,ACC,2), OP(4c,JMP,ABS,3), OP(4d,EOR,ABS,4), OP(4e,LSR,ABS,6),
    BR(50,V), RD(51,EOR,IY,5), OP(55,EOR,ZX,4), OP(56,LSR,ZX,6),
    OP(58,CLI,IMP,2), RD(59,EOR,AY,4), RD(5d,EOR,AX,4), OP(5e,LSR,AX,7),
    OP(60,RTS,IMP,6), OP(61,ADC,IX,6), OP(65,ADC,ZP,3), OP(66,ROR,ZP,5),
    OP(68,PLA,IMP,4), OP(69,ADC,IMM,2), OP(6a,ROR,ACC,2), OP(6c,JMP,IND,5), OP(6d,ADC,ABS,4), OP(6e,ROR,ABS,6),
    BR(70,V), RD(71,ADC,IY,5), OP(75,ADC,ZX,4), OP(76,ROR,ZX,6),
    OP(78,SEI,IMP,2), RD(79,ADC,AY,4), RD(7d,ADC,AX,4), OP(7e,ROR,AX,7),
    OP(81,STA,IX,6), OP(84,STY,ZP,3), OP(85,STA,ZP,3), OP(86,STX,ZP,3),
    OP(88,DEY,IMP,2), OP(8a,TXA,IMP,2), OP(8c,STY,ABS,4), OP(8d,STA,ABS,4), OP(8e,STX,ABS,4),
    BR(90,C), OP(91,STA,IY,6), OP(94,STY,ZX,4), OP(95,STA,ZX,4), OP(96,STX,ZY,4),
    OP(98,TYA,IMP,2), OP(99,STA,AY,5), OP(9a,TXS,IMP,2), OP(9d,STA,AX,5),
    OP(a0,LDY,IMM,2), OP(a1,LDA,IX,6), OP(a2,LDX,IMM,2), OP(a4,LDY,ZP,3), OP(a5,LDA,ZP,3), OP(a6,LDX,ZP,3),
    OP(a8,TAY,IMP,2), OP(a9,LDA,IMM,2), OP(aa,TAX,IMP,2), OP(ac,LDY,ABS,4), OP(ad,LDA,ABS,4), OP(ae,LDX,ABS,4),
    BR(b0,C), RD(b1,LDA,IY,5), OP(b4,LDY,ZX,4), OP(b5,LDA,ZX,4), OP(b6,LDX,ZY,4),
    OP(b8,CLV,IMP,2), RD(b9,LDA,AY,4), OP(ba,TSX,IMP,2), RD(bc,LDY,AX,4), RD(bd,LDA,AX,4), RD(be,LDX,AY,4),
    OP(c0,CPY,IMM,2), OP(c1,CMP,IX,6), OP(c4,CPY,ZP,3), OP(c5,CMP,ZP,3), OP(c6,DEC,ZP,5),
    OP(c8,INY,IMP,2), OP(c9,CMP,IMM,2), OP(ca,DEX,IMP,2), OP(cc,CPY,ABS,4), OP(cd,CMP,ABS,4), OP(ce,DEC,ABS,6),
    BR(d0,Z), RD(d1,CMP,IY,5), OP(d5,CMP,ZX,4), OP(d6,DEC,ZX,6),
    OP(d8,CLD,IMP,2), RD(d9,CMP,AY,4), RD(dd,CMP,AX,4), OP(de,DEC,AX,7),
    OP(e0,CPX,IMM,2), OP(e1,SBC,IX,6), OP(e4,CPX,ZP,3), OP(e5,SBC,ZP,3), OP(e6,INC,ZP,5),
    OP(e8,INX,IMP,2), OP(e9,SBC,IMM,2), OP(ea,NOP,IMP,2), OP(ec,CPX,ABS,4), OP(ed,SBC,ABS,4), OP(ee,INC,ABS,6),
    BR(f0,Z), RD(f1,SBC,IY,5), OP(f5,SBC,ZX,4), OP(f6,INC,ZX,6),
    OP(f8,SED,IMP,2), RD(f9,SBC,AY,4), RD(fd,SBC,AX,4), OP(fe,INC,AX,7)
};
#undef OP
#undef RD
#undef BR

static inline uint8_t fetch(nes_t *n)
{
    uint16_t addr = n->pc++;
    return addr >= 0x8000 ? n->prg[addr & 0x7fff] : read8(n, addr);
}

static inline uint16_t operand(nes_t *n)
{
    uint16_t pc = n->pc;
    if (pc >= 0x8000 && pc < 0xffff) {
        const uint8_t *rom = n->prg + (pc & 0x7fff);
        n->pc = pc + 2;
        return rom[0] | (rom[1] << 8);
    }
    uint8_t lo = fetch(n);
    return lo | (fetch(n) << 8);
}

/* Zero page pointers and JMP ($xxff) both wrap within the page. */
static uint16_t pointer(nes_t *n, uint16_t a)
{
    uint8_t lo = read8(n, a);
    return lo | (read8(n, (a & 0xff00) | ((a + 1) & 255)) << 8);
}

static inline void push(nes_t *n, uint8_t v) { n->ram[256 + n->s--] = v; }
static inline uint8_t pop(nes_t *n) { return n->ram[256 + ++n->s]; }

static inline void save_pc(nes_t *n, uint16_t value)
{
    push(n, value >> 8);
    push(n, value);
}

static inline uint16_t restore_pc(nes_t *n)
{
    uint8_t lo = pop(n);
    return lo | (pop(n) << 8);
}

static void interrupt(nes_t *n, unsigned vector, unsigned brk)
{
    save_pc(n, n->pc);
    push(n, n->p | brk);
    n->p |= I;
    n->pc = pointer(n, vector);
}

static inline uint8_t nz(nes_t *n, uint8_t v)
{
    n->p = (n->p & ~(N | Z)) | (v & N) | (v ? 0 : Z);
    return v;
}

static inline void carry(nes_t *n, int flag)
{
    n->p = (n->p & ~C) | !!flag;
}

static void cmp(nes_t *n, uint8_t a, uint8_t b)
{
    carry(n, a >= b);
    nz(n, a - b);
}

static unsigned cpu_step(nes_t *n)
{
    if (n->nmi || (n->irq && !(n->p & I))) {
        interrupt(n, n->nmi ? 0xfffa : 0xfffe, 0);
        n->nmi = 0;
        return 7;
    }
    uint8_t byte = fetch(n);
    unsigned ins = code[byte], op = ins >> 8, mode = ins & 15;
    uint16_t a = 0, base = 0;
    unsigned cost = (ins >> 4) & 7;
    switch (mode) {
    case IMM: a = n->pc++; break;
    case ZP: a = fetch(n); break;
    case ZX: a = (fetch(n) + n->x) & 255; break;
    case ZY: a = (fetch(n) + n->y) & 255; break;
    case ABS: a = operand(n); break;
    case IND: a = pointer(n, operand(n)); break;
    case IX: a = pointer(n, (fetch(n) + n->x) & 255); break;
    case IY:
    case AX:
    case AY:
        base = mode == IY ? pointer(n, fetch(n)) : operand(n);
        a = base + (mode == AX ? n->x : n->y);
        cost += (ins & 128) && ((a ^ base) & 0xff00);
        break;
    case REL: {
        int offset = (int8_t)fetch(n);
        if (!!(n->p & op) == !!(byte & 32)) {
            a = n->pc + offset;
            cost += 1 + (((a ^ n->pc) & 0xff00) != 0);
            n->pc = a;
        }
        return cost;
    }
    }
    uint8_t value;
    switch (op) {
    case ORA: n->a = nz(n, n->a | read8(n, a)); break;
    case AND: n->a = nz(n, n->a & read8(n, a)); break;
    case EOR: n->a = nz(n, n->a ^ read8(n, a)); break;
    case ADC:
    case SBC: {
        value = read8(n, a) ^ (op == SBC ? 255 : 0);
        unsigned sum = n->a + value + (n->p & C);
        carry(n, sum > 255);
        n->p = (n->p & ~V) | (((n->a ^ sum) & (value ^ sum) & 128) >> 1);
        n->a = nz(n, sum);
        break;
    }
    case CMP: cmp(n, n->a, read8(n, a)); break;
    case CPX: cmp(n, n->x, read8(n, a)); break;
    case CPY: cmp(n, n->y, read8(n, a)); break;
    case BIT:
        value = read8(n, a);
        n->p = (n->p & ~(N | V | Z)) | (value & (N | V)) | ((value & n->a) ? 0 : Z);
        break;
    case ASL:
    case LSR:
    case ROL:
    case ROR: {
        int old_c = n->p & C;
        value = mode == ACC ? n->a : read8(n, a);
        if (op == ASL || op == ROL) {
            carry(n, value & 128);
            value = (value << 1) | (op == ROL ? old_c : 0);
        } else {
            carry(n, value & 1);
            value = (value >> 1) | (op == ROR ? old_c << 7 : 0);
        }
        if (mode == ACC) n->a = nz(n, value);
        else write8(n, a, nz(n, value));
        break;
    }
    case INC: write8(n, a, nz(n, read8(n, a) + 1)); break;
    case DEC: write8(n, a, nz(n, read8(n, a) - 1)); break;
    case INX: n->x = nz(n, n->x + 1); break;
    case INY: n->y = nz(n, n->y + 1); break;
    case DEX: n->x = nz(n, n->x - 1); break;
    case DEY: n->y = nz(n, n->y - 1); break;
    case LDA: n->a = nz(n, read8(n, a)); break;
    case LDX: n->x = nz(n, read8(n, a)); break;
    case LDY: n->y = nz(n, read8(n, a)); break;
    case STA: write8(n, a, n->a); break;
    case STX: write8(n, a, n->x); break;
    case STY: write8(n, a, n->y); break;
    case TAX: n->x = nz(n, n->a); break;
    case TAY: n->y = nz(n, n->a); break;
    case TSX: n->x = nz(n, n->s); break;
    case TXA: n->a = nz(n, n->x); break;
    case TXS: n->s = n->x; break;
    case TYA: n->a = nz(n, n->y); break;
    case PHA: push(n, n->a); break;
    case PHP: push(n, n->p | B); break;
    case PLA: n->a = nz(n, pop(n)); break;
    case PLP: n->p = (pop(n) & ~B) | U; break;
    case CLC: n->p &= ~C; break;
    case CLD: n->p &= ~D; break;
    case CLI: n->p &= ~I; break;
    case CLV: n->p &= ~V; break;
    case SEC: n->p |= C; break;
    case SED: n->p |= D; break;
    case SEI: n->p |= I; break;
    case JMP: n->pc = a; break;
    case JSR: save_pc(n, n->pc - 1); n->pc = a; break;
    case RTS: n->pc = restore_pc(n) + 1; break;
    case RTI: n->p = (pop(n) & ~B) | U; n->pc = restore_pc(n); break;
    case BRK: ++n->pc; interrupt(n, 0xfffe, B); break;
    case NOP: break;
    default: n->fault = byte; --n->pc; return 0;
    }
    return cost;
}

int nes_load(nes_t *n, const uint8_t *rom, size_t length)
{
    if (!n || !rom) return NES_INVALID;
    if (length < 16) return NES_SHORT;
    if (rom[0] != 'N' || rom[1] != 'E' || rom[2] != 'S' || rom[3] != 26)
        return NES_INVALID;
    unsigned prg = rom[4], chr = rom[5], flags = rom[6];
    if ((flags & 0xf0) || rom[7] || prg < 1 || prg > 2 || chr > 1 || rom[8] > 1)
        return NES_UNSUPPORTED;
    unsigned offset = 16 + ((flags & 4) ? 512 : 0);
    if (length < offset + prg * 16384 + chr * 8192) return NES_SHORT;

    memset(n, 0, sizeof(*n));
    if (flags & 4) memcpy(n->save + 0x1000, rom + 16, 512);
    memcpy(n->prg, rom + offset, prg * 16384);
    if (prg == 1) memcpy(n->prg + 16384, n->prg, 16384);
    if (chr) memcpy(n->chr, rom + offset + prg * 16384, 8192);
    else n->chr_ram = 1;
    for (int i = 0; i < 4; ++i) {
        int page = (flags & 8) ? i : (flags & 1) ? (i & 1) : (i >> 1);
        n->nt[i] = page * 1024;
    }
    for (int b = 0; b < 256; ++b)
        for (int k = 0; k < 8; ++k)
            n->spread[b] |= ((b >> (7 - k)) & 1) << (2 * k);

    update_colors(n);
    n->p = U | I;
    n->s = 0xfd;
    n->pc = pointer(n, 0xfffc);
    n->noise = 1;
    n->cycles = 7;
    n->dots = 21;
    return NES_OK;
}

int nes_frame(nes_t *n, uint8_t buttons)
{
    n->pad = buttons;
    /* Preserve instruction overshoot and 1/3-cycle residue across frames. */
    unsigned audio = 0;
    for (int line = 0; line < 262; ++line) {
        if (line == 0) n->status = 0;
        else if (line <= 240) draw_scanline(n, line - 1);
        else if (line == 242) {
            n->status |= 128;
            if (n->ctrl & 128) n->nmi = 1;
        }
        /* DMA already charges n->cycles. Convert the complete line's
         * elapsed CPU cycles to PPU dots once, keeping fractional carry. */
        uint32_t start = n->cycles;
        int due = 341 - n->dots;
        uint32_t budget = due > 0 ? (unsigned)(due + 2) / 3 : 0;
        while (n->cycles - start < budget) {
            unsigned cost = cpu_step(n);
            if (!cost) {
                n->dots = 3 * (int)(n->cycles - start) - due;
                return NES_OPCODE;
            }
            n->cycles += cost;
        }
        n->dots = 3 * (int)(n->cycles - start) - due;
        if (n->mask & 24) {
            if (!line) n->v = n->t;
            else if (line <= 240) next_row(n);
        }
        apu_tick(n);
        unsigned end = (unsigned)(line + 1) * NES_SAMPLES / 262;
        /* Inactive channels advance no phase. Still emit every silent sample. */
        uint32_t lengths;
        __builtin_memcpy(&lengths, n->length, sizeof lengths);
        if (lengths) {
            while (audio < end) n->samples[audio++] = audio_sample(n);
        } else {
            while (audio < end) n->samples[audio++] = 0;
        }
    }
    return NES_OK;
}

uint32_t nes_hash(const nes_t *n)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < NES_WIDTH * NES_HEIGHT; ++i) {
        h = (h ^ (n->pixels[i] & 255)) * 16777619u;
        h = (h ^ (n->pixels[i] >> 8)) * 16777619u;
    }
    return h;
}
