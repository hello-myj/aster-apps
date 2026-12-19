#include "audio.h"

#include "game.h"
#include "platform.h"

#include <string.h>

static int g_music_pct;
static int g_sfx_pct;
static int g_track = CN_MUS_NONE;
static uint32_t g_last_cue[CN_SFX_COUNT];
static bool g_played_cue[CN_SFX_COUNT];

void cn_audio_init(void)
{
    g_music_pct = 70;
    g_sfx_pct = 80;
    g_track = CN_MUS_NONE;
    memset(g_last_cue, 0, sizeof(g_last_cue));
    memset(g_played_cue, 0, sizeof(g_played_cue));
}

void cn_sfx(int cue)
{
    if (cue < 0 || cue >= CN_SFX_COUNT || g_sfx_pct == 0)
        return;

    uint32_t gap = 90;
    if (cue == CN_SFX_SHOOT)
        gap = 70;
    else if (cue == CN_SFX_HIT || cue == CN_SFX_PICKUP)
        gap = 60;

    uint32_t now = cn_now;
    if (g_played_cue[cue] && now - g_last_cue[cue] < gap)
        return;

    g_last_cue[cue] = now;
    g_played_cue[cue] = true;
    cn_pl_sfx(cue);
}

void cn_music(int track)
{
    if (track < CN_MUS_NONE || track >= CN_MUS_COUNT || track == g_track)
        return;

    g_track = track;
    cn_pl_music(g_music_pct == 0 ? CN_MUS_NONE : g_track);
}

int cn_music_from_name(const char *name)
{
    static const char *const names[CN_MUS_COUNT] = {
        [CN_MUS_TITLE] = "title",
        [CN_MUS_HUB] = "hub",
        [CN_MUS_DISTRICT1] = "district1",
        [CN_MUS_DISTRICT2] = "district2",
        [CN_MUS_DISTRICT3] = "district3",
        [CN_MUS_DISTRICT4] = "district4",
        [CN_MUS_DISTRICT5] = "district5",
        [CN_MUS_BOSS] = "boss",
        [CN_MUS_ENDING] = "ending",
    };
    if (name) {
        for (int i = 0; i < CN_MUS_COUNT; ++i) {
            if (strcmp(name, names[i]) == 0)
                return i;
        }
    }
    return CN_MUS_NONE;
}

void cn_audio_set_volume(int music_pct, int sfx_pct)
{
    bool was_muted = g_music_pct == 0;
    g_music_pct = cn_clamp(music_pct, 0, 100);
    g_sfx_pct = cn_clamp(sfx_pct, 0, 100);

    if (g_music_pct == 0 && !was_muted)
        cn_pl_music(CN_MUS_NONE);
    else if (g_music_pct > 0 && was_muted && g_track != CN_MUS_NONE)
        cn_pl_music(g_track);
}

int cn_audio_music_volume(void)
{
    return g_music_pct;
}

int cn_audio_sfx_volume(void)
{
    return g_sfx_pct;
}

int cn_audio_current_music(void)
{
    return g_track;
}
