/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MINE_PARTY_STATE_H
#define MINE_PARTY_STATE_H

#include <stdint.h>

enum { SEATS = 4, MAX_ORES = 25, ORE_KINDS = 14, ROUNDS = 3, TICKS_PER_SECOND = 25 };
enum { ANCHOR_Y = 30, PLATFORM_Y = 40 };
enum { LOBBY, COUNTDOWN, PLAY, BREAK, FINAL };
enum { AIM, OUT, BACK };
enum { CREATE = 1, JOIN, START, FIRE, RETURN_LOBBY };

typedef struct {
    uint8_t status, y, hook, carried, age;
    uint16_t anchor, x, score, round_score, points;
} seat_t;

typedef struct {
    uint16_t x;
    uint8_t y, kind;
} ore_t;

typedef struct {
    uint8_t you, host, phase, round, interrupted, ore_count, bg;
    uint16_t timer, tick;
    char code[5];
    seat_t seats[SEATS];
    ore_t ores[MAX_ORES];
} snapshot_t;

enum { SOLO_SCREEN, HOME_SCREEN, ADDRESS_SCREEN, CODE_SCREEN, CONNECT_SCREEN, ROOM_SCREEN };
enum {
    NONE, EDIT_ADDRESS, OPEN_CODE, CREATE_ROOM, JOIN_ROOM, CLOSE_SCREEN, CONFIRM,
    ERASE, CLEAR, EXIT_APP, START_MATCH, FIRE_HOOK, BACK_TO_LOBBY,
    KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9, KEY_DOT, KEY_COLON
};

typedef struct {
    int page;
    const char *address, *entry, *notice;
    snapshot_t current, previous;
    uint32_t received_at, notice_until, now;
} screen_t;

void view_draw(const screen_t *screen);
int view_hit(const screen_t *screen, int x, int y);
int active_seats(const snapshot_t *snapshot);
int view_frame_mix(const screen_t *screen);

int party_active(void);
void party_open(void);
void party_update(void);
void party_draw(void);
void party_touch(int x, int y);
void party_key(unsigned key);
void party_stop(void);

#endif
