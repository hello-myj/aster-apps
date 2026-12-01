/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "controls.h"
#include "zh_ui.h"

#include <aster_gfx.h>
#include <aster_imports.h>

extern int freedoom_control_context(void);
extern void freedoom_turn(int delta);
extern void freedoom_set_touch_move(int forward, int side);
extern unsigned freedoom_owned_weapon_slots(void);
extern int freedoom_current_weapon_slot(void);

enum {
    WIDTH = 320, GAME_HEIGHT = 200, PAGE_HEIGHT = 320,
    PAD_X = 54, PAD_Y = 253, PAD_RADIUS = 42, PAD_DEAD = 9,
    MOVE_DEAD = 8, RUN_ON = 39, RUN_OFF = 35, FULL_RUN = 54, SUBPIXELS = 16,
    WALK_FORWARD = 20, WALK_SIDE = 19, RUN_FORWARD = 50, RUN_SIDE = 40,
    TOUCH_BOTTOM = 302,
    LOOK_GAIN = 14, TURN_LIMIT = 512, WEAPON_HOLD_MS = 430,
    TOUCH_SLOTS = 10, QUEUE_SIZE = 32,
};

enum { INACTIVE, LEVEL, MENU, AUTOMAP };
enum { NONE, PAD, FIRE, USE, MAIN_MENU, MAP, WEAPON, LOOK, PICK_WEAPON, PICK_BACK };
enum {
    KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
    KEY_FIRE, KEY_USE, KEY_MENU, KEY_ENTER, KEY_MAP, KEY_FOLLOW, KEY_WEAPON1,
};

static const uint8_t key_codes[] = {
    0xad, 0xaf, 0xac, 0xae, 0xa3, 0xa2, 27, 13, 9, 'f',
    '1', '2', '3', '4', '5', '6', '7',
};

typedef struct {
    int x, y, w, h, radius;
    unsigned control;
    const char *label;
} Button;

static const Button buttons[] = {
    {133, 222, 54, 31, 0, MAP, "地图"},
    {193, 222, 54, 31, 0, MAIN_MENU, "菜单"},
    {132, 277, 66, 41, 0, WEAPON, "武器"},
    {199, 277, 0, 0, 23, USE, "互动"},
    {271, 254, 0, 0, 37, FIRE, "开火"},
};

typedef struct {
    int x, y, anchor_x;
    uint32_t down_ms;
    unsigned control, choice;
    bool dragging;
} Contact;

typedef struct {
    uint8_t index, pressed;
} KeyEvent;

static Contact contacts[TOUCH_SLOTS];
static KeyEvent queue[QUEUE_SIZE];
static unsigned head, length;
static uint32_t queued_keys, delivered_keys, pulses;
static bool active, picker, running, dirty = true;
static int context, turn_pending, painted_weapon;
static unsigned painted_owned;

static const uint16_t background = ASTER_RGB565(16, 22, 27);
static const uint16_t border = ASTER_RGB565(53, 71, 76);
static const uint16_t control_fill = ASTER_RGB565(35, 49, 51);
static const uint16_t control_active = ASTER_RGB565(44, 116, 95);
static const uint16_t fire_fill = ASTER_RGB565(111, 55, 33);
static const uint16_t ink = ASTER_RGB565(236, 243, 232);
static const uint16_t muted_ink = ASTER_RGB565(118, 137, 139);

static int clamp(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

static uint32_t key_bit(unsigned index)
{
    return 1u << index;
}

static void pulse(unsigned index)
{
    if (!(queued_keys & key_bit(index)))
        pulses |= key_bit(index);
}

static void queue_keys(uint32_t wanted)
{
    // Releases precede replacement presses, so a change of direction cannot
    // briefly apply both movement keys. Retain short taps until Doom reads them.
    for (unsigned press = 0; press < 2; ++press) {
        uint32_t changed = press ? wanted & ~queued_keys : queued_keys & ~wanted;
        for (unsigned i = 0; i < sizeof(key_codes) && length < QUEUE_SIZE; ++i) {
            const uint32_t bit = key_bit(i);
            if (changed & bit) {
                queue[(head + length++) % QUEUE_SIZE] = (KeyEvent){i, press};
                queued_keys ^= bit;
            }
        }
    }
}

int DG_GetKey(int *pressed, uint8_t *key)
{
    if (!length)
        return 0;
    const KeyEvent event = queue[head];
    head = (head + 1) % QUEUE_SIZE;
    --length;
    const uint32_t bit = key_bit(event.index);
    if (event.pressed) {
        delivered_keys |= bit;
        pulses &= ~bit;
    } else {
        delivered_keys &= ~bit;
    }
    *pressed = event.pressed;
    *key = key_codes[event.index];
    return 1;
}

static void reset_input(void)
{
    memset(contacts, 0, sizeof(contacts));
    head = length = 0;
    queued_keys = delivered_keys;
    pulses = 0;
    turn_pending = 0;
    picker = running = false;
    queue_keys(0);
    freedoom_set_touch_move(0, 0);
    dirty = true;
}

void freedoom_controls_reset(void)
{
    active = false;
    context = INACTIVE;
    reset_input();
}

static void sync_context(void)
{
    const int observed = active ? freedoom_control_context() : INACTIVE;
    if (observed != context) {
        // A held OK cannot become FIRE when its menu closes. Require a new
        // touch after any screen/context transition.
        reset_input();
        context = observed;
    }
}

static int distance_sq(int x, int y, int cx, int cy)
{
    const int dx = x - cx, dy = y - cy;
    return dx * dx + dy * dy;
}

static bool enabled(unsigned control)
{
    switch (control) {
    case PAD: return context != INACTIVE;
    case WEAPON: return context == LEVEL;
    case MAP: return context == LEVEL || context == AUTOMAP;
    default: return true;
    }
}

static unsigned control_at(int x, int y)
{
    if (y >= TOUCH_BOTTOM)
        return NONE;
    if (y < GAME_HEIGHT)
        return context == LEVEL && x >= 160 && x < 308 && y >= 12 && y < 177 ? LOOK : NONE;
    if (enabled(PAD) && distance_sq(x, y, PAD_X, PAD_Y) <= PAD_RADIUS * PAD_RADIUS)
        return PAD;
    for (unsigned i = 0; i < sizeof(buttons) / sizeof(buttons[0]); ++i) {
        const Button *b = &buttons[i];
        const bool hit = b->radius ? distance_sq(x, y, b->x, b->y) <= b->radius * b->radius :
                         x >= b->x - b->w / 2 && x < b->x - b->w / 2 + b->w &&
                         y >= b->y - b->h / 2 && y < b->y - b->h / 2 + b->h;
        if (hit && enabled(b->control))
            return b->control;
    }
    return NONE;
}

static Contact *find_control(unsigned control)
{
    for (unsigned i = 0; i < TOUCH_SLOTS; ++i)
        if (contacts[i].control == control)
            return &contacts[i];
    return NULL;
}

static unsigned picker_at(int x, int y)
{
    if (x < 13 || x >= 307 || y < 214 || y >= TOUCH_BOTTOM)
        return 0;
    const int col = (x - 13) / 75, row = (y - 214) / 49;
    if ((x - 13) % 75 >= 69 || (y - 214) % 49 >= 40 || row >= 2)
        return 0;
    return row * 4 + col + 1;
}

static unsigned action_key(unsigned control)
{
    if (control == FIRE)
        return context == MENU ? KEY_ENTER : context == AUTOMAP ? KEY_MAP : KEY_FIRE;
    if (control == USE)
        return context == MENU ? KEY_ENTER : context == AUTOMAP ? KEY_FOLLOW : KEY_USE;
    return control == MAIN_MENU ? KEY_MENU : KEY_MAP;
}

static void choose_weapon(unsigned slot)
{
    const unsigned owned = freedoom_owned_weapon_slots();
    if (slot > 0 && slot <= 7 && (owned & (1u << (slot - 1))))
        pulse(KEY_WEAPON1 + slot - 1);
}

static void cycle_weapon(void)
{
    const unsigned owned = freedoom_owned_weapon_slots();
    const int current = freedoom_current_weapon_slot();
    const int base = current >= 1 && current <= 7 ? current - 1 : 6;
    for (int step = 1; step < 8; ++step) {
        const unsigned next = (base + step) % 7;
        if (current > 0 && next + 1 == (unsigned)current)
            return;
        if (owned & (1u << next)) {
            pulse(KEY_WEAPON1 + next);
            return;
        }
    }
}

static void open_picker(void)
{
    reset_input();
    picker = true;
}

static void begin_touch(Contact *contact, int x, int y)
{
    unsigned control, choice = 0;
    if (picker) {
        if (y < GAME_HEIGHT || y >= TOUCH_BOTTOM)
            return;
        choice = picker_at(x, y);
        control = choice && choice <= 7 ? PICK_WEAPON : PICK_BACK;
    } else {
        control = control_at(x, y);
        if (!control || ((control == PAD || control == WEAPON || control == LOOK) && find_control(control)))
            return;
    }
    *contact = (Contact){.x = x, .y = y, .anchor_x = x, .down_ms = aster_time_now_ms(),
                         .control = control, .choice = choice};
    if (control == FIRE || control == USE || control == MAIN_MENU || control == MAP)
        pulse(action_key(control));
    if (control != LOOK)
        dirty = true;
}

static void move_touch(Contact *contact, int x, int y)
{
    if (context == LEVEL && (contact->control == LOOK || contact->control == FIRE)) {
        int dx = x - contact->x;
        if (!contact->dragging) {
            dx = x - contact->anchor_x;
            if (dx < -2 || dx > 2)
                contact->dragging = true;
        }
        if (contact->dragging)
            turn_pending = clamp(turn_pending + dx * LOOK_GAIN, -TURN_LIMIT * 2, TURN_LIMIT * 2);
    }
    if (contact->control == PAD &&
        (clamp(x - PAD_X, -20, 20) != clamp(contact->x - PAD_X, -20, 20) ||
         clamp(y - PAD_Y, -20, 20) != clamp(contact->y - PAD_Y, -20, 20)))
        dirty = true;
    contact->x = x;
    contact->y = y;
}

static void end_touch(Contact *contact, int x, int y)
{
    const unsigned control = contact->control;
    if (control == WEAPON && control_at(x, y) == WEAPON) {
        if (aster_time_now_ms() - contact->down_ms >= WEAPON_HOLD_MS) {
            open_picker();
            return;
        }
        cycle_weapon();
    }
    if (control == PICK_WEAPON && picker_at(x, y) == contact->choice &&
        (freedoom_owned_weapon_slots() & (1u << (contact->choice - 1)))) {
        const unsigned slot = contact->choice;
        reset_input();
        choose_weapon(slot);
        return;
    }
    if (control == PICK_BACK && y >= GAME_HEIGHT && y < TOUCH_BOTTOM) {
        reset_input();
        return;
    }
    if (control && control != LOOK)
        dirty = true;
    *contact = (Contact){0};
}

void freedoom_controls_touch(unsigned slot, int x, int y, unsigned action)
{
    if (!active || slot >= TOUCH_SLOTS)
        return;
    sync_context();
    Contact *contact = &contacts[slot];
    x = clamp(x, 0, WIDTH - 1);
    y = clamp(y, 0, PAGE_HEIGHT - 1);
    if (action == ASTER_TOUCH_DOWN) {
        *contact = (Contact){0};
        begin_touch(contact, x, y);
    } else if (action == ASTER_TOUCH_MOVE && contact->control) {
        move_touch(contact, x, y);
    } else if (action == ASTER_TOUCH_UP) {
        end_touch(contact, x, y);
    }
}

static int pad_radius(int dx, int dy)
{
    // Integer square root in sixteenths of a pixel. Preserve fractional
    // distance when normalizing diagonals, without a floating-point dependency.
    uint32_t square = (uint32_t)(dx * dx + dy * dy) * SUBPIXELS * SUBPIXELS;
    uint32_t radius = 0;
    for (uint32_t bit = 1u << 30; bit; bit >>= 2) {
        const uint32_t trial = radius + bit;
        radius >>= 1;
        if (square >= trial) {
            square -= trial;
            radius += bit;
        }
    }
    return (int)radius;
}

static int move_speed(int radius, int walk, int run)
{
    if (radius <= RUN_ON * SUBPIXELS)
        return walk * (radius - MOVE_DEAD * SUBPIXELS) / (RUN_ON - MOVE_DEAD);
    return walk * SUBPIXELS + (run - walk) * (radius - RUN_ON * SUBPIXELS) / (FULL_RUN - RUN_ON);
}

static void pad_move(int dx, int dy, int *forward, int *side)
{
    const int radius = pad_radius(dx, dy);
    const int threshold = running ? RUN_OFF : RUN_ON;
    const bool run = radius >= threshold * SUBPIXELS;
    if (run != running) {
        running = run;
        dirty = true;
    }
    if (radius <= MOVE_DEAD * SUBPIXELS)
        return;

    // The run indicator uses hysteresis. Speed follows one continuous curve
    // in either direction, including when crossing the ring.
    const int limited = clamp(radius, 0, FULL_RUN * SUBPIXELS);
    *forward = -dy * move_speed(limited, WALK_FORWARD, RUN_FORWARD) / radius;
    *side = dx * move_speed(limited, WALK_SIDE, RUN_SIDE) / radius;
}

static uint32_t pad_keys(int *forward, int *side)
{
    uint32_t wanted = 0;
    const Contact *pad = find_control(PAD);
    const int dx = pad ? pad->x - PAD_X : 0, dy = pad ? pad->y - PAD_Y : 0;
    if (context == LEVEL) {
        pad_move(dx, dy, forward, side);
        return 0;
    }
    if (dx < -PAD_DEAD)
        wanted |= key_bit(KEY_LEFT);
    if (dx > PAD_DEAD)
        wanted |= key_bit(KEY_RIGHT);
    if (dy < -PAD_DEAD)
        wanted |= key_bit(KEY_UP);
    if (dy > PAD_DEAD)
        wanted |= key_bit(KEY_DOWN);
    return wanted;
}

void freedoom_controls_update(bool loaded)
{
    active = loaded;
    sync_context();
    if (!active) {
        freedoom_set_touch_move(0, 0);
        return;
    }

    const Contact *weapon = find_control(WEAPON);
    if (weapon && control_at(weapon->x, weapon->y) == WEAPON &&
        aster_time_now_ms() - weapon->down_ms >= WEAPON_HOLD_MS)
        open_picker();

    uint32_t wanted = pulses;
    int forward = 0, side = 0;
    if (!picker) {
        wanted |= pad_keys(&forward, &side);
        if (find_control(FIRE) && context != AUTOMAP)
            wanted |= key_bit(action_key(FIRE));
        if (find_control(USE) && context != AUTOMAP)
            wanted |= key_bit(action_key(USE));
    }
    queue_keys(wanted);
    freedoom_set_touch_move(forward, side);

    if (context == LEVEL && turn_pending) {
        const int step = clamp(turn_pending, -TURN_LIMIT, TURN_LIMIT);
        freedoom_turn(step);
        turn_pending -= step;
    }
}

static void label(aster_gfx_t *gfx, int x, int y, const char *text, uint16_t fg)
{
    freedoom_zh_draw_rgb(gfx, x - freedoom_zh_width(text) / 2,
                         y - FREEDOOM_ZH_HEIGHT / 2, text, fg);
}

static void draw_picker(aster_gfx_t *gfx, unsigned owned, int current)
{
    static const char *const names[] = {"1 近战", "2 手枪", "3 霰弹枪", "4 转管枪",
                                        "5 火箭筒", "6 等离子", "7 BFG", "返回"};
    const Contact *selected = find_control(PICK_WEAPON);
    for (unsigned i = 0; i < 8; ++i) {
        const int x = 13 + (i % 4) * 75, y = 14 + (i / 4) * 49;
        const bool owned_slot = i == 7 || (owned & (1u << i));
        const bool highlighted = owned_slot &&
                                 ((int)i + 1 == current || (selected && selected->choice == i + 1));
        const uint16_t fill = highlighted ? control_active : control_fill;
        aster_gfx_fill_rect(gfx, x, y, 69, 40, fill);
        aster_gfx_frame_rect(gfx, x, y, 69, 40, highlighted ? ink : border);
        label(gfx, x + 34, y + 20, names[i], owned_slot ? ink : muted_ink);
    }
}

static void draw_pad(aster_gfx_t *gfx)
{
    const int py = PAD_Y - GAME_HEIGHT;
    const uint16_t ring = running ? control_active : border;
    aster_gfx_disk(gfx, PAD_X, py, PAD_RADIUS, ring);
    aster_gfx_disk(gfx, PAD_X, py, PAD_RADIUS - 2, control_fill);
    if (context == LEVEL) {
        aster_gfx_disk(gfx, PAD_X, py, RUN_ON, ring);
        aster_gfx_disk(gfx, PAD_X, py, RUN_ON - 1, control_fill);
    }
    const Contact *pad = find_control(PAD);
    const int x = PAD_X + (pad ? clamp(pad->x - PAD_X, -20, 20) : 0);
    const int y = py + (pad ? clamp(pad->y - PAD_Y, -20, 20) : 0);
    aster_gfx_disk(gfx, x, y, 14, pad ? control_active : border);
}

static void draw_buttons(aster_gfx_t *gfx, int current)
{
    for (unsigned i = 0; i < sizeof(buttons) / sizeof(buttons[0]); ++i) {
        const Button *b = &buttons[i];
        const int y = b->y - GAME_HEIGHT;
        const bool on = find_control(b->control) || (b->control == MAP && context == AUTOMAP);
        const uint16_t fill = on ? control_active : b->control == FIRE ? fire_fill : control_fill;
        const char *text = b->label;
        char weapon_name[] = "武器 0";
        if (b->control == FIRE && context == MENU)
            text = "确认";
        else if (b->control == FIRE && context == AUTOMAP)
            text = "返回";
        else if (b->control == USE && context == AUTOMAP)
            text = "跟随";
        else if (b->control == WEAPON && current >= 1 && current <= 7) {
            weapon_name[sizeof(weapon_name) - 2] = (char)('0' + current);
            text = weapon_name;
        }
        if (b->radius) {
            aster_gfx_disk(gfx, b->x, y, b->radius, border);
            aster_gfx_disk(gfx, b->x, y, b->radius - 2, fill);
        } else {
            aster_gfx_fill_rect(gfx, b->x - b->w / 2, y - b->h / 2, b->w, b->h, fill);
            aster_gfx_frame_rect(gfx, b->x - b->w / 2, y - b->h / 2, b->w, b->h, border);
        }
        label(gfx, b->x, y, text, enabled(b->control) ? ink : muted_ink);
    }
}

bool freedoom_controls_dirty(void)
{
    sync_context();
    if (dirty)
        return true;
    return context == LEVEL && (painted_weapon != freedoom_current_weapon_slot() ||
                                (picker && painted_owned != freedoom_owned_weapon_slots()));
}

void freedoom_controls_draw(uint16_t *pixels)
{
    aster_gfx_t gfx;
    aster_gfx_init(&gfx, pixels, WIDTH, PAGE_HEIGHT - GAME_HEIGHT, WIDTH * sizeof(*pixels));
    aster_gfx_clear(&gfx, background);
    aster_gfx_hline(&gfx, 0, WIDTH - 1, 0, border);
    painted_weapon = context == LEVEL ? freedoom_current_weapon_slot() : 0;
    painted_owned = picker ? freedoom_owned_weapon_slots() : 0;
    if (picker)
        draw_picker(&gfx, painted_owned, painted_weapon);
    else {
        draw_pad(&gfx);
        draw_buttons(&gfx, painted_weapon);
    }
    dirty = false;
}
