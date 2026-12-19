/* ChromaNightwalk - scenes and the transitions between them. */
#ifndef CN_SCENES_H
#define CN_SCENES_H

#include <stdint.h>

#include "game.h"

typedef enum {
    CN_SC_TITLE = 0,
    CN_SC_HUB,
    CN_SC_LOADOUT,
    CN_SC_UPGRADE,
    CN_SC_CODEX,
    CN_SC_STORY,
    CN_SC_RUN,
    CN_SC_RESULT,
    CN_SC_ENDING,
    CN_SC_COUNT,
} CnScene;

CnScene cn_scene_current(void);
/* Request a transition; it happens at the end of the current frame. */
void cn_goto(CnScene scene);
/* Play a story segment (CnStoryId), then continue to `after`. */
void cn_story_play(int story_id, CnScene after);
int cn_story_pending(void); /* segment being shown, -1 when idle */
CnScene cn_story_after(void);

/* Each scene implements enter / update / draw. */
void cn_title_enter(void);
void cn_title_update(uint32_t dt_ms);
void cn_title_draw(void);
void cn_hub_enter(void);
void cn_hub_update(uint32_t dt_ms);
void cn_hub_draw(void);
void cn_loadout_enter(void);
void cn_loadout_update(uint32_t dt_ms);
void cn_loadout_draw(void);
void cn_upgrade_enter(void);
void cn_upgrade_update(uint32_t dt_ms);
void cn_upgrade_draw(void);
void cn_codex_enter(void);
void cn_codex_update(uint32_t dt_ms);
void cn_codex_draw(void);
void cn_story_enter(void);
void cn_story_update(uint32_t dt_ms);
void cn_story_draw(void);
void cn_run_scene_enter(void);
void cn_run_scene_update(uint32_t dt_ms);
void cn_run_scene_draw(void);
void cn_result_enter(void);
void cn_result_update(uint32_t dt_ms);
void cn_result_draw(void);
void cn_ending_enter(void);
void cn_ending_update(uint32_t dt_ms);
void cn_ending_draw(void);

/* What the run scene should start / report. Set by the hub before cn_goto. */
extern int cn_next_district;
extern bool cn_next_endless;

/* Elapsed run time in milliseconds, passed from the run scene to results. */
extern uint32_t cn_result_ms;

#ifdef CN_VERIFY_AUTOPLAY
#include "run.h"

const char *cn_verify_scene_name(CnScene scene);
void cn_verify_autoplay_update(CnScene scene, uint32_t now_ms, bool switching);
CnControls cn_verify_autoplay_controls(uint32_t dt_ms, const CnControls *controls);
void cn_verify_autoplay_run_update(uint32_t dt_ms, const CnControls *controls);

/* Redirect the scene's call after it resolves input. run.c uses run.h directly. */
#define cn_run_update(dt_ms, controls) cn_verify_autoplay_run_update((dt_ms), (controls))
#endif

#endif
