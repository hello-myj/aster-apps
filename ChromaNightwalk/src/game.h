/* ChromaNightwalk - shared game types and global state.
 *
 * Module headers (input.h, audio.h, world.h, combat.h, enemies.h, player.h,
 * run.h, meta.h, ui.h) declare the functions that operate on these types.
 */
#ifndef CN_GAME_H
#define CN_GAME_H

#include <stdbool.h>
#include <stdint.h>

#include "data/data_gen.h"
#include "platform.h"
#include "util.h"

/* --- palette (RGB565, constant expressions so they work in static data) --- */
#define CN_RGB(r, g, b) \
    ((uint16_t)(((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))))

#define CN_C_NIGHT CN_RGB(12, 10, 32)
#define CN_C_INK CN_RGB(16, 12, 28)
#define CN_C_DEEP CN_RGB(26, 20, 56)
#define CN_C_VIOLET CN_RGB(58, 34, 110)
#define CN_C_SLATE CN_RGB(72, 78, 110)
#define CN_C_STEEL CN_RGB(120, 124, 132)
#define CN_C_ASH CN_RGB(168, 172, 180)
#define CN_C_PAPER CN_RGB(236, 232, 220)
#define CN_C_WHITE CN_RGB(255, 255, 255)
#define CN_C_CYAN CN_RGB(0, 229, 255)
#define CN_C_MAGENTA CN_RGB(255, 0, 128)
#define CN_C_YELLOW CN_RGB(255, 221, 0)
#define CN_C_GREEN CN_RGB(0, 255, 140)
#define CN_C_ORANGE CN_RGB(255, 122, 0)
#define CN_C_PURPLE CN_RGB(150, 60, 255)
#define CN_C_RED CN_RGB(255, 40, 60)
#define CN_C_BLUE CN_RGB(40, 110, 255)

/* --- geometry ---------------------------------------------------------------
 * A room is one screen: 20x20 tiles of 24 px. Row 0 and column 0/19 are walls,
 * and the last two rows are always wall so the bottom strip can host the HUD
 * and the action buttons without hiding the fight. */
#define CN_TILE 24
#define CN_ROOM_COLS 20
#define CN_ROOM_ROWS 20
#define CN_PLAY_MIN_X (CN_TILE)
#define CN_PLAY_MAX_X (CN_SCREEN_W - CN_TILE)
#define CN_PLAY_MIN_Y (CN_TILE)
#define CN_PLAY_MAX_Y (CN_SCREEN_H - 2 * CN_TILE)
#define CN_PLAY_CX ((CN_PLAY_MIN_X + CN_PLAY_MAX_X) / 2)
#define CN_PLAY_CY ((CN_PLAY_MIN_Y + CN_PLAY_MAX_Y) / 2)

/* --- pools ----------------------------------------------------------------- */
#define CN_MAX_ENEMIES 48
#define CN_MAX_SHOTS 320
#define CN_MAX_ZONES 64
#define CN_MAX_PICKS 64
#define CN_MAX_PARTICLES 384
#define CN_MAX_POPUPS 40

/* --- chroma ---------------------------------------------------------------- */
static inline bool cn_hue_breaks(uint8_t attack_hue, uint8_t shield_hue)
{
    return (attack_hue == CN_HUE_CYAN && shield_hue == CN_HUE_MAGENTA) ||
           (attack_hue == CN_HUE_MAGENTA && shield_hue == CN_HUE_YELLOW) ||
           (attack_hue == CN_HUE_YELLOW && shield_hue == CN_HUE_CYAN);
}

static inline uint16_t cn_hue_color(uint8_t hue)
{
    switch (hue) {
    case CN_HUE_CYAN:
        return CN_C_CYAN;
    case CN_HUE_MAGENTA:
        return CN_C_MAGENTA;
    case CN_HUE_YELLOW:
        return CN_C_YELLOW;
    case CN_HUE_GREEN:
        return CN_C_GREEN;
    case CN_HUE_ORANGE:
        return CN_C_ORANGE;
    case CN_HUE_PURPLE:
        return CN_C_PURPLE;
    default:
        return CN_C_ASH;
    }
}

/* --- entities -------------------------------------------------------------- */
typedef struct {
    uint8_t alive;
    uint8_t def;        /* CnEnemyId, or CnBossId when boss != 0 */
    uint8_t boss;
    uint8_t elite;
    int16_t x, y;       /* centre of the collision circle */
    int16_t r;
    int32_t hp, hp_max;
    uint8_t shield_hue; /* CN_HUE_NONE when unshielded */
    uint16_t stun_ms;
    uint16_t flash_ms;
    uint16_t spawn_ms;  /* rising out of a rift; harmless until it reaches 0 */
    uint16_t slow_ms;
    uint16_t contact_ms;
    uint8_t facing;     /* 0 left, 1 right */
    uint8_t first_hit;
    uint8_t phase;      /* boss phase */
    uint8_t pat;        /* boss: index into the current phase */
    uint16_t pat_ms;
    uint16_t shield_regen_ms;
    /* behaviour state */
    uint8_t move_state;
    uint8_t atk_state;
    uint16_t move_ms;
    uint16_t atk_ms;
    uint16_t windup_ms;
    int16_t tx, ty;
    int16_t ax, ay;
    int16_t spin;       /* spiral angle / misc */
} CnEnemy;

typedef enum {
    CN_SH_NONE = 0,
    CN_SH_BULLET,
    CN_SH_LOB,
    CN_SH_BOOMERANG,
    CN_SH_ORBIT,
    CN_SH_HOMING,
    CN_SH_WAVE,
    CN_SH_HEAVY,
    CN_SH_MINE,
    CN_SH_SPLIT,
    CN_SH_ENEMY,
} CnShotKind;

typedef struct {
    uint8_t kind;
    uint8_t from_player;
    uint8_t hue;
    uint8_t pierce;
    int16_t x, y, vx, vy;
    int16_t r;
    int16_t dmg;
    int16_t life_ms;
    int16_t aux;
    int16_t tx, ty;
    int16_t t_ms, t_total;
    int16_t hit_a, hit_b;
    uint8_t split;
    uint8_t owner;
} CnShot;

typedef enum {
    CN_Z_NONE = 0,
    CN_Z_SLOW,
    CN_Z_SIGIL,
    CN_Z_BLAST,
    CN_Z_MIST,
    CN_Z_AFTERIMAGE,
    CN_Z_TURRET,
    CN_Z_SHOCK,
    CN_Z_TRAIN,
    CN_Z_LASER,
    CN_Z_NOVA,
    CN_Z_BREAK,
    CN_Z_HOOK,
} CnZoneKind;

typedef struct {
    uint8_t kind;
    uint8_t hue;
    int16_t x, y, r;
    int16_t dmg;
    int16_t t_ms;
    int16_t dur_ms;
    int16_t tick_ms;
    int16_t a0;      /* angle for lasers / sweeps */
    int16_t a1;      /* sweep speed, degrees per second */
    int16_t len;     /* beam length / train lane index */
    uint8_t owner;
    uint8_t hit_done;
} CnZone;

typedef enum {
    CN_PK_PIGMENT = 0,
    CN_PK_HEAL,
    CN_PK_CHIP,
    CN_PK_WEAPON,
    CN_PK_EXIT,
} CnPickKind;

typedef struct {
    uint8_t kind;
    uint8_t id;
    int16_t x, y, vx, vy;
    int16_t value;
    int16_t t_ms;
} CnPick;

typedef struct {
    int16_t x, y;
    int16_t vx, vy;
    int16_t life, max_life;
    uint16_t color;
    uint8_t size;
} CnParticle;

typedef struct {
    int16_t x, y;
    int16_t life;
    uint16_t color;
    uint8_t big;
    char text[20];
} CnPopup;

/* --- player ---------------------------------------------------------------- */
#define CN_MAX_CHIPS 8
#define CN_WEAPON_SLOTS 3

typedef struct {
    int16_t x, y;
    int16_t r;
    int16_t hp, hp_max;
    int16_t ward;
    uint8_t facing;
    uint8_t char_id;
    uint16_t invuln_ms;
    uint16_t flash_ms;
    uint16_t slow_ms;
    uint16_t fever_ms;
    uint16_t seep_ms;
    uint16_t dash_guard_ms;
    uint16_t guard_ms;   /* super armour while a skill is active */
    uint16_t phase_ms;   /* Shion: reflect + invincible */
    uint16_t atk_anim_ms;
    int16_t aim_x, aim_y;
    /* dash */
    int16_t dash_charges, dash_max;
    uint16_t dash_cd_ms;
    uint16_t dash_ms;
    int16_t dash_dx, dash_dy;
    /* skill */
    uint16_t skill_cd_ms;
    uint16_t skill_cd_max;
    /* loadout */
    uint8_t weapon[CN_WEAPON_SLOTS];
    uint8_t weapon_lv[CN_WEAPON_SLOTS];
    uint16_t weapon_cd[CN_WEAPON_SLOTS];
    uint8_t active;
    uint8_t chips[CN_MAX_CHIPS];
    uint8_t chip_count;
    CnStats stats;
    /* run inventory */
    int16_t pigment;
    uint8_t heals;
    uint8_t revives;
    uint8_t rerolls;
    int16_t combo;
    uint16_t combo_ms;
    /* statistics for this run */
    int32_t kills;
    int32_t breaks;
    int32_t damage_dealt;
    int32_t pigment_earned;
} CnPlayer;

/* --- rooms and the run ------------------------------------------------------ */
typedef enum {
    CN_RT_START = 0,
    CN_RT_BATTLE,
    CN_RT_ELITE,
    CN_RT_CHEST,
    CN_RT_SHOP,
    CN_RT_REST,
    CN_RT_EVENT,
    CN_RT_BOSS,
} CnRoomType;

#define CN_MAX_LAYERS 14
#define CN_MAX_NODES 3

typedef struct {
    uint8_t type;
    uint8_t cleared;
    uint8_t next_count;
    uint8_t next[CN_MAX_NODES];
} CnMapNode;

typedef enum {
    CN_RS_ENTER = 0,  /* walking in, doors shut */
    CN_RS_FIGHT,      /* waves spawning */
    CN_RS_CLEARED,    /* reward is on the floor */
    CN_RS_REWARD,     /* picking between rewards */
    CN_RS_EXIT,       /* portal open, waiting for the player */
    CN_RS_MAP,        /* choosing the next room */
    CN_RS_SHOP,
    CN_RS_REST,
    CN_RS_EVENT,
    CN_RS_DEAD,
    CN_RS_WON,
} CnRoomState;

typedef struct {
    uint8_t district;
    uint8_t endless;
    uint32_t seed;
    CnRng rng;
    uint8_t layer_count;
    uint8_t layer_size[CN_MAX_LAYERS];
    CnMapNode nodes[CN_MAX_LAYERS][CN_MAX_NODES];
    uint8_t layer;
    uint8_t node;
    uint8_t room_type;
    uint8_t state;
    uint8_t wave, wave_max;
    uint16_t wave_ms;
    uint8_t depth;        /* endless: rooms cleared in this run */
    uint8_t reward_count;
    uint8_t reward_kind[3];
    uint8_t reward_id[3];
    uint8_t reward_taken;
    uint8_t rerolls_left;
    uint8_t shop_item[4];
    uint8_t shop_kind[4];
    int16_t shop_price[4];
    uint8_t shop_sold[4];
    uint8_t event_id;
    uint8_t event_result;
    uint16_t state_ms;
    uint16_t train_ms;
    uint8_t boss_defeated;
} CnRun;

/* --- global state ---------------------------------------------------------- */
extern CnPlayer cn_player;
extern CnRun cn_run;
extern CnEnemy cn_enemies[CN_MAX_ENEMIES];
extern CnShot cn_shots[CN_MAX_SHOTS];
extern CnZone cn_zones[CN_MAX_ZONES];
extern CnPick cn_picks[CN_MAX_PICKS];
extern CnParticle cn_particles[CN_MAX_PARTICLES];
extern CnPopup cn_popups[CN_MAX_POPUPS];
extern CnRng cn_rng;
extern uint32_t cn_frame;
extern uint32_t cn_now;
extern uint32_t cn_dt_ms;      /* clamped frame delta */
extern uint16_t cn_shake_ms;
extern uint16_t cn_flash_ms;
extern uint16_t cn_flash_color;
extern uint16_t cn_hitstop_ms;

#endif
