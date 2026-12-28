/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster/aster.h>
#include <aster_imports.h>
#include "game.h"
#include "state.h"
#include "lan.h"

#define SERVER_PORT 17881u
#define PROFILE_MAGIC 0x31504d47u

static char entry[24];
static screen_t screen = {.entry = entry, .direct = 1};
static int desktop;
static match_t local_game;
static uint32_t local_step, seed = 0xa03df791;
static aster_ws_message_t inbound;
static int32_t socket_handle;
static uint32_t opened_at, retry_at, next_attempt;
static uint8_t ticket[TICKET_SIZE], pending[14];
static unsigned pending_size;
static uint32_t expires;
static int loaded;
const char *const errors[] = {
    "", "联机版本不同，请更新房间服务", "找不到房间，请检查房间号", "房间已满",
    "本局已经开始", "只有房主可以设置", "至少两人，可点空位添加电脑",
    "房间服务已满", "还有玩家未准备", "组队需要四人，点空位添加电脑",
    "座位已过期，请重新加入", "规则已变更，请重新确认"
};

static void move_to(int page)
{
    screen.page = page;
    screen.menu = 0;
    screen.notice = 0;
    screen.changed_at = screen.now;
}

static void notice(const char *message)
{
    screen.notice = message;
    screen.notice_until = screen.now + 2800;
}

static int number(const char **source, unsigned limit, unsigned *value)
{
    const char *p = *source;
    unsigned result = 0;
    if (*p < '0' || *p > '9') return 0;
    do {
        result = result * 10 + (unsigned)(*p++ - '0');
        if (result > limit) return 0;
    } while (*p >= '0' && *p <= '9');
    *source = p;
    *value = result;
    return 1;
}

static int endpoint(const char *text, char *url, unsigned capacity)
{
    unsigned octets[4], port = SERVER_PORT;
    for (int i = 0; i < 4; ++i)
        if (!number(&text, 255, &octets[i]) || (i < 3 && *text++ != '.')) return 0;
    if (*text == ':') {
        ++text;
        if (!number(&text, 65535, &port) || !port) return 0;
    }
    if (*text || !octets[0] || octets[0] >= 224) return 0;
    return aster_snprintf(url, capacity, "ws://%u.%u.%u.%u:%u/mine",
                          octets[0], octets[1], octets[2], octets[3], port);
}

/* Aster exposes no rename operation. Alternate two small records so a short
 * write or a power loss never truncates the most recent valid generation. */
static const char *const slots[] = {"/data/party0.bin", "/data/party1.bin"};

static uint32_t stamp(const profile_t *p)
{
    uint32_t value = 2166136261u;
    const uint8_t *bytes = (const uint8_t *)p;
    for (size_t i = 0; i < offsetof(profile_t, checksum); ++i)
        value = (value ^ bytes[i]) * 16777619u;
    return value;
}

static int read_record(unsigned slot, profile_t *p)
{
    aster_handle_t f;
    const char *path = slots[slot];
    if (aster_fs_open(path, strlen(path), ASTER_FS_O_RDONLY, &f) < 0) return 0;
    int n = aster_fs_read(f, p, sizeof(*p));
    aster_fs_close(f);
    char url[64];
    return n == sizeof(*p) && p->magic == PROFILE_MAGIC && p->checksum == stamp(p) &&
        (p->generation & 1) == slot && !p->address[sizeof(p->address)-1] &&
        p->music <= 1 && p->sounds <= 1 && p->combo <= 5 && endpoint(p->address, url, sizeof url);
}

static void load_profile(void)
{
    profile_t *p = &screen.profile, candidate;
    *p = (profile_t){.magic = PROFILE_MAGIC, .music = 1, .sounds = 1, .address = "127.0.0.1"};
    int found = 0;
    for (unsigned slot = 0; slot < 2; ++slot) {
        if (read_record(slot, &candidate) && (!found || (int32_t)(candidate.generation - p->generation) > 0)) {
            *p = candidate;
            found = 1;
        }
    }
}

static void save_profile(void)
{
    aster_handle_t f;
    profile_t copy = screen.profile, verify;
    ++copy.generation;
    copy.checksum = stamp(&copy);
    unsigned slot = copy.generation & 1;
    const char *path = slots[slot];
    if (aster_fs_open(path, strlen(path),
        ASTER_FS_O_WRONLY | ASTER_FS_O_CREAT | ASTER_FS_O_TRUNC, &f) >= 0) {
        int n = aster_fs_write(f, &copy, sizeof(copy));
        int rc = aster_fs_close(f);
        if (n == sizeof(copy) && rc >= 0 && read_record(slot, &verify) &&
            !memcmp(&verify, &copy, sizeof(copy))) {
            screen.profile = copy;
            screen.save_failed = 0;
            return;
        }
    }
    screen.save_failed = 1;
    notice("存储失败，请检查剩余空间");
    aster_printf("MineParty profile save failed");
}

/* -1 loss, 0 draw, 1 win. Equal leaders share the podium and get a draw. */
int win_state(const snapshot_t *s, int id)
{
    if (s->mode == COOP) return s->stars * 2 > s->rounds ? 1 : -1;
    if (s->mode == TEAMS) {
        unsigned a = earnings(s, team(s, id), 0), b = earnings(s, !team(s, id), 0);
        return a > b ? 1 : a == b ? 0 : -1;
    }
    unsigned score = s->seats[id].score;
    int tied = 0;
    for (int i = 0; i < SEATS; ++i) {
        if (i == id || !s->seats[i].status) continue;
        if (s->seats[i].score > score) return -1;
        if (s->seats[i].score == score) tied = 1;
    }
    return tied ? 0 : 1;
}

static void save_results(const snapshot_t *s)
{
    profile_t *p = &screen.profile;
    const seat_t *mine = &s->seats[s->you];
    ++p->matches;
    if (win_state(s, s->you) > 0) ++p->wins;
    p->catches += mine->catches;
    if (mine->score > p->record) p->record = mine->score;
    if (mine->best_combo > p->combo) p->combo = mine->best_combo;
    save_profile();
}

static void close_socket(void)
{
    lan_leave(screen.now);
    if (socket_handle > 0) aster_ws_close((uint32_t)socket_handle);
    socket_handle = 0;
    pending_size = 0;
}

static void leave(const char *reason)
{
    close_socket();
    screen.received_at = 0;
    screen.current = (snapshot_t){0};
    screen.previous = (snapshot_t){0};
    move_to(screen.local ? HOME_SCREEN : NET_SCREEN);
    screen.reconnect = screen.local = 0;
    if (reason) notice(reason);
}

static void update_music(void)
{
    int playing = screen.page == ROOM_SCREEN && is_match(screen.current.phase);
    int desired = !screen.profile.music || !party_active() ? 0 : playing ? 2 : 1;
    party_music(desired, screen.now);
}

static void observe(const snapshot_t *next)
{
    const snapshot_t *old = &screen.current;
    int first = screen.page != ROOM_SCREEN;
    int changed = first || next->phase != old->phase || next->round != old->round ||
                  (next->phase != LOBBY && next->serial != old->serial);
    int mix = !changed && next->tick > old->tick && next->tick - old->tick <= 5;
    if (changed) {
        if (first) move_to(ROOM_SCREEN);
        screen.reconnect = 0;
        screen.changed_at = screen.now;
        screen.notice = 0;
        aster_logf(ASTER_LOG_INFO, "MineParty phase=%u round=%u seat=%u room=%s",
                   (unsigned)next->phase, (unsigned)next->round, (unsigned)next->you, next->code);
        if (next->phase == FINAL && (old->phase != FINAL || next->serial != old->serial))
            save_results(next);
    }
    if (!first && !screen.local) {
        for (int i = 0; i < SEATS; ++i) {
            if (next->seats[i].status == RELIEF && old->seats[i].status == HUMAN)
                notice("队友断线，电脑暂时代班");
            if (next->seats[i].status == HUMAN && old->seats[i].status == RELIEF)
                notice("玩家已回到矿区");
        }
        if (old->host != next->host && next->host == next->you) notice("你已接任房主");
    }
    if (!screen.local && (changed || old->host != next->host ||
        participants(old) != participants(next) || old->mode != next->mode ||
        old->seats[next->you].ready != next->seats[next->you].ready ||
        old->seats[next->you].choice != next->seats[next->you].choice)) {
        aster_logf(ASTER_LOG_INFO, "MineParty host=%u count=%d ready=%u kit=%u mode=%u",
                   (unsigned)next->host, participants(next), (unsigned)next->seats[next->you].ready,
                   (unsigned)next->seats[next->you].choice, (unsigned)next->mode);
    }
    int sound = -1, raid = NO_RAID;
    for (int i = 0; i < SEATS; ++i) {
        const seat_t *p = next->seats + i, *last = old->seats + i;
        if (!active(p) || !is_match(next->phase) || first) continue;
        if (p->burst_age < last->burst_age) sound = A_EXPLODE;
        if (i != next->you && !(screen.local == 2 && i == 1)) continue;
        if (p->raid && (p->raid_age < last->raid_age || p->raid != last->raid ||
                       p->steals > last->steals)) {
            aster_logf(ASTER_LOG_INFO, "MineParty raid=%u seat=%u steals=%u",
                       (unsigned)p->raid, (unsigned)i, (unsigned)p->steals);
            if (raid != RAID_WON) raid = p->raid;
        }
        if (p->score > last->score) {
            aster_logf(ASTER_LOG_INFO, "MineParty score=%u seat=%u", p->score, (unsigned)i);
            if (sound != A_EXPLODE) sound = A_MONEY;
        } else if (sound < 0 && p->hook != last->hook && p->hook != AIM) {
            sound = p->hook == OUT ? A_START : A_BACK;
        }
        if (p->power == POWER_HIT && last->power != POWER_HIT)
            aster_logf(ASTER_LOG_INFO, "MineParty boost seat=%u", (unsigned)i);
    }
    screen.previous = mix ? *old : (next->tick == old->tick && !changed ? screen.previous : *next);
    screen.current = *next;
    screen.received_at = screen.now;
    if (changed) update_music();
    if (changed && next->phase == FINAL && !first)
        sound = win_state(next, next->you) >= 0 ? A_HIGH : A_NORMAL;
    if (changed && next->phase == COUNTDOWN && screen.profile.sounds)
        party_effects_prepare();
    if (raid && screen.profile.sounds) party_raid_effect(raid == RAID_WON);
    if (sound >= 0 && screen.profile.sounds && (!raid || sound == A_EXPLODE || sound == A_MONEY))
        gm_audio_play(sound);
}

static void start_local(unsigned humans)
{
    screen.local = humans;
    local_step = screen.now;
    seed += screen.now + 0x9e3779b9;
    match_new(&local_game, 0, seed, humans);
    observe(&local_game.s);
}

static void enqueue(int action)
{
    pending[0] = WIRE_VERSION;
    pending[1] = action;
    pending_size = 2;
}

static const char *network_issue(int rc)
{
    switch (rc) {
    case ASTER_EPERM: return "请允许游戏使用网络";
    case ASTER_ENODEV:
    case ASTER_ENETUNREACH: return "请先连接同一局域网的 Wi-Fi";
    case ASTER_ENOTSUP: return "当前设备不支持此联机方式";
    case ASTER_ENOSPC:
    case ASTER_EBUSY: return "网络暂忙，请稍后再试";
    case ASTER_ETIMEDOUT: return screen.direct ? "请检查房间号和同网段连接" : "请检查服务地址和端口";
    case ASTER_ECONNREFUSED: return "请在电脑上开启房间服务";
    case ASTER_EPIPE: return screen.direct ? "房主已解散房间" : "房间连接已断开";
    case ASTER_EINVAL: return screen.direct ? "直连房间号无效" : "房间服务地址无效";
    default: return screen.direct ? "直连失败，请检查无线网络" : "请检查电脑服务地址及网络";
    }
}

/* Keep older profiles readable, but never try to contact the device itself
 * when a saved desktop loopback address is selected on a physical board. */
static int loopback(const char *address)
{
    unsigned first;
    return !desktop && number(&address, 255, &first) && first == 127 && *address == '.';
}

static void connect_room(int action)
{
    if (screen.direct) {
        if (action == CREATE) screen.direct_code[0] = 0;
        else memcpy(screen.direct_code, entry, sizeof screen.direct_code);
        seed += screen.now + 0x9e3779b9u;
        int rc = lan_begin(action == CREATE ? &local_game : NULL, screen.direct_code,
                           screen.now, seed, desktop);
        if (rc < 0) { notice(network_issue(rc)); return; }
        move_to(CONNECT_SCREEN);
        return;
    }
    if (loopback(screen.profile.address)) {
        entry[0] = 0;
        move_to(ADDRESS_SCREEN);
        notice("真机请填写电脑的局域网地址");
        return;
    }
    if (aster_system_has_feature(ASTER_FEATURE_WEBSOCKET) <= 0) {
        notice("请先开启网络功能再联机");
        return;
    }
    enqueue(action);
    if (action == JOIN) {
        memcpy(pending + 2, entry, 4);
        pending_size = 6;
    } else if (action == REJOIN) {
        memcpy(pending + 2, screen.current.code, 4);
        memcpy(pending + 6, ticket, TICKET_SIZE);
        pending_size = 14;
    }
    opened_at = screen.now;
    move_to(CONNECT_SCREEN);
}

static void lost(const char *reason)
{
    close_socket();
    if (screen.page == ROOM_SCREEN && screen.current.phase != LOBBY) {
        screen.reconnect = 1;
        retry_at = screen.now;
    }
    if (!screen.reconnect || screen.now - retry_at >= 20000) {
        leave(reason);
        return;
    }
    next_attempt = screen.now + 550;
    connect_room(REJOIN);
}

static void handle_packet(void)
{
    const uint8_t *data = inbound.data;
    if (inbound.opcode != ASTER_WS_OPCODE_BINARY || inbound.length < 2 ||
        data[0] != WIRE_VERSION) {
        leave(errors[BAD_WIRE]);
        return;
    }
    if (data[1] == 2 && inbound.length == 3) {
        int code = data[2];
        const char *error = errors[code > 0 && code <= RULE_CHANGED ? code : BAD_WIRE];
        if (screen.page == CONNECT_SCREEN) leave(error);
        else notice(error);
        return;
    }
    snapshot_t next = {0};
    if (inbound.length < BASE_SIZE + TICKET_SIZE || inbound.length > sizeof(next) + TICKET_SIZE) {
        leave(errors[BAD_WIRE]);
        return;
    }
    unsigned len = inbound.length - TICKET_SIZE;
    memcpy(&next, data, len);
    if (!snapshot_valid(&next, len)) {
        leave(errors[BAD_WIRE]);
        return;
    }
    memcpy(ticket, data + len, TICKET_SIZE);
    observe(&next);
}

static void poll_direct(void)
{
    snapshot_t next;
    int rule;
    int rc = lan_poll(screen.now, &next, screen.direct_code, &rule);
    if (rc < 0) {
        aster_logf(ASTER_LOG_WARN, "MineParty direct error=%d rule=%d", rc, rule);
        leave(rule ? errors[rule] : network_issue(rc));
        return;
    }
    if (rc) {
        int recovered = screen.reconnect;
        screen.reconnect = 0;
        observe(&next);
        if (recovered) notice("已恢复直连");
    } else if (screen.page == ROOM_SCREEN && screen.current.you != screen.current.host &&
               !screen.reconnect && screen.now - screen.received_at > 4500) {
        screen.reconnect = 1;
        notice("正在等待房主恢复连接");
    }
    if (rule) notice(errors[rule]);
}

static void poll_network(void)
{
    if (screen.page != ROOM_SCREEN && screen.page != CONNECT_SCREEN) return;
    if (screen.direct) { poll_direct(); return; }
    if (screen.page == CONNECT_SCREEN) {
        if (screen.reconnect && (int32_t)(screen.now - next_attempt) < 0) return;
        if (screen.now - opened_at > (screen.reconnect ? 4500u : 10000u)) {
            lost("连接超时，请检查地址");
            return;
        }
    }
    if (screen.page == ROOM_SCREEN && screen.now - screen.received_at > 4500) {
        lost("与房间失去联系");
        return;
    }
    if (!socket_handle) {
        char url[64];
        int n = endpoint(screen.profile.address, url, sizeof url);
        if (!n) {
            leave("房间服务地址无效");
            return;
        }
        int32_t opened = aster_ws_connect(url, (uint32_t)n, screen.reconnect ? 3500 : 8000);
        if (opened == ASTER_EAGAIN || opened == ASTER_EBUSY || opened == ASTER_ENOSPC) return;
        if (opened < 0) {
            lost(network_issue(opened));
            return;
        }
        socket_handle = opened;
    }
    uint32_t handle = (uint32_t)socket_handle;
    aster_ws_status_t status;
    int rc = aster_ws_status(handle, &status, sizeof status);
    if (rc == ASTER_EAGAIN) return;
    if (rc < 0 || status.state >= ASTER_WS_STATE_CLOSING) {
        lost(screen.page == CONNECT_SCREEN ? network_issue(rc < 0 ? rc : status.error) : "房间连接已断开");
        return;
    }
    if (status.state != ASTER_WS_STATE_READY) return;
    for (int i = 0; i < 4; ++i) {
        rc = aster_ws_recv(handle, &inbound, sizeof inbound);
        if (rc == ASTER_EAGAIN) break;
        if (rc < 0) { lost("房间连接已断开"); return; }
        handle_packet();
        if (!socket_handle) return;
    }
    if (pending_size == 5 && pending[1] != READY_UP && (screen.current.phase != PLAY ||
        pending[2] != screen.current.round || (int32_t)(screen.now - expires) >= 0))
        pending_size = 0;
    if (pending_size) {
        rc = aster_ws_send(handle, ASTER_WS_OPCODE_BINARY, pending, pending_size);
        if (rc == ASTER_OK) pending_size = 0;
        else if (rc != ASTER_EAGAIN) lost("房间连接已断开");
    }
}

static void command(unsigned id, unsigned action, unsigned arg, unsigned seen)
{
    if (screen.local) {
        int error = match_command(&local_game, id, action, arg, seen);
        if (error) {
            if (error != BUSY_ROOM) notice(errors[error]);
        } else observe(&local_game.s);
        return;
    }
    if (screen.direct) {
        int error = lan_command(action, arg, seen, screen.current.serial, screen.now);
        if (error && error != BUSY_ROOM) notice(errors[error]);
        else if (!error) poll_direct();
        return;
    }
    if (pending_size || !socket_handle) return;
    enqueue(action);
    switch (action) {
    case CONFIG:
    case BOT:
        pending[2] = arg;
        pending_size = 3;
        break;
    case TOOL:
        pending[2] = arg;
        pending[3] = seen;
        pending_size = 4;
        break;
    case FIRE:
    case REEL:
    case BOMB:
    case READY_UP:
        pending[2] = arg;
        pending[3] = seen;
        pending[4] = seen >> 8;
        pending_size = 5;
        expires = screen.now + 250;
        break;
    }
    poll_network();
}

static void operate(unsigned id, int bomb)
{
    const snapshot_t *s = &screen.current;
    if (screen.menu || s->phase != PLAY || id >= SEATS) return;
    const seat_t *p = &s->seats[id];
    if (bomb) {
        if (!p->bombs) { notice("本轮炸药用完了"); return; }
        if (!p->carried) { notice("勾住东西后再点炸药"); return; }
    } else if (p->hook == BACK && (!p->carried || p->power)) return;
    unsigned seen = p->hook == AIM ? screen.aim_frame[id] : s->tick;
    command(id, bomb ? BOMB : p->hook == AIM ? FIRE : REEL, s->round, seen);
}

static void edit_entry(int action)
{
    size_t length = strlen(entry);
    if (action == CLEAR) entry[0] = 0;
    else if (action == ERASE && length) entry[length - 1] = 0;
    else if (action >= KEY_0 && action <= KEY_COLON &&
             (screen.page == ADDRESS_SCREEN || action <= KEY_9) &&
             length < (screen.page == CODE_SCREEN ? (screen.direct ? 8u : 4u) : sizeof entry - 1)) {
        entry[length] = action <= KEY_9 ? (char)('0' + action - KEY_0) :
                        action == KEY_DOT ? '.' : ':';
        entry[length + 1] = 0;
    }
}

static void activate(int action)
{
    snapshot_t *s = &screen.current;
    unsigned me = s->you;
    switch (action) {
    case CLASSIC: move_to(SOLO_SCREEN); update_music(); break;
    case NETWORK: move_to(NET_SCREEN); break;
    case USE_DIRECT:
    case USE_SERVER:
        screen.direct = action == USE_DIRECT;
        screen.notice = 0;
        break;
    case GUIDE: screen.guide = 0; move_to(GUIDE_SCREEN); break;
    case NEXT_GUIDE: screen.guide = (screen.guide + 1) % GUIDE_PAGES; break;
    case PREV_GUIDE: screen.guide = (screen.guide + GUIDE_PAGES - 1) % GUIDE_PAGES; break;
    case STATS: move_to(STATS_SCREEN); break;
    case PRACTICE: start_local(1); break;
    case SHARED: start_local(2); break;
    case EDIT_ADDRESS:
        if (loopback(screen.profile.address)) entry[0] = 0;
        else memcpy(entry, screen.profile.address, sizeof entry);
        move_to(ADDRESS_SCREEN);
        break;
    case OPEN_CODE: entry[0] = 0; move_to(CODE_SCREEN); break;
    case CREATE_ROOM: connect_room(CREATE); break;
    case CONFIRM: {
        char url[64];
        if (screen.page == CODE_SCREEN) {
            if (strlen(entry) == (screen.direct ? 8u : 4u)) connect_room(JOIN);
            else notice(screen.direct ? "请输入八位房间号" : "请输入四位房间号");
        } else if (loopback(entry)) {
            notice("真机请填写电脑的局域网地址");
        } else if (screen.page == ADDRESS_SCREEN && endpoint(entry, url, sizeof url)) {
            memcpy(screen.profile.address, entry, sizeof entry);
            move_to(NET_SCREEN);
            save_profile();
        } else notice("请输入 IPv4 地址，可带端口");
        break;
    }
    case CLOSE_SCREEN:
        if (screen.menu) screen.menu = 0;
        else if (screen.page == CONNECT_SCREEN) leave(0);
        else if (screen.page == ROOM_SCREEN) {
            if (s->phase == LOBBY || s->phase == FINAL) leave(0);
            else screen.menu = 1;
        } else if (screen.page == ADDRESS_SCREEN || screen.page == CODE_SCREEN)
            move_to(NET_SCREEN);
        else if (screen.page == HOME_SCREEN) activate(CLASSIC);
        else move_to(HOME_SCREEN);
        break;
    case TOGGLE_MUSIC:
        screen.profile.music ^= 1;
        save_profile();
        update_music();
        break;
    case TOGGLE_FX:
        screen.profile.sounds ^= 1;
        if (screen.profile.sounds) party_effects_prepare();
        save_profile();
        break;
    case PAUSE_MENU: screen.menu = 1; screen.notice = 0; break;
    case KEEP_PLAYING: screen.menu = 0; local_step = screen.now; break;
    case LEAVE_ROOM: leave(0); break;
    case START_MATCH:
        if (screen.page == ROOM_SCREEN && (s->phase == LOBBY || s->phase == FINAL)) {
            if (me == s->host) command(me, START, 0, 0);
            else if (s->phase == LOBBY) command(me, READY_UP, !s->seats[me].ready, s->serial);
        }
        break;
    case BACK_TO_LOBBY: command(me, RETURN_LOBBY, 0, 0); break;
    case NEXT_MODE: command(me, CONFIG, RULE_MODE, 0); break;
    case NEXT_TIME: command(me, CONFIG, RULE_TIME, 0); break;
    case NEXT_ROUNDS: command(me, CONFIG, RULE_ROUNDS, 0); break;
    case NEXT_SKILL: command(me, CONFIG, RULE_SKILL, 0); break;
    case NEXT_PAIRS: command(me, CONFIG, RULE_PAIRS, 0); break;
    default:
        if (action >= SLOT_1 && action <= SLOT_4) {
            unsigned i = action - SLOT_1;
            const seat_t *p = &s->seats[i];
            if (i == me || (screen.local == 2 && i == 1)) {
                command(i, TOOL, p->choice % 4 + 1, 0);
            } else if (me == s->host && p->status != HUMAN)
                command(me, BOT, i, 0);
        } else if (action >= KIT_1 && action <= OTHER_4) {
            unsigned id = action >= OTHER_1 ? 1 : me;
            command(id, TOOL, 1 + (action - KIT_1) % 4, s->round);
        } else if (screen.page == ADDRESS_SCREEN || screen.page == CODE_SCREEN)
            edit_entry(action);
        break;
    }
}

int party_active(void) { return screen.page != SOLO_SCREEN; }

void party_open(void)
{
    screen.now = aster_time_now_ms();
    if (!loaded) {
        aster_system_info_t info = {.size = sizeof info, .version = 1};
        if (aster_system_get_info(&info, sizeof info) == ASTER_OK)
            desktop = !strcmp(info.platform, "simulator") || !strcmp(info.platform, "desktop");
        load_profile();
        loaded = 1;
    }
    if (screen.profile.sounds) party_effects_prepare();
    move_to(HOME_SCREEN);
    update_music();
}

void party_update(void)
{
    screen.now = aster_time_now_ms();
    if (screen.local) {
        if (screen.menu || screen.now - local_step > 600) local_step = screen.now;
        while (screen.now - local_step >= TICK_MS) {
            local_step += TICK_MS;
            if (local_game.s.phase != LOBBY && local_game.s.phase != FINAL) {
                match_tick(&local_game);
                observe(&local_game.s);
            }
        }
    } else poll_network();
    if (screen.notice && screen.page != NET_SCREEN && (int32_t)(screen.now - screen.notice_until) >= 0)
        screen.notice = 0;
    update_music();
}

/* Smooth a direct guest against the simulation clock, not the arrival
 * time of each UDP datagram. A fresh packet must not rewind the hook.
 * Aiming, drawing and input all use this same bounded presentation time. */
static int frame_mix(const snapshot_t *r, const snapshot_t *prev)
{
    static uint32_t last_draw;
    static int shown;
    uint32_t dt = screen.now - last_draw;
    last_draw = screen.now;
    int upper = r->tick * TICK_MS, lower = prev->tick * TICK_MS;
    if (screen.local || upper <= lower || (screen.direct && r->you == r->host) || dt > 200) {
        shown = upper;
        return 100;
    }
    uint32_t age = screen.now - screen.received_at;
    if (!screen.direct)
        return age < 2 * TICK_MS ? (int)(age * 100 / (2 * TICK_MS)) : 100;

    /* Keep up to one physics step in reserve. Correct drift gradually and
     * never show a future angle that the room host would refuse to fire. */
    int goal = upper - (age < TICK_MS ? TICK_MS - (int)age : 0);
    int next = shown + (int)dt;
    next += (goal - next) / 4;
    if (next < shown && shown <= upper) next = shown;
    if (next < lower) next = lower;
    if (next > upper) next = upper;
    shown = next;
    return (shown - lower) * 100 / (upper - lower);
}

void party_draw(void)
{
    /* Latch the actual displayed tick. Input can arrive between draws. */
    const snapshot_t *r = &screen.current, *prev = &screen.previous;
    int mix = screen.mix = frame_mix(r, prev);
    for (int i = 0; i < SEATS; ++i) {
        screen.aim_frame[i] = prev->seats[i].hook != AIM ? r->tick :
            (prev->tick * (100 - mix) + r->tick * mix + 50) / 100;
    }
    view_draw(&screen);
}

int party_press(int x, int y)
{
    const snapshot_t *s = &screen.current;
    if (screen.page != ROOM_SCREEN || screen.menu || y < PLATFORM_Y || !is_match(s->phase))
        return 0;
    screen.now = aster_time_now_ms();
    int id = screen.local == 2 && x >= 160 ? 1 : s->you;
    operate(id, view_bomb(&screen, id, x, y));
    return 1;
}

void party_touch(int x, int y)
{
    screen.now = aster_time_now_ms();
    activate(view_hit(&screen, x, y));
}

void party_key(unsigned key)
{
    screen.now = aster_time_now_ms();
    if (key == 1) { activate(CLOSE_SCREEN); return; }
    if (screen.menu) {
        if (key == 28 || key == 57) activate(KEEP_PLAYING);
        return;
    }
    if (screen.page == ADDRESS_SCREEN || screen.page == CODE_SCREEN) {
        if (key >= 2 && key <= 11) activate(KEY_0 + (int)((key - 1) % 10));
        else if (key == 14) activate(ERASE);
        else if (key == 52) activate(KEY_DOT);
        else if (key == 28) activate(CONFIRM);
        return;
    }
    if (screen.page == HOME_SCREEN) {
        if (key == 2 || key == 28) activate(PRACTICE);
        if (key == 3) activate(SHARED);
        if (key == 4) activate(NETWORK);
        return;
    }
    if (screen.page != ROOM_SCREEN) return;
    if (screen.current.phase == PLAY) {
        int right = screen.local == 2 && (key == 38 || key == 24 || key == 106);
        if (key == 57 || key == 30 || key == 38 || key == 105 || key == 106 || key == 108)
            operate(right ? 1 : screen.current.you, 0);
        else if (key == 16 || key == 24 || key == 103)
            operate(right ? 1 : screen.current.you, 1);
    } else if (screen.current.phase == BREAK && key >= 2 && key <= 5)
        activate(KIT_1 + (int)key - 2);
    else if (key == 57 || key == 28) activate(START_MATCH);
}

void party_resume(void) { local_step = aster_time_now_ms(); }

void party_stop(void)
{
    close_socket();
    party_music(0, screen.now);
}
