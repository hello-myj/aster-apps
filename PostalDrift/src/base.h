#pragma once
#include <aster_imports.h>
#include <stdbool.h>
#include <stdint.h>
#include "../tools/music/fx.h"
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define FOR(i, n) for (int i = 0; i < (int)(n); ++i)
#define PATH(x) "/assets/res/" x
#define format(buf, ...) aster_snprintf(buf, sizeof(buf), __VA_ARGS__)
static inline int min(int x, int y) {
    return x < y ? x : y;
}
static inline int max(int x, int y) {
    return x > y ? x : y;
}
static inline int clamp(int x, int l, int h) {
    return min(max(l, x), h);
}
static inline int mag(int v) {
    return v < 0 ? -v : v;
}
static inline int sign(int v) {
    return (v > 0) - (v < 0);
}
static inline float low(float x, float y) {
    return x < y ? x : y;
}
static inline float high(float x, float y) {
    return x > y ? x : y;
}
static inline float limit(float x, float l, float h) {
    return low(high(l, x), h);
}
static inline float absf(float v) {
    return __builtin_fabsf(v);
}
static inline int nearest(float v) {
    return (int)(v + (v < 0 ? -.5f : .5f));
}
static inline float mix(float a, float b, float t) {
    return a + (b - a) * t;
}
static inline float approach(float a, float b, float dv) {
    return a + limit(b - a, -dv, dv);
}
static inline int wave(int a) {
    // A turn has 1024 phases. This parabolic sine is used for idle animation.
    int x = a & 511, n = (x * (512 - x) + 32) >> 6;
    return a & 512 ? -n : n;
}
static inline uint32_t noise(uint32_t k) {
    k ^= k >> 16;
    k *= 0x7feb352du;
    k ^= k >> 15;
    k *= 0x846ca68bu;
    return k ^ (k >> 16);
}

enum { DISTRICTS = 6, CARS = 7, ORDERS = 36, REMIX = 18, TOUCH_SLOTS = 5, FRAME_HZ = 30 };
enum { LEFT, RIGHT, UP, DOWN, DRIFT, POWER, OK, BACK, NEXT, RETRY };
enum { THEME = 24, SONGS = 25 };
enum {
    FX_OFF = 1,
    RADIO_OFF = 2,
    MOTOR_OFF = 4,
    REDUCE = 8,
    GHOST = 16,
    TUTORIAL_DONE = 32,
    NO_VOCALS = 64,
    DASH_CAM = 128
};
typedef struct {
    uint32_t magic, serial;
    int cleared, car, credit, flags;
    int paint[CARS], owned[CARS], gear[3], equipped;
    int stars[ORDERS + REMIX], best[ORDERS + REMIX];
    int quests[DISTRICTS], endings, meters, record, drifts, letters, passes, combo, top;
    int last, slows, flawless, wins, trips, cassette, style_best;
    int collection[DISTRICTS];
    int short_best[ORDERS + REMIX]; // Times from the shorter 1.0 routes, for display only.
    uint32_t crc;
} Save;
extern Save save;
static inline bool cockpit(void) {
    return (save.flags & DASH_CAM) != 0;
}
bool read_file(const char *path, int off, void *dst, int n);
void store(void);
uint32_t crc32(const void *p, unsigned bytes);
bool write_file(const char *path, void *src, int bytes);
void play_fx(int id, int pitch, int gain);
static inline void cue(int id) {
    play_fx(id, 65536, 39800);
}
void music(int id);
void engine(int pitch, int gain);
int music_time(void);
int music_track(void);
int music_length(void);
