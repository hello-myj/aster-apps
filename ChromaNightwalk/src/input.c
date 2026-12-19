#include "input.h"

#include "util.h"

CnPointer cn_pointers[CN_MAX_POINTERS];

#define CN_MAX_EVENTS 16

typedef struct {
    uint8_t phase;
    uint8_t slot;
    int16_t x, y;
    int16_t start_x, start_y;
} CnInputEvent;

static CnInputEvent g_events[CN_MAX_EVENTS];
static int g_event_count;

static bool inside(int px, int py, int x, int y, int w, int h)
{
    return px >= x && px < x + w && py >= y && py < y + h;
}

void cn_input_touch(CnTouch phase, int slot, int x, int y, uint32_t now_ms)
{
    if (slot < 0 || slot >= CN_MAX_POINTERS)
        return;
    CnPointer *p = &cn_pointers[slot];
    if (phase == CN_TOUCH_DOWN) {
        p->down = true;
        p->x = (int16_t)x;
        p->y = (int16_t)y;
        p->start_x = (int16_t)x;
        p->start_y = (int16_t)y;
        p->down_ms = now_ms;
    } else if (phase == CN_TOUCH_MOVE) {
        if (!p->down)
            return;
        p->x = (int16_t)x;
        p->y = (int16_t)y;
        return; /* Queue only edges. Pointer state already tracks motion. */
    } else {
        if (!p->down)
            return;
        p->down = false;
        p->x = (int16_t)x;
        p->y = (int16_t)y;
    }
    if (g_event_count < CN_MAX_EVENTS) {
        g_events[g_event_count++] = (CnInputEvent){
            (uint8_t)phase, (uint8_t)slot, (int16_t)x, (int16_t)y, p->start_x, p->start_y
        };
    }
}

void cn_input_begin_frame(void)
{
    g_event_count = 0;
}

bool cn_input_pressed(int x, int y, int w, int h)
{
    for (int i = 0; i < g_event_count; ++i) {
        const CnInputEvent *e = &g_events[i];
        if (e->phase == CN_TOUCH_DOWN && inside(e->x, e->y, x, y, w, h))
            return true;
    }
    return false;
}

bool cn_input_clicked(int x, int y, int w, int h)
{
    for (int i = 0; i < g_event_count; ++i) {
        const CnInputEvent *e = &g_events[i];
        if (e->phase == CN_TOUCH_DOWN && inside(e->x, e->y, x, y, w, h))
            return true;
        if (e->phase == CN_TOUCH_UP && inside(e->start_x, e->start_y, x, y, w, h) &&
            inside(e->x, e->y, x, y, w, h))
            return true;
    }
    return false;
}

int cn_input_holder(int x, int y, int w, int h)
{
    for (int i = 0; i < CN_MAX_POINTERS; ++i) {
        const CnPointer *p = &cn_pointers[i];
        if (p->down && inside(p->start_x, p->start_y, x, y, w, h))
            return i;
    }
    return -1;
}

bool cn_input_held(int x, int y, int w, int h)
{
    return cn_input_holder(x, y, w, h) >= 0;
}

int cn_input_drag_dy(int x, int y, int w, int h)
{
    int slot = cn_input_holder(x, y, w, h);
    if (slot < 0)
        return 0;
    return cn_pointers[slot].y - cn_pointers[slot].start_y;
}

bool cn_input_any_pressed(void)
{
    for (int i = 0; i < g_event_count; ++i) {
        if (g_events[i].phase == CN_TOUCH_DOWN)
            return true;
    }
    return false;
}

void cn_input_consume(void)
{
    g_event_count = 0;
}
