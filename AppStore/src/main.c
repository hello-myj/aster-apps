/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster_imports.h>
#include <aster_gfx_engine.h>
#include "codec.h"
#ifndef STORE_URL
#error "Configure STORE_URL in app.toml or tools/build.py"
#endif
#ifndef STORE_UPDATE_URL
#define STORE_UPDATE_URL STORE_URL
#endif
#define PAGE 8
#define PART (8u * 1024u * 1024u)

typedef struct {
    char id[64], name[96], release[65], version[24], description[384], permissions[192],
        icon_sha[65], installed_version[24];
    int installed, install_state, verified;
    uint32_t bytes, count, icon_bytes, icon_handle;
    int icon_state;
} entry;

typedef struct {
    char path[96], sha[65];
    uint32_t index, bytes;
    int package;
} artifact;

static entry entries[PAGE];
static artifact files[PAGE];
static uint32_t catalog_total;
static int catalog_ready, catalog_tail;
static int entry_count, selected, catalog_page, list_offset,
    catalog_next = -1, manifest_page, file_count, file_at, manifest_next = -1;
static aster_system_info_t device;
static aster_handle_t surface, output;
static aster_ge_t ge;
static aster_gfx_cmd_t commands[128];
static uint8_t arena[4096];
static char server[192] = STORE_URL, edit[192], target[16], query[256], url[1024], headers[160];
static char static_base[192];
static char catalog_prefix[sizeof("extended-")];
static uint32_t admission_started;
static store_rate download_rate;
static char custom_server[192];
static unsigned edit_cursor, edit_scroll;
static int source_choice, edit_upper;
static int cursor_hold, cursor_consumed;
static uint32_t cursor_pressed_ms, cursor_repeat_ms;
static char body[16384], status_line[128], stage[64], cleanup[64], local_file[160];
static uint8_t buffer[8192];
static unsigned buffered;
static uint32_t reused_bytes;
static aster_handle_t cached_input;
enum { NO_ACTION, SUBMIT, RETRY_INSTALL };
static int after_cleanup;
static json_doc doc;
static int request, closing, active, wanted, view, dirty = 1, header_checked, icon_at;
static uint32_t body_len, chunk_start, chunk_end, chunk_received, file_received, total_received,
    total_files, completed_files, last_draw;
static store_sha256 checksum;

enum { LIST, DETAIL, SETTINGS, DOWNLOAD, RESULT, STORE_UPDATE };

enum { NONE, CATALOG, MANIFEST, FILE_DATA, ICON, SOURCE, UPDATE_SOURCE, UPDATE_PLAN,
       UPDATE_ARTIFACT, UPDATE_PREFIX };

/* A public catalog can be user-configured; only the built-in release channel
 * and its board-specific bootstrap package may replace the Store itself. */
static char update_base[192], update_release[65], local_version[24], prefix_digest[65];
static artifact update_file;
static char remote_version[24];
static int update_available, self_install;
static unsigned update_index;
static const unsigned prefix_limit = 4096;

static uint32_t download_bytes(void)
{
    return self_install ? update_file.bytes : entries[selected].bytes;
}

static const char *download_name(void)
{
    return self_install ? "Aster 商城" : entries[selected].name;
}

static const char *package_leaf(void)
{
    return self_install ? "store-update.ast" : "package.ast";
}

static uint16_t ink, bg, muted, blue, white;

static int text(int o, const char *key, char *p, size_t n)
{
    return json_string(&doc, json_key(&doc, o, key), p, n);
}

static int number(int o, const char *key, uint32_t *p)
{
    return json_uint(&doc, json_key(&doc, o, key), p);
}

static void copystr(char *d, const char *s)
{
    memcpy(d, s, strlen(s) + 1);
}

static void appendstr(char *d, const char *s)
{
    copystr(d + strlen(d), s);
}

static int equals(const char *a, const char *b)
{
    return !strcmp(a, b);
}

static int hex64(const char *s)
{
    if (strlen(s) != 64)
        return 0;
    for (unsigned i = 0; i < 64; i++)
        if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f')))
            return 0;
    return 1;
}

static int next_page(void)
{
    uint32_t n;
    if (!number(0, "next", &n))
        return n <= 10000 ? (int)n : -2;
    int k = json_key(&doc, 0, "next");
    return k >= 0 && doc.tokens[k].end - doc.tokens[k].start == 2 &&
                   !memcmp(body + doc.tokens[k].start, "-1", 2)
               ? -1
               : -2;
}

static void draw(void);
static int visible(void);

static int network_busy(void)
{
    return request && !closing && active != ICON;
}

static void release_icons(void)
{
    for (int i = 0; i < entry_count; i++)
        if (entries[i].icon_handle) {
            aster_gfx_bmp_free(entries[i].icon_handle);
            entries[i].icon_handle = 0;
        }
}

enum { APP_MISSING, APP_UPDATE, APP_CURRENT, APP_NEWER, APP_UNKNOWN };

static void installed_snapshot(void)
{
    int count = aster_appmgr_count(), valid = count >= 0 && count <= 32;
    for (int j = 0; j < entry_count; j++) {
        entries[j].installed = 0;
        entries[j].installed_version[0] = 0;
        entries[j].install_state = valid ? APP_MISSING : APP_UNKNOWN;
    }
    for (int i = 0; valid && i < count; i++) {
        aster_app_info_t info = {.size = sizeof(info), .version = 2};
        if (aster_appmgr_list(i, &info, sizeof(info))) {
            valid = 0;
            break;
        }
        for (int j = 0; j < entry_count; j++)
            if (equals(info.id, entries[j].id)) {
                entry *e = &entries[j];
                int order;
                e->installed = 1;
                memcpy(e->installed_version, info.app_version, sizeof(e->installed_version));
                e->installed_version[sizeof(e->installed_version) - 1] = 0;
                e->install_state = store_version_compare(e->version, e->installed_version, &order)
                                       ? APP_UNKNOWN
                                   : order > 0 ? APP_UPDATE
                                   : order < 0 ? APP_NEWER
                                               : APP_CURRENT;
            }
    }
    if (!valid)
        for (int j = 0; j < entry_count; j++)
            entries[j].install_state = APP_UNKNOWN;
    for (int j = 0; j < entry_count; j++)
        aster_logf(ASTER_LOG_INFO, "STORE version id=%s local=%s remote=%s state=%d", entries[j].id,
                   entries[j].installed_version[0] ? entries[j].installed_version : "none",
                   entries[j].version, entries[j].install_state);
}

static int is_installed(const entry *e)
{
    return e->installed;
}

static int can_install(const entry *e)
{
    return (e->install_state == APP_MISSING || e->install_state == APP_UPDATE) &&
           !equals(e->id, "aster.store");
}

static const char *install_action(const entry *e)
{
    return e->install_state == APP_MISSING   ? "下载"
           : e->install_state == APP_UPDATE  ? "更新"
           : e->install_state == APP_NEWER   ? "本机较新"
           : e->install_state == APP_CURRENT ? "已是最新"
                                             : "版本未知";
}

static const char *list_action(const entry *e)
{
    return equals(e->id, "aster.store") ? "当前"
           : can_install(e)             ? install_action(e)
           : e->installed               ? "打开"
                                        : "不可用";
}

static const char *install_status(const entry *e)
{
    return e->install_state == APP_UPDATE    ? "有更新"
           : e->install_state == APP_CURRENT ? "已安装"
           : e->install_state == APP_NEWER   ? "本机较新"
           : e->install_state == APP_UNKNOWN ? "版本未知"
                                             : "未安装";
}

static int valid_server(const char *s)
{
    size_t n = strlen(s);
    if (n < 8 || n >= sizeof(server))
        return 0;
    if (strncmp(s, "http://", 7) && strncmp(s, "https://", 8))
        return 0;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)s[i] <= 32 || (unsigned char)s[i] >= 127 || s[i] == '@' || s[i] == '?' ||
            s[i] == '#')
            return 0;
    const char *host = s + (!strncmp(s, "https://", 8) ? 8 : 7), *end = strchr(host, '/');
    if (!end)
        end = s + n;
    if (host == end || *host == '/' || *host == ':' || end[-1] == ':')
        return 0;
    if (*host != '[') {
        const char *port = strchr(host, ':');
        if (port && port < end) {
            unsigned number = 0;
            for (const char *p = port + 1; p < end; p++) {
                if (*p < '0' || *p > '9')
                    return 0;
                number = number * 10 + (unsigned)(*p - '0');
                if (number > 65535)
                    return 0;
            }
            if (!number)
                return 0;
        }
    }
    return 1;
}

static int relpath(const char *s)
{
    if (!s[0] || s[0] == '/' || strlen(s) > 95)
        return 0;
    const char *part = s;
    unsigned depth = 0;
    for (const char *p = s;; p++) {
        if (*p && ((unsigned char)*p < 32 || strchr("\\:\"*?<>|", *p)))
            return 0;
        /* A literal tilde is valid. Reject generated short-name spellings
         * such as MUSIC~1.BIN before they can alias a staged long name. */
        if (*p == '~' && p[1] >= '0' && p[1] <= '9') {
            const char *end = p + 1;
            while (*end >= '0' && *end <= '9')
                ++end;
            if (end - part <= 8) {
                if (*end == '.') {
                    const char *ext = ++end;
                    while (*end && *end != '/' && *end != '.' && end - ext < 3)
                        ++end;
                }
                if (!*end || *end == '/')
                    return 0;
            }
        }
        if (*p == '/' || !*p) {
            size_t n = p - part;
            if (!n || p[-1] == '.' || p[-1] == ' ' || (*p && ++depth > 16))
                return 0;
            part = p + 1;
        }
        if (!*p)
            break;
    }
    return 1;
}

static void message(const char *s, int error)
{
    aster_snprintf(status_line, sizeof(status_line), "%s (%d)", s, error);
    dirty = 1;
}

static void stop_network(void)
{
    if (cached_input) {
        aster_fs_close(cached_input);
        cached_input = 0;
    }
    wanted = NONE;
    active = NONE;
    buffered = 0;
    admission_started = 0;
    if (output) {
        aster_fs_close(output);
        output = 0;
    }
    if (request > 0) {
        aster_http_cancel(request);
        closing = 1;
    }
}

static void fail(const char *s, int error)
{
    if (view == STORE_UPDATE) {
        stop_network();
        update_available = 0;
        message(s, error);
        aster_logf(ASTER_LOG_WARN, "STORE update check: %s (%d)", s, error);
        return;
    }
    if (active == ICON) {
        entries[icon_at].icon_state = 3;
        stop_network();
        dirty = 1;
        aster_logf(ASTER_LOG_WARN, "STORE icon unavailable id=%s code=%d", entries[icon_at].id,
                   error);
        return;
    }
    stop_network();
    after_cleanup = NO_ACTION;
    view = RESULT;
    message(s, error);
    if (stage[0]) {
        copystr(cleanup, stage);
        stage[0] = 0;
    }
    aster_logf(ASTER_LOG_ERROR, "STORE FAIL %s code=%d", s, error);
}

static int mkdirs(char *path)
{
    for (char *p = path + 1; *p; p++)
        if (*p == '/') {
            *p = 0;
            int r = aster_fs_mkdir(path, strlen(path));
            *p = '/';
            if (r && r != ASTER_EEXIST)
                return r;
        }
    return 0;
}

/* aster_snprintf reports bytes written, so never use its return value to
 * detect a truncated file name. Check the complete path before copying. */
static int stage_path(char *out, size_t cap, const char *base, const char *separator, const char *name)
{
    size_t a = strlen(base), b = strlen(separator), c = strlen(name);
    if (a + b + c + 1 > cap)
        return ASTER_EINVAL;
    memcpy(out, base, a);
    memcpy(out + a, separator, b);
    memcpy(out + a + b, name, c + 1);
    return (int)(a + b + c);
}

static int missing_directory(const char *path, unsigned depth)
{
    /* A child just appeared in its parent. ENOENT there cannot count as
     * progress. Stop and let a refresh re-enumerate from the root. */
    if (depth)
        return ASTER_EIO;
    aster_stat_t st = {.size = sizeof(st), .version = 1};
    int r = aster_fs_stat(path, strlen(path), &st, sizeof(st));
    return r == ASTER_ENOENT ? 0 : r ? r : ASTER_EIO;
}

/* One deletion per frame; close the parent before recursion (four FD limit). */
static int erase_one(const char *path, unsigned depth)
{
    if (depth > 17) /* assets/ plus at most 16 bundle subdirectories */
        return ASTER_EINVAL;
    aster_handle_t dir;
    int r = aster_fs_opendir(path, strlen(path), &dir);
    if (r == ASTER_ENOENT)
        return missing_directory(path, depth);
    if (r)
        return r;
    char name[128] = {0};
    uint32_t is_dir = 0;
    r = aster_fs_dir_next(dir, name, sizeof(name), &is_dir);
    int close = aster_fs_closedir(dir);
    if (r < 0 || close)
        return r < 0 ? r : close;
    if (!r) {
        r = aster_fs_unlink(path, strlen(path));
        return r == ASTER_ENOENT ? missing_directory(path, depth) : r;
    }
    if ((unsigned)r >= sizeof(name) || name[r] || strlen(name) != (unsigned)r ||
        !relpath(name) || strchr(name, '/'))
        return ASTER_EINVAL;
    char child[160];
    if (stage_path(child, sizeof(child), path, "/", name) < 0)
        return ASTER_EINVAL;
    r = is_dir ? erase_one(child, depth + 1) : aster_fs_unlink(child, strlen(child));
    return r < 0 ? r : 1;
}

#include "resource_cache.inc"

static void make_query(void)
{
    aster_snprintf(query, sizeof(query), "board=%s&target=%s&abi=%u&features=%u&width=%u&height=%u",
                   device.board, target, device.abi_version, (uint32_t)device.feature_flags, ge.w,
                   ge.h);
}

static void refresh(void)
{
    cache_blocked = 0; /* A user refresh retries a failed staging cleanup. */
    self_install = 0;
    release_icons();
    entry_count = 0;
    list_offset = 0;
    catalog_page = 0;
    catalog_total = 0;
    catalog_ready = catalog_tail = 0;
    view = LIST;
    static_base[0] = 0;
    catalog_prefix[0] = 0;
    size_t n = strlen(server);
    wanted = n >= 5 && equals(server + n - 5, ".json") ? SOURCE : CATALOG;
    message("正在获取兼容应用", 0);
}

static int verify_metadata(int object, const entry *e);

static int read_source(void)
{
    char kind[32], base[192];
    if (text(0, "kind", kind, sizeof(kind)) < 0 || !equals(kind, "aster-static-source") ||
        text(0, "base_url", base, sizeof(base)) < 0 || !valid_server(base) ||
        (!strncmp(server, "https://", 8) && strncmp(base, "https://", 8)))
        return -1;
    copystr(static_base, base);
    wanted = CATALOG;
    return 0;
}

static void check_store_update(void)
{
    stop_network();
    view = STORE_UPDATE;
    self_install = update_available = 0;
    local_version[0] = remote_version[0] = 0;
    dirty = 1;
    int count = aster_appmgr_count();
    for (int i = 0; i < count; i++) {
        aster_app_info_t info = {.size = sizeof(info), .version = 2};
        if (aster_appmgr_list(i, &info, sizeof(info)))
            break;
        if (equals(info.id, "aster.store")) {
            memcpy(local_version, info.app_version, sizeof(local_version) - 1);
            local_version[sizeof(local_version) - 1] = 0;
            break;
        }
    }
    if (!local_version[0]) {
        message("无法读取本机商城版本", ASTER_EIO);
        return;
    }
    copystr(status_line, "正在检查商城版本…");
    wanted = UPDATE_SOURCE;
}

static uint32_t little32(const char *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}

static int array_contains(int id, const char *value);
static int supported_requirements(int needs);

static int read_update_version(void)
{
    if (body_len != chunk_end + 1 || body_len < 64 || memcmp(body, "ASTP", 4) ||
        (uint8_t)body[4] != 1 || body[5])
        return -1;
    unsigned header = (uint8_t)body[6] | (unsigned)(uint8_t)body[7] << 8;
    uint32_t offset = little32(body + 12), length = little32(body + 16);
    if (header < 64 || offset < header || offset > body_len || !length || length > body_len - offset)
        return -1;
    char id[64], arch[24], minimum[24], built[24];
    int order;
    if (json_parse(&doc, body + offset, length) ||
        text(0, "id", id, sizeof(id)) < 0 || !equals(id, "aster.store") ||
        text(0, "target_id", arch, sizeof(arch)) < 0 || !equals(arch, target) ||
        text(json_key(&doc, 0, "abi"), "min", minimum, sizeof(minimum)) < 0 ||
        text(json_key(&doc, 0, "abi"), "target", built, sizeof(built)) < 0 ||
        !store_abi_supported(minimum, built, device.abi_version) ||
        supported_requirements(json_key(&doc, 0, "requires")) ||
        text(0, "version", remote_version, sizeof(remote_version)) < 0 ||
        store_version_compare(remote_version, local_version, &order))
        return -1;
    int boards = json_key(&doc, 0, "supported_boards");
    if (boards >= 0 && (doc.tokens[boards].type != '[' ||
        (doc.tokens[boards].count && !array_contains(boards, device.board))))
        return -1;
    store_sha256 prefix;
    sha_init(&prefix);
    sha_update(&prefix, body, body_len);
    sha_hex(&prefix, prefix_digest);
    update_available = order > 0;
    copystr(status_line, order > 0 ? "有新版本可更新" : order < 0 ? "本机版本较新" : "已是最新版本");
    aster_logf(ASTER_LOG_INFO, "STORE self-update local=%s remote=%s available=%d",
               local_version, remote_version, update_available);
    dirty = 1;
    return 0;
}

static int read_update_metadata(int kind)
{
    char value[96];
    if (kind == UPDATE_SOURCE) {
        if (text(0, "kind", value, sizeof(value)) < 0 || !equals(value, "aster-static-source") ||
            text(0, "base_url", update_base, sizeof(update_base)) < 0 || !valid_server(update_base) ||
            strncmp(update_base, "https://", 8))
            return -1;
        wanted = UPDATE_PLAN;
    } else if (kind == UPDATE_PLAN) {
        uint32_t count, abi, features, w, h;
        if (text(0, "board", value, sizeof(value)) < 0 || !equals(value, device.board) ||
            text(0, "target", value, sizeof(value)) < 0 || !equals(value, target) ||
            number(0, "abi_min", &abi) || abi >> 16 != device.abi_version >> 16 ||
            abi > device.abi_version || number(0, "features", &features) ||
            (features & ~device.feature_flags) || number(0, "width", &w) || number(0, "height", &h) ||
            !((w == ge.w && h == ge.h) || (w == ge.h && h == ge.w)) ||
            number(0, "files", &count) || count < 1 || count > 128 ||
            text(0, "release", update_release, sizeof(update_release)) < 0 || !hex64(update_release))
            return -1;
        /* Schema 2 places the Store after the font objects. */
        update_index = count - 1;
        wanted = UPDATE_ARTIFACT;
    } else {
        uint32_t index;
        if (number(0, "index", &index) || index != update_index ||
            text(0, "kind", value, sizeof(value)) < 0 || !equals(value, "store") ||
            text(0, "path", value, sizeof(value)) < 0 || !equals(value, "store/package.ast") ||
            number(0, "bytes", &update_file.bytes) || update_file.bytes < 64 ||
            text(0, "sha256", update_file.sha, sizeof(update_file.sha)) < 0 || !hex64(update_file.sha) ||
            text(0, "url", value, sizeof(value)) < 0 || strncmp(value, "blob-", 5) ||
            !equals(value + 5, update_file.sha))
            return -1;
        update_file.package = 1;
        wanted = UPDATE_PREFIX;
    }
    return 0;
}

static int matches_device(uint32_t abi, uint32_t flags)
{
    return (device.abi_version >> 16) == (abi >> 16) && device.abi_version >= abi &&
           (device.feature_flags & flags) == flags;
}

enum { BASE_CATALOG, SELECTED_CATALOG, OTHER_ABI_VIEWS };

static int other_major(uint32_t abi)
{
    return abi >= 0x10000 && abi <= 0xffffff && (abi >> 16) != (device.abi_version >> 16);
}

/* The source orders compatible views by preference. Only the first base page
 * may select one. Keep the prefix when paging in either direction. */
static int select_catalog(void)
{
    uint32_t abi, flags, seen[32] = {0};
    int views = json_key(&doc, 0, "catalog_views");
    int foreign = views >= 0 && doc.tokens[views].type == '[' && doc.tokens[views].count;
    if (views >= 0 && doc.tokens[views].type == '[') {
        int at = views + 1;
        for (int i = 0; i < doc.tokens[views].count; i++, at = doc.tokens[at].next) {
            uint32_t id;
            if (number(at, "id", &id) || id < 1 || id > 999 ||
                number(at, "abi", &abi) || number(at, "features", &flags)) {
                foreign = 0;
                continue;
            }
            if (matches_device(abi, flags)) {
                aster_snprintf(catalog_prefix, sizeof(catalog_prefix), "v%u-", id);
                return SELECTED_CATALOG;
            }
            uint32_t bit = 1u << (id % 32);
            if (!other_major(abi) || (seen[id / 32] & bit))
                foreign = 0;
            seen[id / 32] |= bit;
        }
    }
    if (json_key(&doc, 0, "extended_abi") >= 0 || json_key(&doc, 0, "extended_features") >= 0) {
        if (number(0, "extended_abi", &abi) || number(0, "extended_features", &flags))
            return BASE_CATALOG;
        if (matches_device(abi, flags)) {
            copystr(catalog_prefix, "extended-");
            return SELECTED_CATALOG;
        }
        if (!other_major(abi))
            return BASE_CATALOG;
        if (views < 0)
            foreign = 1;
    }
    return foreign ? OTHER_ABI_VIEWS : BASE_CATALOG;
}

static int read_catalog(void)
{
    int selection = BASE_CATALOG, incompatible = 0;
    if (static_base[0]) {
        char board[64], backend[24];
        if (text(0, "board", board, sizeof(board)) < 0 || !equals(board, device.board) ||
            text(0, "target", backend, sizeof(backend)) < 0 || !equals(backend, target))
            return -1;
        if (!catalog_prefix[0] && catalog_page == 0)
            selection = select_catalog();
        if (selection == SELECTED_CATALOG) {
            wanted = CATALOG;
            return 0;
        }
    }
    release_icons();
    entry_count = catalog_ready = 0;
    int array = json_key(&doc, 0, "items");
    if (array < 0 || doc.tokens[array].type != '[' || doc.tokens[array].count > PAGE)
        return -1;
    int count = doc.tokens[array].count;
    int at = array + 1;
    for (int i = 0; i < count; i++) {
        entry *e = &entries[i];
        memset(e, 0, sizeof(*e));
        if (text(at, "id", e->id, sizeof(e->id)) < 0 ||
            text(at, "name", e->name, sizeof(e->name)) < 0 ||
            text(at, "release", e->release, sizeof(e->release)) < 0 || !hex64(e->release) ||
            text(at, "version", e->version, sizeof(e->version)) < 0 ||
            store_version_compare(e->version, e->version, &(int){0}) ||
            number(at, "bytes", &e->bytes) || number(at, "file_count", &e->count) || !e->count ||
            e->count > 4097)
            return -1;
        if (static_base[0]) {
            int rc = verify_metadata(at, e);
            if (rc == ASTER_EABI && selection == OTHER_ABI_VIEWS)
                incompatible++;
            else if (rc)
                return -1;
        }
        uint32_t verified = 0;
        e->verified = number(at, "verified", &verified) == 0 && verified == 1;
        if (text(at, "description", e->description, sizeof(e->description)) < 0)
            copystr(e->description, "此应用未提供简介。");
        int icon = json_key(&doc, at, "icon");
        if (icon >= 0 && doc.tokens[icon].type == '{' && !number(icon, "bytes", &e->icon_bytes) &&
            e->icon_bytes >= 54 && e->icon_bytes <= 8192 &&
            text(icon, "sha256", e->icon_sha, sizeof(e->icon_sha)) >= 0 && hex64(e->icon_sha))
            e->icon_state = 1;
        int perms = json_key(&doc, at, "permissions");
        if (perms < 0 || doc.tokens[perms].type != '[')
            return -1;
        int p = perms + 1;
        for (int j = 0; j < doc.tokens[perms].count; j++) {
            char perm[24];
            if (json_string(&doc, p, perm, sizeof(perm)) < 0)
                return -1;
            size_t n = strlen(e->permissions);
            const char *display = equals(perm, "fs")       ? "文件读写"
                                  : equals(perm, "kv")     ? "保存设置"
                                  : equals(perm, "net")    ? "联网"
                                  : equals(perm, "appmgr") ? "应用管理"
                                  : equals(perm, "sd")     ? "SD 卡访问"
                                  : equals(perm, "pcm")    ? "音频播放"
                                  : equals(perm, "mic")    ? "麦克风"
                                  : equals(perm, "camera") ? "摄像头"
                                  : equals(perm, "wifi")   ? "无线网络设置"
                                  : equals(perm, "cli")    ? "系统命令"
                                  : equals(perm, "ime")    ? "输入法"
                                  : equals(perm, "ipc")    ? "应用间通信"
                                                           : perm;
            if (n + strlen(display) + 3 >= sizeof(e->permissions))
                return -1;
            if (n)
                appendstr(e->permissions, ", ");
            appendstr(e->permissions, display);
            p = doc.tokens[p].next;
        }
        at = doc.tokens[at].next;
    }
    if (number(0, "total", &catalog_total) || catalog_total > 80008u)
        return -1;
    if (catalog_page > 0 && !count && catalog_total <= (uint32_t)catalog_page * PAGE) {
        catalog_page = list_offset = catalog_tail = 0;
        catalog_ready = 0;
        wanted = CATALOG;
        return 0;
    }
    catalog_next = next_page();
    if (catalog_next < -1 || catalog_total < (uint32_t)catalog_page * PAGE + (unsigned)count)
        return -1;
    /* Only a complete, validated base page can prove that the source is
     * for another ABI. A mixed page or a failed selected view is an error. */
    if (incompatible) {
        if (incompatible != count || catalog_next != -1 || catalog_total != (unsigned)count)
            return -1;
        catalog_total = count = 0;
        aster_logf(ASTER_LOG_INFO, "STORE empty reason=abi board=%s target=%s abi=%u excluded=%d",
                   device.board, target, device.abi_version, incompatible);
    }
    entry_count = count;
    if (catalog_tail)
        list_offset = entry_count ? ((entry_count - 1) / visible()) * visible() : 0;
    catalog_tail = 0;
    catalog_ready = 1;
    if (entry_count)
        installed_snapshot();
    dirty = 1;
    copystr(status_line, incompatible ? "当前源暂无兼容应用，可在设置中换源"
                         : entry_count ? "仅显示与此设备兼容的版本"
                                       : "没有适配此设备的已发布应用");
    return 0;
}

static int array_contains(int id, const char *value)
{
    if (id < 0 || doc.tokens[id].type != '[')
        return 0;
    int at = id + 1;
    for (int i = 0; i < doc.tokens[id].count; i++) {
        char s[96];
        if (json_string(&doc, at, s, sizeof(s)) >= 0 && equals(s, value))
            return 1;
        at = doc.tokens[at].next;
    }
    return 0;
}

static int verify_metadata(int object, const entry *e)
{
    char id[64], release[65], backend[24], version[24];
    if (text(object, "id", id, sizeof(id)) < 0 || !equals(id, e->id) ||
        text(object, "release", release, sizeof(release)) < 0 || !equals(release, e->release) ||
        text(object, "version", version, sizeof(version)) < 0 || !equals(version, e->version) ||
        text(object, "target", backend, sizeof(backend)) < 0 || !equals(backend, target) ||
        !array_contains(json_key(&doc, object, "boards"), device.board))
        return -1;
    int a = json_key(&doc, object, "abi_min");
    if (a < 0 || doc.tokens[a].type != '[' || doc.tokens[a].count != 3)
        return -1;
    uint32_t v[3];
    for (int i = 0; i < 3; i++)
        if (json_uint(&doc, a + 1 + i, &v[i]) || v[i] > 255)
            return -1;
    uint32_t abi = (v[0] << 16) | (v[1] << 8) | v[2];
    if (!v[0] || (!other_major(abi) && abi > device.abi_version))
        return -1;
    int screens = json_key(&doc, object, "screens");
    if (screens < 0 || doc.tokens[screens].type != '[')
        return -1;
    if (doc.tokens[screens].count) {
        int fit = 0, at = screens + 1;
        for (int i = 0; i < doc.tokens[screens].count; i++) {
            uint32_t w, h;
            if (doc.tokens[at].type != '[' || doc.tokens[at].count != 2 ||
                json_uint(&doc, at + 1, &w) || json_uint(&doc, at + 2, &h))
                return -1;
            if ((w == ge.w && h == ge.h) || (w == ge.h && h == ge.w))
                fit = 1;
            at = doc.tokens[at].next;
        }
        if (!fit)
            return -1;
    }
    if (supported_requirements(json_key(&doc, object, "requires")))
        return -1;
    return other_major(abi) ? ASTER_EABI : 0;
}

static int supported_requirements(int needs)
{
    static const char *names[] = {"display",
                                  "touch",
                                  "mouse",
                                  "keyboard",
                                  "camera",
                                  "audio-in",
                                  "audio-out",
                                  "wifi",
                                  "bluetooth",
                                  "accelerometer",
                                  "gyroscope",
                                  "filesystem",
                                  "rtc",
                                  "psram",
                                  "framebuffer",
                                  "network",
                                  "http",
                                  "tls",
                                  "audio-stream",
                                  "mqtt",
                                  "websocket",
                                  "audio-effects",
                                  "audio-effects-memory",
                                  [ASTER_FEATURE_MEDIA_PLAYER] = "media-player",
                                  [ASTER_FEATURE_GRAPHICS_ACCEL] = "graphics-accel",
                                  [ASTER_FEATURE_CLI] = "cli"};
    if (needs < 0 || doc.tokens[needs].type != '[')
        return -1;
    int at = needs + 1;
    for (int i = 0; i < doc.tokens[needs].count; i++) {
        char name[32];
        if (json_string(&doc, at, name, sizeof(name)) < 0)
            return -1;
        int bit = -1;
        for (unsigned n = 0; n < sizeof(names) / sizeof(names[0]); n++)
            if (names[n] && equals(names[n], name))
                bit = n;
        if (equals(name, "storage.app"))
            bit = 11;
        if (bit < 0 || !(device.feature_flags & (UINT64_C(1) << bit)))
            return -1;
        at = doc.tokens[at].next;
    }
    return 0;
}

static int verify_release(void)
{
    return verify_metadata(0, &entries[selected]);
}

static void begin_file(int allow_reuse);
static void submit_install(void);

static int read_manifest(void)
{
    if (verify_release())
        return -1;
    uint32_t total;
    if (number(0, "total", &total) || total != entries[selected].count)
        return -1;
    int array = json_key(&doc, 0, "files");
    if (array < 0 || doc.tokens[array].type != '[' || doc.tokens[array].count > PAGE ||
        !doc.tokens[array].count)
        return -1;
    file_count = doc.tokens[array].count;
    int at = array + 1;
    uint32_t remaining = entries[selected].bytes - total_received;
    for (int i = 0; i < file_count; i++) {
        artifact *f = &files[i];
        char role[24];
        if (text(at, "path", f->path, sizeof(f->path)) < 0 || !relpath(f->path) ||
            text(at, "sha256", f->sha, sizeof(f->sha)) < 0 || !hex64(f->sha) ||
            text(at, "role", role, sizeof(role)) < 0 ||
            (!equals(role, "package") && !equals(role, "resource")) ||
            number(at, "bytes", &f->bytes) || f->bytes > 1073741824u ||
            number(at, "index", &f->index) || f->index != completed_files + (unsigned)i)
            return -1;
        if (f->bytes > remaining)
            return -1;
        remaining -= f->bytes;
        f->package = equals(role, "package");
        if (f->package != (f->index == 0))
            return -1;
        at = doc.tokens[at].next;
    }
    manifest_next = next_page();
    if (manifest_next < -1)
        return -1;
    file_at = 0;
    begin_file(1);
    return 0;
}

static void file_done(void)
{
    int local = cached_input != 0;
    int read_error = local ? aster_fs_close(cached_input) : 0;
    cached_input = 0;
    char hash[65];
    sha_hex(&checksum, hash);
    if (output) {
        int r = aster_fs_close(output);
        output = 0;
        if (r) {
            staging_error("关闭下载文件失败", r);
            return;
        }
    }
    if (read_error || !equals(hash, files[file_at].sha)) {
        if (local) {
            begin_file(0); /* Truncate the untrusted copy and use HTTP. */
            return;
        }
        fail("文件校验失败，请重试", ASTER_ECORRUPT);
        return;
    }
    if (local) {
        reused_bytes += file_received;
        total_received += file_received;
    }
    completed_files++;
    file_at++;
    dirty = 1;
    if (file_at < file_count) {
        begin_file(1);
        return;
    }
    if (manifest_next >= 0) {
        manifest_page = manifest_next;
        wanted = MANIFEST;
        return;
    }
    if (completed_files != total_files || total_received != download_bytes()) {
        fail("资源清单不完整", ASTER_ECORRUPT);
        return;
    }
    if (!self_install && total_files > 1 && retained.state == 'R') {
        evict_cache();
        after_cleanup = SUBMIT;
        return;
    }
    submit_install();
}

static void submit_install(void)
{
    char package[96], assets[96];
    if (stage_path(package, sizeof(package), stage, "/", package_leaf()) < 0 ||
        stage_path(assets, sizeof(assets), stage, "/", "assets") < 0) {
        fail("安装路径过长", ASTER_EINVAL);
        return;
    }
    if (!self_install && total_files > 1) {
        if (aster_kv_set("store.reuse", 11, &pending, sizeof(pending)))
            aster_logf(ASTER_LOG_WARN, "STORE cache disabled for this install");
        aster_logf(ASTER_LOG_INFO, "STORE transfer network=%u reused=%u",
                   total_received - reused_bytes, reused_bytes);
    }
    message("正在安装，完成后返回商城", 0);
    view = RESULT;
    draw();
    int r = self_install ? aster_kv_set("store.self.version", 18, remote_version, strlen(remote_version) + 1) : 0;
    if (!r)
        r = aster_appmgr_install(package, strlen(package), assets, strlen(assets));
    if (r) {
        if (self_install)
            aster_kv_delete("store.self.version", 18);
        fail("无法提交安装", r);
    }
}

static void begin_file(int allow_reuse)
{
    artifact *f = &files[file_at];
    file_received = 0;
    sha_init(&checksum);
    if (stage_path(local_file, sizeof(local_file), stage, f->package ? "/" : "/assets/",
                   f->package ? package_leaf() : f->path) < 0) {
        fail("资源路径过长", ASTER_EINVAL);
        return;
    }
    if (allow_reuse && !f->package) {
        /* Refuse duplicate manifest destinations (including FAT aliases).
         * Only a fallback for this same file may truncate a staged copy. */
        aster_stat_t st = {.size = sizeof(st), .version = 1};
        int exists = aster_fs_stat(local_file, strlen(local_file), &st, sizeof(st));
        if (exists != ASTER_ENOENT) {
            fail("资源路径冲突", exists ? exists : ASTER_EEXIST);
            return;
        }
    }
    int r = mkdirs(local_file);
    if (r) {
        staging_error("创建资源目录失败", r);
        return;
    }
    r = aster_fs_open(local_file, strlen(local_file),
                      ASTER_FS_O_CREAT | ASTER_FS_O_TRUNC | ASTER_FS_O_WRONLY, &output);
    if (r) {
        staging_error("无法写入 SD 卡", r);
        return;
    }
    if (!f->bytes) {
        file_done();
        return;
    }
    if (allow_reuse)
        try_cached_file(f);
    if (!cached_input)
        wanted = FILE_DATA;
}

static void begin_install(void)
{
    self_install = view == STORE_UPDATE;
    if (self_install ? !update_available : !can_install(&entries[selected]))
        return;
    buffered = 0;
    if (cache_busy() || network_busy() || wanted)
        return;
    view = DOWNLOAD;
    const char *root = roots[retained.state == 'R' && retained.slot == 0];
    aster_stat_t st = {.size = sizeof(st), .version = 1};
    if (aster_fs_stat(root, strlen(root), &st, sizeof(st)) != ASTER_ENOENT) {
        fail("暂存目录不可用", ASTER_EIO);
        return;
    }
    copystr(stage, root);
    int r = aster_fs_mkdir(stage, strlen(stage));
    if (r) {
        staging_error("无法创建暂存目录", r);
        return;
    }
    char assets[96];
    int n = stage_path(assets, sizeof(assets), stage, "/", "assets");
    r = n < 0 ? n : aster_fs_mkdir(assets, n);
    if (r || (r = aster_kv_set("store.stage", 11, stage, strlen(stage) + 1))) {
        staging_error("无法保存下载状态", r);
        return;
    }
    total_received = completed_files = reused_bytes = 0;
    total_files = self_install ? 1 : entries[selected].count;
    store_rate_reset(&download_rate, aster_time_now_ms(), 0);
    manifest_page = 0;
    message("正在下载并校验资源", 0);
    if (self_install) {
        files[0] = update_file;
        file_at = 0;
        file_count = 1;
        manifest_next = -1;
        begin_file(0);
    } else {
        begin_cache_record();
        wanted = MANIFEST;
    }
}

static int start_request(void)
{
    headers[0] = 0;
    body_len = 0;
    header_checked = 0;
    active = wanted;
    if (active == SOURCE)
        copystr(url, server);
    else if (active == UPDATE_SOURCE)
        copystr(url, STORE_UPDATE_URL);
    else if (active == UPDATE_PLAN)
        aster_snprintf(url, sizeof(url), "%s/setup-%s-%s.json", update_base, device.board, target);
    else if (active == UPDATE_ARTIFACT)
        aster_snprintf(url, sizeof(url), "%s/setup-%s-%u.json", update_base, update_release, update_index);
    else if (active == UPDATE_PREFIX) {
        chunk_start = 0;
        chunk_end = (update_file.bytes < prefix_limit ? update_file.bytes : prefix_limit) - 1;
        aster_snprintf(url, sizeof(url), "%s/blob-%s", update_base, update_file.sha);
        aster_snprintf(headers, sizeof(headers), "Range: bytes=0-%u\r\n", chunk_end);
    }
    else if (active == CATALOG) {
        if (static_base[0])
            aster_snprintf(url, sizeof(url), "%s/catalog-%s%s-%s-%d.json", static_base,
                           catalog_prefix, device.board, target, catalog_page);
        else
            aster_snprintf(url, sizeof(url), "%s/v1/catalog?%s&page=%d", server, query,
                           catalog_page);
    } else if (active == MANIFEST) {
        if (static_base[0])
            aster_snprintf(url, sizeof(url), "%s/manifest-%s-%d.json", static_base,
                           entries[selected].release, manifest_page);
        else
            aster_snprintf(url, sizeof(url), "%s/v1/releases/%s?%s&page=%d", server,
                           entries[selected].release, query, manifest_page);
    } else if (active == ICON) {
        if (static_base[0])
            aster_snprintf(url, sizeof(url), "%s/icon-%s.bmp", static_base,
                           entries[icon_at].release);
        else
            aster_snprintf(url, sizeof(url), "%s/v1/releases/%s/icon?%s", server,
                           entries[icon_at].release, query);
    } else {
        artifact *f = &files[file_at];
        chunk_start = file_received;
        chunk_end = f->bytes - 1;
        if (chunk_end - chunk_start >= PART)
            chunk_end = chunk_start + PART - 1;
        chunk_received = 0;
        if (self_install || static_base[0]) {
            aster_snprintf(url, sizeof(url), "%s/blob-%s", self_install ? update_base : static_base, f->sha);
            aster_snprintf(headers, sizeof(headers), "Range: bytes=%u-%u\r\n", chunk_start,
                           chunk_end);
        } else {
            aster_snprintf(url, sizeof(url), "%s/v1/releases/%s/files/%u?%s", server,
                           entries[selected].release, f->index, query);
            aster_snprintf(headers, sizeof(headers), "Range: bytes=%u-%u\r\nIf-Range: \"%s\"\r\n",
                           chunk_start, chunk_end, f->sha);
        }
    }
    int r = aster_http_request(ASTER_HTTP_METHOD_GET, url, strlen(url), headers[0] ? headers : NULL,
                               strlen(headers), NULL, 0,
                               active == ICON ? (static_base[0] ? 120000 : 10000) : 600000,
                               active == FILE_DATA ? PART : sizeof(body) - 1);
    if (r == ASTER_EAGAIN || r == ASTER_EBUSY || r == ASTER_ENOSPC) {
        uint32_t now = aster_time_now_ms();
        if (!admission_started)
            admission_started = now ? now : 1;
        if ((uint32_t)(now - admission_started) >= 15000) {
            admission_started = 0;
            return ASTER_ETIMEDOUT;
        }
        active = NONE;
        return 0;
    }
    admission_started = 0;
    if (r < 0)
        return r;
    request = r;
    wanted = NONE;
    return 0;
}

static int check_headers(const aster_http_status_t *status)
{
    if (!(status->flags & ASTER_HTTP_FLAG_HEADERS))
        return ASTER_EAGAIN;
    if (active == ICON)
        return status->status == 200 && (status->flags & ASTER_HTTP_FLAG_LENGTH) &&
                       status->content_length == entries[icon_at].icon_bytes
                   ? 0
                   : ASTER_EPROTO;
    if (active != FILE_DATA && active != UPDATE_PREFIX)
        return status->status == 200 ? 0 : ASTER_EPROTO;
    if (status->status != 206 || !(status->flags & ASTER_HTTP_FLAG_LENGTH) ||
        status->content_length != chunk_end - chunk_start + 1)
        return ASTER_EPROTO;
    char got[128], expected[128];
    uint32_t required;
    int r = aster_http_header(request, "Content-Range", 13, 0, got, sizeof(got) - 1, &required);
    if (r < 0)
        return r;
    got[r] = 0;
    aster_snprintf(expected, sizeof(expected), "bytes %u-%u/%u", chunk_start, chunk_end,
                   active == UPDATE_PREFIX ? update_file.bytes : files[file_at].bytes);
    if (!equals(got, expected))
        return ASTER_EPROTO;
    if (static_base[0] || self_install || active == UPDATE_PREFIX)
        return 0; /* Opaque hosting ETag; SHA256 is verified for the whole file. */
    r = aster_http_header(request, "ETag", 4, 0, got, sizeof(got) - 1, &required);
    if (r < 0)
        return r;
    got[r] = 0;
    aster_snprintf(expected, sizeof(expected), "\"%s\"", files[file_at].sha);
    return equals(got, expected) ? 0 : ASTER_EPROTO;
}

static int flush_download(void)
{
    unsigned written = 0;
    while (written < buffered) {
        int n = aster_fs_write(output, buffer + written, buffered - written);
        if (n <= 0 || (unsigned)n > buffered - written)
            return n < 0 ? n : ASTER_EIO;
        written += (unsigned)n;
    }
    buffered = 0;
    return 0;
}

static void copy_cached_file(void)
{
    const artifact *f = &files[file_at];
    uint32_t started = aster_time_now_ms();
    /* Reuse the network buffer, with no per-resource allocation. Only a
     * verified whole file advances progress or bypasses its HTTP request. */
    for (unsigned i = 0; i < 4; ++i) {
        unsigned n = f->bytes - file_received;
        if (n > sizeof(buffer))
            n = sizeof(buffer);
        int got = aster_fs_read(cached_input, buffer, n);
        if (got <= 0 || (unsigned)got > n) {
            aster_fs_close(cached_input);
            cached_input = 0;
            aster_fs_close(output);
            output = 0;
            begin_file(0);
            return;
        }
        sha_update(&checksum, buffer, (unsigned)got);
        buffered = (unsigned)got;
        int r = flush_download();
        if (r) {
            staging_error("SD 卡写入失败", r);
            return;
        }
        file_received += (unsigned)got;
        dirty = 1;
        if (file_received == f->bytes) {
            file_done();
            return;
        }
        if (aster_time_now_ms() - started >= 4)
            return;
    }
}

static void network_tick(void)
{
    if (closing) {
        int r = aster_http_close(request);
        if (r == ASTER_EAGAIN)
            return;
        request = closing = 0;
    }
    if (cached_input) {
        copy_cached_file();
        return;
    }
    if (!request && wanted) {
        int r = start_request();
        if (r) {
            fail("无法连接服务器", r);
            return;
        }
    }
    if (!request)
        return;
    aster_http_status_t status;
    int r = aster_http_status(request, &status, sizeof(status));
    if (r == ASTER_EAGAIN)
        return;
    if (r) {
        fail("读取网络状态失败", r);
        return;
    }
    if (status.state == ASTER_HTTP_STATE_FAILED || status.state == ASTER_HTTP_STATE_CANCELLED) {
        fail("网络连接失败", status.error ? status.error : ASTER_EIO);
        return;
    }
    if (!header_checked) {
        r = check_headers(&status);
        if (r == ASTER_EAGAIN)
            return;
        if (r) {
            fail("服务器响应不匹配", r);
            return;
        }
        header_checked = 1;
    }
    uint32_t started = aster_time_now_ms();
    for (unsigned i = 0; i < 16; i++) {
        unsigned room = active == FILE_DATA ? sizeof(buffer) - buffered : sizeof(buffer);
        if (room > ASTER_HTTP_READ_LIMIT)
            room = ASTER_HTTP_READ_LIMIT;
        r = aster_http_read(request, buffer + (active == FILE_DATA ? buffered : 0), room);
        if (r == ASTER_EAGAIN)
            return;
        if (r < 0) {
            fail("下载中断，请重试", r);
            return;
        }
        if (!r) {
            /* read()==0 is successful EOF by the HTTP ABI. A second,
             * nonblocking status query can return EAGAIN even after EOF;
             * treating that lock contention as failure rejects valid files. */
            closing = 1;
            if (active == FILE_DATA) {
                if ((r = flush_download())) {
                    staging_error("SD 卡写入失败", r);
                    return;
                }
                if (chunk_received != chunk_end - chunk_start + 1) {
                    fail("下载长度错误", ASTER_ECORRUPT);
                    return;
                }
                active = NONE;
                if (file_received == files[file_at].bytes)
                    file_done();
                else
                    wanted = FILE_DATA;
            } else if (active == UPDATE_PREFIX) {
                active = NONE;
                if (read_update_version())
                    fail("商城安装包版本无效", ASTER_ECORRUPT);
            } else if (active == ICON) {
                entry *e = &entries[icon_at];
                char digest[65];
                store_sha256 sum;
                sha_init(&sum);
                sha_update(&sum, body, body_len);
                sha_hex(&sum, digest);
                if (body_len != e->icon_bytes || !equals(digest, e->icon_sha)) {
                    fail("图标校验失败", ASTER_ECORRUPT);
                    return;
                }
                const char path[] = "/cache/store-icon.bmp";
                aster_handle_t file;
                int error = aster_fs_mkdir("/cache", 6);
                if (error == ASTER_EEXIST)
                    error = 0;
                if (!error)
                    error = aster_fs_open(path, sizeof(path) - 1,
                                          ASTER_FS_O_WRONLY | ASTER_FS_O_CREAT | ASTER_FS_O_TRUNC,
                                          &file);
                if (!error) {
                    unsigned at = 0;
                    while (at < body_len) {
                        int n = aster_fs_write(file, body + at, body_len - at);
                        if (n <= 0) {
                            error = n ? n : ASTER_EIO;
                            break;
                        }
                        at += (unsigned)n;
                    }
                    int closed = aster_fs_close(file);
                    if (!error)
                        error = closed;
                }
                uint32_t w, h;
                if (!error)
                    error =
                        aster_gfx_bmp_load(path, sizeof(path) - 1, 48, 48, &e->icon_handle, &w, &h);
                aster_fs_unlink(path, sizeof(path) - 1);
                if (error) {
                    fail("图标读取失败", error);
                    return;
                }
                e->icon_state = 2;
                active = NONE;
                dirty = 1;
                aster_logf(ASTER_LOG_INFO, "STORE icon ready id=%s", e->id);
            } else {
                int kind = active;
                active = NONE;
                body[body_len] = 0;
                uint32_t schema;
                if (json_parse(&doc, body, body_len) || number(0, "schema", &schema) ||
                    schema != (kind == UPDATE_PLAN ? 2u : 1u) ||
                    (kind >= UPDATE_SOURCE ? read_update_metadata(kind)
                     : kind == SOURCE    ? read_source()
                     : kind == CATALOG ? read_catalog()
                                       : read_manifest()))
                    fail("无效的商城数据", ASTER_ECORRUPT);
            }
            return;
        }
        if (active == FILE_DATA) {
            if ((uint32_t)r > chunk_end - chunk_start + 1 - chunk_received ||
                (uint32_t)r > files[file_at].bytes - file_received) {
                fail("文件超出声明长度", ASTER_ECORRUPT);
                return;
            }
            /* Bind the displayed version to the bytes being installed, even
             * if the server returns a different prefix on the second GET. */
            if (self_install && file_received < prefix_limit) {
                unsigned limit = update_file.bytes < prefix_limit ? update_file.bytes : prefix_limit;
                unsigned n = limit - file_received;
                if (n > (unsigned)r)
                    n = (unsigned)r;
                memcpy(body + file_received, buffer + buffered, n);
                if (file_received + n == limit) {
                    store_sha256 prefix;
                    char digest[65];
                    sha_init(&prefix);
                    sha_update(&prefix, body, limit);
                    sha_hex(&prefix, digest);
                    if (!equals(digest, prefix_digest)) {
                        fail("商城版本校验失败", ASTER_ECORRUPT);
                        return;
                    }
                }
            }
            sha_update(&checksum, buffer + buffered, (unsigned)r);
            buffered += (unsigned)r;
            if (buffered == sizeof(buffer)) {
                int error = flush_download();
                if (error) {
                    staging_error("SD 卡写入失败或空间不足", error);
                    return;
                }
            }
            file_received += (unsigned)r;
            chunk_received += (unsigned)r;
            total_received += (unsigned)r;
            dirty = 1;
        } else {
            if (body_len + (unsigned)r >= sizeof(body) ||
                (active == ICON && body_len + (unsigned)r > entries[icon_at].icon_bytes)) {
                fail("商城数据过大", ASTER_EMSGSIZE);
                return;
            }
            memcpy(body + body_len, buffer, (unsigned)r);
            body_len += (unsigned)r;
        }
        if (aster_time_now_ms() - started >= 4)
            return;
    }
}

static void label(int x, int y, unsigned size, uint16_t color, const char *s)
{
    aster_ge_text(&ge, x, y + aster_text_asc(size), size, color, ASTER_GFX_NOBG, s);
}

static void button(int x, int y, int w, int h, const char *s, int enabled)
{
    if (ge.w >= ge.h || ge.w >= 320) {
        aster_ge_rect_r(&ge, x, y, w, h, enabled ? blue : muted, 8, 0);
        label(x + 10, y + (h - 16) / 2, 16, white, s);
        return;
    }
    unsigned px = 16;
    if (strlen(s) > 9 && w < 90)
        px = 12;
    aster_ge_rect_r(&ge, x, y, w, h, enabled ? blue : muted, 8, 0);
    int tw = aster_gfx_text_w(px, s, strlen(s));
    if (tw < 0)
        tw = px * 2;
    label(x + (w - tw) / 2, y + (h - (int)px) / 2, px, white, s);
}

static int portrait(void)
{
    return ge.w < ge.h && ge.w < 320;
}

static int compact(void)
{
    return ge.h < 300;
}

static int empty_catalog(void)
{
    return view == LIST && catalog_ready && !catalog_total && !entry_count && catalog_next < 0;
}

typedef struct {
    int x, y, w, h;
} empty_action;

static empty_action empty_button(int right)
{
    int small = portrait() || compact(), margin = small ? 8 : 12;
    int w = ((int)ge.w - 2 * margin - 12) / 2;
    return (empty_action){right ? (int)ge.w - margin - w : margin,
                          (int)ge.h - (small ? 44 : 56), w, small ? 36 : 40};
}

static void centered_label(int cx, int y, unsigned px, uint16_t color, const char *s)
{
    int width = aster_gfx_text_w(px, s, strlen(s));
    if (width < 0)
        width = (int)(strlen(s) / 3 * px);
    label(cx - width / 2, y, px, color, s);
}

static void draw_empty_catalog(void)
{
    empty_action left = empty_button(0);
    int cx = ge.w / 2, cy = (left.y + (portrait() || compact() ? 48 : 64)) / 2;
    int half = compact() ? 44 : 56;
    aster_ge_rect_r(&ge, left.x, cy - half, ge.w - 2 * left.x, 2 * half, white, 10, 0);
    centered_label(cx, cy - 25, portrait() ? 18 : 20, ink, "当前源暂无兼容应用");
    centered_label(cx, cy + 9, 14, muted, "可在设置中更换下载源");
    for (int i = 0; i < 2; i++) {
        empty_action b = empty_button(i);
        aster_ge_rect_r(&ge, b.x, b.y, b.w, b.h, i && network_busy() ? muted : blue, 8, 0);
        centered_label(b.x + b.w / 2, b.y + (b.h - 16) / 2, 16, white, i ? "刷新" : "设置");
    }
}

static int visible(void)
{
    int n = portrait()  ? ((int)ge.h - 152) / 56
            : compact() ? ((int)ge.h - 118) / 50
                        : ((int)ge.h - 164) / 72;
    return n < 1 ? 1 : n > 6 ? 6 : n;
}

static void catalog_fetch(int page, int tail)
{
    release_icons();
    entry_count = list_offset = 0;
    catalog_ready = 0;
    catalog_tail = tail;
    catalog_page = page;
    wanted = CATALOG;
    message("正在获取兼容应用", 0);
}

static void previous_page(void)
{
    if (network_busy() || !catalog_ready)
        return;
    if (list_offset > 0) {
        list_offset -= visible();
        if (list_offset < 0)
            list_offset = 0;
    } else if (catalog_page > 0)
        catalog_fetch(catalog_page - 1, 1);
}

static void next_catalog_page(void)
{
    if (network_busy() || !catalog_ready)
        return;
    if (list_offset + visible() < entry_count)
        list_offset += visible();
    else if (catalog_next >= 0)
        catalog_fetch(catalog_next, 0);
}

static void page_indicator(int y, unsigned px)
{
    char text[64];
    if (!catalog_ready)
        copystr(text, "正在加载页数…");
    else {
        unsigned n = visible(), per = (PAGE + n - 1) / n;
        unsigned total = (catalog_total / PAGE) * per + ((catalog_total % PAGE) + n - 1) / n;
        unsigned current =
            catalog_total ? (unsigned)catalog_page * per + (unsigned)list_offset / n + 1 : 0;
        aster_snprintf(text, sizeof(text), "第 %u / %u 页", current, total);
        static unsigned last_page = UINT32_MAX, last_total = UINT32_MAX;
        if (current != last_page || total != last_total) {
            aster_logf(ASTER_LOG_INFO, "STORE page current=%u total=%u", current, total);
            last_page = current;
            last_total = total;
        }
    }
    int width = aster_gfx_text_w(px, text, strlen(text));
    if (width < 0)
        width = 100;
    label(((int)ge.w - width) / 2, y, px, muted, text);
}

static void icon_tick(void)
{
    if (request || wanted || cache_busy() || (view != LIST && view != DETAIL))
        return;
    int first = view == DETAIL ? selected : list_offset,
        last = view == DETAIL ? selected + 1 : list_offset + visible();
    if (last > entry_count)
        last = entry_count;
    for (int i = 0; i < entry_count; i++)
        if ((i < first || i >= last) && entries[i].icon_handle) {
            aster_gfx_bmp_free(entries[i].icon_handle);
            entries[i].icon_handle = 0;
            entries[i].icon_state = 1;
        }
    for (int i = first; i < last; i++)
        if (entries[i].icon_state == 1) {
            icon_at = i;
            wanted = ICON;
            return;
        }
}

static void app_icon(entry *e, int x, int y, unsigned size)
{
    if (e->icon_handle) {
        aster_ge_bmp(&ge, e->icon_handle, 48, 48, x, y, (uint16_t)(size * 256 / 48), 255);
        return;
    }
    unsigned hash = 0;
    for (const char *p = e->id; *p; p++)
        hash = hash * 33 + (unsigned char)*p;
    uint16_t color =
        ASTER_RGB565(40 + (hash & 63), 75 + ((hash >> 6) & 63), 130 + ((hash >> 12) & 63));
    aster_ge_rect_r(&ge, x, y, size, size, color, 7, 0);
    char initial[5] = {0};
    unsigned n = ((unsigned char)e->name[0] < 128)   ? 1
                 : ((unsigned char)e->name[0] < 224) ? 2
                 : ((unsigned char)e->name[0] < 240) ? 3
                                                     : 4;
    for (unsigned i = 0; i < n && e->name[i]; i++)
        initial[i] = e->name[i];
    label(x + 8, y + (size - 20) / 2, 20, white, initial);
}

/* Compact geometry is shared with hit testing; the larger layout stays intact. */
static const char keyboard[] = "1234567890qwertyuiopasdfghjklzxcvbnm.:/-_";

static void paragraph(int y, unsigned size, const char *p, int lines)
{
    for (int line = 0; *p && line < lines; line++) {
        char row[128];
        unsigned n = 0, chars = 0, max = (ge.w - 36) / size;
        while (*p && *p != '\n' && chars < max && n < sizeof(row) - 5) {
            unsigned bytes = ((unsigned char)*p < 128)   ? 1
                             : ((unsigned char)*p < 224) ? 2
                             : ((unsigned char)*p < 240) ? 3
                                                         : 4;
            for (unsigned k = 0; k < bytes && *p; k++)
                row[n++] = *p++;
            chars++;
        }
        if (*p == '\n')
            p++;
        row[n] = 0;
        label(18, y, size, ink, row);
        y += size + 4;
    }
}

static void fit_label(int x, int y, unsigned size, uint16_t color, const char *text, unsigned width)
{
    char out[96];
    unsigned n = 0, used = 0;
    const char *p = text;
    while (*p && n < sizeof(out) - 5) {
        unsigned bytes = (unsigned char)*p < 128   ? 1
                         : (unsigned char)*p < 224 ? 2
                         : (unsigned char)*p < 240 ? 3
                                                   : 4;
        unsigned advance = bytes == 1 ? size / 2 : size;
        if (used + advance + size > width)
            break;
        for (unsigned k = 0; k < bytes && *p; k++)
            out[n++] = *p++;
        used += advance;
    }
    if (*p) {
        memcpy(out + n, "…", 3);
        n += 3;
    }
    out[n] = 0;
    label(x, y, size, color, out);
}

static void permission_heading(const entry *e, int y, unsigned size)
{
    label(18, y, size, muted, "所需权限");
    const char *tested = e->verified ? "本机型已实测" : "暂无本机型实测记录";
    unsigned chars = e->verified ? 6 : 9;
    label(ge.w - 18 - chars * size, y, size, e->verified ? blue : muted, tested);
}

static int action_ready(const entry *e)
{
    return !network_busy() && !cache_busy() && !equals(e->id, "aster.store") &&
           (can_install(e) || e->installed);
}

static void row_action(entry *e)
{
    if (!action_ready(e))
        return;
    if (can_install(e))
        begin_install();
    else if (e->installed) {
        int r = aster_appmgr_start(e->id, strlen(e->id));
        if (r)
            message("打开失败", r);
    }
}

static void list_tap(int x, int y, int first, int step, int height)
{
    if (x < 12 || x >= (int)ge.w - 12 || y < first)
        return;
    int row = (y - first) / step, index = list_offset + row, inside = (y - first) % step;
    if (row >= visible() || index >= entry_count || inside >= height)
        return;
    selected = index;
    int top = portrait() ? 8 : compact() ? 4 : 12, button_h = portrait() ? 34 : compact() ? 36 : 40;
    if (x >= (int)ge.w - (portrait() ? 76 : 92) && x < (int)ge.w - 20 && inside >= top &&
        inside < top + button_h)
        row_action(&entries[index]);
    else
        view = DETAIL;
}

static void open_settings(void)
{
    stop_network();
    copystr(edit, server);
    copystr(custom_server, server);
    char saved[192];
    int n = aster_kv_get("store.custom.url", 16, saved, sizeof(saved) - 1);
    if (n > 0 && n < (int)sizeof(saved)) {
        saved[n] = 0;
        if (valid_server(saved))
            copystr(custom_server, saved);
    }
    source_choice = !equals(server, STORE_URL);
    edit_cursor = edit_scroll = 0;
    edit_upper = 0;
    cursor_hold = cursor_consumed = 0;
    view = SETTINGS;
}

static int input_width(unsigned start, unsigned end)
{
    int width = aster_gfx_text_w(12, edit + start, end - start);
    return width < 0 ? (int)(end - start) * 6 : width;
}

static void settings_metrics(int *source_y, int *field_y, int *field_h, int *keys_y, int *step,
                             int *actions_y, int *bottom)
{
    int small = ge.h < 300, tall = ge.h >= 400;
    *source_y = tall ? 54 : small ? 26 : 42;
    *field_y = tall ? 100 : small ? 54 : 78;
    *field_h = tall ? 40 : small ? 30 : 34;
    *keys_y = tall ? 152 : small ? 90 : 120;
    *step = tall ? 46 : small ? 19 : 24;
    *actions_y = tall ? 390 : small ? 188 : 246;
    *bottom = ge.h - (tall ? 48 : small ? 28 : 40);
}

static void source_select(int choice)
{
    if (choice == source_choice)
        return;
    if (source_choice)
        copystr(custom_server, edit);
    source_choice = choice;
    copystr(edit, choice ? custom_server : STORE_URL);
    edit_cursor = edit_scroll = 0;
}

static int cursor_arrow_at(int x, int y)
{
    if (view != SETTINGS)
        return 0;
    int sy, fy, fh, ky, step, ay, bottom;
    settings_metrics(&sy, &fy, &fh, &ky, &step, &ay, &bottom);
    int h = ge.h < 300 ? 22 : ge.h >= 400 ? 32 : 26, w = (ge.w - 32) / 5;
    if (y < ay || y >= ay + h || x < 12 || x >= (int)ge.w - 12)
        return 0;
    int action = (x - 12) / (w + 2);
    return action == 1 ? -1 : action == 2 ? 1 : 0;
}

static void move_cursor(int direction)
{
    unsigned old = edit_cursor, len = strlen(edit);
    if (direction < 0) {
        if (edit_cursor)
            edit_cursor--;
    } else if (edit_cursor < len)
        edit_cursor++;
    if (edit_cursor != old)
        dirty = 1;
}

static void cursor_repeat(void)
{
    if (!cursor_hold || view != SETTINGS) {
        cursor_hold = 0;
        return;
    }
    uint32_t now = aster_time_now_ms();
    unsigned interval = (uint32_t)(now - cursor_pressed_ms) >= 1000 ? 25 : 60;
    for (unsigned i = 0; i < 4 && (int32_t)(now - cursor_repeat_ms) >= 0; i++) {
        move_cursor(cursor_hold);
        cursor_repeat_ms += interval;
    }
}

static void input_insert(const char *value)
{
    if (!source_choice)
        source_choice = 1;
    size_t n = strlen(edit), added = strlen(value);
    if (n + added >= sizeof(edit))
        return;
    memmove(edit + edit_cursor + added, edit + edit_cursor, n - edit_cursor + 1);
    memcpy(edit + edit_cursor, value, added);
    edit_cursor += (unsigned)added;
}

static void draw_settings(void)
{
    int sy, fy, fh, ky, step, ay, bottom;
    settings_metrics(&sy, &fy, &fh, &ky, &step, &ay, &bottom);
    label(12, ge.h < 300 ? 3 : 10, ge.h < 300 ? 16 : 20, ink, "服务器设置");
    button(ge.w - 98, 2, 86, sy - 5, "商城更新", 1);
    int half = (ge.w - 30) / 2, sh = ge.h >= 400 ? 32 : ge.h < 300 ? 24 : 28;
    for (int i = 0; i < 2; i++) {
        int x = 12 + i * (half + 6);
        aster_ge_rect_r(&ge, x, sy, half, sh, i == source_choice ? blue : white, 5, 0);
        label(x + 10, sy + (sh - 14) / 2, 14, i == source_choice ? white : ink,
              i ? "自定义地址" : "默认下载源");
    }
    aster_ge_rect_r(&ge, 12, fy, ge.w - 24, fh, white, 5, 0);
    aster_ge_rect_r(&ge, 12, fy + fh - 2, ge.w - 24, 2, blue, 0, 0);
    unsigned len = strlen(edit);
    if (edit_cursor > len)
        edit_cursor = len;
    if (edit_scroll > edit_cursor)
        edit_scroll = edit_cursor;
    while (edit_scroll < edit_cursor && input_width(edit_scroll, edit_cursor) > (int)ge.w - 54)
        edit_scroll++;
    unsigned end = edit_scroll;
    while (end < len && input_width(edit_scroll, end + 1) <= (int)ge.w - 48)
        end++;
    char shown[192];
    memcpy(shown, edit + edit_scroll, end - edit_scroll);
    shown[end - edit_scroll] = 0;
    label(22, fy + (fh - 12) / 2, 12, ink, shown);
    if (source_choice)
        aster_ge_rect_r(&ge, 22 + input_width(edit_scroll, edit_cursor), fy + (fh - 16) / 2, 1, 16,
                        blue, 0, 0);
    int keyw = (ge.w - 24) / 10;
    for (unsigned i = 0; i < sizeof(keyboard) - 1; i++) {
        char t[2] = {keyboard[i], 0};
        if (edit_upper && t[0] >= 'a' && t[0] <= 'z')
            t[0] -= 'a' - 'A';
        int x = 12 + (i % 10) * keyw, y = ky + (i / 10) * step;
        aster_ge_rect_r(&ge, x, y, keyw - 2, step - 3, blue, 3, 0);
        label(x + (keyw - 8) / 2, y + (step - 15) / 2, 12, white, t);
    }
    const char *quick[] = {"http://", "https://", ".json"};
    for (int i = 0; i < 3; i++) {
        int x = 12 + (1 + 3 * i) * keyw, y = ky + 4 * step, w = 3 * keyw - 2;
        aster_ge_rect_r(&ge, x, y, w, step - 3, blue, 3, 0);
        int tw = aster_gfx_text_w(12, quick[i], strlen(quick[i]));
        if (tw < 0)
            tw = strlen(quick[i]) * 6;
        label(x + (w - tw) / 2, y + (step - 15) / 2, 12, white, quick[i]);
    }
    int ah = ge.h < 300 ? 22 : ge.h >= 400 ? 32 : 26, aw = (ge.w - 32) / 5;
    const char *actions[] = {edit_upper ? "abc" : "ABC", "<", ">", "删除", "清空"};
    for (int i = 0; i < 5; i++)
        button(12 + i * (aw + 2), ay, aw, ah, actions[i], 1);
    button(12, bottom, 70, ge.h < 300 ? 24 : 32, "返回", 1);
    button(90, bottom, ge.w - 102, ge.h < 300 ? 24 : 32, "保存并连接", valid_server(edit));
}

static void tap_settings(int x, int y)
{
    int sy, fy, fh, ky, step, ay, bottom;
    settings_metrics(&sy, &fy, &fh, &ky, &step, &ay, &bottom);
    int half = (ge.w - 30) / 2, sh = ge.h >= 400 ? 32 : ge.h < 300 ? 24 : 28;
    if (x >= (int)ge.w - 98 && x < (int)ge.w - 12 && y >= 2 && y < sy - 3) {
        check_store_update();
        return;
    }
    if (y >= sy && y < sy + sh && x >= 12 && x < (int)ge.w - 12) {
        source_select(x >= 18 + half);
        return;
    }
    if (y >= fy && y < fy + fh && x >= 12 && x < (int)ge.w - 12) {
        source_choice = 1;
        unsigned len = strlen(edit), at = edit_scroll;
        while (at < len && input_width(edit_scroll, at + 1) < x - 22)
            at++;
        edit_cursor = at;
        return;
    }
    int keyw = (ge.w - 24) / 10;
    if (y >= ky && y < ky + 5 * step && x >= 12 && x < 12 + 10 * keyw) {
        unsigned row = (y - ky) / step, col = (x - 12) / keyw, i = row * 10 + col;
        if (row == 4 && col >= 1) {
            const char *quick[] = {"http://", "https://", ".json"};
            input_insert(quick[(col - 1) / 3]);
            return;
        }
        if (i < sizeof(keyboard) - 1) {
            char t[2] = {keyboard[i], 0};
            if (edit_upper && t[0] >= 'a' && t[0] <= 'z')
                t[0] -= 'a' - 'A';
            input_insert(t);
        }
        return;
    }
    int ah = ge.h < 300 ? 22 : ge.h >= 400 ? 32 : 26, aw = (ge.w - 32) / 5;
    if (y >= ay && y < ay + ah && x >= 12 && x < (int)ge.w - 12) {
        int action = (x - 12) / (aw + 2);
        unsigned len = strlen(edit);
        if (action == 0)
            edit_upper = !edit_upper;
        else if (action == 1) {
            if (edit_cursor)
                edit_cursor--;
        } else if (action == 2) {
            if (edit_cursor < len)
                edit_cursor++;
        } else if (action == 3) {
            source_choice = 1;
            if (edit_cursor) {
                memmove(edit + edit_cursor - 1, edit + edit_cursor, len - edit_cursor + 1);
                edit_cursor--;
            }
        } else if (action == 4) {
            source_choice = 1;
            edit[0] = 0;
            edit_cursor = edit_scroll = 0;
        }
        return;
    }
    if (y >= bottom && y < bottom + (ge.h < 300 ? 24 : 32)) {
        if (x < 86) {
            view = LIST;
            if (!catalog_ready)
                refresh();
            return;
        }
        if (!valid_server(edit))
            return;
        size_t n = strlen(edit);
        while (n > 8 && edit[n - 1] == '/')
            edit[--n] = 0;
        if (source_choice)
            copystr(custom_server, edit);
        int r = 0;
        if (valid_server(custom_server))
            r = aster_kv_set("store.custom.url", 16, custom_server, strlen(custom_server) + 1);
        if (!r)
            r = aster_kv_set("store.url", 9, edit, n + 1);
        if (r) {
            fail("服务器设置保存失败", r);
            return;
        }
        copystr(server, edit);
        refresh();
    }
}

static void download_progress_text(char output[192], uint32_t progress)
{
    char received[32], total[32];
    store_format_bytes(total_received, received);
    store_format_bytes(download_bytes(), total);
    aster_snprintf(output, 192, "%u%% · %s / %s", progress, received, total);
}

static void download_speed_text(char output[192])
{
    char rate[32];
    if (cached_input || after_cleanup) {
        store_format_bytes(file_received, rate);
        if (after_cleanup)
            copystr(output, "正在清理暂存文件");
        else
            aster_snprintf(output, 192, "本地校验 %s", rate);
        return;
    }
    store_format_bytes(download_rate.bytes_per_second, rate);
    if (download_rate.bytes_per_second < 1024)
        aster_snprintf(output, 192, "速度 %u.%u KB/s", download_rate.bytes_per_second / 1024,
                       (unsigned)((uint64_t)(download_rate.bytes_per_second % 1024) * 10 / 1024));
    else
        aster_snprintf(output, 192, "速度 %s/s", rate);
}

static void draw_portrait(void)
{
    char s[192], size[32];
    int bottom = ge.h - 44;
    label(12, 10, 20, ink, "Aster 商城");
    aster_snprintf(s, sizeof(s), "%s · %s", device.board, target);
    fit_label(12, 36, 10, muted, s, ge.w - 24);
    if (empty_catalog())
        draw_empty_catalog();
    else if (view == LIST) {
        fit_label(12, 56, 11, muted, status_line, ge.w - 24);
        for (int row = 0; row < visible() && list_offset + row < entry_count; row++) {
            entry *e = &entries[list_offset + row];
            int y = 74 + row * 56;
            aster_ge_rect_r(&ge, 12, y, ge.w - 24, 50, white, 7, 0);
            app_icon(e, 18, y + 7, 36);
            fit_label(62, y + 7, 14, ink, e->name, ge.w - 146);
            aster_snprintf(s, sizeof(s), "v%s · %s", e->version, install_status(e));
            fit_label(62, y + 29, 10, muted, s, ge.w - 146);
            button(ge.w - 76, y + 8, 56, 34, list_action(e), action_ready(e));
        }
        int w = (ge.w - 28) / 4;
        page_indicator(bottom - 22, 12);
        button(8, bottom, w, 36, "设置", 1);
        button(12 + w, bottom, w, 36, "刷新", !network_busy());
        button(16 + 2 * w, bottom, w, 36, "上页",
               catalog_ready && !network_busy() && (list_offset > 0 || catalog_page > 0));
        button(20 + 3 * w, bottom, w, 36, "下页",
               catalog_ready && !network_busy() &&
                   (list_offset + visible() < entry_count || catalog_next >= 0));
    } else if (view == DETAIL) {
        entry *e = &entries[selected];
        app_icon(e, 12, 66, 40);
        fit_label(60, 68, 18, ink, e->name, ge.w - 72);
        store_format_bytes(e->bytes, size);
        aster_snprintf(s, sizeof(s), "v%s · %s", e->version, size);
        fit_label(60, 94, 11, muted, s, ge.w - 72);
        paragraph(122, 13, e->description, 3);
        permission_heading(e, 181, 11);
        paragraph(201, 11, e->permissions[0] ? e->permissions : "无额外权限", 2);
        if (e->installed) {
            aster_snprintf(s, sizeof(s), "本机 %s · %s", e->installed_version, install_status(e));
            fit_label(12, bottom - 24, 11, muted, s, ge.w - 24);
        }
        button(12, bottom, 64, 36, "返回", 1);
        button(88, bottom, 64, 36, "打开", is_installed(e));
        button(164, bottom, ge.w - 176, 36, install_action(e),
               can_install(e) && !cache_busy() && !network_busy());
    } else if (view == DOWNLOAD) {
        fit_label(18, 80, 18, ink, download_name(), ge.w - 36);
        label(18, 118, 14, ink, "下载并校验中");
        unsigned progress =
            download_bytes() ? (uint64_t)total_received * 100 / download_bytes() : 0;
        aster_ge_rect_r(&ge, 18, 154, ge.w - 36, 12, white, 6, 0);
        aster_ge_rect_r(&ge, 18, 154, (ge.w - 36) * progress / 100, 12, blue, 6, 0);
        download_progress_text(s, progress);
        fit_label(18, 179, 12, ink, s, ge.w - 36);
        download_speed_text(s);
        label(18, 207, 12, ink, s);
        aster_snprintf(s, sizeof(s), "已校验 %u / %u 个文件", completed_files, total_files);
        label(18, 231, 12, muted, s);
        button(18, bottom, ge.w - 36, 36, "取消下载", 1);
    } else {
        label(18, 80, 18, ink, "操作结果");
        paragraph(122, 14, status_line, 5);
        button(18, bottom, ge.w - 36, 36, "返回商城", 1);
    }
}

static void tap_portrait(int x, int y)
{
    int bottom = ge.h - 44;
    if (view == LIST) {
        if (y >= bottom && y < bottom + 36) {
            int col = (x - 8) / (((int)ge.w - 28) / 4 + 4);
            if (col == 0) {
                open_settings();
            } else if (!network_busy() && col == 1)
                refresh();
            else if (col == 2)
                previous_page();
            else if (col == 3)
                next_catalog_page();
        } else
            list_tap(x, y, 74, 56, 50);
    } else if (view == DETAIL && y >= bottom && y < bottom + 36) {
        if (x < 82)
            view = LIST;
        else if (x < 158) {
            if (is_installed(&entries[selected])) {
                int r = aster_appmgr_start(entries[selected].id, strlen(entries[selected].id));
                if (r)
                    message("打开失败", r);
            }
        } else
            begin_install();
    } else if (view == DOWNLOAD && y >= bottom && y < bottom + 36)
        fail("下载已取消", 0);
    else if (view == RESULT && y >= bottom && y < bottom + 36) {
        view = LIST;
        if (!network_busy())
            refresh();
    }
}

static void draw_compact(void)
{
    char s[192], size[32];
    int bottom = ge.h - 44;
    label(12, 8, 20, ink, "Aster 商城");
    aster_snprintf(s, sizeof(s), "%s · %s", device.board, target);
    label(12, 34, 10, muted, s);
    if (empty_catalog())
        draw_empty_catalog();
    else if (view == LIST) {
        label(12, 56, 11, muted, status_line);
        for (int row = 0; row < visible() && list_offset + row < entry_count; row++) {
            entry *e = &entries[list_offset + row];
            int y = 74 + row * 50;
            aster_ge_rect_r(&ge, 12, y, ge.w - 24, 44, white, 6, 0);
            app_icon(e, 18, y + 4, 36);
            fit_label(64, y + 3, 16, ink, e->name, ge.w - 164);
            aster_snprintf(s, sizeof(s), "v%s · %s", e->version, install_status(e));
            fit_label(64, y + 25, 10, muted, s, ge.w - 164);
            button(ge.w - 92, y + 4, 72, 36, list_action(e), action_ready(e));
        }
        int w = (ge.w - 28) / 4;
        button(8, bottom, w, 36, "设置", 1);
        button(12 + w, bottom, w, 36, "刷新", !network_busy());
        page_indicator(bottom - 22, 12);
        button(16 + 2 * w, bottom, w, 36, "上页",
               catalog_ready && !network_busy() && (list_offset > 0 || catalog_page > 0));
        button(20 + 3 * w, bottom, w, 36, "下页",
               catalog_ready && !network_busy() &&
                   (list_offset + visible() < entry_count || catalog_next >= 0));
    } else if (view == DETAIL) {
        entry *e = &entries[selected];
        app_icon(e, 18, 60, 40);
        label(70, 60, 18, ink, e->name);
        store_format_bytes(e->bytes, size);
        if (e->installed)
            aster_snprintf(s, sizeof(s), "本机 %s → 商城 %s", e->installed_version, e->version);
        else
            aster_snprintf(s, sizeof(s), "v%s · %s · %u 个文件", e->version, size, e->count);
        label(70, 84, 11, muted, s);
        paragraph(105, 12, e->description, 2);
        permission_heading(e, 140, 10);
        paragraph(154, 11, e->permissions[0] ? e->permissions : "无额外权限", 2);
        button(12, bottom, 62, 36, "返回", 1);
        button(80, bottom, 62, 36, "打开", is_installed(e));
        button(148, bottom, ge.w - 160, 36, install_action(e),
               can_install(e) && !cache_busy() && !network_busy());
    } else if (view == DOWNLOAD) {
        label(18, 62, 18, ink, download_name());
        label(18, 90, 12, ink, "下载并校验中");
        unsigned progress =
            download_bytes() ? (uint64_t)total_received * 100 / download_bytes() : 0;
        aster_ge_rect_r(&ge, 18, 116, ge.w - 36, 10, white, 5, 0);
        aster_ge_rect_r(&ge, 18, 116, (ge.w - 36) * progress / 100, 10, blue, 5, 0);
        download_progress_text(s, progress);
        label(18, 137, 12, ink, s);
        download_speed_text(s);
        label(18, 157, 11, ink, s);
        aster_snprintf(s, sizeof(s), "已校验 %u / %u 个文件", completed_files, total_files);
        label(18, 176, 11, muted, s);
        button(18, bottom, ge.w - 36, 36, "取消下载", 1);
    } else {
        label(18, 78, 18, ink, "操作结果");
        paragraph(112, 12, status_line, 3);
        button(18, bottom, ge.w - 36, 36, "返回商城", 1);
    }
}

static void tap_compact(int x, int y)
{
    int bottom = ge.h - 44;
    if (view == LIST) {
        if (y >= bottom && y < bottom + 36) {
            int col = (x - 8) / (((int)ge.w - 28) / 4 + 4);
            if (col == 0) {
                open_settings();
            } else if (!network_busy() && col == 1)
                refresh();
            else if (col == 2)
                previous_page();
            else if (col == 3)
                next_catalog_page();
        } else
            list_tap(x, y, 74, 50, 44);
    } else if (view == DETAIL && y >= bottom && y < bottom + 36) {
        if (x < 77)
            view = LIST;
        else if (x < 145) {
            if (is_installed(&entries[selected])) {
                int r = aster_appmgr_start(entries[selected].id, strlen(entries[selected].id));
                if (r)
                    message("打开失败", r);
            }
        } else
            begin_install();
    } else if (view == DOWNLOAD && y >= bottom && y < bottom + 36)
        fail("下载已取消", 0);
    else if (view == RESULT && y >= bottom && y < bottom + 36) {
        view = LIST;
        if (!network_busy())
            refresh();
    }
}

static void draw(void)
{
    aster_ge_clear(&ge, bg);
    if (view == STORE_UPDATE) {
        char line[96];
        int top = ge.h / 4, gap = ge.h >= 400 ? 48 : 34;
        label(14, 12, 20, ink, "商城更新");
        aster_snprintf(line, sizeof(line), "当前版本  %s", local_version[0] ? local_version : "—");
        label(14, top, 18, ink, line);
        aster_snprintf(line, sizeof(line), "线上版本  %s", remote_version[0] ? remote_version : "—");
        label(14, top + gap, 18, ink, line);
        fit_label(14, top + gap * 2, 14, muted, status_line, ge.w - 28);
        button(12, ge.h - 48, 74, 38, "返回", 1);
        button(96, ge.h - 48, ge.w - 108, 38, update_available ? "立即更新" : "重新检查",
               !wanted && !network_busy() && !cache_busy());
        goto present;
    }
    if (view == SETTINGS) {
        draw_settings();
        goto present;
    }
    if (portrait()) {
        draw_portrait();
        goto present;
    }
    if (compact()) {
        draw_compact();
        goto present;
    }
    label(18, 16, 24, ink, "Aster 商城");
    char s[192], size[32];
    aster_snprintf(s, sizeof(s), "%s · %s", device.board, target);
    label(18, 49, 12, muted, s);
    int bottom = (int)ge.h - 56;
    if (empty_catalog())
        draw_empty_catalog();
    else if (view == LIST) {
        label(18, 79, 12, muted, status_line);
        int n = visible();
        for (int row = 0; row < n && list_offset + row < entry_count; row++) {
            entry *e = &entries[list_offset + row];
            int y = 104 + row * 72;
            aster_ge_rect_r(&ge, 12, y, ge.w - 24, 64, white, 10, 0);
            app_icon(e, 20, y + 8, 48);
            fit_label(80, y + 8, 18, ink, e->name, ge.w - 184);
            store_format_bytes(e->bytes, size);
            aster_snprintf(s, sizeof(s), "v%s · %s · %s", e->version, size, install_status(e));
            fit_label(80, y + 36, 12, muted, s, ge.w - 184);
            button(ge.w - 92, y + 12, 72, 40, list_action(e), action_ready(e));
        }
        button(12, bottom, 66, 40, "设置", 1);
        button(84, bottom, 66, 40, "刷新", !network_busy());
        page_indicator(bottom - 24, 12);
        button(156, bottom, 66, 40, "上页",
               catalog_ready && !network_busy() && (list_offset > 0 || catalog_page > 0));
        button(228, bottom, (int)ge.w - 240, 40, "下页",
               catalog_ready && !network_busy() &&
                   (list_offset + n < entry_count || catalog_next >= 0));
    } else if (view == DETAIL) {
        entry *e = &entries[selected];
        app_icon(e, 18, 86, ge.h >= 400 ? 56 : 36);
        label(ge.h >= 400 ? 90 : 64, 92, 22, ink, e->name);
        store_format_bytes(e->bytes, size);
        aster_snprintf(s, sizeof(s), "版本 %s · 下载 %s · %u 个文件", e->version, size, e->count);
        label(18, ge.h >= 400 ? 150 : 128, 12, muted, s);
        /* Bounded lines; UTF-8 glyph boundaries are preserved. */
        const char *p = e->description;
        int y = ge.h >= 400 ? 182 : 164;
        for (int line = 0; *p && line < (ge.h >= 400 ? 3 : 1); line++) {
            char row[96];
            unsigned n = 0, chars = 0, max = (ge.w - 36) / 16;
            while (*p && *p != '\n' && chars < max && n < sizeof(row) - 5) {
                unsigned bytes = ((unsigned char)*p < 128)   ? 1
                                 : ((unsigned char)*p < 224) ? 2
                                 : ((unsigned char)*p < 240) ? 3
                                                             : 4;
                for (unsigned k = 0; k < bytes && *p; k++)
                    row[n++] = *p++;
                chars++;
            }
            if (*p == '\n')
                p++;
            row[n] = 0;
            label(18, y, 16, ink, row);
            y += 25;
        }
        permission_heading(e, y + 12, 14);
        label(18, y + 38, 12, ink, e->permissions[0] ? e->permissions : "无额外权限");
        if (ge.h >= 400) {
            if (e->installed)
                aster_snprintf(s, sizeof(s), "本机版本 %s · %s", e->installed_version,
                               install_status(e));
            else
                copystr(s, "程序及资源校验完成后安装");
            label(18, bottom - 34, 12, muted, cache_blocked ? "清理失败，请刷新重试"
                                          : cache_busy() ? "正在清理上次下载…" : s);
        }
        button(18, bottom, 70, 40, "返回", 1);
        button(96, bottom, 70, 40, "打开", is_installed(e));
        button(174, bottom, (int)ge.w - 192, 40, install_action(e),
               can_install(e) && !cache_busy() && !network_busy());
    } else if (view == DOWNLOAD) {
        label(18, ge.h >= 400 ? 100 : 92, 22, ink, download_name());
        label(18, ge.h >= 400 ? 145 : 128, 16, ink, "下载并校验中");
        uint32_t total = download_bytes();
        unsigned progress = total ? (uint64_t)total_received * 100 / total : 0;
        int bar_y = ge.h >= 400 ? 195 : 167;
        aster_ge_rect_r(&ge, 18, bar_y, ge.w - 36, 12, white, 6, 0);
        aster_ge_rect_r(&ge, 18, bar_y, (ge.w - 36) * progress / 100, 12, blue, 6, 0);
        download_progress_text(s, progress);
        label(18, ge.h >= 400 ? 230 : 194, 16, ink, s);
        download_speed_text(s);
        label(18, ge.h >= 400 ? 265 : 218, 14, ink, s);
        aster_snprintf(s, sizeof(s), "已校验 %u / %u 个文件", completed_files, total_files);
        label(18, ge.h >= 400 ? 294 : 242, 14, muted, s);
        if (ge.h >= 400)
            label(18, bottom - 34, 12, muted, "安装前不会更改现有版本");
        button(18, bottom, ge.w - 36, 40, "取消下载", 1);
    } else {
        label(18, 112, 20, ink, "操作结果");
        label(18, 162, 14, muted, status_line);
        button(18, bottom, ge.w - 36, 40, "返回商城", 1);
    }
present:;
    int r = aster_ge_present(&ge);
    if (r < 0)
        aster_logf(ASTER_LOG_ERROR, "STORE draw error=%d", r);
    dirty = 0;
    last_draw = aster_time_now_ms();
}

static void tap(int x, int y)
{
    if (x < 0 || y < 0 || (unsigned)x >= ge.w || (unsigned)y >= ge.h)
        return;
    if (active == ICON)
        stop_network();
    if (wanted == ICON)
        wanted = NONE;
    if (view == STORE_UPDATE) {
        if (y >= (int)ge.h - 48 && y < (int)ge.h - 10) {
            if (x >= 12 && x < 86) {
                stop_network();
                view = SETTINGS;
            } else if (x >= 96 && x < (int)ge.w - 12 && !wanted && !network_busy() && !cache_busy()) {
                if (update_available)
                    begin_install();
                else
                    check_store_update();
            }
        }
        dirty = 1;
        return;
    }
    if (view == SETTINGS) {
        tap_settings(x, y);
        dirty = 1;
        return;
    }
    if (empty_catalog()) {
        for (int i = 0; i < 2; i++) {
            empty_action b = empty_button(i);
            if (x < b.x || x >= b.x + b.w || y < b.y || y >= b.y + b.h)
                continue;
            if (!i)
                open_settings();
            else if (!network_busy())
                refresh();
            dirty = 1;
            break;
        }
        return;
    }
    if (portrait()) {
        tap_portrait(x, y);
        dirty = 1;
        return;
    }
    if (compact()) {
        tap_compact(x, y);
        dirty = 1;
        return;
    }
    int bottom = (int)ge.h - 56;
    if (view == LIST) {
        if (y >= bottom) {
            if (x < 78) {
                open_settings();
            } else if (x < 150 && !network_busy())
                refresh();
            else if (x < 222)
                previous_page();
            else
                next_catalog_page();
        } else
            list_tap(x, y, 104, 72, 64);
    } else if (view == DETAIL && y >= bottom) {
        if (x < 88)
            view = LIST;
        else if (x < 166) {
            if (is_installed(&entries[selected])) {
                int r = aster_appmgr_start(entries[selected].id, strlen(entries[selected].id));
                if (r)
                    message("打开失败", r);
            }
        } else
            begin_install();
    } else if (view == DOWNLOAD && y >= bottom)
        fail("下载已取消", 0);
    else if (view == RESULT && y >= bottom) {
        view = LIST;
        if (!network_busy())
            refresh();
    }
    dirty = 1;
}

ASTER_APP_EXPORT int aster_app_init(void)
{
    device.size = sizeof(device);
    device.version = 1;
    int r = aster_system_get_info(&device, sizeof(device));
    if (r)
        return r;
    if ((device.abi_version >> 16) != ASTER_ABI_MAJOR)
        return ASTER_EABI;
    copystr(target, equals(device.platform, "simulator")   ? "wasm"
                    : device.cpu_arch == ASTER_ARCH_RISCV  ? "riscv"
                    : device.cpu_arch == ASTER_ARCH_XTENSA ? "xtensa"
                    : device.cpu_arch == ASTER_ARCH_X86    ? "x86_64"
                                                           : "unknown");
    if (equals(target, "unknown") || !device.board[0])
        return ASTER_ENOTSUP;
    aster_display_info_t display = {.size = sizeof(display), .version = 1};
    r = aster_display_get_info(0, &display, sizeof(display));
    if (r)
        return r;
    unsigned width = display.app_width, height = display.app_height;
    aster_surface_desc_t desc = {.size = sizeof(desc),
                                 .version = 1,
                                 .width = width,
                                 .height = height,
                                 .format = ASTER_PIXEL_RGB565};
    r = aster_surface_create(&desc, sizeof(desc), &surface);
    if (r)
        return r;
    aster_surface_buffer_t b = {.size = sizeof(b), .version = 1};
    r = aster_surface_acquire(surface, &b, sizeof(b));
    if (r)
        return r;
    if ((b.width < 240 || b.height < 320) && (b.width < 320 || b.height < 240))
        return ASTER_ENOTSUP;
    aster_ge_init(&ge, surface, b.width, b.height, commands, 128, arena, sizeof(arena));
    ink = ASTER_RGB565(25, 38, 58);
    bg = ASTER_RGB565(242, 245, 250);
    muted = ASTER_RGB565(111, 126, 145);
    blue = ASTER_RGB565(36, 102, 220);
    white = ASTER_RGB565(255, 255, 255);
    char saved[192];
    r = aster_kv_get("store.url", 9, saved, sizeof(saved) - 1);
    if (r > 0 && r < (int)sizeof(saved)) {
        /* Earlier settings stored the official URL with or without its NUL.
         * Match the entire value, never a custom host, path or suffix. */
        static const char old_source[] =
            "https://aster-releases.obs.cn-south-1.myhuaweicloud.com/aster-source.json";
        saved[r] = 0;
        if (((size_t)r == sizeof(old_source) - 1 || (size_t)r == sizeof(old_source)) &&
            !memcmp(saved, old_source, sizeof(old_source)))
            copystr(server, STORE_UPDATE_URL);
        else if (valid_server(saved))
            copystr(server, saved);
    }
    aster_logf(ASTER_LOG_INFO, "STORE source=%s", server);
    make_query();
    refresh();
    int32_t installed;
    r = aster_kv_get("store.install.result", 20, &installed, sizeof(installed));
    cache_restore(r == sizeof(installed) && installed == ASTER_OK);
    if (r == sizeof(installed)) {
        view = RESULT;
        message(installed == 0              ? "应用与资源已安装"
                : installed == ASTER_EAGAIN ? "上次安装未完成，请重试"
                                            : "安装失败，原版本仍保留",
                installed);
        wanted = NONE;
        aster_kv_delete("store.install.result", 20);
        char version[24];
        int n = aster_kv_get("store.self.version", 18, version, sizeof(version));
        if (n > 0 && n <= (int)sizeof(version) && !version[n - 1]) {
            if (!installed)
                aster_snprintf(status_line, sizeof(status_line), "商城已更新至 %s", version);
            else if (installed == ASTER_EPERM)
                message("更新被拒，请核对固件和版本", installed);
        }
    }
    aster_kv_delete("store.self.version", 18);
    aster_app_set_framerate(60);
    aster_logf(ASTER_LOG_INFO, "STORE ready board=%s target=%s abi=%u", device.board, target,
               device.abi_version);
    return 0;
}

ASTER_APP_EXPORT void aster_app_event(const aster_event_t *event)
{
    if (event->type == ASTER_EVENT_TOUCH && event->u.touch.slot == 0) {
        int x = event->u.touch.x, y = event->u.touch.y;
        if (event->u.touch.action == ASTER_TOUCH_DOWN) {
            cursor_hold = cursor_arrow_at(x, y);
            cursor_consumed = cursor_hold != 0;
            if (cursor_hold) {
                source_choice = 1;
                move_cursor(cursor_hold);
                cursor_pressed_ms = aster_time_now_ms();
                cursor_repeat_ms = cursor_pressed_ms + 350;
            }
        } else if (event->u.touch.action == ASTER_TOUCH_MOVE) {
            if (cursor_hold && cursor_arrow_at(x, y) != cursor_hold)
                cursor_hold = 0;
        } else if (event->u.touch.action == ASTER_TOUCH_UP) {
            cursor_hold = 0;
            if (cursor_consumed) {
                cursor_consumed = 0;
                return;
            }
            tap(x, y);
        }
    }
    if (event->type != ASTER_EVENT_FRAME)
        return;
    cursor_repeat();
    network_tick();
    if (view == DOWNLOAD &&
        store_rate_sample(&download_rate, aster_time_now_ms(), total_received - reused_bytes))
        dirty = 1;
    icon_tick();
    if (!request && !output && !cache_blocked && cache_busy())
        cache_maintenance();
    if (!cache_busy() && !request && !output && after_cleanup) {
        int action = after_cleanup;
        after_cleanup = NO_ACTION;
        if (action == RETRY_INSTALL) {
            view = self_install ? STORE_UPDATE : DETAIL;
            begin_install();
        } else {
            submit_install();
        }
    }
    if (dirty && aster_time_now_ms() - last_draw >= 100)
        draw();
}

ASTER_APP_EXPORT void aster_app_pause(void)
{
    cursor_hold = cursor_consumed = 0;
}

ASTER_APP_EXPORT void aster_app_resume(void)
{
    cursor_hold = cursor_consumed = 0;
}

ASTER_APP_EXPORT void aster_app_stop(void)
{
    trim_close();
    if (cached_input)
        aster_fs_close(cached_input);
    cached_input = 0;
    if (request > 0)
        aster_http_cancel(request);
    release_icons();
    if (output)
        aster_fs_close(output);
    if (surface)
        aster_surface_destroy(surface);
    output = surface = 0;
}
