/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster_imports.h>
#include <math.h>
#include "game.h"
#include "state.h"

#define WHITE 0xffff
#define BROWN 0x6200
#define LIGHT 0xffd8

static const uint16_t seat_colors[SEATS] = {0x07ff, 0xffe0, 0xfcbb, 0xb41f};
static const char *const ore_sprite[ORE_KINDS] = {
    "gold_mini.png", "gold_normal.png", "gold_normal_plus.png", "gold_big.png",
    "rock_mini.png", "rock_normal.png", "rock_big.png", "diamond.png",
    "question_bag.png", "mole_sheet.png", "mole_with_diamond_sheet.png",
    "skull.png", "bone.png", "tnt.png"
};

typedef struct { int x, y, w, h; } region_t;
static const region_t home_create = {38, 114, 119, 28};
static const region_t home_join = {163, 114, 119, 28};
static const region_t home_address = {38, 153, 244, 28};
static const region_t back = {255, 7, 60, 27};
static const region_t game_menu = {137, 17, 46, 22};
static const region_t keypad_clear = {219, 77, 76, 28};
static const region_t keypad_erase = {219, 108, 76, 28};
static const region_t keypad_colon = {219, 139, 76, 28};
static const region_t keypad_confirm = {219, 170, 76, 28};
static const region_t start_button = {87, 177, 146, 29};
static const region_t cancel_button = {99, 150, 122, 29};
static const region_t rematch_button = {160, 177, 121, 28};
static const region_t lobby_button = {39, 177, 116, 28};

static void sprite(const char *name, int frame, float x, float y, float angle, float ox, float oy)
{
    gm_blit(name, frame, x, y, angle, 1, 1, ox, oy);
}

static void plain(const char *name, int x, int y)
{
    sprite(name, 0, x, y, 0, 0, 0);
}

static int contains(region_t shape, int x, int y)
{
    return x >= shape.x && x < shape.x + shape.w && y >= shape.y && y < shape.y + shape.h;
}

static void border(region_t a, uint16_t color)
{
    gm_line(a.x, a.y, a.x + a.w - 1, a.y, color, 225);
    gm_line(a.x, a.y + a.h - 1, a.x + a.w - 1, a.y + a.h - 1, color, 225);
    gm_line(a.x, a.y, a.x, a.y + a.h - 1, color, 225);
    gm_line(a.x + a.w - 1, a.y, a.x + a.w - 1, a.y + a.h - 1, color, 225);
}

static void button(region_t a, const char *label, int enabled)
{
    gm_rect(a.x, a.y, a.w, a.h, enabled ? BROWN : 0x52a0, 215);
    border(a, enabled ? YELLOW : 0x9b64);
    gm_text(1, label, a.x + 8, a.y + 5, enabled ? WHITE : LIGHT);
}

static void shell(const char *title)
{
    plain("bg_goal.png", 0, 0);
    plain("text_goldminer.png", 54, 20);
    plain("panel.png", 27, 80);
    gm_text(2, title, 36, 88, YELLOW);
}

static void notice_line(const screen_t *s)
{
    if (!s->notice)
        return;
    gm_rect(27, 211, 266, 19, 0x2104, 220);
    gm_text(1, s->notice, 35, 212, YELLOW);
}

static void home(const screen_t *s)
{
    shell("Multiplayer");
    button(back, "BACK", 1);
    button(home_create, "Create Room", 1);
    button(home_join, "Join Room", 1);
    gm_rect(38, 153, 244, 28, BROWN, 215);
    border(home_address, YELLOW);
    gm_text(1, "Server:", 46, 158, LIGHT);
    gm_text(1, s->address, 98, 158, WHITE);
    gm_text(1, "Edit", 248, 158, YELLOW);
    gm_text(4, "2-4 players on the same network", 38, 184, LIGHT);
    notice_line(s);
}

static region_t key_cell(int column, int row)
{
    return (region_t){30 + column * 62, 77 + row * 31, 55, 28};
}

static const int keypad[4][3] = {
    {KEY_1, KEY_2, KEY_3}, {KEY_4, KEY_5, KEY_6},
    {KEY_7, KEY_8, KEY_9}, {NONE, KEY_0, KEY_DOT}
};

static int key_at(int page, int row, int col)
{
    int key = keypad[row][col];
    return page == CODE_SCREEN && key == KEY_DOT ? NONE : key;
}

static void edit(const screen_t *s)
{
    int address = s->page == ADDRESS_SCREEN;
    plain("bg_goal.png", 0, 0);
    gm_text(2, address ? "Server Address" : "Join Room", 25, 16, YELLOW);
    button(back, "BACK", 1);
    const region_t field = {30, 46, 265, 25};
    gm_rect(field.x, field.y, field.w, field.h, BROWN, 220);
    border(field, YELLOW);
    gm_text(1, *s->entry ? s->entry : address ? "192.168.1.10:17881" : "Four-digit room code",
            39, 50, *s->entry ? WHITE : LIGHT);
    for (int row = 0; row < 4; ++row)
        for (int col = 0; col < 3; ++col) {
            int key = key_at(s->page, row, col);
            if (key != NONE) {
                char digit[2] = {key == KEY_DOT ? '.' : (char)('0' + key - KEY_0), 0};
                region_t a = key_cell(col, row);
                button(a, "", 1);
                gm_text(1, digit, a.x + 24, a.y + 5, WHITE);
            }
        }
    button(keypad_clear, "Clear", 1);
    button(keypad_erase, "Delete", 1);
    if (address)
        button(keypad_colon, ":", 1);
    button(keypad_confirm, address ? "Save" : "Join", 1);
    notice_line(s);
}

int active_seats(const snapshot_t *room)
{
    int count = 0;
    for (int i = 0; i < SEATS; ++i)
        count += room->seats[i].status == 1;
    return count;
}

static void lobby(const screen_t *s)
{
    const snapshot_t *room = &s->current;
    shell("Room");
    button(back, "LEAVE", 1);
    gm_text(2, room->code, 109, 88, WHITE);
    char text[24];
    aster_snprintf(text, sizeof text, "%d / 4", active_seats(room));
    gm_text(1, text, 246, 94, LIGHT);
    for (int i = 0; i < SEATS; ++i) {
        region_t a = {38 + i * 62, 116, 59, 54};
        gm_rect(a.x, a.y, a.w, a.h, BROWN, 215);
        border(a, room->you == i ? WHITE : YELLOW);
        if (room->seats[i].status == 1) {
            sprite("miner_sheet.png", 0, a.x + 30, a.y + 1, 0, 16, 0);
            aster_snprintf(text, sizeof text, "P%d%s", i + 1,
                           room->you == i ? " You" : room->host == i ? " Host" : "");
        } else
            aster_snprintf(text, sizeof text, "Open");
        gm_text(4, text, a.x + 5, a.y + 37, LIGHT);
    }
    if (room->you == room->host)
        button(start_button, active_seats(room) >= 2 ? "Start Match" : "Need 2 Players",
               active_seats(room) >= 2);
    else
        gm_text(1, "Waiting for the host", 88, 179, WHITE);
    if (s->notice)
        notice_line(s);
    else {
        gm_rect(27, 210, 266, 19, BROWN, 220);
        gm_text(4, room->interrupted ? "Too few players. The match ended." :
                "Share the four-digit room code", 34, 210, YELLOW);
    }
}

int view_frame_mix(const screen_t *s)
{
    if (s->current.tick == s->previous.tick)
        return 100;
    unsigned age = s->now - s->received_at;
    return age < 80 ? (int)(age * 100 / 80) : 100;
}

static void draw_hooks(const screen_t *s)
{
    const snapshot_t *room = &s->current;
    int mix = view_frame_mix(s);
    for (int i = 0; i < SEATS; ++i) {
        const seat_t *seat = &room->seats[i];
        if (seat->status != 1)
            continue;
        const seat_t *old = &s->previous.seats[i];
        int x = seat->x, y = seat->y;
        if (old->status == 1 && old->anchor == seat->anchor &&
            !(old->hook == BACK && seat->hook == AIM)) {
            x = (old->x * (100 - mix) + x * mix) / 100;
            y = (old->y * (100 - mix) + y * mix) / 100;
        }
        float dx = x - (int)seat->anchor, dy = y - ANCHOR_Y;
        float angle = -atan2f(dx, dy);
        float length = sqrtf(dx * dx + dy * dy);
        float base = length > 13 ? 1 - 13 / length : 0;
        int hx = (int)(seat->anchor + dx * base), hy = (int)(ANCHOR_Y + dy * base);
        gm_line(seat->anchor, ANCHOR_Y, hx, hy, 0x4208, 255);
        if (seat->carried) {
            const char *name = ore_sprite[seat->carried - 1];
            sprite(name, 0, x, y, angle, gm_width(name) / 2.f, gm_height(name) / 3.f);
        }
        sprite("hook_sheet.png", seat->carried ? 2 : seat->hook == OUT ? 1 : 0,
               hx, hy, angle, 6.5f, 0);
        if (seat->points && seat->age < 20) {
            char points[12];
            aster_snprintf(points, sizeof points, "+$%u", (unsigned)seat->points);
            gm_text(5, points, seat->anchor - 13, 65 - seat->age / 2, YELLOW);
        }
    }
}

static void game_view(const screen_t *s)
{
    const snapshot_t *room = &s->current;
    char text[24], bg[] = "bg_level_A.png";
    bg[9] = (char)('A' + room->bg);
    plain("bg_top.png", 0, 0);
    plain(bg, 0, PLATFORM_Y);
    for (unsigned i = 0; i < room->ore_count; ++i) {
        const ore_t *ore = &room->ores[i];
        plain(ore_sprite[ore->kind - 1], ore->x, ore->y);
    }
    for (int i = 0; i < SEATS; ++i) {
        const seat_t *seat = &room->seats[i];
        if (seat->status != 1)
            continue;

        int frame = seat->hook == BACK ? room->tick / 4 % 3 : seat->hook == OUT ? 2 : 0;
        sprite("miner_sheet.png", frame, seat->anchor + 7, PLATFORM_Y - 1, 0, 16, 40);

        int x = seat->anchor < 160 ? seat->anchor - 45 : seat->anchor + 23;
        region_t card = {x, 3, 35, 32};
        gm_rect(card.x, card.y, card.w, card.h, BROWN, 218);
        border(card, seat_colors[i]);
        aster_snprintf(text, sizeof text, "P%d%s", i + 1, i == room->you ? "*" : "");
        gm_text(4, text, x + 3, 3, WHITE);
        aster_snprintf(text, sizeof text, "$%u", (unsigned)seat->score);
        gm_text(3, text, x + 2, 18, YELLOW);
    }
    draw_hooks(s);
    unsigned seconds = (room->timer + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND;
    gm_rect(137, 2, 46, 14, BROWN, 218);
    aster_snprintf(text, sizeof text, "%us %u/%d", seconds, (unsigned)room->round, ROUNDS);
    gm_text(3, text, 141, 1, WHITE);
    button(game_menu, "MENU", 1);
    if (room->phase == COUNTDOWN) {
        region_t prompt = {106, 90, 108, 54};
        gm_rect(prompt.x, prompt.y, prompt.w, prompt.h, BROWN, 224);
        border(prompt, YELLOW);
        gm_text(1, "Get Ready", 124, 95, WHITE);
        aster_snprintf(text, sizeof text, "%u", seconds);
        gm_text(2, text, 155, 111, YELLOW);
    }
    notice_line(s);
}

static void results(const screen_t *s)
{
    const snapshot_t *room = &s->current;
    int final = room->phase == FINAL;
    shell(final ? "Match Results" : "Round Results");
    button(back, "LEAVE", 1);
    gm_text(4, "Round", 174, 95, LIGHT);
    gm_text(4, "Total", 244, 95, LIGHT);
    int order[SEATS], count = 0;
    for (int i = 0; i < SEATS; ++i) {
        if (!room->seats[i].status)
            continue;
        int at = count++;
        while (at > 0) {
            const seat_t *a = &room->seats[i], *b = &room->seats[order[at - 1]];
            unsigned first = final ? a->score : a->round_score;
            unsigned second = final ? b->score : b->round_score;
            int withdrawn_a = a->status == 2, withdrawn_b = b->status == 2;
            if (withdrawn_a > withdrawn_b || (withdrawn_a == withdrawn_b && first <= second))
                break;
            order[at] = order[at - 1];
            --at;
        }
        order[at] = i;
    }
    for (int row = 0; row < count; ++row) {
        int i = order[row], y = 108 + row * 16;
        const seat_t *seat = &room->seats[i];
        char label[32];
        const char *marker = final && seat->status != 2 &&
                             seat->score == room->seats[order[0]].score ? "*" : "";
        aster_snprintf(label, sizeof label, "%sP%d%s", marker, i + 1,
                       i == room->you ? " You" : seat->status == 2 ? " Left" : "");
        gm_text(4, label, 42, y, seat_colors[i]);
        aster_snprintf(label, sizeof label, "$%u", (unsigned)seat->round_score);
        gm_text(4, label, 174, y, WHITE);
        aster_snprintf(label, sizeof label, "$%u", (unsigned)seat->score);
        gm_text(4, label, 244, y, YELLOW);
    }
    if (final && room->you == room->host) {
        button(lobby_button, "Room Lobby", 1);
        button(rematch_button, "Play Again", active_seats(room) >= 2);
    } else if (!final) {
        char caption[32];
        aster_snprintf(caption, sizeof caption, "Next round in %us",
                       (unsigned)((room->timer + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND));
        gm_text(4, caption, 105, 181, LIGHT);
    } else
        gm_text(4, "Waiting for the host", 102, 181, LIGHT);
    notice_line(s);
}

int view_hit(const screen_t *s, int x, int y)
{
    const snapshot_t *r = &s->current;
    switch (s->page) {
    case HOME_SCREEN:
        if (contains(back, x, y)) return EXIT_APP;
        if (contains(home_create, x, y)) return CREATE_ROOM;
        if (contains(home_join, x, y)) return OPEN_CODE;
        if (contains(home_address, x, y)) return EDIT_ADDRESS;
        break;
    case ADDRESS_SCREEN:
    case CODE_SCREEN:
        if (contains(back, x, y)) return CLOSE_SCREEN;
        if (contains(keypad_clear, x, y)) return CLEAR;
        if (contains(keypad_erase, x, y)) return ERASE;
        if (contains(keypad_confirm, x, y)) return CONFIRM;
        if (s->page == ADDRESS_SCREEN && contains(keypad_colon, x, y)) return KEY_COLON;
        for (int row = 0; row < 4; ++row)
            for (int col = 0; col < 3; ++col)
                if (contains(key_cell(col, row), x, y)) return key_at(s->page, row, col);
        break;
    case CONNECT_SCREEN:
        if (contains(cancel_button, x, y)) return CLOSE_SCREEN;
        break;
    case ROOM_SCREEN:
        if (r->phase == COUNTDOWN || r->phase == PLAY) {
            if (contains(game_menu, x, y)) return CLOSE_SCREEN;
            if (r->phase == PLAY && r->seats[r->you].hook == AIM && y >= PLATFORM_Y)
                return FIRE_HOOK;
            break;
        }
        if (contains(back, x, y)) return CLOSE_SCREEN;
        if (r->you != r->host) break;
        if (r->phase == LOBBY && active_seats(r) >= 2 && contains(start_button, x, y))
            return START_MATCH;
        if (r->phase == FINAL && contains(lobby_button, x, y)) return BACK_TO_LOBBY;
        if (r->phase == FINAL && active_seats(r) >= 2 && contains(rematch_button, x, y))
            return START_MATCH;
        break;
    }
    return NONE;
}

void view_draw(const screen_t *s)
{
    switch (s->page) {
    case HOME_SCREEN: home(s); break;
    case ADDRESS_SCREEN:
    case CODE_SCREEN: edit(s); break;
    case CONNECT_SCREEN:
        shell("Connecting...");
        gm_text(1, s->address, 39, 120, LIGHT);
        button(cancel_button, "Cancel", 1);
        break;
    case ROOM_SCREEN:
        if (s->current.phase == LOBBY) lobby(s);
        else if (s->current.phase <= PLAY) game_view(s);
        else results(s);
        break;
    }
}
