/* ChromaNightwalk - permanent progress: profile, save slots, upgrades, codex. */
#ifndef CN_META_H
#define CN_META_H

#include <stdbool.h>
#include <stdint.h>

#include "game.h"

#define CN_PROFILE_VERSION 1

typedef struct {
    uint32_t version;
    uint32_t seq;            /* +1 on every save; the newest valid slot wins */
    uint32_t pigment;        /* banked pigment */
    uint8_t upgrade[CN_UPGRADE_COUNT];
    uint8_t char_unlocked;   /* bit per CnCharId */
    uint8_t district_cleared;/* bit per district id (1..6) */
    uint8_t endless_best;
    uint8_t loadout_char;
    uint8_t loadout_weapon[CN_WEAPON_SLOTS];
    uint8_t loadout_weapon_lv[CN_WEAPON_SLOTS];
    uint8_t loadout_chip[CN_MAX_CHIPS];
    uint8_t loadout_chip_count;
    uint32_t weapon_owned;   /* bit per CnWeaponId */
    uint32_t chip_owned[2];  /* 40 chips */
    uint32_t seen_enemy[2];  /* 24 enemies */
    uint32_t seen_boss;
    uint32_t seen_chip[2];
    uint32_t seen_cg;
    uint32_t seen_story[2];  /* up to 64 story segments */
    uint8_t endings;         /* bit per ending 0..2 */
    uint32_t achievements;
    uint8_t music_vol, sfx_vol, shake, auto_fire, show_fps;
    uint32_t runs, wins, deaths, kills, breaks, pigment_total, revives, boss_no_hit;
    uint32_t best_combo, play_ms;
    uint32_t crc;            /* CRC32 of everything above */
} CnProfile;

extern CnProfile cn_profile;
extern int cn_meta_last_depth; /* Rooms completed in the current run. */

/* Load the newest valid slot (or start fresh). False when no slot was valid. */
bool cn_meta_load(void);
/* Write to the older slot and bump seq. */
bool cn_meta_save(void);
void cn_meta_reset(void); /* wipe progress (keeps settings) */

/* Sum of base upgrades, character passive and loadout chips.
 * cn_player_recalc_stats adds the current run's bonuses. */
void cn_meta_player_stats(int char_id, const uint8_t *chips, int chip_count, CnStats *out);
int cn_meta_upgrade_level(int id);
int cn_meta_upgrade_cost(int id);          /* price of the next level, -1 when maxed */
bool cn_meta_buy_upgrade(int id);
int cn_meta_chip_slots(void);              /* 3 + upgrades */
bool cn_meta_char_unlocked(int id);
bool cn_meta_district_unlocked(int id);    /* district 1 always; n+1 after clearing n */
bool cn_meta_weapon_owned(int id);
void cn_meta_grant_weapon(int id);
bool cn_meta_chip_owned(int id);
void cn_meta_grant_chip(int id);
void cn_meta_see_enemy(int id);
void cn_meta_see_boss(int id);
void cn_meta_see_chip(int id);
void cn_meta_see_cg(int id);
void cn_meta_see_story(int id);
bool cn_meta_story_seen(int id);
bool cn_meta_has_ending(int i);
void cn_meta_set_ending(int i);
void cn_meta_add_pigment(int amount);
void cn_meta_add_play_ms(uint32_t ms);
/* Fold a finished run into the profile. won: boss defeated. */
void cn_meta_run_finished(bool won, int district, const CnPlayer *player, uint32_t play_ms);
/* Evaluate every achievement; newly unlocked ones are queued. */
void cn_meta_check_achievements(void);
/* Take up to `max` newly unlocked achievement ids; returns the count. */
int cn_meta_take_unlocked(int *out, int max);
int cn_meta_stat_value(int stat); /* CnAchStat */

#endif
