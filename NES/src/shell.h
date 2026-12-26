#ifndef ASTER_NES_SHELL_H
#define ASTER_NES_SHELL_H
#include <aster_imports.h>
#include "nes.h"

enum { HOME, LIBRARY, LOADING, PLAY, FAULT };
enum { PER_PAGE = 5, MAX_FILES = 60, NAME_CAP = 120, VIEW_X = 112, VIEW_Y = 44 };

typedef struct {
    int page, first, count;
    uint8_t buttons, audio, changed_buttons;
    const char *message;
    char names[MAX_FILES][NAME_CAP];
} shell_t;

int nes_paint(aster_handle_t surface, const shell_t *ui, const nes_t *n);
uint8_t nes_pad_at(int x, int y);
#endif
