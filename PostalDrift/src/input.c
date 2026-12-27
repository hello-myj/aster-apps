#include "game.h"

// The source of each held key is independent. Releasing A must not cancel
// the left arrow, a pointer, or a second finger that happens to be there.
typedef struct {
    int held, kind, x, y, last;
} Touch;
static Touch finger[TOUCH_SLOTS];
static int physical[128], keyboard;
static const int map_keys[128] = {[30] = LEFT + 1,  [105] = LEFT + 1, [32] = RIGHT + 1, [106] = RIGHT + 1,
                                  [17] = UP + 1,    [103] = UP + 1,   [31] = DOWN + 1,  [108] = DOWN + 1,
                                  [36] = DRIFT + 1, [57] = DRIFT + 1, [37] = POWER + 1, [42] = POWER + 1,
                                  [38] = POWER + 1, [28] = OK + 1,    [1] = BACK + 1,   [14] = BACK + 1,
                                  [25] = BACK + 1,  [15] = NEXT + 1,  [19] = RETRY + 1};
static void combine(void) {
    int mask = keyboard;
    FOR (i, TOUCH_SLOTS) mask |= finger[i].held;
    v.pressed |= mask & ~v.held;
    v.held = mask;
}
void clear_input(void) {
    memset(physical, 0, sizeof physical);
    memset(finger, 0, sizeof finger);
    keyboard = v.held = v.pressed = v.move_x = v.move_y = 0;
}
static void select_button(int code) {
    if (v.count == 0) return;
    int focus = v.focus >= 0 ? v.focus : max(0, v.primary);
    if (code == NEXT) {
        v.focus = (focus + 1) % v.count;
        return;
    }
    if (focus >= v.count) focus = 0;
    Button b = v.buttons[focus];
    int w = code == UP || code == DOWN ? 0 : 1;
    int best = 10000000, index = -1;
    FOR (i, v.count) {
        Button a = v.buttons[i];
        int x = (a.x - b.x) * 2 + a.w - b.w;
        int y = (a.y - b.y) * 2 + a.h - b.h;
        int d = (w ? x : y) * (code == UP || code == LEFT ? -1 : 1);
        if (d <= 7) continue;
        int transverse = mag(w ? y : x);
        int score = d * d + transverse * transverse * 4;
        if (score < best) {
            best = score;
            index = i;
        }
    }
    if (index >= 0) {
        v.focus = index;
        play_fx(FX_TAP, 86700, 19800);
    } else
        v.focus = focus;
}
static void activate(int index) {
    if ((unsigned)index >= (unsigned)v.count) return;
    Button b = v.buttons[index];
    action(b.action, b.value);
}
void key_event(int code, bool down) {
    if (code == 46 && down && (v.scene == DRIVE || (v.scene == PAUSED && v.from == DRIVE))) {
        action(VOLUME, DASH_CAM);
        return;
    }
    if ((unsigned)code >= COUNT(map_keys) || !map_keys[code]) return;
    int k = map_keys[code] - 1;
    if (!!physical[code] == down) return;
    physical[code] = down ? bit(k) : 0;
    keyboard = 0;
    FOR (i, COUNT(physical)) keyboard |= physical[i];
    if (live_drive()) {
        if (down && (k == BACK || k == OK)) {
            pause_game();
            return;
        }
        if (down && k == RETRY && v.scene == DRIVE && v.mode != MARATHON) {
            action(AGAIN, 0);
            return;
        }
        if (down && k == RETRY && v.scene == TOWN && rushing()) {
            rush_begin();
            return;
        }
        combine();
        return;
    }
    if (!down || v.scene == FINISH) return;
    v.keyboard = true;
    v.dirty = true;
    if (k == BACK) {
        action(RETURN, 0);
        return;
    }
    if (k == RETRY && v.scene == RESULT) {
        action(AGAIN, 0);
        return;
    }
    if (v.scene == FILM && v.hidden) {
        film_event(4);
        return;
    }
    if (v.scene == GALLERY && v.hidden) {
        if (k == RIGHT || k == LEFT)
            action(CHANGE, k == LEFT ? -1 : 1);
        else
            action(VIEW, 0);
        return;
    }
    if ((k == OK || k == DRIFT) && v.focus >= 0) {
        activate(v.focus);
        return;
    }
    if (v.scene == LETTER || v.scene == ENDING || (v.scene == LOCAL && !in_minigame() && !rushing())) {
        if (k == POWER && v.scene == LETTER) {
            action(SKIP, 0);
            return;
        }
        if (k == OK || k == DRIFT || k == RIGHT || k == POWER) {
            action(ADVANCE, 0);
            return;
        }
    }
    if (k == OK || k == DRIFT) {
        if (!v.count && v.scene == TITLE) {
            action(BEGIN, 0);
            return;
        }
        activate(v.focus >= 0 ? v.focus : v.primary);
        return;
    }
    if (k == POWER && v.scene == PLAYLIST) {
        action(PLAY_TRACK, 0);
        return;
    }
    if (k == NEXT || k <= DOWN) select_button(k);
}
static int race_mask(int x, int y) {
    if (y < 304) return 0;
    if (x < 165) return bit(x < 85 ? LEFT : RIGHT);
    if (x < 292) return bit(y < 441 ? UP : DOWN);
    if (x < 389) return bit(DRIFT);
    return bit(POWER);
}
static void town_mask(Touch *finger, int x, int y) {
    int dx = x - finger->x, dy = y - finger->y;
    int d = max(mag(dx), mag(dy));
    if (d > 95) {
        finger->x = x - dx * 95 / d;
        finger->y = y - dy * 95 / d;
    }
    v.move_x = clamp(dx, -64, 64);
    v.move_y = clamp(dy, -64, 64);
    finger->held = 0;
    if (d > 8) {
        if (mag(dx) * 3 > d) finger->held |= bit(dx < 0 ? LEFT : RIGHT);
        if (mag(dy) * 3 > d) finger->held |= bit(dy < 0 ? UP : DOWN);
    }
}
void touch(int slot, int type, int x, int y) {
    Touch *f = finger + slot;
    if (type != ASTER_TOUCH_DOWN && type != ASTER_TOUCH_MOVE) {
        if (f->kind == 2) v.move_x = v.move_y = 0;
        *f = (Touch){0};
        combine();
        return;
    }
    bool down = type == ASTER_TOUCH_DOWN;
    if (!down && !f->kind) return;
    v.keyboard = false;
    v.dirty = true;
    v.focus = -1;
    if (live_drive()) {
        if (v.scene == TOWN && down && !rushing()) {
            if (town_postcard() || (x >= 395 && y >= 58 && y < 114)) {
                town_view();
                return;
            }
            if (x >= 225 && x <= 326 && y < 56) {
                town_sky();
                return;
            }
        }
        if (v.scene == DRIVE && down && x >= 152 && x < 307 && y < 55) {
            action(VOLUME, DASH_CAM);
            return;
        }
        if (down && x >= 421 && y < 58) {
            pause_game();
            return;
        }
        if (v.scene == DRIVE) {
            if (down) *f = (Touch){.kind = 1, .x = x, .y = y};
            if (f->kind == 1) f->held = race_mask(x, y);
        } else {
            if (down) {
                if (x > 322 && y > 361) {
                    town_event(1);
                    if (v.scene != TOWN) return;
                    *f = (Touch){.kind = 3, .held = bit(DRIFT)};
                } else if (x < 148 && y > 331) {
                    *f = (Touch){.x = 83, .y = 400, .kind = 2};
                } else
                    *f = (Touch){.x = x, .y = y, .kind = 2};
            }
            if (f->kind == 2) town_mask(f, x, y);
        }
        combine();
        return;
    }
    if (v.scene == GARAGE && y > 60 && y < 259) {
        if (down && x > 70 && x < 410) *f = (Touch){.kind = 4, .last = x};
        if (f->kind == 4) {
            v.rotation += ((x - f->last) * 26);
            v.spin = 2400;
            f->last = x;
            return;
        }
    }
    if (!down || v.scene == FINISH) return;
    for (int i = v.count - 1; i >= 0; i--) {
        Button b = v.buttons[i];
        if (x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h) {
            activate(i);
            return;
        }
    }
    if (v.scene == LETTER || (v.scene == LOCAL && !in_minigame() && !rushing()) || v.scene == ENDING)
        action(ADVANCE, 0);
    else if (v.scene == GALLERY)
        action(VIEW, 0);
    else if (v.scene == FILM)
        film_event(4);
}
