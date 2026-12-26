/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "protocol.h"

void forget(void *ptr, unsigned bytes)
{
    volatile uint8_t *p = ptr;
    while (bytes--) *p++ = 0;
}

static int identifier(const char *s, unsigned limit, int token)
{
    unsigned n = 0;
    for (; *s; ++s) {
        char c = *s;
        if (++n > limit || !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                             (c >= '0' && c <= '9') || strchr(token ? "-._~+/=" : "-._:", c)))
            return 0;
    }
    return n > 0;
}

static int parse_profile(char *bytes, unsigned len, Profile *out)
{
    static const char *names[] = {"url=", "token=", "device_id=", "client_id="};
    char *field[4];
    unsigned pos = 0;
    for (int i = 0; i < 4; ++i) {
        unsigned start = pos;
        while (pos < len && bytes[pos] != '\r' && bytes[pos] != '\n') {
            if (bytes[pos] < 33 || bytes[pos] > 126) return ASTER_EINVAL;
            ++pos;
        }
        unsigned end = pos;
        if (pos < len && bytes[pos] == '\r') ++pos;
        if (pos < len && bytes[pos++] != '\n') return ASTER_EINVAL;
        bytes[end] = 0;
        unsigned prefix = strlen(names[i]);
        if (strncmp(bytes + start, names[i], prefix)) return ASTER_EINVAL;
        field[i] = bytes + start + prefix;
    }
    const char *url = field[0];
    if (pos != len || strncmp(url, "wss://", 6) || !url[6] || url[6] == '/' ||
        strlen(url) > ASTER_WS_URL_LIMIT || strchr(url, '@') || strchr(url, '?') ||
        strchr(url, '#') || strchr(url, '\\') || !identifier(field[1], 512, 1) ||
        !identifier(field[2], 64, 0) || !identifier(field[3], 64, 0))
        return ASTER_EINVAL;
    const char *host = url + 6;
    unsigned n = 0, port = 0;
    while (host[n] && host[n] != '/' && host[n] != ':') {
        char c = host[n++];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
              (c >= 'A' && c <= 'Z') || c == '-' || c == '.')) return ASTER_EINVAL;
    }
    if (!n) return ASTER_EINVAL;
    if (host[n] == ':') {
        for (++n; host[n] && host[n] != '/'; ++n) {
            if (host[n] < '0' || host[n] > '9') return ASTER_EINVAL;
            port = port * 10 + host[n] - '0';
            if (port > 65535) return ASTER_EINVAL;
        }
        if (!port) return ASTER_EINVAL;
    }
    memcpy(out->url, url, strlen(url) + 1);
    /* Bounded field lengths above keep the combined headers below 768 bytes. */
    aster_snprintf(out->headers, sizeof(out->headers),
                   "Authorization: Bearer %s\r\nProtocol-Version: 1\r\n"
                   "Device-Id: %s\r\nClient-Id: %s\r\n", field[1], field[2], field[3]);
    return 0;
}

int profile_read(Profile *out)
{
    aster_handle_t file = 0;
    char buf[1792];
    unsigned n = 0;
    forget(out, sizeof(*out));
    int rc = aster_fs_open(CONFIG_PATH, sizeof(CONFIG_PATH) - 1, ASTER_FS_O_RDONLY, &file);
    if (rc) return rc;
    while (n + 1 < sizeof(buf)) {
        rc = aster_fs_read(file, buf + n, sizeof(buf) - 1 - n);
        if (rc <= 0) break;
        n += (unsigned)rc;
    }
    int close_rc = aster_fs_close(file);
    if (rc >= 0)
        rc = close_rc ? close_rc : n + 1 >= sizeof(buf) ? ASTER_EMSGSIZE : parse_profile(buf, n, out);
    forget(buf, sizeof(buf));
    return rc;
}

/* The WebSocket layer validates UTF-8. Read a bounded JSON object, distinguishing
 * top-level fields from other objects (notably MCP payloads). Unknown fields are
 * skipped only after validating their structure. No token buffer or allocation. */
typedef struct {
    const uint8_t *p, *end;
    Message *msg;
    unsigned seen;
} Reader;

static int peek(Reader *r)
{
    while (r->p < r->end && (*r->p == ' ' || *r->p == '\t' || *r->p == '\r' || *r->p == '\n'))
        ++r->p;
    return r->p < r->end ? *r->p : -1;
}

static int take(Reader *r, int c)
{
    if (peek(r) != c) return 0;
    ++r->p;
    return 1;
}

static int hex4(Reader *r)
{
    int n = 0;
    for (int i = 0; i < 4; ++i) {
        if (r->p == r->end) return -1;
        int c = *r->p++;
        if (c >= '0' && c <= '9') n = 16 * n + c - '0';
        else if ((c | 32) >= 'a' && (c | 32) <= 'f') n = 16 * n + (c | 32) - 'a' + 10;
        else return -1;
    }
    return n;
}

static int string(Reader *r, char *out, unsigned size, int clip)
{
    if (!take(r, '"')) return 0;
    unsigned used = 0;
    while (r->p < r->end) {
        int c = *r->p++;
        if (c == '"') {
            if (out) out[used] = 0;
            return 1;
        }
        if (c < 32) return 0;
        uint8_t bytes[4] = {(uint8_t)c};
        unsigned n = 1;
        if (c == '\\') {
            if (r->p == r->end) return 0;
            c = *r->p++;
            if (c == 'u') {
                c = hex4(r);
                if (c <= 0 || (c >= 0xdc00 && c <= 0xdfff)) return 0;
                if (c >= 0xd800 && c <= 0xdbff) {
                    if (r->end - r->p < 6 || *r->p++ != '\\' || *r->p++ != 'u') return 0;
                    int low = hex4(r);
                    if (low < 0xdc00 || low > 0xdfff) return 0;
                    c = 0x10000 + (c - 0xd800) * 1024 + low - 0xdc00;
                }
                n = c < 128 ? 1 : c < 2048 ? 2 : c < 65536 ? 3 : 4;
                for (unsigned i = n - 1; i; --i, c >>= 6)
                    bytes[i] = 0x80 | (c & 63);
                bytes[0] = (n == 1 ? 0 : n == 2 ? 0xc0 : n == 3 ? 0xe0 : 0xf0) | c;
            } else if (c && strchr("\\/\"", c)) bytes[0] = c;
            else if (c && strchr("nrtbf", c)) bytes[0] = ' ';
            else return 0;
        } else if (c >= 128) {
            n = c < 224 ? 2 : c < 240 ? 3 : 4;
            if ((unsigned)(r->end - r->p) < n - 1) return 0;
            for (unsigned i = 1; i < n; ++i) bytes[i] = *r->p++;
        }
        if (!out) continue;
        if (used + n >= size) {
            if (!clip) return 0;
            out[used] = 0;
            out = NULL;
        } else {
            if (bytes[0] < 32) bytes[0] = ' ';
            memcpy(out + used, bytes, n);
            used += n;
        }
    }
    return 0;
}

static int digits(Reader *r, unsigned *value)
{
    const uint8_t *start = r->p;
    while (r->p < r->end && *r->p >= '0' && *r->p <= '9') {
        if (value) {
            if (*value > 99999) return 0;
            *value = *value * 10 + *r->p - '0';
        }
        ++r->p;
    }
    return start != r->p;
}

static int scalar(Reader *r)
{
    const char *literal = *r->p == 't' ? "true" : *r->p == 'f' ? "false" : *r->p == 'n' ? "null" : NULL;
    if (literal) {
        unsigned n = strlen(literal);
        if ((unsigned)(r->end - r->p) < n || memcmp(r->p, literal, n)) return 0;
        r->p += n;
        return 1;
    }
    if (*r->p == '-') ++r->p;
    if (r->p < r->end && *r->p == '0') ++r->p;
    else if (!digits(r, NULL)) return 0;
    if (r->p < r->end && *r->p == '.') {
        ++r->p;
        if (!digits(r, NULL)) return 0;
    }
    if (r->p < r->end && (*r->p | 32) == 'e') {
        ++r->p;
        if (r->p < r->end && (*r->p == '+' || *r->p == '-')) ++r->p;
        if (!digits(r, NULL)) return 0;
    }
    return 1;
}

enum { IGNORE, ROOT, AUDIO, TYPE, STATE, SESSION_ID, TRANSPORT, TEXT, VERSION,
       FORMAT, RATE, CHANNELS, DURATION };

static int field(int parent, const char *name)
{
    static const char *keys[] = {"", "", "audio_params", "type", "state", "session_id",
        "transport", "text", "version", "format", "sample_rate", "channels", "frame_duration"};
    if (parent == ROOT || parent == AUDIO)
        for (int i = parent == ROOT ? AUDIO : FORMAT; i <= (parent == ROOT ? VERSION : DURATION); ++i)
            if (!strcmp(name, keys[i])) return i;
    return IGNORE;
}

static int value(Reader *r, int key, unsigned depth)
{
    int c = peek(r);
    if (depth > 10 || c < 0) return 0;
    if (key != IGNORE) {
        if (r->seen & (1u << key)) return 0;
        r->seen |= 1u << key;
        Message *m = r->msg;
        switch (key) {
        case TYPE: return string(r, m->type, sizeof(m->type), 0);
        case STATE: return string(r, m->state, sizeof(m->state), 0);
        case SESSION_ID: return string(r, m->session, sizeof(m->session), 0) &&
                               identifier(m->session, SESSION - 1, 0);
        case TRANSPORT: return string(r, m->transport, sizeof(m->transport), 0);
        case TEXT: return string(r, m->text, sizeof(m->text), 1);
        case FORMAT: return string(r, m->format, sizeof(m->format), 0) && m->format[0];
        case ROOT: case AUDIO: if (c != '{') return 0; break;
        default:
            if (c == '0') return 0;
            return digits(r, key == RATE ? &m->rate : key == VERSION ? &m->version :
                             key == CHANNELS ? &m->channels : &m->duration);
        }
    }
    if (c == '"') return string(r, NULL, 0, 0);
    if (c != '[' && c != '{') return scalar(r);
    ++r->p;
    int end = c == '[' ? ']' : '}';
    if (take(r, end)) return 1;
    do {
        char name[32] = {0};
        if (c == '{' && (!string(r, name, sizeof(name), 1) || !take(r, ':'))) return 0;
        if (!value(r, field(key, name), depth + 1)) return 0;
    } while (take(r, ','));
    return take(r, end);
}

int parse_message(const uint8_t *data, unsigned len, Message *msg)
{
    Reader r = {data, data + len, msg, 0};
    memset(msg, 0, sizeof(*msg));
    if (!value(&r, ROOT, 0) || peek(&r) != -1 || !msg->type[0]) return ASTER_EPROTO;
    if (!strcmp(msg->type, "hello")) {
        if (strcmp(msg->transport, "websocket") || (msg->version && msg->version != 1) ||
            (msg->format[0] && strcmp(msg->format, "opus")) || msg->channels > 1 ||
            (msg->rate && msg->rate != 16000 && msg->rate != 24000 && msg->rate != 48000))
            return ASTER_EPROTO;
        if (!msg->rate) msg->rate = 24000;
    }
    return 0;
}

int protocol_check(void)
{
    static const uint8_t hello[] = "{\"type\":\"hello\",\"transport\":\"websocket\","
        "\"audio_params\":{\"format\":\"opus\",\"sample_rate\":16000},\"session_id\":\"check\"}";
    static const uint8_t stt[] = "{\"type\":\"stt\",\"text\":\"\\u8bed\\u97f3\"}";
    Message m;
    if (parse_message(hello, sizeof(hello) - 1, &m) || strcmp(m.session, "check") || m.rate != 16000 ||
        parse_message(stt, sizeof(stt) - 1, &m) || strcmp(m.text, "语音") ||
        !parse_message(hello, sizeof(hello) - 2, &m))
        return ASTER_EPROTO;
    return 0;
}
