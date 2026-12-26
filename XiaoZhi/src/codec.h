/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef XIAOZHI_CODEC_H
#define XIAOZHI_CODEC_H
#include <stdint.h>

enum { SAMPLES = 960, MAX_PACKET = 512, MAX_DECODED = 5760 };
extern uint8_t packet[MAX_PACKET];
extern int16_t decoded[MAX_DECODED];

int capture_setup(uint32_t rate, uint32_t channels);
unsigned capture_limit(void);
int capture_feed(const int16_t *src, unsigned frames);
int capture_encode(int final);
int speaker_setup(unsigned rate);
int speaker_decode(const uint8_t *src, unsigned bytes);
int codec_check(void);
void codec_clear(void);
#endif
