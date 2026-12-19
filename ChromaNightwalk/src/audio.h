/* ChromaNightwalk - music and sound cues.
 *
 * Cue and track numbers match the file order in src/platform_aster.c.
 */
#ifndef CN_AUDIO_H
#define CN_AUDIO_H

enum {
    CN_SFX_SELECT = 0,
    CN_SFX_MOVE,
    CN_SFX_SHOOT,
    CN_SFX_HIT,
    CN_SFX_BREAK,
    CN_SFX_DASH,
    CN_SFX_PICKUP,
    CN_SFX_ERROR,
    CN_SFX_DOOR,
    CN_SFX_EXPLODE,
    CN_SFX_SKILL,
    CN_SFX_VICTORY,
    CN_SFX_DEFEAT,
    CN_SFX_COUNT,
};

enum {
    CN_MUS_NONE = -1,
    CN_MUS_TITLE = 0,
    CN_MUS_HUB,
    CN_MUS_DISTRICT1,
    CN_MUS_DISTRICT2,
    CN_MUS_DISTRICT3,
    CN_MUS_DISTRICT4,
    CN_MUS_DISTRICT5,
    CN_MUS_BOSS,
    CN_MUS_ENDING,
    CN_MUS_COUNT,
};

void cn_audio_init(void);
/* Rate-limited: the same cue cannot retrigger within its minimum gap. */
void cn_sfx(int cue);
void cn_music(int track);
/* "title" | "hub" | "district1".."district5" | "boss" | "ending"; unknown -> CN_MUS_NONE. */
int cn_music_from_name(const char *name);
void cn_audio_set_volume(int music_pct, int sfx_pct);
int cn_audio_music_volume(void);
int cn_audio_sfx_volume(void);
int cn_audio_current_music(void);

#endif
