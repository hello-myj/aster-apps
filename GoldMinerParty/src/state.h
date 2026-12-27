/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MINE_PARTY_STATE_H
#define MINE_PARTY_STATE_H
#include "party.h"

enum { GUIDE_PAGES = 4 };
enum { SOLO_SCREEN, HOME_SCREEN, NET_SCREEN, ADDRESS_SCREEN, CODE_SCREEN, CONNECT_SCREEN,
       ROOM_SCREEN, GUIDE_SCREEN, STATS_SCREEN };
enum {
    NONE, EDIT_ADDRESS, OPEN_CODE, CREATE_ROOM, CLOSE_SCREEN, CONFIRM, ERASE, CLEAR,
    CLASSIC, PRACTICE, SHARED, NETWORK, GUIDE, STATS, NEXT_GUIDE, PREV_GUIDE,
    START_MATCH, BACK_TO_LOBBY, PAUSE_MENU, KEEP_PLAYING, LEAVE_ROOM, TOGGLE_MUSIC,
    TOGGLE_FX, NEXT_MODE, NEXT_TIME, NEXT_ROUNDS, NEXT_SKILL, NEXT_PAIRS,
    SLOT_1, SLOT_2, SLOT_3, SLOT_4,
    KIT_1, KIT_2, KIT_3, KIT_4, OTHER_1, OTHER_2, OTHER_3, OTHER_4,
    KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9, KEY_DOT, KEY_COLON,
    USE_DIRECT, USE_SERVER
};

typedef struct {
    uint32_t magic, matches, record, wins, catches;
    uint8_t combo, music, sounds, reserved;
    char address[24];
    uint32_t generation, checksum;
} profile_t;

typedef struct {
    int page, guide, local, menu, reconnect, save_failed;
    int direct;
    char direct_code[9];
    const char *entry, *notice;
    snapshot_t current, previous;
    profile_t profile;
    uint16_t aim_frame[SEATS];
    uint32_t received_at, notice_until, now, changed_at;
} screen_t;

extern const char *const errors[RULE_CHANGED + 1];
void view_draw(const screen_t *screen);
int view_hit(const screen_t *screen, int x, int y);
int view_frame_mix(const screen_t *screen);
int view_bomb(const screen_t *s, int id, int x, int y);
int win_state(const snapshot_t *s, int id);

int party_active(void);
void party_open(void);
void party_update(void);
void party_draw(void);
void party_touch(int x, int y);
int party_press(int x, int y);
void party_key(unsigned key);
void party_stop(void);
void party_resume(void);
void party_music(int desired, uint32_t now);
void party_effects_prepare(void);
void party_raid_effect(int won);

#endif
