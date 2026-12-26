/* SPDX-License-Identifier: MIT
 * Offline test for a user-supplied cartridge. No cartridge bytes are bundled.
 * Replay the same input twice and compare with a no-input run. */
#include "../src/nes.h"
#include <stdio.h>
#include <string.h>

enum { FRAMES = 600 };
static nes_t machine;
static uint8_t rom[NES_MAX_SIZE + 1];
static uint32_t reference[FRAMES];

static uint8_t buttons(int f)
{
    if (f >= 120 && f < 130) return NES_START;
    if (f >= 210 && f < 290) return NES_UP;
    if (f >= 290 && f < 330) return NES_RIGHT;
    if (f >= 330 && f < 425) return NES_UP | ((f % 18 < 6) ? NES_A : 0);
    if (f >= 450 && f < 530) return NES_B;
    if (f >= 540 && f < 548) return NES_SELECT;
    return 0;
}

int main(int argc, char **argv)
{
    int trace = argc == 3 && !strcmp(argv[2], "--hashes");
    if (argc != 2 && !trace) {
        fprintf(stderr, "Usage: cartridge path/to/game.nes [--hashes]\n");
        return 2;
    }
    FILE *in = fopen(argv[1], "rb");
    if (!in) { perror("cartridge"); return 2; }
    size_t len = fread(rom, 1, sizeof rom, in);
    int failed = ferror(in);
    fclose(in);
    if (failed || len > NES_MAX_SIZE) { fprintf(stderr, "Invalid size or read error\n"); return 2; }

    int changes = 0, diverged = 0;
    for (int run = 0; run < 3; ++run) {
        int rc = nes_load(&machine, rom, len);
        if (rc) { fprintf(stderr, "Load error %d\n", rc); return 1; }
        for (int f = 0; f < FRAMES; ++f) {
            rc = nes_frame(&machine, run == 2 ? 0 : buttons(f));
            if (rc) {
                fprintf(stderr, "Frame %d: error %d, pc=%04x opcode=%02x\n",
                        f, rc, machine.pc, machine.fault);
                return 1;
            }
            uint32_t h = nes_hash(&machine);
            if (!run) {
                reference[f] = h;
                changes += f && h != reference[f - 1];
            } else if (h != reference[f]) {
                if (run == 1 || f < 120) {
                    fprintf(stderr, "Replay diverged at frame %d\n", f);
                    return 1;
                }
                ++diverged;
            }
        }
    }
    printf("{\"frames_per_run\":%d,\"runs\":3,\"replay_equal\":true,\"changed_frames\":%d,"
           "\"input_affected_frames\":%d,\"before\":\"%08x\",\"after\":\"%08x\",\"final\":\"%08x\"",
           FRAMES, changes, diverged, reference[119], reference[300], reference[FRAMES-1]);
    if (trace) {
        printf(",\"hashes\":[");
        for (int i = 0; i < FRAMES; ++i) printf("%s%u", i ? "," : "", reference[i]);
        printf("]");
    }
    puts("}");
    /* Static images and noninteractive test ROMs may have zero differences.
     * Report these separately from execution errors and nondeterminism. */
    return 0;
}
