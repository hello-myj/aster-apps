/* ChromaNightwalk - game shell: init, frame loop, scene dispatch. */
#include "app.h"
#include "art.h"
#include "audio.h"
#include "font.h"
#include "game.h"
#include "gfx.h"
#include "input.h"
#include "meta.h"
#include "run.h"
#include "scenes.h"
#include "util.h"

#ifdef CN_VERIFY_AUTOPLAY
#include "illus.h"
#include "verify_dump.h"

#undef cn_run_update

#ifndef CN_VERIFY_CAPTURE
/* Autoplay runs on a clock that only advances by clamped frame time, so a
 * stalled or frozen frame can never trip its scene and room timeouts. */
static uint32_t g_virtual_ms;
#endif
#endif

#ifdef CN_VERIFY_CAPTURE
#ifndef CN_VERIFY_AUTOPLAY
#error CN_VERIFY_CAPTURE requires CN_VERIFY_AUTOPLAY
#endif
#ifndef CN_VERIFY_STEP_MS
#define CN_VERIFY_STEP_MS 33
#endif
_Static_assert(CN_VERIFY_STEP_MS > 0 && CN_VERIFY_STEP_MS <= 50, "invalid capture step");
static uint32_t g_scene_frame;
#endif

/* --- global state (declared in game.h) ------------------------------------ */
CnPlayer cn_player;
CnRun cn_run;
CnEnemy cn_enemies[CN_MAX_ENEMIES];
CnShot cn_shots[CN_MAX_SHOTS];
CnZone cn_zones[CN_MAX_ZONES];
CnPick cn_picks[CN_MAX_PICKS];
CnParticle cn_particles[CN_MAX_PARTICLES];
CnPopup cn_popups[CN_MAX_POPUPS];
CnRng cn_rng;
uint32_t cn_frame;
uint32_t cn_now;
uint32_t cn_dt_ms;
uint16_t cn_shake_ms;
uint16_t cn_flash_ms;
uint16_t cn_flash_color;
uint16_t cn_hitstop_ms;
int cn_next_district = 1;
bool cn_next_endless;

static CnScene g_scene = CN_SC_TITLE;
static CnScene g_next = CN_SC_TITLE;
static bool g_switch;
static int g_story = -1;
static CnScene g_story_after = CN_SC_TITLE;
static uint32_t g_last_ms;
#ifdef CN_VERIFY_AUTOPLAY
static uint32_t g_perf_start_ms;
static uint32_t g_perf_frames;
static uint32_t g_perf_begin_ms;
static uint32_t g_perf_draw_ms;
static uint32_t g_perf_present_ms;

void cn_verify_autoplay_run_update(uint32_t dt_ms, const CnControls *controls)
{
    CnControls synthetic = cn_verify_autoplay_controls(dt_ms, controls);
    cn_run_update(dt_ms, &synthetic);
}

static void log_perf(CnScene scene)
{
    uint32_t now = cn_pl_now_ms();
    uint32_t elapsed = now - g_perf_start_ms;
    ++g_perf_frames;
    if (elapsed < 2000u)
        return;

    uint32_t frames = g_perf_frames ? g_perf_frames : 1u;
    uint32_t fps = (uint32_t)(((uint64_t)frames * 10000u + elapsed / 2u) / elapsed);
    uint32_t begin = g_perf_begin_ms * 10u / frames;
    uint32_t draw = g_perf_draw_ms * 10u / frames;
    uint32_t present = g_perf_present_ms * 10u / frames;
    cn_pl_log("perf t=%u scene=%s d=%d fps=%u.%u begin=%u.%u draw=%u.%u present=%u.%u illus=%u small=%u",
              now, cn_verify_scene_name(scene), cn_run_district(), fps / 10u, fps % 10u,
              begin / 10u, begin % 10u, draw / 10u, draw % 10u,
              present / 10u, present % 10u,
              cn_illus_decode_count(), cn_assets_decode_count());
    g_perf_start_ms = now;
    g_perf_frames = 0;
    g_perf_begin_ms = 0;
    g_perf_draw_ms = 0;
    g_perf_present_ms = 0;
}
#else
static uint32_t g_frame_acc_ms;
static uint32_t g_frame_count;
#endif

void cn_goto(CnScene scene)
{
    g_next = scene;
    g_switch = true;
}

void cn_story_play(int story_id, CnScene after)
{
    g_story = story_id;
    g_story_after = after;
    cn_goto(CN_SC_STORY);
}

int cn_story_pending(void)
{
    return g_story;
}

CnScene cn_story_after(void)
{
    return g_story_after;
}

CnScene cn_scene_current(void)
{
    return g_scene;
}

typedef struct {
    void (*enter)(void);
    void (*update)(uint32_t);
    void (*draw)(void);
} CnSceneVTable;

static const CnSceneVTable k_scenes[CN_SC_COUNT] = {
    [CN_SC_TITLE] = { cn_title_enter, cn_title_update, cn_title_draw },
    [CN_SC_HUB] = { cn_hub_enter, cn_hub_update, cn_hub_draw },
    [CN_SC_LOADOUT] = { cn_loadout_enter, cn_loadout_update, cn_loadout_draw },
    [CN_SC_UPGRADE] = { cn_upgrade_enter, cn_upgrade_update, cn_upgrade_draw },
    [CN_SC_CODEX] = { cn_codex_enter, cn_codex_update, cn_codex_draw },
    [CN_SC_STORY] = { cn_story_enter, cn_story_update, cn_story_draw },
    [CN_SC_RUN] = { cn_run_scene_enter, cn_run_scene_update, cn_run_scene_draw },
    [CN_SC_RESULT] = { cn_result_enter, cn_result_update, cn_result_draw },
    [CN_SC_ENDING] = { cn_ending_enter, cn_ending_update, cn_ending_draw },
};

int cn_app_init(void)
{
#ifdef CN_VERIFY_CAPTURE
    cn_now = 0;
    cn_frame = 0;
    g_scene_frame = 0;
    cn_verify_capture_reset();
#endif
    cn_rng_seed(&cn_rng, 0xC0FFEEu);
    if (!cn_font_load("font.bin")) {
        cn_pl_log("font load failed");
        return -1;
    }
    cn_art_init(); /* missing packs are tolerated: art helpers fall back */
    cn_meta_load();
    cn_audio_init();
    cn_audio_set_volume(cn_profile.music_vol, cn_profile.sfx_vol);
    g_scene = CN_SC_TITLE;
#ifndef CN_VERIFY_CAPTURE
    int debug_scene = cn_pl_debug_scene();
    if (debug_scene >= 0 && debug_scene < CN_SC_COUNT) {
        g_scene = (CnScene)debug_scene;
        if (g_scene == CN_SC_RUN) {
            int district = cn_pl_debug_district();
            uint32_t seed = cn_pl_debug_seed();
            /* Match the run scene's normal seed at startup time zero. */
            cn_run_start(district < 0 ? 1 : district, false, seed ? seed : 0x9E3779B9u);
        } else if (g_scene == CN_SC_STORY) {
            g_story = CN_ST_PROLOGUE;
            g_story_after = CN_SC_HUB;
        }
    }
#endif
    k_scenes[g_scene].enter();
    cn_pl_log("ready: font %dx%d, pool %u/%u", cn_font_cell_w(), cn_font_cell_h(),
              cn_assets_used(), cn_assets_capacity());
#ifdef CN_VERIFY_AUTOPLAY
    g_perf_start_ms = cn_pl_now_ms();
    g_perf_frames = 0;
#ifndef CN_VERIFY_CAPTURE
    g_virtual_ms = 0;
    cn_verify_dump_reset();
#endif
#endif
    return 0;
}

void cn_app_touch(CnTouch phase, int slot, int x, int y, uint32_t now_ms)
{
#ifdef CN_VERIFY_CAPTURE
    /* Autoplay is the only input for a comparable run. */
    (void)phase;
    (void)slot;
    (void)x;
    (void)y;
    (void)now_ms;
#else
    cn_input_touch(phase, slot, x, y, now_ms);
#endif
}

void cn_app_pause(void) {}

void cn_app_resume(void)
{
    g_last_ms = cn_pl_now_ms();
#ifdef CN_VERIFY_AUTOPLAY
    g_perf_start_ms = g_last_ms;
    g_perf_frames = 0;
#endif
}

void cn_app_frame(uint32_t now_ms)
{
#ifdef CN_VERIFY_CAPTURE
    (void)now_ms;
    const uint32_t dt = CN_VERIFY_STEP_MS;
    cn_now += dt;
    cn_dt_ms = dt;
    ++cn_frame;
#else
    uint32_t dt = now_ms - g_last_ms;
    g_last_ms = now_ms;
    if (dt > 50)
        dt = 50;
#ifdef CN_VERIFY_AUTOPLAY
    /* A streaming snapshot holds the scene still so every redraw is identical. */
    bool frozen = cn_verify_dump_active();
    if (frozen)
        dt = 0;
    else {
        cn_now = now_ms;
        ++cn_frame;
    }
    cn_dt_ms = dt;
    g_virtual_ms += dt;
#else
    cn_now = now_ms;
    cn_dt_ms = dt;
    ++cn_frame;
#endif
#endif

    bool run_update = g_scene >= 0 && g_scene < CN_SC_COUNT && k_scenes[g_scene].update;
#if defined(CN_VERIFY_AUTOPLAY) && !defined(CN_VERIFY_CAPTURE)
    if (frozen)
        run_update = false;
#endif
    if (run_update)
        k_scenes[g_scene].update(dt);
    cn_meta_add_play_ms(dt);
#ifdef CN_VERIFY_AUTOPLAY
    uint32_t t_update = cn_pl_now_ms();
#endif

    cn_gfx_begin();
#ifdef CN_VERIFY_AUTOPLAY
    uint32_t t_begin = cn_pl_now_ms();
#endif
    if (cn_fb && g_scene >= 0 && g_scene < CN_SC_COUNT && k_scenes[g_scene].draw)
        k_scenes[g_scene].draw();
#ifdef CN_VERIFY_AUTOPLAY
    uint32_t t_draw = cn_pl_now_ms();
#ifdef CN_VERIFY_CAPTURE
    cn_verify_capture_step(g_scene, ++g_scene_frame);
#else
    cn_verify_dump_step(t_draw);
#endif
#endif
    /* Both update and immediate-mode drawing can query the queued edges. */
    cn_input_consume();
    cn_gfx_present();
#ifdef CN_VERIFY_AUTOPLAY
    uint32_t t_present = cn_pl_now_ms();
    g_perf_begin_ms += t_begin - t_update;
    g_perf_draw_ms += t_draw - t_begin;
    g_perf_present_ms += t_present - t_draw;
#endif

#ifdef CN_VERIFY_AUTOPLAY
    CnScene drawn_scene = g_scene;
#ifdef CN_VERIFY_CAPTURE
    int district = cn_run_district();
    cn_verify_autoplay_update(g_scene, cn_now, g_switch);
    /* The autoplay switch replaces the run without leaving CN_SC_RUN. */
    if (g_scene == CN_SC_RUN && district != cn_run_district())
        g_scene_frame = 0;
#else
    cn_verify_autoplay_update(g_scene, g_virtual_ms, g_switch);
#endif
#endif
    if (g_switch) {
        g_switch = false;
        if (g_next != CN_SC_STORY)
            g_story = -1;
        g_scene = g_next;
#ifdef CN_VERIFY_CAPTURE
        g_scene_frame = 0;
#endif
        if (k_scenes[g_scene].enter)
            k_scenes[g_scene].enter();
    }

#ifdef CN_VERIFY_AUTOPLAY
    log_perf(drawn_scene);
#else
    g_frame_acc_ms += dt;
    ++g_frame_count;
    if (g_frame_acc_ms >= 5000) {
        cn_pl_log("fps %u", g_frame_count * 1000u / g_frame_acc_ms);
        g_frame_acc_ms = 0;
        g_frame_count = 0;
    }
#endif
}
