/* SPDX-License-Identifier: GPL-3.0-or-later */

#include <stdlib.h>

#include <aster_imports.h>

#include "deh_str.h"
#include "i_sound.h"
#include "w_wad.h"
#include "z_zone.h"

enum {
    EFFECT_COUNT = 4,
    PCM_BYTES = 65536,
    WAV_HEADER = 44,
    DMX_HEADER = 8,
    DMX_PAD = 16,
    DMX_MAX_BYTES = 1024 * 1024,
    UNITY_Q16 = 65536,
};

typedef struct {
    uint32_t handle, started, duration, pitch, gain;
    int lump, pan, owner, voice;
} Voice;

typedef struct {
    uint8_t *data;
    uint32_t bytes, duration, pitch;
    int pan;
} Wave;

static Voice voices[EFFECT_COUNT];
static boolean sfx_prefix;
static unsigned next_voice;
static unsigned played;

static int clamp(int value, int low, int high)
{
    if (value < low)
        return low;
    return value > high ? high : value;
}

static uint32_t read_le(const uint8_t *data, unsigned bytes)
{
    uint32_t value = 0;
    for (unsigned i = 0; i < bytes; ++i)
        value |= (uint32_t)data[i] << (i * 8);
    return value;
}

static void write_le(uint8_t *data, uint32_t value, unsigned bytes)
{
    for (unsigned i = 0; i < bytes; ++i) {
        data[i] = (uint8_t)value;
        value >>= 8;
    }
}

static void wav_header(uint8_t *wav, uint32_t bytes, uint32_t rate, unsigned channels)
{
    memcpy(wav, "RIFF\0\0\0\0WAVEfmt ", 16);
    write_le(wav + 4, bytes + WAV_HEADER - 8, 4);
    write_le(wav + 16, 16, 4);
    write_le(wav + 20, 1, 2);
    write_le(wav + 22, channels, 2);
    write_le(wav + 24, rate, 4);
    write_le(wav + 28, rate * channels * 2, 4);
    write_le(wav + 32, channels * 2, 2);
    write_le(wav + 34, 16, 2);
    memcpy(wav + 36, "data", 4);
    write_le(wav + 40, bytes, 4);
}

static Wave encode_wave(const uint8_t *data, uint32_t length, int separation)
{
    const uint32_t count = read_le(data + 4, 4);
    const uint32_t rate = read_le(data + 2, 2);
    if (read_le(data, 2) != 3 || !rate || count <= 48 || count > length - DMX_HEADER)
        return (Wave){0};

    // DMX discards the 16 padding samples at either end.
    const uint8_t *samples = data + DMX_HEADER + DMX_PAD;
    const uint32_t source_frames = count - 2 * DMX_PAD;
    const unsigned channels = source_frames <= PCM_BYTES / 4 ? 2 : 1;
    const uint32_t capacity = PCM_BYTES / (channels * 2);
    const uint32_t frames = source_frames < capacity ? source_frames : capacity;
    const uint32_t wav_rate = (uint32_t)clamp((int)((uint64_t)frames * rate / source_frames),
                                               8000, 48000);
    // A long clip can use all 32,768 mono frames. Pair resampling with
    // hardware pitch so the clip keeps its original duration.
    const uint64_t divisor = (uint64_t)source_frames * wav_rate;
    const uint32_t pitch = (uint32_t)(((uint64_t)frames * rate * UNITY_Q16 + divisor / 2) / divisor);
    if (pitch < UNITY_Q16 / 2 || pitch > UNITY_Q16 * 2)
        return (Wave){0};

    const uint32_t pcm_size = frames * channels * 2;
    uint8_t *wav = malloc(WAV_HEADER + pcm_size);
    if (!wav)
        return (Wave){0};
    wav_header(wav, pcm_size, wav_rate, channels);

    uint8_t *output = wav + WAV_HEADER;
    const uint64_t step = ((uint64_t)source_frames << 16) / frames;
    uint64_t position = 0;
    for (uint32_t i = 0; i < frames; ++i, position += step) {
        const uint32_t at = (uint32_t)(position >> 16);
        const int sample = ((int)samples[at] - 128) * 256;
        int value = sample;
        if (at + 1 < source_frames) {
            const int difference = (int)samples[at + 1] - samples[at];
            value += difference * (int)(position & 65535) / 256;
        }
        if (channels == 2) {
            write_le(output, (uint16_t)(value * (254 - separation) / 255), 2);
            write_le(output + 2, (uint16_t)(value * separation / 255), 2);
        } else {
            write_le(output, (uint16_t)(value / 2), 2);
        }
        output += channels * 2;
    }
    return (Wave){.data = wav, .bytes = WAV_HEADER + pcm_size,
                  .duration = (uint32_t)(((uint64_t)source_frames * 1000 + rate - 1) / rate),
                  .pitch = pitch, .pan = channels == 2 ? separation : -1};
}

static Wave read_wave(int lump, int separation)
{
    if (lump < 0 || (unsigned)lump >= numlumps)
        return (Wave){0};
    const int size = W_LumpLength((unsigned)lump);
    if (size < DMX_HEADER || size > DMX_MAX_BYTES)
        return (Wave){0};
    const uint8_t *data = W_CacheLumpNum(lump, PU_STATIC);
    const Wave wav = encode_wave(data, (uint32_t)size, separation);
    W_ReleaseLumpNum(lump);
    return wav;
}

static int sfx_lump(sfxinfo_t *sound)
{
    if (sound->link)
        sound = sound->link;
    const char *name = DEH_String(sound->name);
    char lump[9];
    unsigned i = 0;
    if (sfx_prefix) {
        lump[i++] = 'D';
        lump[i++] = 'S';
    }
    for (; i < sizeof(lump) - 1 && *name; ++i)
        lump[i] = *name++;
    lump[i] = '\0';
    return *name ? -1 : W_CheckNumForName(lump);
}

static uint32_t sound_gain(int volume)
{
    return (uint32_t)clamp(volume, 0, 127) * UNITY_Q16 / 127;
}

static void check_end(Voice *slot, uint32_t now)
{
    // The effect ABI exposes no playhead. Account for the published sample
    // duration and let Doom reap the finished logical channel on its next tic.
    if (slot->voice && now - slot->started >= slot->duration)
        slot->voice = 0;
}

static Voice *find_voice(int voice)
{
    if (voice <= 0)
        return NULL;
    const uint32_t now = aster_time_now_ms();
    for (unsigned i = 0; i < EFFECT_COUNT; ++i) {
        check_end(&voices[i], now);
        if (voices[i].voice == voice)
            return &voices[i];
    }
    return NULL;
}

static bool matches(const Voice *slot, int lump, int separation)
{
    return slot->handle && slot->lump == lump && (slot->pan < 0 || slot->pan == separation);
}

static Voice *choose_slot(int channel, int lump, int separation, uint32_t now)
{
    Voice *idle = NULL;
    Voice *oldest = &voices[0];
    for (unsigned i = 0; i < EFFECT_COUNT; ++i) {
        Voice *slot = &voices[i];
        check_end(slot, now);
        if (slot->voice && slot->owner == channel)
            return slot;
        if (!slot->voice && (!idle || matches(slot, lump, separation) ||
                             (!slot->handle && !matches(idle, lump, separation))))
            idle = slot;
        if (now - slot->started > now - oldest->started)
            oldest = slot;
    }
    return idle ? idle : oldest;
}

static bool unload(Voice *slot)
{
    if (slot->handle) {
        const int32_t rc = aster_audio_effect_unload(slot->handle);
        if (rc < 0 && rc != ASTER_EBADF)
            return false;
    }
    *slot = (Voice){0};
    return true;
}

void freedoom_sfx_stop_all(void)
{
    for (unsigned i = 0; i < EFFECT_COUNT; ++i) {
        Voice *slot = &voices[i];
        if (!unload(slot) && slot->handle) {
            aster_audio_effect_stop(slot->handle, 0);
            slot->voice = 0;
        }
    }
}

static int sfx_start(sfxinfo_t *sound, int channel, int volume, int separation)
{
    if (channel < 0)
        return -1;
    const int lump = sound->lumpnum;
    separation = clamp(separation, 0, 254);
    Voice *slot = choose_slot(channel, lump, separation, aster_time_now_ms());
    if (!matches(slot, lump, separation)) {
        const Wave wav = read_wave(lump, separation);
        if (!wav.data)
            return -1;
        const int32_t handle = unload(slot) ? aster_audio_effect_load_memory(wav.data, wav.bytes) :
                                              ASTER_EBUSY;
        free(wav.data);
        if (handle <= 0)
            return -1;
        *slot = (Voice){.handle = (uint32_t)handle, .duration = wav.duration,
                        .pitch = wav.pitch, .lump = lump, .pan = wav.pan};
    }

    const aster_audio_effect_play_desc_t desc = {.size = sizeof(desc), .version = 1,
        .pitch_q16 = slot->pitch, .gain_q16 = sound_gain(volume)};
    const int32_t rc = aster_audio_effect_play_ex(slot->handle, &desc, sizeof(desc));
    if (rc < 0)
        return -1;
    slot->started = aster_time_now_ms();
    slot->gain = desc.gain_q16;
    slot->owner = channel;
    next_voice = next_voice >= INT_MAX ? 1 : next_voice + 1;
    slot->voice = (int)next_voice;
    // Keep serial evidence of actual audio submission without logging every shot.
    if (played++ < 12)
        aster_printf("FREEDOOM_SFX_START lump=%d voice=%d ms=%u gain=%u\n", lump, slot->voice,
                     slot->duration, slot->gain);
    return slot->voice;
}

static void sfx_params(int voice, int volume, int separation)
{
    // Pan is baked into the initial stereo WAV. Aster supports gain ramps
    // on a playing effect, but changing its channels would restart it.
    (void)separation;
    Voice *slot = find_voice(voice);
    const uint32_t gain = sound_gain(volume);
    if (!slot || slot->gain == gain)
        return;
    const aster_audio_effect_params_t params = {.size = sizeof(params), .version = 1,
        .pitch_q16 = slot->pitch, .gain_q16 = gain, .ramp_ms = 5};
    if (aster_audio_effect_set_params(slot->handle, &params, sizeof(params)) >= 0)
        slot->gain = gain;
}

static void sfx_stop(int voice)
{
    Voice *slot = find_voice(voice);
    if (slot && aster_audio_effect_stop(slot->handle, 0) >= 0)
        slot->voice = 0;
}

static boolean sfx_playing(int voice)
{
    return find_voice(voice) != NULL;
}

static boolean sfx_init(boolean use_prefix)
{
    aster_audio_info_t info = {.size = sizeof(info), .version = 1};
    if (aster_audio_get_info(&info, sizeof(info)) < 0)
        return false;
    sfx_prefix = use_prefix;
    return true;
}

static void sfx_update(void) {}

static snddevice_t devices[] = {
    SNDDEVICE_SB, SNDDEVICE_PAS, SNDDEVICE_GUS, SNDDEVICE_WAVEBLASTER,
    SNDDEVICE_SOUNDCANVAS, SNDDEVICE_AWE32,
};

sound_module_t DG_sound_module = {
    .sound_devices = devices,
    .num_sound_devices = sizeof(devices) / sizeof(devices[0]),
    .Init = sfx_init,
    .Shutdown = freedoom_sfx_stop_all,
    .GetSfxLumpNum = sfx_lump,
    .Update = sfx_update,
    .UpdateSoundParams = sfx_params,
    .StartSound = sfx_start,
    .StopSound = sfx_stop,
    .SoundIsPlaying = sfx_playing,
};
