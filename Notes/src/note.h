/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NOTES_NOTE_H
#define NOTES_NOTE_H

#include <aster/launch.h>

enum { NOTE_MAX = ASTER_LAUNCH_BYTES, INPUT_MAX = NOTE_MAX - 1 };

typedef struct {
    char saved[NOTE_MAX + 1];
    char preview[NOTE_MAX + 1];
    char sender[64];
    uint32_t serial;
    int blocked;
} note_t;

int note_valid_text(const char *s, uint32_t bytes);
int note_valid_id(const char id[64]);
/* Startup returns a status message. A non-empty preview is unconfirmed. */
const char *note_start(note_t *n);
int note_request(note_t *n, const char id[64]);
int note_accept(note_t *n);
int note_erase(note_t *n);
#endif
