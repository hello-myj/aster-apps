/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster_imports.h>
#include "state.h"

/* Only the two long tracks use the streaming channel. The four gameplay
 * effects are retained in firmware while the song changes. */
void party_music(int desired, uint32_t now)
{
    static int track;
    static uint32_t check_at;
    static const char *const paths[] = {
        "", "/assets/assets/audio/party_room.mp3", "/assets/assets/audio/party_shift.mp3"
    };
    if (desired == 0) {
        if (track) aster_audio_stop();
        track = 0;
        check_at = 0;
        return;
    }
    if (desired == track) {
        if ((int32_t)(now - check_at) < 0) return;
        check_at = now + 150;
        aster_audio_state_t a = {.size = sizeof(a), .version = 2};
        if (aster_audio_get_state(&a, sizeof(a)) != ASTER_OK || a.state == ASTER_AUDIO_PAUSED)
            return;
        /* The ESP port reports a 1-byte placeholder when short effects outlive
         * the file. Waiting for IDLE there could mute a whole busy round. */
        if (a.state != ASTER_AUDIO_IDLE && a.bytes_total > 1 &&
            (!a.msec_total || a.msec_done < a.msec_total)) return;
    }
    const char *path = paths[desired];
    int rc = aster_audio_start_file(path, strlen(path));
    track = desired;
    check_at = now + (rc == ASTER_OK ? 700 : 6000);
    if (rc != ASTER_OK) aster_printf("MineParty music file=%d error=%d", track, rc);
}
