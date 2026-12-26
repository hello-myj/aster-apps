/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster_imports.h>
#include <opus.h>
#include "codec.h"

/* Recording and playback never overlap. Reinitialize for each direction. */
static _Alignas(16) uint8_t state[65536];
static int16_t voice[SAMPLES];
uint8_t packet[MAX_PACKET];
int16_t decoded[MAX_DECODED];
static uint32_t rate, channels, used, weight, playback_rate;
static int32_t sum;

void codec_clear(void)
{
    memset(state, 0, sizeof(state));
    memset(voice, 0, sizeof(voice));
    memset(packet, 0, sizeof(packet));
    memset(decoded, 0, sizeof(decoded));
    used = weight = sum = 0;
}

int capture_setup(uint32_t hz, uint32_t count)
{
    if (hz < 16000 || hz > 48000 || !count || count > 2 ||
        (unsigned)opus_encoder_get_size(1) > sizeof(state))
        return ASTER_ENOTSUP;
    OpusEncoder *enc = (OpusEncoder *)state;
    if (opus_encoder_init(enc, 16000, 1, OPUS_APPLICATION_VOIP) ||
        opus_encoder_ctl(enc, OPUS_SET_BITRATE(18000)) ||
        opus_encoder_ctl(enc, OPUS_SET_COMPLEXITY(0)) ||
        opus_encoder_ctl(enc, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE)))
        return ASTER_EIO;
    rate = hz;
    channels = count;
    used = weight = sum = 0;
    return 0;
}

/* Area-average over each output sample. Carry the fractional input frame
 * across calls (e.g. 44.1 kHz) and never consume beyond one 60 ms packet. */
unsigned capture_limit(void)
{
    return used == SAMPLES ? 0 : ((SAMPLES - used) * rate - weight + 15999) / 16000;
}

int capture_feed(const int16_t *src, unsigned frames)
{
    if (frames > capture_limit())
        return ASTER_EINVAL;
    while (frames--) {
        int32_t value = *src++;
        if (channels == 2)
            value = (value + *src++) / 2;
        uint32_t remaining = 16000;
        if (weight + remaining >= rate) {
            sum += (int32_t)(rate - weight) * value;
            voice[used++] = (int16_t)(sum / (int32_t)rate);
            remaining -= rate - weight;
            sum = weight = 0;
        }
        weight += remaining;
        sum += (int32_t)remaining * value;
    }
    return 0;
}

int capture_encode(int final)
{
    if (used < SAMPLES && !final)
        return 0;
    if (weight && used < SAMPLES)
        voice[used++] = (int16_t)(sum / (int32_t)weight);
    if (!used)
        return 0;
    memset(voice + used, 0, (SAMPLES - used) * sizeof(voice[0]));
    used = 0;
    int n = opus_encode((OpusEncoder *)state, voice, SAMPLES, packet, sizeof(packet));
    return n > 0 ? n : ASTER_EIO;
}

int speaker_setup(unsigned hz)
{
    if ((hz != 16000 && hz != 24000 && hz != 48000) ||
        (unsigned)opus_decoder_get_size(1) > sizeof(state))
        return ASTER_ENOTSUP;
    playback_rate = hz;
    return opus_decoder_init((OpusDecoder *)state, hz, 1) ? ASTER_EIO : 0;
}

int speaker_decode(const uint8_t *src, unsigned bytes)
{
    if (!bytes || bytes > ASTER_WS_MESSAGE_LIMIT)
        return ASTER_EPROTO;
    int n = opus_decode((OpusDecoder *)state, src, bytes, decoded, playback_rate * 120 / 1000, 0);
    return n > 0 ? n : ASTER_EPROTO;
}

/* No hardware I/O. Exercise both halves with a synthetic stepped signal. */
int codec_check(void)
{
    uint32_t start = aster_time_now_ms();
    if (capture_setup(48000, 2) || capture_limit() != 2880)
        return ASTER_EIO;
    for (unsigned i = 0; i < 2880; ++i) {
        int16_t pair[2] = {(int16_t)((i % 128) * 32 - 2048), 0};
        if (capture_feed(pair, 1))
            return ASTER_EIO;
    }
    int n = capture_encode(0);
    uint32_t encoded = aster_time_now_ms();
    if (n <= 0 || speaker_setup(24000))
        return ASTER_EIO;
    int samples = speaker_decode(packet, n);
    uint32_t end = aster_time_now_ms();
    int audible = 0;
    for (int i = 0; i < samples; ++i)
        audible |= decoded[i] != 0;
    codec_clear();
    aster_logf(ASTER_LOG_INFO, "XZ codec 60ms bytes=%d samples=%d enc_ms=%u dec_ms=%u",
               n, samples, encoded - start, end - encoded);
    return samples == 1440 && audible ? 0 : ASTER_EIO;
}
