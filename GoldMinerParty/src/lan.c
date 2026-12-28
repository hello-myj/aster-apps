/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster_imports.h>
#include "lan.h"

/* An invitation is the host's last IPv4 octet followed by its dynamic UDP
 * port. No discovery traffic or fixed listener is required. Only use this
 * mode on a trusted local network with the same first three octets. */
enum { HELLO = 1, PULSE, INPUT, DEPART, STATE, REJECT, END_ROOM };
enum { JOIN_MS = 8000, SILENT_MS = 4500, RECOVER_MS = 20000, RETRY_MS = 80 };
typedef struct {
    uint8_t magic[2], version, kind;
    uint32_t session, member, frame;
    uint16_t command;
    uint8_t result, reserved;
} header_t;
typedef struct {
    uint8_t action, arg;
    uint16_t seen;
} input_t;
typedef struct {
    header_t h;
    union { input_t input; snapshot_t state; } body;
} message_t;
_Static_assert(sizeof(header_t) == 20 && offsetof(message_t, body) == 20, "LAN v1 header");
_Static_assert(sizeof(message_t) <= ASTER_NETWORK_UDP_MAX, "One snapshot per datagram");

typedef struct {
    char address[16];
    uint32_t member, heard, sent;
    uint16_t port, command;
    uint8_t error, due;
} peer_t;

typedef struct {
    match_t *host;
    uint32_t socket, session, frame, started, step, seed, closing_at;
    peer_t peer[SEATS]; /* guests use index 0 for their host */
    message_t pending;
    uint32_t queued_at;
    unsigned local, cursor;
    /* Guest-side applied state gaps and input confirmations, not socket RTT. */
    uint32_t first, last, updates, max_gap, accepted, confirm_ms;
    uint16_t last_tick;
    int desktop, ready, dirty, closing;
    char prefix[16];
} lan_state_t;

static lan_state_t lan;
static uint8_t packet[ASTER_NETWORK_UDP_MAX];

static int number(const char *p, unsigned n)
{
    int v = 0;
    for (unsigned i = 0; i < n; ++i) {
        if (p[i] < '0' || p[i] > '9') return -1;
        v = v * 10 + p[i] - '0';
    }
    return v;
}

static int interface_address(void)
{
    aster_network_info_t info;
    int rc = aster_network_get_info(&info, sizeof info);
    if (rc < 0) return rc;
    if (!(info.flags & ASTER_NETWORK_IF_IPV4) || info.ipv4[15]) return ASTER_ENETUNREACH;
    const char *p = info.ipv4;
    unsigned part[4];
    for (int i = 0; i < 4; ++i) {
        const char *end = i == 3 ? p + strlen(p) : strchr(p, '.');
        if (!end || end == p || end - p > 3) return ASTER_ENETUNREACH;
        part[i] = number(p, (unsigned)(end - p));
        if (part[i] > 255) return ASTER_ENETUNREACH;
        if (i != 3) p = end + 1;
    }
    if (!(part[0] == 10 || (part[0] == 192 && part[1] == 168) ||
          (part[0] == 172 && part[1] >= 16 && part[1] <= 31) ||
          (part[0] == 169 && part[1] == 254) || (lan.desktop && part[0] == 127)) ||
        !part[3] || part[3] == 255) return ASTER_ENETUNREACH;
    lan.local = part[3];
    memcpy(lan.prefix, info.ipv4, (size_t)(p - info.ipv4));
    return 0;
}

static header_t header(unsigned kind, const peer_t *p)
{
    return (header_t){.magic={'G','M'}, .version=1, .kind=kind, .session=lan.session,
                      .member=p->member, .command=p->command};
}

static int transmit(const peer_t *p, const void *buf, unsigned size)
{
    int n = aster_network_send(lan.socket, buf, size, p->address, strlen(p->address), p->port);
    return n == (int)size ? 0 : n < 0 ? n : ASTER_EIO;
}

/* Give the asynchronous sender time to deliver departure notices, even when
 * three guests share a two-datagram queue. Never wait inside a frame. */
void lan_drain(uint32_t now)
{
    if (!lan.closing) return;
    for (int i = 0; i < SEATS; ++i) {
        peer_t *p = &lan.peer[i];
        if (!p->member || !lan.ready || !lan.session) continue;
        header_t bye = header(lan.host ? END_ROOM : DEPART, p);
        if (transmit(p, &bye, sizeof bye) == 0) p->member = 0;
    }
    if (now - lan.closing_at < 200) return;
    if (aster_network_close(lan.socket) != ASTER_EAGAIN) lan = (lan_state_t){0};
}

void lan_leave(uint32_t now)
{
    if (!lan.socket) { lan = (lan_state_t){0}; return; }
    if (lan.closing) return;
    lan.closing = 1;
    lan.closing_at = now;
    lan_drain(now);
}

int lan_begin(match_t *host, const char *digits, uint32_t now, uint32_t seed, int desktop)
{
    lan_drain(now);
    if (lan.socket) return ASTER_EBUSY;
    lan = (lan_state_t){.host=host, .started=now, .seed=seed, .desktop=desktop};
    if (!host) {
        if (strlen(digits) != 8) return ASTER_EINVAL;
        int octet = number(digits, 3), port = number(digits + 3, 5);
        if (octet < 1 || octet > 254 || port < 1024 || port > 65535) return ASTER_EINVAL;
        lan.peer[0].port = port;
    }
    return 0;
}

static void changed(void)
{
    lan.dirty = 1;
    for (int i = 1; i < SEATS; ++i) lan.peer[i].due = 1;
}

static int start_socket(uint32_t now, char digits[9])
{
    if (now - lan.started >= JOIN_MS) return ASTER_ETIMEDOUT;
    if (!lan.socket) {
        int rc = interface_address();
        if (rc == ASTER_EAGAIN) return 0;
        if (rc < 0) return rc;
        rc = aster_network_open(ASTER_NETWORK_UDP, NULL, 0, 0, 0);
        if (rc == ASTER_EBUSY || rc == ASTER_ENOSPC || rc == ASTER_EAGAIN) return 0;
        if (rc <= 0) return rc ? rc : ASTER_EIO;
        lan.socket = (uint32_t)rc;
    }
    aster_network_status_t status;
    int rc = aster_network_status(lan.socket, &status, sizeof status);
    if (rc == ASTER_EAGAIN) return 0;
    if (rc < 0) return rc;
    if (status.state >= ASTER_NETWORK_EOF) return status.error < 0 ? status.error : ASTER_EIO;
    if (status.state != ASTER_NETWORK_READY) return 0;
    unsigned port = status.local_port;
    if (port < 1024 || port > 65535) return ASTER_EIO;
    uint32_t nonce = (lan.seed ^ now ^ (port << 16) ^ (lan.local << 8)) | 1u;
    if (lan.host) {
        lan.session = nonce;
        lan.step = now;
        match_new(lan.host, port % 10000u, lan.seed, 0);
        if (match_join(lan.host) != 0) return ASTER_EIO;
        aster_snprintf(digits, 9, "%03u%05u", lan.local, port);
        changed();
    } else {
        peer_t *p = &lan.peer[0];
        p->member = nonce;
        p->due = 1;
        aster_snprintf(p->address, sizeof p->address, "%s%u", lan.prefix, (unsigned)number(digits, 3));
    }
    lan.ready = 1;
    aster_logf(ASTER_LOG_INFO, "MineParty direct code=%s", digits);
    return 1;
}

static int same_endpoint(const peer_t *a, const peer_t *b)
{
    return a->member == b->member && a->port == b->port && !strcmp(a->address, b->address);
}

static void reject(const peer_t *from, int reason)
{
    header_t reply = header(REJECT, from);
    reply.result = reason;
    transmit(from, &reply, sizeof reply);
}

static void host_receive(const peer_t *from, const header_t *h, int bytes, uint32_t now)
{
    int id = 1;
    while (id < SEATS && !same_endpoint(from, &lan.peer[id])) ++id;
    match_t *m = lan.host;
    if (h->kind == HELLO && (!h->session || h->session == lan.session) && bytes == 0) {
        if (id == SEATS) {
            if (m->s.phase != LOBBY) { reject(from, BUSY_ROOM); return; }
            id = match_join(m);
            if (id < 1) { reject(from, FULL_ROOM); return; }
            lan.peer[id] = *from;
            changed();
        } else if (m->s.seats[id].status != HUMAN) {
            if (now - lan.peer[id].heard > RECOVER_MS || !match_rejoin(m, id)) return;
            changed();
        }
        lan.peer[id].heard = now;
        lan.peer[id].due = 1;
        return;
    }
    if (h->session != lan.session || id == SEATS) return;
    int input = h->kind == INPUT && bytes == (int)sizeof(input_t);
    if (!input && (bytes || (h->kind != PULSE && h->kind != DEPART))) return;
    peer_t *p = &lan.peer[id];
    if (h->kind == DEPART) {
        match_leave(m, id);
        *p = (peer_t){0};
        changed();
        return;
    }
    if (m->s.seats[id].status != HUMAN) {
        if (now - p->heard > RECOVER_MS || !match_rejoin(m, id)) return;
        changed();
    }
    p->heard = now;
    if (!input) return;
    /* An input is retried until its sequence is reflected in a snapshot.
     * A duplicate needs the same acknowledgement, never a second action. */
    p->due = 1;
    if ((int16_t)(h->command - p->command) <= 0) return;
    input_t cmd;
    memcpy(&cmd, packet + sizeof(*h), sizeof cmd);
    p->command = h->command;
    p->error = h->frame != m->s.serial ? RULE_CHANGED :
        match_command(m, id, cmd.action, cmd.arg, cmd.seen);
    if (!p->error) changed();
}

static int guest_receive(const peer_t *from, const header_t *h, int bytes,
                         uint32_t now, snapshot_t *out, int *rule)
{
    peer_t *host = &lan.peer[0];
    if (!same_endpoint(from, host) || !h->session ||
        (lan.session && h->session != lan.session)) return 0;
    if (h->kind == END_ROOM && !bytes && lan.session) return ASTER_EPIPE;
    if (h->kind == REJECT && !bytes && (!lan.session || now - host->heard >= 1500)) {
        *rule = h->result > 0 && h->result <= RULE_CHANGED ? h->result : BAD_WIRE;
        return ASTER_ESTATE;
    }
    if (h->kind != STATE || bytes < (int)BASE_SIZE || bytes > (int)sizeof(*out) ||
        (int32_t)(h->frame - lan.frame) <= 0) return 0;
    snapshot_t next = {0};
    memcpy(&next, packet + sizeof(*h), bytes);
    if (!snapshot_valid(&next, bytes) || !next.you || next.host != 0) return 0;
    if (lan.pending.h.kind && h->command == host->command) {
        lan.pending.h.kind = 0;
        if (next.phase == PLAY && !h->result) {
            ++lan.accepted;
            lan.confirm_ms += now - lan.queued_at;
        }
        if (h->result && h->result <= RULE_CHANGED && h->result != BUSY_ROOM) *rule = h->result;
    }
    lan.session = h->session;
    lan.frame = h->frame;
    host->heard = now;
    *out = next;
    return 1;
}

static int receive_packets(uint32_t now, snapshot_t *out, int *rule)
{
    int changed_view = 0;
    for (int i = 0; i < 4; ++i) {
        aster_network_packet_t source;
        int n = aster_network_recv(lan.socket, packet, sizeof packet, &source, sizeof source);
        if (n == ASTER_EAGAIN) break;
        if (n < 0) return n;
        if (n < (int)sizeof(header_t) || source.ipv4[15] ||
            strncmp(lan.prefix, source.ipv4, strlen(lan.prefix)) ||
            source.port < 1024 || source.port > 65535) continue;
        header_t h;
        memcpy(&h, packet, sizeof h);
        if (h.magic[0] != 'G' || h.magic[1] != 'M' || h.version != 1 || !h.member || h.reserved)
            continue;
        peer_t from = {.port=source.port, .member=h.member};
        memcpy(from.address, source.ipv4, sizeof from.address);
        n -= sizeof h;
        if (lan.host) host_receive(&from, &h, n, now);
        else {
            int rc = guest_receive(&from, &h, n, now, out, rule);
            if (rc < 0) return rc;
            /* The caller commits results on FINAL. Do not coalesce it with
             * a queued return-to-lobby, rematch or room closure. */
            if (rc && out->phase == FINAL) return 1;
            changed_view |= rc;
        }
    }
    return changed_view;
}

static int host_step(uint32_t now, snapshot_t *out)
{
    match_t *m = lan.host;
    for (int i = 1; i < SEATS; ++i) {
        peer_t *p = &lan.peer[i];
        if (!p->member) continue;
        if (now - p->heard >= SILENT_MS && m->s.seats[i].status == HUMAN) {
            match_leave(m, i);
            changed();
        }
        if (now - p->heard >= RECOVER_MS || m->s.seats[i].status == OPEN_SEAT ||
            m->s.seats[i].status == ROBOT) *p = (peer_t){0};
    }
    if (m->s.phase == LOBBY || m->s.phase == FINAL) lan.step = now;
    /* Limit catch-up after a pause. Host rendering and physics use the same
     * clock, but displays can run faster or slower than the 25 Hz simulation. */
    if (now - lan.step > 5 * TICK_MS) lan.step = now - 5 * TICK_MS;
    while (now - lan.step >= TICK_MS) {
        unsigned before = m->s.phase;
        lan.step += TICK_MS;
        match_tick(m);
        lan.dirty = 1;
        /* Send the latest simulation step once per rendered frame. A fixed
         * 80 ms gate skipped every other frame on a 70 ms host. */
        if (before != m->s.phase || is_match(before)) changed();
    }
    unsigned interval = m->s.phase == BREAK ? 180 : 500;
    for (unsigned count = 0; count < SEATS - 1; ++count) {
        unsigned i = lan.cursor % (SEATS - 1) + 1;
        peer_t *p = &lan.peer[i];
        if (p->member && m->s.seats[i].status == HUMAN &&
            (p->due || now - p->sent >= interval)) {
            message_t msg;
            msg.h = header(STATE, p);
            msg.h.frame = ++lan.frame;
            msg.h.result = p->error;
            msg.body.state = m->s;
            msg.body.state.you = i;
            unsigned size = sizeof(header_t) + BASE_SIZE + m->s.ore_count * sizeof(ore_t);
            int rc = transmit(p, &msg, size);
            if (rc == ASTER_EAGAIN) break; /* first in line on the next frame */
            if (rc < 0) return rc;
            p->sent = now;
            p->due = 0;
        }
        lan.cursor = i;
    }
    if (!lan.dirty) return 0;
    lan.dirty = 0;
    *out = m->s;
    return 1;
}

static int guest_step(uint32_t now)
{
    peer_t *host = &lan.peer[0];
    if (lan.session ? now - host->heard >= RECOVER_MS : now - lan.started >= JOIN_MS)
        return ASTER_ETIMEDOUT;
    int input = lan.pending.h.kind == INPUT;
    if (input) {
        unsigned action = lan.pending.body.input.action;
        unsigned limit = (action == READY_UP || action == TOOL) ? 3000 : 280;
        if (now - lan.queued_at >= limit) lan.pending.h.kind = input = 0;
    }
    unsigned interval = !lan.session ? 300 : input ? RETRY_MS : 500;
    if (!host->due && now - host->sent < interval) return 0;
    /* Lobby timeouts free a seat. After losing the host, renew the join
     * against the same session; a heartbeat alone cannot reclaim it. */
    int renew = !lan.session || now - host->heard >= 1500;
    header_t pulse = header(renew ? HELLO : PULSE, host);
    int rc = input ? transmit(host, &lan.pending, sizeof(header_t) + sizeof(input_t))
                   : transmit(host, &pulse, sizeof pulse);
    if (rc == ASTER_EAGAIN) return 0;
    if (rc < 0) return rc;
    host->sent = now;
    host->due = 0;
    return 0;
}

static void sample_updates(uint32_t now, const snapshot_t *next)
{
    if (next->phase != PLAY) {
        lan.first = lan.updates = lan.max_gap = lan.accepted = lan.confirm_ms = 0;
        return;
    }
    if (!lan.first) {
        lan.first = lan.last = now;
        lan.last_tick = next->tick;
        return;
    }
    if (next->tick == lan.last_tick) return;
    uint32_t gap = now - lan.last, elapsed = now - lan.first;
    lan.last_tick = next->tick;
    lan.last = now;
    if (gap > lan.max_gap) lan.max_gap = gap;
    ++lan.updates;
    if (elapsed < 4000) return;
    aster_logf(ASTER_LOG_INFO,
        "MineParty SYNC updates=%u ms=%u max_gap=%u inputs=%u confirm_ms=%u\n",
        lan.updates, elapsed, lan.max_gap, lan.accepted, lan.confirm_ms);
    lan.first = now;
    lan.updates = lan.max_gap = lan.accepted = lan.confirm_ms = 0;
}

int lan_poll(uint32_t now, snapshot_t *next, char digits[9], int *rule)
{
    *rule = 0;
    if (lan.closing) return ASTER_ESTATE;
    if (!lan.ready) {
        int rc = start_socket(now, digits);
        if (rc <= 0) return rc;
    }
    int got = receive_packets(now, next, rule);
    if (got < 0) return got;
    if (lan.host) return host_step(now, next);
    if (got) sample_updates(now, next);
    int rc = guest_step(now);
    return rc < 0 ? rc : got;
}

int lan_command(unsigned action, unsigned arg, unsigned seen, unsigned serial, uint32_t now)
{
    if (!lan.ready || lan.closing || !lan.session) return BUSY_ROOM;
    if (lan.host) {
        int rc = match_command(lan.host, 0, action, arg, seen);
        if (!rc) {
            if (action == START) lan.step = now;
            changed();
        }
        return rc;
    }
    if (lan.pending.h.kind) return BUSY_ROOM;
    peer_t *host = &lan.peer[0];
    ++host->command;
    lan.pending.h = header(INPUT, host);
    lan.pending.h.frame = serial;
    lan.pending.body.input = (input_t){.action=action, .arg=arg, .seen=seen};
    lan.queued_at = now;
    host->due = 1;
    return OK_GAME;
}
