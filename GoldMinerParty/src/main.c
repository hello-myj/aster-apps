/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster/aster.h>
#include <aster_imports.h>
#include "game.h"
#include "state.h"

#define SERVER_PORT 17881u
#define VERSION 2u
#define HEADER 15u
#define SEAT_BYTES 15u
#define SNAPSHOT_MIN (HEADER + SEATS * SEAT_BYTES + 1u)

static char address[22] = "127.0.0.1";
static char entry[sizeof address];
static screen_t screen = {.address = address, .entry = entry};
static aster_ws_message_t inbound;
static int32_t socket_handle;
static uint32_t opened_at, fire_expiration;
static uint8_t pending[6];
static uint32_t pending_size;

static void move_to(int page)
{
    screen.page = page;
}

static void notice(const char *message)
{
    screen.notice = message;
    screen.notice_until = screen.now + 4200;
}

static void disconnect(const char *message)
{
    if (socket_handle > 0)
        aster_ws_close((uint32_t)socket_handle);
    socket_handle = 0;
    pending_size = 0;
    screen.received_at = 0;
    screen.current = (snapshot_t){0};
    screen.previous = (snapshot_t){0};
    move_to(HOME_SCREEN);
    notice(message);
}

static int number(const char **source, unsigned limit, unsigned *value)
{
    const char *p = *source;
    unsigned result = 0;
    if (*p < '0' || *p > '9')
        return 0;
    do {
        result = result * 10 + (unsigned)(*p++ - '0');
        if (result > limit)
            return 0;
    } while (*p >= '0' && *p <= '9');
    *source = p;
    *value = result;
    return 1;
}

static int endpoint(const char *text, char *url, unsigned capacity)
{
    unsigned octets[4], port = SERVER_PORT;
    for (int i = 0; i < 4; ++i) {
        if (!number(&text, 255, &octets[i]) || (i < 3 && *text++ != '.'))
            return 0;
    }
    if (*text == ':') {
        ++text;
        if (!number(&text, 65535, &port) || !port)
            return 0;
    }
    if (*text || !octets[0] || octets[0] >= 224)
        return 0;
    return aster_snprintf(url, capacity, "ws://%u.%u.%u.%u:%u/mine",
                          octets[0], octets[1], octets[2], octets[3], port);
}

static uint16_t u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (uint16_t)p[1] << 8);
}

static int read_snapshot(const uint8_t *data, uint32_t size, snapshot_t *out)
{
    if (size < SNAPSHOT_MIN || data[2] >= SEATS || data[3] >= SEATS ||
        data[4] > FINAL || data[5] > ROUNDS || (data[4] != LOBBY && !data[5]))
        return 0;
    out->you = data[2];
    out->host = data[3];
    out->phase = data[4];
    out->round = data[5];
    for (unsigned i = 0; i < 4; ++i) {
        if (data[6 + i] < '0' || data[6 + i] > '9')
            return 0;
        out->code[i] = (char)data[6 + i];
    }
    out->timer = u16(data + 10);
    out->tick = u16(data + 12);
    out->interrupted = data[14] & 1;
    out->bg = data[14] >> 4;
    if (out->bg > 4)
        return 0;
    const uint8_t *p = data + HEADER;
    for (int i = 0; i < SEATS; ++i, p += SEAT_BYTES) {
        if (p[0] > 3 || u16(p + 1) > 320 || u16(p + 3) > 320 || p[5] > 239 ||
            p[6] > BACK || p[7] > ORE_KINDS)
            return 0;
        out->seats[i] = (seat_t){
            .status = p[0], .anchor = u16(p + 1), .x = u16(p + 3), .y = p[5],
            .hook = p[6], .carried = p[7], .score = u16(p + 8), .round_score = u16(p + 10),
            .points = u16(p + 12), .age = p[14]
        };
    }
    out->ore_count = *p++;
    if (out->seats[out->you].status != 1 || out->seats[out->host].status != 1 ||
        out->ore_count > MAX_ORES || size != SNAPSHOT_MIN + 4u * out->ore_count)
        return 0;
    for (unsigned i = 0; i < out->ore_count; ++i, p += 4) {
        if (u16(p) >= 320 || p[2] < 40 || p[2] >= 240 || !p[3] || p[3] > ORE_KINDS)
            return 0;
        out->ores[i] = (ore_t){u16(p), p[2], p[3]};
    }
    return 1;
}

static void handle_packet(void)
{
    static const char *const errors[] = {
        "Incompatible room service", "Room code not found", "Room is full", "Match in progress",
        "Only the host can do that", "At least two players required", "Room service is full"
    };
    const uint8_t *data = inbound.data;
    if (inbound.opcode != ASTER_WS_OPCODE_BINARY || inbound.length < 2 || data[0] != VERSION) {
        disconnect(errors[0]);
        return;
    }
    if (data[1] == 2 && inbound.length == 3) {
        unsigned code = data[2];
        const char *error = code >= 1 && code <= sizeof errors / sizeof errors[0]
                            ? errors[code - 1] : errors[0];
        if (screen.page == CONNECT_SCREEN)
            disconnect(error);
        else
            notice(error);
        return;
    }
    snapshot_t next = {0};
    if (data[1] != 1 || !read_snapshot(data, inbound.length, &next)) {
        disconnect(errors[0]);
        return;
    }
    const snapshot_t *old = &screen.current;
    int waiting = screen.page == CONNECT_SCREEN;
    int changed = waiting || next.phase != old->phase || next.round != old->round;
    int phase_changed = changed || next.interrupted != old->interrupted;
    int mix = !changed && next.tick > old->tick && next.tick - old->tick <= 4;
    screen.previous = mix ? *old : next;
    if (phase_changed)
        aster_logf(ASTER_LOG_INFO, "MineParty phase=%u round=%u seat=%u room=%s",
                   (unsigned)next.phase, (unsigned)next.round, (unsigned)next.you, next.code);
    const seat_t *mine = &next.seats[next.you], *before = &old->seats[next.you];
    if (mine->score > before->score) {
        aster_logf(ASTER_LOG_INFO, "MineParty score=%u", (unsigned)next.seats[next.you].score);
        gm_audio_play(A_MONEY);
    } else if (next.phase == PLAY && mine->hook != before->hook) {
        gm_audio_play(mine->hook == OUT ? A_START : mine->hook == BACK ? A_BACK : A_RESET);
    }
    screen.current = next;
    screen.received_at = screen.now;
    if (waiting) {
        move_to(ROOM_SCREEN);
        notice(0);
    }
}

static void poll_network(void)
{
    if (screen.page != ROOM_SCREEN && screen.page != CONNECT_SCREEN)
        return;
    if (screen.page == CONNECT_SCREEN && screen.now - opened_at > 10000) {
        disconnect("Connection timed out");
        return;
    }
    if (screen.page == ROOM_SCREEN && screen.now - screen.received_at > 6000) {
        disconnect("Room connection lost");
        return;
    }
    if (!socket_handle) {
        char url[64];
        int length = endpoint(address, url, sizeof url);
        if (!length) {
            disconnect("Invalid server address");
            return;
        }
        int32_t opened = aster_ws_connect(url, (uint32_t)length, 8000);
        if (opened == ASTER_EAGAIN || opened == ASTER_EBUSY)
            return;
        if (opened < 0) {
            disconnect("Cannot connect. Check Wi-Fi");
            return;
        }
        socket_handle = opened;
    }

    uint32_t handle = (uint32_t)socket_handle;
    aster_ws_status_t status;
    int rc = aster_ws_status(handle, &status, sizeof status);
    if (rc == ASTER_EAGAIN)
        return;
    if (rc < 0 || status.state >= ASTER_WS_STATE_CLOSING) {
        disconnect(screen.page == CONNECT_SCREEN ? "Cannot reach server. Check address"
                                                  : "Room disconnected");
        return;
    }
    if (status.state != ASTER_WS_STATE_READY)
        return;
    for (int i = 0; i < 4; ++i) {
        rc = aster_ws_recv(handle, &inbound, sizeof inbound);
        if (rc == ASTER_EAGAIN)
            break;
        if (rc < 0) {
            disconnect("Room disconnected");
            return;
        }
        handle_packet();
        if (!socket_handle)
            return;
    }
    if (pending_size && pending[1] == FIRE && (screen.current.phase != PLAY ||
        pending[2] != screen.current.round || (int32_t)(screen.now - fire_expiration) >= 0))
        pending_size = 0;
    if (pending_size) {
        rc = aster_ws_send(handle, ASTER_WS_OPCODE_BINARY, pending, pending_size);
        if (rc == ASTER_OK)
            pending_size = 0;
        else if (rc != ASTER_EAGAIN)
            disconnect("Room disconnected");
    }
}

static void enqueue(uint8_t action)
{
    pending[0] = VERSION;
    pending[1] = action;
    pending_size = 2;
}

static void connect_room(uint8_t action)
{
    enqueue(action);
    if (action == JOIN) {
        memcpy(pending + 2, entry, 4);
        pending_size += 4;
    }
    opened_at = screen.now;
    move_to(CONNECT_SCREEN);
    notice(0);
}

static void edit_entry(int action)
{
    size_t length = strlen(entry);
    if (action == CLEAR)
        entry[0] = 0;
    else if (action == ERASE && length > 0)
        entry[length - 1] = 0;
    else if (action >= KEY_0 && action <= KEY_COLON &&
             (screen.page == ADDRESS_SCREEN || action <= KEY_9) &&
             length < (screen.page == CODE_SCREEN ? 4 : sizeof entry - 1)) {
        entry[length] = action <= KEY_9 ? (char)('0' + action - KEY_0) :
                        action == KEY_DOT ? '.' : ':';
        entry[length + 1] = 0;
    }
}

static void activate(int action)
{
    snapshot_t *s = &screen.current;
    switch (action) {
    case EDIT_ADDRESS:
        memcpy(entry, address, sizeof entry);
        move_to(ADDRESS_SCREEN);
        notice(0);
        break;
    case OPEN_CODE:
        entry[0] = 0;
        move_to(CODE_SCREEN);
        notice(0);
        break;
    case CREATE_ROOM: connect_room(CREATE); break;
    case CONFIRM: {
        char url[64];
        if (screen.page == CODE_SCREEN && strlen(entry) == 4)
            connect_room(JOIN);
        else if (screen.page == ADDRESS_SCREEN && endpoint(entry, url, sizeof url)) {
            memcpy(address, entry, sizeof entry);
            move_to(HOME_SCREEN);
            notice(0);
        } else
            notice(screen.page == CODE_SCREEN ? "Enter four digits" : "Enter IPv4 address and optional port");
        break;
    }
    case CLOSE_SCREEN: disconnect(0); break;
    case EXIT_APP: move_to(SOLO_SCREEN); break;
    case START_MATCH:
        if (!pending_size && s->you == s->host && active_seats(s) >= 2 &&
            (s->phase == LOBBY || s->phase == FINAL))
            enqueue(START);
        break;
    case BACK_TO_LOBBY:
        if (!pending_size && s->you == s->host && s->phase == FINAL)
            enqueue(RETURN_LOBBY);
        break;
    case FIRE_HOOK:
        if (!pending_size && s->phase == PLAY && s->seats[s->you].hook == AIM) {
            int mix = view_frame_mix(&screen);
            uint16_t tick = mix < 50 ? screen.previous.tick : s->tick;
            enqueue(FIRE);
            pending[2] = s->round;
            pending[3] = (uint8_t)tick;
            pending[4] = (uint8_t)(tick >> 8);
            pending_size = 5;
            fire_expiration = screen.now + 200;
        }
        break;
    default:
        if (screen.page == ADDRESS_SCREEN || screen.page == CODE_SCREEN)
            edit_entry(action);
        break;
    }
}

int party_active(void)
{
    return screen.page != SOLO_SCREEN;
}

void party_open(void)
{
    move_to(HOME_SCREEN);
    notice(0);
}

void party_update(void)
{
    screen.now = aster_time_now_ms();
    poll_network();
    if (screen.notice && (int32_t)(screen.now - screen.notice_until) >= 0)
        notice(0);
}

void party_draw(void)
{
    view_draw(&screen);
}

void party_touch(int x, int y)
{
    screen.now = aster_time_now_ms();
    activate(view_hit(&screen, x, y));
}

void party_key(unsigned key)
{
    screen.now = aster_time_now_ms();
    int editing = screen.page == ADDRESS_SCREEN || screen.page == CODE_SCREEN;
    if (key == 1)
        activate(screen.page == HOME_SCREEN ? EXIT_APP : CLOSE_SCREEN);
    else if (editing && key >= 2 && key <= 11)
        activate(KEY_0 + (int)((key - 1) % 10));
    else if (editing && key == 14)
        activate(ERASE);
    else if (editing && key == 52)
        activate(KEY_DOT);
    else if (editing && key == 28)
        activate(CONFIRM);
    else if (screen.page == ROOM_SCREEN && key == 57)
        activate(screen.current.phase == PLAY ? FIRE_HOOK : START_MATCH);
}

void party_stop(void)
{
    if (socket_handle > 0) {
        aster_ws_close((uint32_t)socket_handle);
        socket_handle = 0;
    }
}
