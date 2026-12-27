#include "game.h"
static aster_handle_t surface;
static uint32_t last;
static bool suspended;
Save save;
enum { EARLY_SAVE = 0x50440100, SHORT_SAVE = 0x50440101, SIGNATURE = 0x50440110 };
static const char *const files[2] = {"/data/station-a.sav", "/data/station-b.sav"};
static bool io(const char *path, int offset, void *dst, int n, bool write) {
    aster_handle_t f;
    int flags = write ? ASTER_FS_O_WRONLY | ASTER_FS_O_CREAT | ASTER_FS_O_TRUNC : ASTER_FS_O_RDONLY;
    if (aster_fs_open(path, strlen(path), flags, &f) != ASTER_OK) return false;
    bool ok = offset == 0 || aster_fs_seek(f, offset, ASTER_FS_SEEK_SET) == ASTER_OK;
    while (ok && n > 0) {
        int count = min(n, 32768);
        int k = write ? aster_fs_write(f, dst, count) : aster_fs_read(f, dst, count);
        if (k <= 0 || k > count) {
            ok = false;
            break;
        }
        n -= k;
        dst = (uint8_t *)dst + k;
    }
    return aster_fs_close(f) == ASTER_OK && ok;
}
bool read_file(const char *path, int off, void *dst, int n) {
    return io(path, off, dst, n, false);
}
bool write_file(const char *path, void *src, int bytes) {
    return io(path, 0, src, bytes, true);
}
uint32_t crc32(const void *s, unsigned bytes) {
    uint32_t h = ~0u;
    for (unsigned i = 0; i < bytes; i++) {
        h ^= ((const uint8_t *)s)[i];
        FOR (j, 8) h = (h >> 1) ^ ((h & 1u) ? 0xedb88320u : 0);
    }
    return ~h;
}
static bool valid(const Save *s) {
    if (s->magic != SIGNATURE || s->crc != crc32(s, offsetof(Save, crc)) || (unsigned)s->car >= CARS ||
        (unsigned)s->cleared > ORDERS || s->car > s->cleared / 6 || (unsigned)s->last >= ORDERS ||
        (unsigned)s->equipped > 6 || (unsigned)s->slows > 2 || (unsigned)s->cassette > SONGS ||
        (unsigned)s->credit > 999999 || (unsigned)s->endings > 3)
        return false;
    FOR (i, CARS)
        if ((unsigned)s->paint[i] > 3 || !(s->owned[i] & bit(s->paint[i]))) return false;
    FOR (i, 3)
        if ((unsigned)s->gear[i] > 3) return false;
    FOR (i, DISTRICTS)
        if ((unsigned)s->quests[i] > 3 || (unsigned)s->collection[i] > 6000) return false;
    FOR (i, ORDERS + REMIX)
        if ((unsigned)s->stars[i] > 3 || (unsigned)s->best[i] > 200000 ||
            (unsigned)s->short_best[i] > 200000)
            return false;
    return true;
}
static void load(void) {
    save = (Save){.magic = SIGNATURE, .credit = 24, .slows = NORMAL};
    FOR (i, CARS) save.owned[i] = 1;
    FOR (i, 2) {
        Save s = {0};
        if (!read_file(files[i], 0, &s, 4)) continue;
        if (s.magic == EARLY_SAVE || s.magic == SHORT_SAVE) {
            // Migrate the highest valid serial without writing either slot.
            // New, longer stages must not compete with the short-course clock.
            int len = s.magic == EARLY_SAVE ? offsetof(Save, collection) : offsetof(Save, short_best);
            uint32_t old_crc;
            if (!read_file(files[i], 0, &s, len + 4)) continue;
            memcpy(&old_crc, (uint8_t *)&s + len, 4);
            if (old_crc != crc32(&s, len)) continue;
            memset((uint8_t *)&s + len, 0, sizeof s - len);
            memcpy(s.short_best, s.best, sizeof s.best);
            memset(s.best, 0, sizeof s.best);
            s.magic = SIGNATURE;
            s.crc = crc32(&s, offsetof(Save, crc));
        } else if (!read_file(files[i], 0, &s, sizeof s))
            continue;
        if (valid(&s) && s.serial > save.serial) save = s;
    }
}
void store(void) {
    ++save.serial;
    save.crc = crc32(&save, offsetof(Save, crc));
    v.failed = !io(files[save.serial & 1], 0, &save, sizeof save, true);
    if (v.failed) --save.serial;
}

typedef struct {
    int handle, id;
    uint32_t until;
} Channel;
static Channel voices[4];
static uint32_t bank[(FX_BYTES + 3) / 4];
static int bgm = -1, elapsed, length, probe, calls, errors;
static bool bank_ready, spinning;
static int last_pitch, last_gain;
static void unload(Channel *c) {
    if (c->handle > 0) aster_audio_effect_unload(c->handle);
    *c = (Channel){0};
}
// Voice four runs the engine continuously. Smooth parameter ramps track
// wheel speed; menu transitions return the voice to the common pool.
void engine(int pitch, int gain) {
    Channel *c = &voices[3];
    if (!pitch || !bank_ready || (save.flags & (FX_OFF | MOTOR_OFF))) {
        if (spinning) {
            aster_audio_effect_stop(c->handle, 70);
            c->until = aster_time_now_ms() + 70;
            spinning = false;
        }
        return;
    }
    pitch = clamp(pitch, 32768, 131072);
    if (bgm == THEME) gain = gain * 3 / 4;
    if (spinning) {
        if (mag(last_pitch - pitch) < 900 && mag(last_gain - gain) < 900) return;
        aster_audio_effect_params_t p = {
            .size = sizeof p, .version = 1, .pitch_q16 = pitch, .gain_q16 = gain, .ramp_ms = 87};
        if (aster_audio_effect_set_params(c->handle, &p, sizeof p) != ASTER_OK) errors++;
    } else {
        unsigned len = fx_start[FX_REV + 1] - fx_start[FX_REV];
        if (!c->handle || c->id != FX_REV) {
            unload(c);
            int h = aster_audio_effect_load_memory((uint8_t *)bank + fx_start[FX_REV], len);
            if (h <= 0) {
                errors++;
                return;
            }
            c->id = FX_REV;
            c->handle = h;
        }
        aster_audio_effect_play_desc_t d = {.size = sizeof d,
                                            .version = 1,
                                            .pitch_q16 = pitch,
                                            .gain_q16 = gain,
                                            .fade_in_ms = 86,
                                            .flags = ASTER_AUDIO_EFFECT_F_LOOP,
                                            .loop_start_frame = 473,
                                            .loop_end_frame = (len - 44) / 2 - 245,
                                            .crossfade_frames = 1076};
        if (aster_audio_effect_play_ex(c->handle, &d, sizeof d) != ASTER_OK) {
            errors++;
            return;
        }
        spinning = true;
        calls++;
    }
    last_pitch = pitch;
    last_gain = gain;
}
void play_fx(int id, int pitch, int gain) {
    if (!bank_ready || (unsigned)id >= FX_COUNT || save.flags & FX_OFF ||
        ((id == FX_REV || id == FX_SKID) && save.flags & MOTOR_OFF))
        return;
    // Leave room for the Mandarin voice. Preserve warning and countdown
    // transients; repeated revs and pickup sounds sit further back in the mix.
    if (bgm == THEME) {
        if (id == FX_COIN || id == FX_MAIL || id == FX_BOOST || id == FX_CHIME)
            gain = gain * 53 / 100;
        else if (id != FX_GO && id != FX_COUNTIN && id != FX_ERR)
            gain = gain * 74 / 100;
    }
    uint32_t now = aster_time_now_ms();
    int best = 0x7fffffff, slot = 0;
    FOR (i, COUNT(voices) - spinning) {
        Channel *c = voices + i;
        if (c->handle > 0 && c->id == id) {
            if (id == FX_BOOST && (int32_t)(c->until - now) > 160) return;
            slot = i;
            best = 0;
            break;
        }
        int left = c->handle ? (int32_t)(c->until - now) : -1000000;
        if (left < best) {
            best = left;
            slot = i;
        }
    }
    if (best > 0 && (id == FX_REV || id == FX_SKID)) return;
    Channel *c = voices + slot;
    unsigned length = fx_start[id + 1] - fx_start[id];
    if (!c->handle || c->id != id) {
        unload(c);
        int h = aster_audio_effect_load_memory((const uint8_t *)bank + fx_start[id], length);
        if (h <= 0) {
            errors++;
            return;
        }
        c->handle = h;
        c->id = id;
    }
    pitch = clamp(pitch, 32768, 131072);
    aster_audio_effect_play_desc_t d = {
        .size = sizeof d, .version = 1, .pitch_q16 = pitch, .gain_q16 = gain};
    if (aster_audio_effect_play_ex(c->handle, &d, sizeof d) == ASTER_OK) {
        calls++;
        c->until = now + ((length - 44u) * 1000u / 44100u * 65536u) / (unsigned)pitch;
    } else
        errors++;
}
int music_track(void) {
    return bgm;
}
int music_time(void) {
    return elapsed;
}
int music_length(void) {
    return length;
}
void music(int id) {
    if ((save.flags & RADIO_OFF) && v.scene != PLAYLIST && v.scene != TUNES &&
        !(v.scene == GALLERY && v.gallery_from == PLAYLIST))
        id = -1;
    if ((unsigned)id >= SONGS) id = -1;
    if (id == bgm) return;
    if (bgm >= 0) {
        engine(0, 0);
        aster_audio_stop();
    }
    bgm = -1;
    elapsed = length = 0;
    if (id < 0) return;
    char path[56];
    int n = format(path, PATH("snd/%02d.mp3"), id);
    if (aster_audio_start_file(path, n) == ASTER_OK) {
        bgm = id;
        probe = 500;
    } else
        aster_errfmt("Music unavailable %d", id);
}
static void audio_step(int dt) {
    if (bgm < 0 || (probe -= dt) > 0) return;
    probe = 100;
    aster_audio_state_t s = {.size = sizeof s, .version = 2};
    if (aster_audio_get_state(&s, sizeof s) != ASTER_OK) return;
    // A continuously looping engine can keep the mixer "playing" even
    // when the current MP3 has already ended. The stream clock still stops.
    if (s.state == ASTER_AUDIO_PLAYING) {
        elapsed = s.msec_done;
        length = s.msec_total;
        if (length == 0 || elapsed < length) return;
    }
    if (s.state == ASTER_AUDIO_IDLE || s.state == ASTER_AUDIO_PLAYING) {
        int track = bgm;
        engine(0, 0);
        bgm = -1;
        on_track_end(track);
    }
}
static void stats(uint32_t a, uint32_t b, uint32_t c, bool good) {
    static unsigned since, frames, draw_ms, present_ms, dropped;
    if ((v.scene != DRIVE && v.scene != TOWN) || c - since > 4000) {
        since = c;
        frames = draw_ms = present_ms = dropped = 0;
        return;
    }
    if (good)
        frames++;
    else
        dropped++;
    draw_ms += b - a;
    present_ms += c - b;
    if (c - since >= 3000) {
        int n = frames + dropped;
        aster_printf(
            "drift scene=%d route=%d ms=%u frames=%u fail=%u fps10=%u draw10=%u present10=%u sfx=%d/%d",
            v.scene, v.order, c - since, frames, dropped, frames * 10000 / (c - since), draw_ms * 10 / n,
            present_ms * 10 / n, calls, errors);
        since = c;
        frames = draw_ms = present_ms = dropped = 0;
    }
}
static void frame(void) {
    if (suspended) return;
    uint32_t now = aster_time_now_ms(), delta = now - last;
    last = now;
    int dt = delta > 150 ? 50 : (int)delta;
    tick(dt);
    audio_step(dt);
    if (!v.dirty) return;
    aster_surface_buffer_t b = {.size = sizeof b, .version = 1};
    if (aster_surface_acquire(surface, &b, sizeof b) != ASTER_OK || !b.ptr) return;
    uint32_t start = aster_time_now_ms();
    screen = b.ptr;
    stride = b.pitch / 2;
    draw();
    uint32_t t = aster_time_now_ms();
    v.dirty = aster_surface_present(surface) != ASTER_OK;
    stats(start, t, aster_time_now_ms(), !v.dirty);
}

ASTER_APP_EXPORT int aster_app_init(void) {
    aster_display_info_t info = {.size = sizeof info, .version = 1};
    if (aster_display_get_info(0, &info, sizeof info) < 0 || info.app_width != 480 ||
        info.app_height != 480)
        return -3;
    aster_surface_desc_t desc = {
        .size = sizeof desc, .version = 1, .width = 480, .height = 480, .format = ASTER_PIXEL_RGB565};
    if (aster_surface_create(&desc, sizeof desc, &surface) < 0) return -2;
    load();
    if (!art_init()) {
        aster_surface_destroy(surface);
        surface = 0;
        return -7;
    }
    bank_ready = read_file(PATH("snd/fx.bin"), 0, bank, FX_BYTES);
    if (!bank_ready) aster_errfmt("Effect bank unavailable");
    v.radio = THEME;
    v.order = next_order();
    v.region = zone_of(v.order);
    show(TITLE);
    last = aster_time_now_ms();
    aster_printf("Postal Drift 480x480. Postcards delivered %d", save.cleared);
    return aster_app_set_framerate(FRAME_HZ);
}
ASTER_APP_EXPORT void aster_app_event(const aster_event_t *e) {
    if (e->type == ASTER_EVENT_FRAME) frame();
    if (suspended) return;
    if (e->type == ASTER_EVENT_TOUCH && e->u.touch.slot < TOUCH_SLOTS)
        touch(e->u.touch.slot, e->u.touch.action, clamp(e->u.touch.x, 0, 479), clamp(e->u.touch.y, 0, 479));
    if (e->type == ASTER_EVENT_KEY) {
        // KEY_PAUSE from the desktop launcher on loss of foreground. Unlike
        // Escape this has no effect in menus or on an already paused drive.
        if (e->u.key.code == 119 && e->u.key.pressed) {
            if (live_drive()) pause_game();
            if (v.scene == FILM && !v.freeze) film_event(2);
        } else
            key_event(e->u.key.code, e->u.key.pressed);
    }
}
ASTER_APP_EXPORT void aster_app_pause(void) {
    if (suspended) return;
    clear_input();
    if (live_drive()) pause_game();
    if (v.scene == FILM) {
        v.freeze = true;
        v.hidden = false;
        engine(0, 0);
    }
    if (bgm >= 0) aster_audio_pause();
    suspended = true;
}
ASTER_APP_EXPORT void aster_app_resume(void) {
    if (!suspended) return;
    if (bgm >= 0) aster_audio_resume();
    suspended = false;
    v.dirty = true;
    last = aster_time_now_ms();
}
static void release(void) {
    if (bgm >= 0) {
        aster_audio_stop();
        bgm = -1;
    }
    FOR (i, COUNT(voices)) unload(voices + i);
    if (surface) {
        aster_surface_destroy(surface);
        surface = 0;
    }
}
ASTER_APP_EXPORT void aster_app_stop(void) {
    release();
}
ASTER_APP_EXPORT void aster_app_destroy(void) {
    release();
}
