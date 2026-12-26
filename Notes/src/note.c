/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "note.h"
#include <aster/kv.h>
#include <aster_libc.h>

typedef struct {
    uint32_t token;
    char id[64]; /* An empty ID retains only the last issued token. */
} request_t;
_Static_assert(sizeof(request_t) == 68, "request.v1 layout");

#define TEXT_KEY "text", 4
#define REQUEST_KEY "request.v1", 10

int note_valid_id(const char id[64])
{
    for (unsigned i = 0; i < 64; ++i) {
        char c = id[i];
        if (!c) return i > 0;
        if (c == '.' && i && id[i - 1] == '.') return 0;
        if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') &&
            !(c >= '0' && c <= '9') && c != '.' && c != '_' && c != '-') return 0;
    }
    return 0;
}

/* UTF-8 scalar values only. Reject control codes, directional overrides
 * and invisible separators that can make the preview misleading. */
int note_valid_text(const char *s, uint32_t bytes)
{
    if (!s || !bytes || bytes > NOTE_MAX) return 0;
    uint32_t i = 0;
    while (i < bytes) {
        uint32_t c = (uint8_t)s[i++], rest = 0, min = 0;
        if (c >= 0xc2 && c <= 0xdf) { rest = 1; min = 0x80; c &= 31; }
        else if (c >= 0xe0 && c <= 0xef) { rest = 2; min = 0x800; c &= 15; }
        else if (c >= 0xf0 && c <= 0xf4) { rest = 3; min = 0x10000; c &= 7; }
        else if (c > 127) return 0;
        if (rest > bytes - i) return 0;
        for (uint32_t j = 0; j < rest; ++j) {
            unsigned b = (uint8_t)s[i++];
            if ((b & 0xc0) != 0x80) return 0;
            c = (c << 6) | (b & 63);
        }
        if (c < min || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff) ||
            c < 32 || (c >= 127 && c <= 159) || c == 0x61c || c == 0xfeff ||
            (c >= 0x200b && c <= 0x200f) || (c >= 0x2028 && c <= 0x202e) ||
            (c >= 0x2060 && c <= 0x206f)) return 0;
    }
    return 1;
}

static int save(note_t *n, const char *s, uint32_t len)
{
    if (n->blocked || !note_valid_text(s, len)) return ASTER_EINVAL;
    int rc = aster_kv_set(TEXT_KEY, s, len);
    if (rc < 0) return rc;
    memcpy(n->saved, s, len);
    n->saved[len] = 0;
    return 0;
}

int note_accept(note_t *n)
{
    int rc = save(n, n->preview, strlen(n->preview));
    if (!rc) n->preview[0] = 0;
    return rc;
}

int note_erase(note_t *n)
{
    if (n->blocked) return ASTER_ESTATE;
    int rc = aster_kv_delete(TEXT_KEY);
    if (rc < 0 && rc != ASTER_ENOENT) return rc;
    n->saved[0] = 0;
    return 0;
}

static int retire(note_t *n)
{
    request_t empty = {.token = n->serial};
    int rc = aster_kv_set(REQUEST_KEY, &empty, sizeof(empty));
    if (rc < 0) n->blocked = 1;
    return rc;
}

int note_request(note_t *n, const char id[64])
{
    if (n->blocked || !note_valid_id(id) || n->serial == UINT32_MAX) return ASTER_ESTATE;
    request_t request = {.token = n->serial + 1};
    memcpy(request.id, id, strlen(id));
    int rc = aster_kv_set(REQUEST_KEY, &request, sizeof(request));
    if (rc < 0) return rc;
    n->serial = request.token;
    rc = aster_ime_request(request.id, strlen(request.id), request.token, INPUT_MAX);
    if (rc < 0) retire(n);
    return rc;
}

const char *note_start(note_t *n)
{
    *n = (note_t){0};
    aster_launch_t launch = {0};
    int received = aster_launch_read(&launch, sizeof(launch));
    request_t request = {0};
    int bytes = aster_kv_get(REQUEST_KEY, &request, sizeof(request));
    if (bytes != ASTER_ENOENT) {
        if (bytes != sizeof(request) || !request.token ||
            (request.id[0] && !note_valid_id(request.id))) {
            n->blocked = 1;
            return "输入请求读取失败";
        }
        n->serial = request.token;
        /* Each handoff has one opportunity to return. Retire first, even
         * on cancellation, a different launch, or a mismatched reply. */
        if (request.id[0] && retire(n) < 0) return "无法结束上次输入";
    }
    bytes = aster_kv_get(TEXT_KEY, n->saved, NOTE_MAX);
    if (bytes == ASTER_ENOENT) n->saved[0] = 0;
    else if (bytes <= 0 || !note_valid_text(n->saved, bytes)) {
        n->blocked = 1;
        n->saved[0] = 0;
        return "读取失败，已暂停写入";
    } else n->saved[bytes] = 0;

    if (received == ASTER_ENOENT) return "";
    if (received || !note_valid_id(launch.sender)) return "未接收启动内容";
    if (launch.kind == ASTER_LAUNCH_MESSAGE) {
        if (!note_valid_text(launch.text, launch.length)) return "消息格式无效，已忽略";
        memcpy(n->preview, launch.text, launch.length);
        memcpy(n->sender, launch.sender, strlen(launch.sender) + 1);
        return "";
    }
    if (launch.kind != ASTER_LAUNCH_IME_RESULT || !request.id[0] ||
        launch.token != request.token || strlen(launch.sender) != strlen(request.id) ||
        memcmp(launch.sender, request.id, strlen(request.id)) ||
        launch.length > INPUT_MAX || (launch.limit && launch.limit != INPUT_MAX))
        return "输入请求不匹配，已忽略";
    if (!launch.length) return "已取消输入";
    if (!note_valid_text(launch.text, launch.length)) return "文字格式无效，已忽略";
    return save(n, launch.text, launch.length) < 0 ? "保存失败" : "已保存";
}
