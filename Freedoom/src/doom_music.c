/* SPDX-License-Identifier: GPL-3.0-or-later */

#include <aster_imports.h>

#include "i_sound.h"
#include "w_wad.h"

enum { POLL_MS = 120, START_GRACE_MS = 1500 };

static const lumpinfo_t *playing_song;
static uint32_t last_poll, started_at;
static bool available, looping, session_open, session_paused, playback_seen;
static bool app_suspended, game_paused;
static int music_volume = 127;

static bool song_name(const lumpinfo_t *song, char name[9])
{
    if (!song || song->name[0] != 'D' || song->name[1] != '_')
        return false;
    unsigned i = 0;
    for (; i < sizeof(song->name) && song->name[i]; ++i) {
        const char c = song->name[i];
        if (c >= 'A' && c <= 'Z')
            name[i] = c + ('a' - 'A');
        else if (c == '_' || (c >= '0' && c <= '9'))
            name[i] = c;
        else
            return false;
    }
    name[i] = 0;
    return i > 2;
}

static bool wants_pause(void)
{
    return app_suspended || game_paused || music_volume == 0;
}

static void start_file(void)
{
    char name[9], path[48];
    if (!song_name(playing_song, name)) {
        playing_song = NULL;
        return;
    }

    aster_stat_t info = {.size = sizeof(info), .version = 1};
    snprintf(path, sizeof(path), "/sd/freedoom-music/%s.mp3", name);
    int rc = aster_fs_stat(path, strlen(path), &info, sizeof(info));
    if (rc == ASTER_ENOENT) {
        snprintf(path, sizeof(path), "/assets/music/%s.mp3", name);
        rc = aster_fs_stat(path, strlen(path), &info, sizeof(info));
    }
    if (rc >= 0)
        rc = (info.mode & ASTER_STAT_DIR) || info.filesize < 4 ? ASTER_ECORRUPT :
             aster_audio_start_file(path, strlen(path));
    if (rc == ASTER_EAGAIN || rc == ASTER_EBUSY)
        return;
    if (rc < 0) {
        aster_printf("FREEDOOM_MUSIC_UNAVAILABLE path=%s rc=%d\n", path, rc);
        playing_song = NULL;
        return;
    }

    session_open = true;
    session_paused = playback_seen = false;
    started_at = aster_time_now_ms();
    aster_printf("FREEDOOM_MUSIC_START track=%s loop=%u path=%s\n", name, (unsigned)looping, path);
}

static void sync_pause(void)
{
    if (!session_open)
        return;

    const bool pause = wants_pause();
    if (pause == session_paused)
        return;

    const int rc = pause ? aster_audio_pause() : aster_audio_resume();
    if (rc >= 0) {
        session_paused = pause;
        started_at = aster_time_now_ms();
    }
}

static void stop_song(void)
{
    if (session_open)
        aster_audio_stop();
    playing_song = NULL;
    session_open = session_paused = playback_seen = game_paused = false;
}

void freedoom_music_suspend(bool suspended)
{
    app_suspended = suspended;
    sync_pause();
}

void freedoom_music_shutdown(void)
{
    stop_song();
    available = false;
}

static boolean init(void)
{
    aster_audio_info_t info = {.size = sizeof(info), .version = 1};
    available = aster_audio_get_info(&info, sizeof(info)) >= 0;
    return available;
}

static void set_volume(int volume)
{
    // The background player exposes a device-wide volume control. Keep the
    // game's mute toggle local so other audio retains its own level.
    music_volume = volume;
    sync_pause();
}

static void pause_song(void)
{
    game_paused = true;
    sync_pause();
}

static void resume_song(void)
{
    game_paused = false;
    sync_pause();
}

static void *register_song(void *data, int len)
{
    if (!available || !data || len < 14 || memcmp(data, "MThd", 4) != 0)
        return NULL;
    for (unsigned i = 0; i < numlumps; ++i) {
        lumpinfo_t *entry = &lumpinfo[i];
        char name[9];
        if (entry->cache == data && entry->size == len && song_name(entry, name))
            return entry;
    }
    return NULL;
}

static void unregister_song(void *handle)
{
    if (handle && handle == playing_song)
        stop_song();
}

static void play_song(void *handle, boolean repeat)
{
    stop_song();
    playing_song = handle;
    looping = repeat != 0;
    last_poll = aster_time_now_ms();
    if (playing_song && !wants_pause())
        start_file();
}

static boolean music_is_playing(void)
{
    return session_open;
}

static void poll(void)
{
    if (!playing_song)
        return;
    const uint32_t now = aster_time_now_ms();
    if (now - last_poll < POLL_MS)
        return;
    last_poll = now;
    sync_pause();
    if (wants_pause())
        return;
    if (!session_open) {
        start_file();
        return;
    }

    aster_audio_state_t state = {.size = sizeof(state), .version = 2};
    if (aster_audio_get_state(&state, sizeof(state)) < 0)
        return;
    if (state.state == ASTER_AUDIO_PLAYING || state.state == ASTER_AUDIO_PAUSED) {
        if (!playback_seen && (state.msec_done || state.bytes_done)) {
            char name[9];
            if (song_name(playing_song, name))
                aster_printf("FREEDOOM_MUSIC_PLAYING track=%s elapsed_ms=%u\n", name, state.msec_done);
            playback_seen = true;
        }
        return;
    }
    if (!playback_seen && now - started_at < START_GRACE_MS)
        return;

    session_open = session_paused = false;
    if (playback_seen && looping)
        start_file();
    else
        playing_song = NULL;
}

static snddevice_t devices[] = {SNDDEVICE_SB, SNDDEVICE_ADLIB, SNDDEVICE_GENMIDI};

music_module_t DG_music_module = {
    .sound_devices = devices,
    .num_sound_devices = arrlen(devices),
    .Init = init,
    .Shutdown = freedoom_music_shutdown,
    .SetMusicVolume = set_volume,
    .PauseMusic = pause_song,
    .ResumeMusic = resume_song,
    .RegisterSong = register_song,
    .UnRegisterSong = unregister_song,
    .PlaySong = play_song,
    .StopSong = stop_song,
    .MusicIsPlaying = music_is_playing,
    .Poll = poll,
};
