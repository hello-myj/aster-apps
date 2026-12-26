/* SPDX-License-Identifier: GPL-3.0-or-later
 * Reference runner for the same core. stdin is one verified cartridge,
 * stdout is a sequence of 600 uint32 frame checksums on a little-endian host. */
#include <stdio.h>
#include <stdint.h>
#include <mgba-util/crc32.h>

extern uint32_t cartridge[];
int lab_init(unsigned);
const uint16_t *lab_frame(unsigned);
void lab_stop(void);

int main(int argc, char **argv)
{
    (void)argv;
    if (fread(cartridge, 1, 827676, stdin) != 827676 || fgetc(stdin) != EOF) return 1;
    if (lab_init(827676)) return 2;
    for (unsigned i = 0; i < 600; ++i) {
        /* Classify the button intervals independently of the guest runner. */
        unsigned buttons = 0;
        if (argc == 2) {
            if (i >= 120 && i < 130) buttons |= 8;
            if ((i >= 170 && i < 180) || (i >= 210 && i < 220) ||
                (i >= 250 && i < 540)) buttons |= 1;
            if (i >= 300 && i < 340) buttons |= 16;
            if (i >= 250 && i < 540 && i % 18 < 7) buttons |= 2;
        }
        const uint16_t *frame = lab_frame(buttons);
        if (!frame) return 3;
        uint32_t sum = doCrc32(frame, 240 * 160 * 2);
        if (fwrite(&sum, sizeof(sum), 1, stdout) != 1) return 4;
    }
    lab_stop();
    return 0;
}
