/* SPDX-License-Identifier: GPL-3.0-or-later
 * Reuse the existing controller sequence. Only counters and hashes leave RAM. */
#define main cartridge_test_main
#include "tests/cartridge.c"
#undef main

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    FILE *in = fopen(argv[1], "rb");
    if (!in) return 2;
    size_t len = fread(rom, 1, sizeof rom, in);
    int failed = ferror(in);
    fclose(in);
    if (failed || len > NES_MAX_SIZE || nes_load(&machine, rom, len)) return 2;

    FILE *out = fopen(argv[2], "wb");
    if (!out) return 2;
    for (int frame = 0; frame < 216000; ++frame) {
        if (nes_frame(&machine, buttons(frame % FRAMES))) {
            fprintf(stderr, "Failed at frame %d\n", frame + 1);
            return 1;
        }
        uint32_t pcm = 2166136261u;
        for (size_t i = 0; i < sizeof machine.samples; ++i)
            pcm = (pcm ^ ((const unsigned char *)machine.samples)[i]) * 16777619u;
        uint32_t record[] = {nes_hash(&machine), machine.cycles, pcm};
        if (fwrite(record, sizeof record, 1, out) != 1) return 1;
    }
    return fclose(out) != 0;
}
