/* White-box CPU and PPU tests, using the very same implementation as the app.
 * Compile this file and demo.c. The implementation is included here so that
 * a single-instruction test does not need to expose a debugger API in builds. */
#include "../src/nes.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static nes_t n;
static uint8_t image[NES_MAX_SIZE];

static void load_blank(void)
{
    memset(image, 0, sizeof image);
    memcpy(image, "NES\x1a\x01", 5);
    image[16 + 0x3ffd] = 0x80;
    assert(nes_load(&n, image, 16400) == NES_OK);
}

static void loading(void)
{
    load_blank();
    assert(n.pc == 0x8000 && n.chr_ram);
    assert(nes_load(&n, NULL, 16) == NES_INVALID);
    for (size_t len = 0; len < 16400; ++len)
        assert(nes_load(&n, image, len) == NES_SHORT);
    image[0] = 'A';
    assert(nes_load(&n, image, sizeof image) == NES_INVALID);
    image[0] = 'N';
    image[7] = 8;
    assert(nes_load(&n, image, sizeof image) == NES_UNSUPPORTED);
    image[7] = 0;
    image[6] = 16;
    assert(nes_load(&n, image, sizeof image) == NES_UNSUPPORTED);
    image[6] = 5;
    image[4] = 2;
    image[5] = 1;
    image[16] = 99;
    image[528] = 77;
    image[528 + 16384] = 33;
    image[528 + 32768] = 11;
    assert(nes_load(&n, image, sizeof image - 1) == NES_SHORT);
    assert(nes_load(&n, image, sizeof image) == NES_OK);
    assert(read8(&n, 0x7000) == 99 && read8(&n, 0x8000) == 77 && read8(&n, 0xc000) == 33);
    ppu_write(&n, 0, 88);
    assert(ppu_read(&n, 0) == 11);
    ppu_write(&n, 0x2000, 99);
    assert(ppu_read(&n, 0x2800) == 99 && ppu_read(&n, 0x2400) == 0);
    image[6] = 8;
    assert(nes_load(&n, image, sizeof image) == NES_OK);
    for (int i = 0; i < 4; ++i) assert(n.nt[i] == 1024 * i);
    load_blank();
    write8(&n, 0x0804, 11);
    assert(read8(&n, 0x1804) == 11);
    write8(&n, 0x8000, 22);
    assert(!read8(&n, 0x8000) && !read8(&n, 0xc000));
}

static unsigned step(uint8_t op, uint8_t lo, uint8_t hi)
{
    n.pc = 0x8000;
    n.prg[0] = op;
    n.prg[1] = lo;
    n.prg[2] = hi;
    return cpu_step(&n);
}

static void opcodes(void)
{
    static const uint16_t documented[16] = {
        0x6763, 0x6363, 0x7773, 0x6363, 0x7763, 0x6363, 0x7763, 0x6363,
        0x7572, 0x2773, 0x7777, 0x7773, 0x7773, 0x6363, 0x7773, 0x6363
    };
    int count = 0;
    for (int op = 0; op < 256; ++op) {
        load_blank();
        unsigned cycles = step(op, 0, 0);
        if ((documented[op >> 4] >> (op & 15)) & 1) {
            assert(cycles >= 2 && cycles <= 7);
            ++count;
        } else {
            assert(cycles == 0 && n.pc == 0x8000 && n.fault == op);
        }
    }
    assert(count == 151);
    load_blank();
    n.prg[0] = 0x02;
    assert(nes_frame(&n, 0) == NES_OPCODE && n.pc == 0x8000);
}

static void arithmetic(void)
{
    load_blank();
    for (int sub = 0; sub < 2; ++sub) {
        for (int a = 0; a < 256; ++a) {
            for (int v = 0; v < 256; ++v) {
                for (int c = 0; c < 2; ++c) {
                    n.a = a;
                    n.p = U | D | c;
                    assert(step(sub ? 0xe9 : 0x69, v, 0) == 2);
                    int full = sub ? a - v - !c : a + v + c;
                    int signed_full = (int8_t)a + (sub ? -(int8_t)v - !c : (int8_t)v + c);
                    int overflow = signed_full > 127 || signed_full < -128;
                    int carry_out = sub ? full >= 0 : full > 255;
                    assert(n.a == (uint8_t)full);
                    assert(n.p == (U | D | carry_out | (overflow ? V : 0) |
                                   (n.a ? 0 : Z) | (n.a & N)));
                }
            }
        }
    }
    n.a = 0x81;
    n.p = U;
    assert(step(0x2a, 0, 0) == 2 && n.a == 2 && (n.p & C));
    assert(step(0x6a, 0, 0) == 2 && n.a == 0x81 && !(n.p & C));
    n.ram[9] = 0xc0;
    n.a = 0x0f;
    assert(step(0x24, 9, 0) == 3 && (n.p & (N | V | Z)) == (N | V | Z));
}

static void addressing(void)
{
    load_blank();
    n.x = 2; n.y = 3;
    n.ram[0xff] = 0xfe;
    n.ram[0] = 3;
    n.ram[1] = 66;
    n.ram[0x3fe] = 55;
    n.ram[0x401] = 88;
    assert(step(0xb5, 255, 0) == 4 && n.a == 66);       /* zero page X */
    assert(step(0xa1, 253, 0) == 6 && n.a == 55);       /* (zp,X) */
    assert(step(0xb1, 255, 0) == 6 && n.a == 88);       /* (zp),Y + page */
    assert(step(0xbd, 0xfc, 3) == 4 && n.a == 55);
    assert(step(0xbd, 0xff, 3) == 5 && n.a == 88);
    assert(step(0x9d, 0xfc, 3) == 5 && n.ram[0x3fe] == 88);
    n.ram[0x2ff] = 0x23;
    n.ram[0x200] = 0xf8;
    n.ram[0x300] = 0x90;
    assert(step(0x6c, 255, 2) == 5 && n.pc == 0xf823);
    n.p = U;
    assert(step(0xd0, 0xfd, 0) == 4 && n.pc == 0x7fff);
    assert(step(0xd0, 0xfe, 0) == 3 && n.pc == 0x8000);
    assert(step(0xf0, 0xfd, 0) == 2 && n.pc == 0x8002);
    const unsigned flags[] = {N, V, C, Z};
    for (int i = 0; i < 4; ++i) {
        for (int set = 0; set < 2; ++set) {
            n.p = U | (set ? flags[i] : 0);
            for (int sense = 0; sense < 2; ++sense) {
                int taken = set == sense;
                uint8_t opcode = 0x10 + i * 64 + sense * 32;
                assert(step(opcode, 0xfd, 0) == (taken ? 4u : 2u));
                assert(n.pc == (taken ? 0x7fff : 0x8002));
                assert(step(opcode, 0x7f, 0) == (taken ? 3u : 2u));
                assert(n.pc == (taken ? 0x8081 : 0x8002));
            }
        }
    }
    n.p = U;
    assert(step(0x20, 0x10, 0x80) == 6 && n.pc == 0x8010 && n.s == 0xfb);
    n.prg[16] = 0x60;
    assert(cpu_step(&n) == 6 && n.pc == 0x8003 && n.s == 0xfd);
    n.prg[0x7fff] = 0x90;
    n.prg[0x1000] = 0x40;
    assert(step(0, 0, 0) == 7 && n.pc == 0x9000 && n.s == 0xfa);
    assert(n.ram[0x1fb] & B);
    assert(cpu_step(&n) == 6 && n.pc == 0x8002 && n.p == U);
    n.nmi = 1;
    n.irq = 1;
    n.prg[0x7ffb] = 0x91;
    n.prg[0x1100] = 0x40;
    assert(cpu_step(&n) == 7 && n.pc == 0x9100 && !(n.ram[0x1fb] & B));
    assert(cpu_step(&n) == 6 && n.pc == 0x8002);
    assert(cpu_step(&n) == 7 && n.pc == 0x9000 && (n.p & I));
}

static void video(void)
{
    load_blank();
    ppu_write(&n, 0x2401, 0xee);
    assert(ppu_read(&n, 0x3001) == 0xee && ppu_read(&n, 0x2801) == 0);
    write8(&n, 0x2006, 0x20);
    write8(&n, 0x3ffe, 1);
    assert(read8(&n, 0x2007) == 0);
    assert(read8(&n, 0x2007) == 0xee);
    write8(&n, 0x2006, 0x3f);
    write8(&n, 0x2006, 0x10);
    write8(&n, 0x2007, 0x31);
    assert(ppu_read(&n, 0x3f00) == 0x31);
    write8(&n, 0x2005, 0x0b);
    n.status = 0xc0;
    assert(read8(&n, 0x2002) == 0xcb && !n.second && n.status == 0x40);
    assert(n.fine_x == 3);
    n.v = 0x73a0; n.t = 0x40f;
    next_row(&n);
    assert(n.v == 0xc0f);
    n.v = 0x73e0;
    next_row(&n);
    assert(n.v == 0x40f);
    memset(n.ram + 512, 255, 256);
    n.ram[512] = 0; n.ram[513] = 1; n.ram[514] = 0; n.ram[515] = 0;
    write8(&n, 0x4014, 2);
    assert(n.cycles == 521 && n.oam_addr == 0);
    n.fine_x = 0; n.v = 0;
    n.status = 0;
    ppu_write(&n, 0x3f01, 0x12);
    ppu_write(&n, 0x3f11, 0x23);
    ppu_write(&n, 0, 0x80);
    ppu_write(&n, 16, 0x80);
    write8(&n, 0x2001, 0x1e);
    draw_row(&n, 1);
    assert(n.pixels[256] == colors[0x23] && n.status == 64);
    n.oam[2] = 32;
    draw_row(&n, 1);
    assert(n.pixels[256] == colors[0x12]);
    n.oam[2] = 64;
    draw_row(&n, 1);
    assert(n.pixels[263] == colors[0x23]);
    n.oam[2] = 128;
    n.ctrl = 32;
    ppu_write(&n, 4096 + 16 + 7, 0x80);
    draw_row(&n, 1);
    assert(n.pixels[256] == colors[0x23]);
    write8(&n, 0x2001, 0x18);
    draw_row(&n, 1);
    assert(n.pixels[256] == colors[0x31]);
    memset(n.oam, 0, 36);
    draw_row(&n, 1);
    assert(n.status & 32);
}

/* Cover clipped tiles, palette changes between scanlines, and the sprite
 * priority bit when two sprites overlap a non-transparent background. */
static void scrolling(void)
{
    load_blank();
    ppu_write(&n, 0, 0x55);
    ppu_write(&n, 8, 0x33);
    for (int i = 0; i < 4; ++i) ppu_write(&n, 0x3f00 + i, 0x20 + i);
    write8(&n, 0x2001, 0x0a);
    for (int fine = 0; fine < 8; ++fine) {
        n.fine_x = fine;
        ppu_write(&n, 0x3f01, 0x11 + fine);
        draw_row(&n, fine);
        for (int x = 0; x < 256; ++x) {
            int ink = (x + fine) & 3;
            assert(n.pixels[fine * 256 + x] == colors[ink == 1 ? 0x11 + fine : 0x20 + ink]);
        }
    }
    write8(&n, 0x2001, 0x0b);
    draw_row(&n, 8);
    assert(n.pixels[8 * 256 + 2] == colors[0x10]);
    memset(n.oam, 255, sizeof n.oam);
    memset(n.oam, 0, 8);
    n.oam[1] = n.oam[5] = 1;
    n.oam[2] = 32;
    ppu_write(&n, 16, 0xff);
    ppu_write(&n, 0x3f11, 0x26);
    write8(&n, 0x2001, 0x1e);
    draw_row(&n, 1);
    assert(n.pixels[256] == colors[0x23]);
    assert(n.pixels[257] == colors[0x26]);
    assert(n.status & 64);
    n.status = 0;
    write8(&n, 0x2001, 0x1c);
    draw_row(&n, 1);
    assert(n.pixels[256] == colors[0x26] && !(n.status & 64));
}

/* Render the same row with and without reuse. Clear the reference pixels
 * first, and check status on a fresh scan as well as on a repeated one. */
static void compare_row(int y)
{
    static nes_t raw;
    raw = n;
    raw.status = 0x80;
    memset(raw.pixels + 256 * y, 0xaa, 512);
    draw_row(&raw, y);
    for (int repeat = 0; repeat < 2; ++repeat) {
        n.status = 0x80;
        draw_scanline(&n, y);
        assert(raw.status == n.status);
        assert(!memcmp(n.pixels + 256 * y, raw.pixels + 256 * y, 512));
    }
}

static void row_reuse(void)
{
    load_blank();
    for (int i = 0; i < 32; ++i) ppu_write(&n, 0x3f00 + i, 0x10 + i);
    for (int i = 0; i < 8; ++i) {
        ppu_write(&n, i, 0x81 + i);
        ppu_write(&n, 16 + 8 + i, 0xff);
        ppu_write(&n, 4096 + i, 0xf0);
    }
    write8(&n, 0x2001, 0x0a);
    compare_row(1);
    compare_row(2);
    ppu_write(&n, 0, 0xff);
    compare_row(1);
    compare_row(2); /* The change also invalidates rows not drawn yet. */
    ppu_write(&n, 0x2000, 1);
    compare_row(1);
    ppu_write(&n, 0x23c0, 0x55);
    compare_row(1);
    ppu_write(&n, 0x3f06, 0x2a);
    compare_row(1);
    for (int x = 0; x < 8; ++x) {
        n.fine_x = x;
        compare_row(1);
    }
    n.v = 0x701f;
    compare_row(1);
    write8(&n, 0x2000, 16);
    compare_row(1);
    const uint8_t masks[] = {8, 9, 11, 0, 0x1e};
    for (unsigned i = 0; i < sizeof masks; ++i) {
        write8(&n, 0x2001, masks[i]);
        compare_row(1);
    }
    n.fine_x = n.v = 0;
    write8(&n, 0x2000, 0);
    memset(n.ram + 512, 255, 256);
    write8(&n, 0x4014, 10); /* mirrored page 2 */
    compare_row(1);
    compare_row(9);
    assert(n.row_key[1] && n.row_key[9]);
    write8(&n, 0x2003, 0);
    for (int i = 0; i < 4; ++i) write8(&n, 0x2004, 0);
    compare_row(1);
    assert(n.status & 64);
    compare_row(9);
    assert(!(n.status & 64));
    write8(&n, 0x2000, 32);
    compare_row(9);
    assert(n.status & 64);
    memset(n.ram + 512, 0, 36);
    write8(&n, 0x4014, 2); /* OAMADDR = 4, wrapped DMA */
    compare_row(1);
    assert((n.status & 0x60) == 32);
    write8(&n, 0x2003, 0);
    write8(&n, 0x4014, 2);
    compare_row(1);
    assert((n.status & 0x60) == 0x60);
    memset(n.ram + 512, 255, 256);
    write8(&n, 0x4014, 2);
    compare_row(1);
    assert(n.row_key[1]);
    load_blank();
    assert(!n.row_key[1]);
    write8(&n, 0x2001, 0x1e);
    compare_row(1);
}

static void pad_and_audio(void)
{
    load_blank();
    n.pad = 0xa5;
    write8(&n, 0x4016, 1);
    assert(read8(&n, 0x4016) == 65 && read8(&n, 0x4016) == 65);
    write8(&n, 0x4016, 0);
    for (int i = 0; i < 8; ++i) assert((read8(&n, 0x4016) & 1) == ((n.pad >> i) & 1));
    assert(read8(&n, 0x4016) == 65);
    assert(!audio_sample(&n));
    for (int i = 0; i < 4; ++i) {
        write8(&n, 0x4015, 1 << i);
        write8(&n, 0x4000 + 4 * i, 0xbf);
        write8(&n, 0x4002 + 4 * i, 86);
        write8(&n, 0x4003 + 4 * i, 0x10);
        for (int k = 0; k < 66; ++k) apu_tick(&n);
        assert(read8(&n, 0x4015) == ((1 << i) | (i == 3 ? 64 : 0)));
        assert(read8(&n, 0x4015) == 1 << i);
        int positive = 0, negative = 0;
        for (int k = 0; k < NES_SAMPLES; ++k) {
            int sample = audio_sample(&n);
            positive += sample > 0; negative += sample < 0;
        }
        assert(positive && negative);
    }
    write8(&n, 0x4015, 0);
    assert(audio_sample(&n) == 0);
    n.prg[0] = 0x4c; n.prg[1] = 0; n.prg[2] = 0x80;
    memset(n.samples, 0x77, sizeof n.samples);
    assert(nes_frame(&n, 0) == NES_OK);
    for (int i = 0; i < NES_SAMPLES; ++i) assert(n.samples[i] == 0);
}

static void run_card(unsigned frames)
{
    nes_demo(image);
    assert(nes_load(&n, image, NES_DEMO_SIZE) == 0);
    clock_t begin = clock();
    for (unsigned i = 0; i < frames; ++i) {
        assert(nes_frame(&n, 0) == 0);
        if (i == 3) assert(nes_hash(&n) == 0xf40e742fu);
    }
    double elapsed = (double)(clock() - begin) / CLOCKS_PER_SEC;
    uint32_t result = nes_hash(&n);
    printf("host frames=%u ms=%.2f fps=%.2f cycles=%u hash=%08x\n", frames, elapsed * 1000,
           elapsed ? frames / elapsed : 0.0, (unsigned)n.cycles, (unsigned)result);
    if (frames == 240) {
        assert(result == 0xe708183bu);
        assert(n.cycles >= 7147360 && n.cycles <= 7147366);
        assert(nes_frame(&n, NES_RIGHT | NES_A) == 0);
        assert(n.ram[2] == (NES_RIGHT | NES_A) && n.ram[0] == 37);
        assert(n.oam[0x21] == 8 && n.oam[0x3d] == 8 && n.oam[0x25] == 9);
    }
}

int main(int argc, char **argv)
{
    unsigned frames = 240;
#ifdef NDEBUG
#error "Core tests must be built with assertions enabled."
#endif
    if (argc > 1) {
        char *end = NULL;
        unsigned long value = strtoul(argv[1], &end, 10);
        if (argc != 2 || !value || *end || value > 100000) return 2;
        frames = (unsigned)value;
    }
    loading();
    opcodes();
    arithmetic();
    addressing();
    video();
    scrolling();
    row_reuse();
    pad_and_audio();
    run_card(frames);
    puts("PASS  NROM, CPU, PPU, pad, APU, ORBIT");
    return 0;
}
