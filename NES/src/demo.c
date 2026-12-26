/* ORBIT. A diagnostic program assembled into a 16 KiB NROM image.
 * The host builds the cartridge, then all animation and input run on the 6502. */
#include "nes.h"
#include "letters.h"
#if defined(__wasm__)
#include <aster_libc.h>
#else
#include <string.h>
#endif

unsigned nes_glyph(unsigned c, unsigned y)
{
    static const unsigned char shapes[][7] = {
        {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {15,16,16,16,16,16,15},
        {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
        {15,16,16,23,17,17,15}, {17,17,17,31,17,17,17}, {31,4,4,4,4,4,31},
        {7,2,2,2,2,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17}, {17,25,25,21,19,19,17}, {14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14}, {0,0,0,0,0,6,6}, {1,1,2,4,8,16,16},
        {0,0,0,31,0,0,0}, {4,8,16,31,16,8,4}, {4,2,1,31,1,2,4},
        {0,0,0,0,0,0,31}, {14,17,1,2,4,0,4}
    };
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c >= 'A' && c <= 'Z') return shapes[c - 'A'][y];
    if (c >= '0' && c <= '9') return shapes[26 + c - '0'][y];
    if (c == ' ') return 0;
    return shapes[c == '.' ? 36 : c == '/' ? 37 : c == '-' ? 38 :
                  c == '<' ? 39 : c == '>' ? 40 : c == '_' ? 41 : 42][y];
}

static int label(const char *s, int x, int y, int scale)
{
    if (x < 0 || y < 0 || y >= 7 * scale) return 0;
    for (x /= scale; *s; ++s, x -= 6)
        if (x < 6) return x < 5 && (nes_glyph(*s, y / scale) & (16 >> x));
    return 0;
}

static int magnitude(int x) { return x < 0 ? -x : x; }

static int field(int x, int y)
{
    /* Pad monitor in the lower strip. */
    if (y >= 192) {
        if (y == 192) return 1;
        if (x < 16 || x >= 240) return 0;
        int slot = (x - 16) / 28, dx = (x - 16) % 28;
        if (y >= 216 && y < 224 && dx >= 10 && dx < 18) return 1;
        if (y >= 202 && y < 209)
            return (nes_glyph("ABSTUDLR"[slot], y - 202) & (dx < 11 || dx > 15 ? 0 : 16 >> (dx - 11))) ? 3 : 0;
        return 0;
    }
    if (y >= 128) {
        int ridge = magnitude((x & 63) - 32);
        if (y >= 174 + magnitude(((x + 10) & 31) - 16) / 2) return 1;
        if (y >= 139 + ridge) return y < 143 + ridge ? 3 : (x & 32) ? 1 : 2;
        if (y >= 133 + magnitude(((x + 31) & 63) - 32)) return 1;
        return 0;
    }
    if (x < 112) {
        if (label("ORBIT", x - 16, y - 20, 3)) return y < 33 ? 3 : 2;
        if (label("TEST CARD", x - 17, y - 51, 1)) return 3;
    } else {
        int u = (x & ~1) - 184, v = (y & ~1) - 66;
        int d2 = u * u + v * v;
        int slope = v + u * 3 / 8;
        int ring = u * u + 20 * slope * slope;
        if ((slope >= 0 || d2 > 1600) && ring > 2650 && ring <= 4356)
            return ring > 3550 ? 2 : 3;
        if (d2 <= 1600) {
            if (d2 > 1400 && u + v < 0) return 3;
            if ((u + 12) * (u + 12) + (v + 8) * (v + 8) > 1300) return 1;
            return ((v - u / 4 + 64) & 15) < 3 ? 1 : 2;
        }
    }
    unsigned star = ((unsigned)(x >> 3) * 31 + (y >> 3) * 17) % 41;
    int dist = magnitude((x & 7) - 4) + magnitude((y & 7) - 4);
    if (star == 0 && dist < 3) return dist ? 2 : 3;
    return star < 5 && !dist ? 3 : 0;
}

static void put_dot(uint8_t *pattern, int x, int y, int ink)
{
    pattern[y] |= (ink & 1) << (7 - x);
    pattern[y + 8] |= (ink >> 1) << (7 - x);
}

static void scenery(uint8_t *map, uint8_t *chr)
{
    unsigned count = 0;
    uint16_t index[512] = {0};
    for (int y = 0; y < 240; y += 8) {
        for (int x = 0; x < 256; x += 8) {
            uint8_t pixels[16] = {0};
            for (int dy = 0; dy < 8; ++dy)
                for (int dx = 0; dx < 8; ++dx)
                    put_dot(pixels, dx, dy, field(x + dx, y + dy));
            unsigned h = 0;
            for (int i = 0; i < 16; ++i) h = h * 31 + pixels[i];
            h &= 511;
            while (index[h] && memcmp(chr + (index[h] - 1) * 16, pixels, 16))
                h = (h + 1) & 511;
            if (!index[h] && count < 256) {
                memcpy(chr + count * 16, pixels, 16);
                index[h] = ++count;
            }
            map[y * 4 + x / 8] = index[h] ? index[h] - 1 : 0;
            if (!((x | y) & 15)) {
                unsigned pal = y >= 192 ? 0 : y >= 128 ? 3 : x >= 112 ? 1 : 0;
                map[960 + (y / 32) * 8 + x / 32] |= pal << ((x & 16 ? 2 : 0) + (y & 16 ? 4 : 0));
            }
        }
    }

    /* Sprite bank: a 24x16 survey craft, exhaust and status lamps. */
    static const char ship[][25] = {
        "          33            ",
        "         3333           ",
        "        333333          ",
        "  2    33322233         ",
        "  22  3332222233        ",
        "  22333333333333333     ",
        "  23333333333333333333  ",
        "  3333333333333333333333",
        "  122222222222222222221 ",
        "  111122211111111111    ",
        "  11  12111111          ",
        "  1  121111             ",
        "    1211                ",
        "   111                  ",
        "   1                    ",
        "                        "
    };
    uint8_t *bank = chr + 4096;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 24; ++x)
            if (ship[y][x] > '0')
                put_dot(bank + 16 * (x / 8 + 3 * (y / 8)), x & 7, y & 7, ship[y][x] - '0');
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) {
            if (magnitude(y - 4) <= x / 3) put_dot(bank + 6 * 16, x, y, y == 4 ? 3 : 2);
            if (magnitude(y - 4) <= (x - 3) / 4 && x > 3) put_dot(bank + 7 * 16, x, y, 2);
            if (x && x < 7 && y && y < 7) put_dot(bank + 8 * 16, x, y, 2);
        }
}

/* Opcodes and little-endian operands, emitted together so that the repeated
 * initialization and OAM writes can be expressed as loops in C. */
#define EMIT(...) do { \
    const uint8_t bytes[] = { __VA_ARGS__ }; \
    for (unsigned k = 0; k < sizeof bytes; ++k) *out++ = bytes[k]; \
} while (0)
#define IMM(v) EMIT(0xa9, (v))
#define STA(a) EMIT(0x8d, (a) & 255, (a) >> 8)

void nes_demo(uint8_t rom[NES_DEMO_SIZE])
{
    static const uint8_t palette[32] = {
        0x01,0x11,0x2c,0x30, 0x01,0x14,0x25,0x37,
        0x01,0x02,0x15,0x27, 0x01,0x0f,0x11,0x2c,
        0x01,0x16,0x2c,0x30, 0x01,0x16,0x27,0x37,
        0x01,0x0a,0x2a,0x30, 0x01,0x15,0x25,0x30
    };
    memset(rom, 0, NES_DEMO_SIZE);
    memcpy(rom, "NES\x1a\x01\x01", 6);
    uint8_t *prg = rom + 16;
    scenery(prg + 0x1000, prg + 16384);
    memcpy(prg + 0x600, palette, sizeof palette);
    for (int i = 0; i < 256; ++i) {
        prg[0x700 + i] = magnitude(i - 128) / 2;
        prg[0x800 + i] = magnitude((i & 63) - 32) / 3;
    }

    /* Reset at $8000. Wait for two vertical blanks, then fill VRAM. */
    uint8_t *out = prg;
    EMIT(0x78,0xd8,0xa2,0xff,0x9a);   /* SEI CLD LDX #$ff TXS */
    IMM(0); STA(0x2000); STA(0x2001);
    EMIT(0x85,0x02,0x85,0x03);         /* pad and tick */
    IMM(0x40); STA(0x4017);
    IMM(9); STA(0x4015);
    for (int i = 0; i < 2; ++i) EMIT(0x2c,0x02,0x20,0x10,0xfb);
    IMM(0x3f); STA(0x2006);
    IMM(0); STA(0x2006);
    EMIT(0xa2,0, 0xbd,0,0x86, 0x8d,7,0x20, 0xe8, 0xe0,32, 0xd0,0xf5);
    IMM(0x20); STA(0x2006);
    IMM(0); STA(0x2006);
    EMIT(0xa2,0);
    for (int page = 0x90; page <= 0x93; ++page)
        EMIT(0xbd,0,page, 0x8d,7,0x20, 0xe8, 0xd0,0xf7);
    IMM(0xff);
    EMIT(0x9d,0,2, 0xe8,0xd0,0xfa);   /* Hide unused sprites. */
    for (int i = 0; i < 7; ++i) {
        IMM(i); STA(0x201 + 4 * i);
        IMM(i == 6); STA(0x202 + 4 * i);
    }
    for (int i = 0; i < 8; ++i) {
        IMM(215); STA(0x220 + 4 * i);
        IMM(2); STA(0x222 + 4 * i);
        IMM(26 + 28 * i); STA(0x223 + 4 * i);
    }
    IMM(36); EMIT(0x85,0);              /* ship origin X, Y */
    IMM(84); EMIT(0x85,1);
    IMM(0); STA(0x2005); STA(0x2005);
    IMM(0x88); STA(0x2000);
    /* Real instructions run in the foreground during the performance test. */
    unsigned loop = (unsigned)(out - prg);
    EMIT(0xe6,7, 0x4c,loop & 255,0x80 + (loop >> 8));

    /* NMI at $8200. Read A, B, Select, Start, Up, Down, Left, Right. */
    out = prg + 0x200;
    IMM(1); STA(0x4016);
    IMM(0); STA(0x4016);
    EMIT(0xa2,8, 0xad,0x16,0x40, 0x4a, 0x66,2, 0xca, 0xd0,0xf7);
    EMIT(0xe6,3, 0xa6,3);              /* INC tick, LDX tick */
    for (int i = 0; i < 4; ++i)
        EMIT(0xa5,2, 0x29,16 << i, 0xf0,2, i & 1 ? 0xe6 : 0xc6, i < 2);
    EMIT(0xbd,0,0x87,0x18,0x65,0,0x85,4); /* X = origin + sweep[tick] */
    EMIT(0xbd,0,0x88,0x18,0x65,1,0x85,5);
    for (int i = 0; i < 7; ++i) {
        EMIT(0xa5,4, 0x18,0x69, i == 6 ? 250 : (i % 3) * 8);
        STA(0x203 + 4 * i);
        EMIT(0xa5,5, 0x18,0x69, i == 6 ? 3 : (i / 3) * 8);
        STA(0x200 + 4 * i);
    }
    EMIT(0xa5,3,0x4a,0x4a,0x29,1,0x09,6); STA(0x219);
    EMIT(0xa5,2,0x85,6);
    for (int i = 0; i < 8; ++i) {
        /* A pressed lamp has tile 8, an unlit lamp has blank tile 9. */
        EMIT(0xa5,6,0x29,1,0x49,9); STA(0x221 + i * 4);
        EMIT(0x46,6);
    }

    /* A short launch chirp and manual pulse/noise button tests. */
    EMIT(0xa5,2,0x29,1,0xd0,4,0xe0,1,0xd0,15);
    IMM(0x82); STA(0x4000);
    IMM(0x97); STA(0x4002);
    IMM(0x18); STA(0x4003);
    EMIT(0xa5,2,0x29,2,0xf0,15);
    IMM(0x02); STA(0x400c);
    IMM(0x08); STA(0x400e);
    IMM(0x18); STA(0x400f);
    IMM(0); STA(0x2003);
    IMM(2); STA(0x4014);
    IMM(0x1e); STA(0x2001);
    EMIT(0x40);                         /* RTI */

    prg[0x3ffa] = 0; prg[0x3ffb] = 0x82;
    prg[0x3ffc] = 0; prg[0x3ffd] = 0x80;
    prg[0x3ffe] = 0; prg[0x3fff] = 0x85;
    prg[0x500] = 0x40;
}
