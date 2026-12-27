/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A successful install's private staging tree becomes the next source.
 * Never copy assets just to populate the cache. Only these two fixed paths
 * are owned by this scheme. A malformed or lost KV entry cannot invent a
 * cleanup path or leave an unbounded collection of abandoned downloads. */
#define CACHE_BYTES (32u * 1024u * 1024u)
#define CACHE_FILES 128u
static const char *const roots[] = {"/data/s-assets-0", "/data/s-assets-1"};
typedef struct {
    uint8_t slot, state;
    char scope[65], id[64], version[24];
    uint8_t seen[128];
} cache_record;
static cache_record retained, pending;

static struct {
    char path[160];
    aster_handle_t dir;
    uint32_t bytes;
    unsigned level, count, skip;
    uint16_t kept[17];
    uint8_t parent[16];
} trim;
static unsigned sweep;
static int cache_blocked;

static void begin_cache_record(void)
{
    memset(&pending, 0, sizeof(pending));
    pending.slot = equals(stage, roots[1]);
    pending.state = 'P';
    copystr(pending.id, entries[selected].id);
    copystr(pending.version, entries[selected].version);
    /* A static deployment can change release directories on each update.
     * Bind its stable pointer URL and the resolved origin (including port). */
    store_sha256 id;
    sha_init(&id);
    sha_update(&id, server, strlen(server) + 1);
    if (static_base[0]) {
        const char *host = static_base + (static_base[4] == 's' ? 8 : 7);
        const char *path = strchr(host, '/');
        sha_update(&id, static_base, path ? (size_t)(path - static_base) : strlen(static_base));
    }
    sha_update(&id, "", 1);
    sha_update(&id, device.board, strlen(device.board) + 1);
    sha_update(&id, target, strlen(target) + 1);
    sha_update(&id, entries[selected].id, strlen(entries[selected].id) + 1);
    sha_hex(&id, pending.scope);
}

static int matching_install(void)
{
    if (retained.id[63] || retained.version[23])
        return 0;
    int n = aster_appmgr_count();
    if (n > 64)
        return 0;
    for (int i = 0; i < n; ++i) {
        aster_app_info_t app = {.size = sizeof(app), .version = 2};
        if (aster_appmgr_list(i, &app, sizeof(app)))
            return 0;
        if (equals(retained.id, app.id))
            return equals(retained.version, app.app_version);
    }
    return 0;
}

static int cache_busy(void)
{
    return cleanup[0] || sweep || trim.path[0] || cache_blocked;
}

static void trim_close(void)
{
    if (trim.dir)
        aster_fs_closedir(trim.dir);
    trim.dir = 0;
}

static void evict_cache(void)
{
    if (retained.state) {
        sweep |= 1u << retained.slot;
        retained.state = 0;
        aster_kv_delete("store.reuse", 11);
    }
}

static void cache_restore(int installed)
{
    int n = aster_kv_get("store.stage", 11, cleanup, sizeof(cleanup));
    if (n <= 0 || n > (int)sizeof(cleanup) || cleanup[n - 1] || strlen(cleanup) + 1 != (unsigned)n)
        cleanup[0] = 0;
    n = aster_kv_get("store.reuse", 11, &retained, sizeof(retained));
    sweep = 3;
    if (n == sizeof(retained) && retained.slot <= 1 && !retained.scope[64] && hex64(retained.scope)) {
        const char *root = roots[retained.slot];
        if (retained.state == 'R' && !equals(cleanup, root)) {
            sweep &= ~(1u << retained.slot);
        } else if (retained.state == 'P' && installed && equals(cleanup, root) && matching_install()) {
            /* Only a matching success receipt can promote a pending tree.
             * An interruption during pruning simply discards that tree. */
            char package[64];
            int length = stage_path(package, sizeof(package), root, "/", "package.ast");
            if (length > 0 && !aster_fs_unlink(package, length) &&
                stage_path(trim.path, sizeof(trim.path), root, "/", "assets") > 0) {
                sweep &= ~(1u << retained.slot);
            }
        }
    }
    if (sweep == 3)
        memset(&retained, 0, sizeof(retained));
    /* Older staging markers were "/data/s" plus exactly ten hex digits.
     * Fixed roots are recovered by sweep, never by following a KV path. */
    if (strlen(cleanup) != 17 || strncmp(cleanup, "/data/s", 7))
        cleanup[0] = 0;
    for (unsigned i = 7; cleanup[0] && i < 17; ++i)
        if (!strchr("0123456789abcdef", cleanup[i]))
            cleanup[0] = 0;
    if (!cleanup[0])
        aster_kv_delete("store.stage", 11);
}

/* At most one open directory, even for a deeply nested bundle. On return
 * from a child, skip only the retained siblings. Skipping is budgeted too. */
static int trim_step(void)
{
    if (!trim.dir) {
        int r = aster_fs_opendir(trim.path, strlen(trim.path), &trim.dir);
        if (r)
            return r;
        trim.skip = trim.kept[trim.level];
    }
    char name[128] = {0};
    uint32_t dir = 0;
    int r = aster_fs_dir_next(trim.dir, name, sizeof(name), &dir);
    if (r < 0)
        return r;
    if (trim.skip) {
        trim.skip--;
        return r ? 1 : ASTER_EIO;
    }
    if (!r || dir) {
        int close = aster_fs_closedir(trim.dir);
        trim.dir = 0;
        if (close)
            return close;
    }
    if (!r) {
        if (!trim.level)
            return 0;
        if (trim.kept[trim.level])
            trim.kept[trim.level - 1]++;
        else if ((r = aster_fs_unlink(trim.path, strlen(trim.path))))
            return r;
        trim.path[trim.parent[--trim.level]] = 0;
        return 1;
    }
    if ((unsigned)r >= sizeof(name) || name[r] || strlen(name) != (unsigned)r ||
        !relpath(name) || strchr(name, '/'))
        return ASTER_EINVAL;
    size_t end = strlen(trim.path);
    if (end + strlen(name) + 2 > sizeof(trim.path))
        return ASTER_EINVAL;
    trim.path[end] = '/';
    copystr(trim.path + end + 1, name);
    if (dir) {
        if (trim.level >= 16)
            return ASTER_EINVAL;
        trim.parent[trim.level] = (uint8_t)end;
        trim.kept[++trim.level] = 0;
        return 1;
    }
    aster_stat_t st = {.size = sizeof(st), .version = 1};
    r = aster_fs_stat(trim.path, strlen(trim.path), &st, sizeof(st));
    if (r)
        return r;
    if (trim.count < CACHE_FILES && st.filesize && st.filesize <= CACHE_BYTES - trim.bytes) {
        trim.count++;
        trim.bytes += (uint32_t)st.filesize;
        trim.kept[trim.level]++;
    } else if ((r = aster_fs_unlink(trim.path, strlen(trim.path))))
        return r;
    trim.path[end] = 0;
    return 1;
}

static void cache_maintenance(void)
{
    int r = 0;
    if (trim.path[0]) {
        uint32_t started = aster_time_now_ms();
        for (unsigned i = 0; i < 8; ++i) {
            if ((r = trim_step()) <= 0)
                break;
            if (aster_time_now_ms() - started >= 4)
                return;
        }
        if (r > 0)
            return;
        trim_close();
        trim.path[0] = 0;
        retained.state = 'R';
        if (r || !trim.count || aster_kv_set("store.reuse", 11, &retained, sizeof(retained))) {
            evict_cache();
            r = 0;
        } else
            aster_logf(ASTER_LOG_INFO, "STORE cache retained files=%u bytes=%u", trim.count, trim.bytes);
    } else if (cleanup[0]) {
        r = erase_one(cleanup, 0);
        if (!r) {
            cleanup[0] = 0;
            aster_kv_delete("store.stage", 11);
        }
    } else if (sweep) {
        unsigned slot = sweep & 1u ? 0 : 1;
        r = erase_one(roots[slot], 0);
        if (!r)
            sweep &= ~(1u << slot);
    }
    if (r < 0) {
        cache_blocked = 1;
        aster_logf(ASTER_LOG_WARN, "STORE cleanup paused error=%d", r);
        if (view == DOWNLOAD)
            fail("清理失败，请刷新重试", r);
        else
            message("清理失败，请刷新重试", r);
    }
    if (!cache_busy())
        dirty = 1;
}

/* Drop the old slot before retrying a failed staging write. A short write on
 * a full FAT volume can be reported as EIO. Retrying is possible only before
 * the install request, and only once because the source is then gone. */
static void staging_error(const char *message_text, int error)
{
    if (retained.state != 'R' || (error != ASTER_ENOSPC && error != ASTER_EIO)) {
        fail(message_text, error);
        return;
    }
    stop_network();
    evict_cache();
    copystr(cleanup, stage);
    stage[0] = 0;
    after_cleanup = RETRY_INSTALL;
    aster_logf(ASTER_LOG_WARN, "STORE cache evicted after write failure=%d", error);
}

static void try_cached_file(const artifact *f)
{
    if (self_install || f->package || !f->bytes || f->bytes > CACHE_BYTES)
        return;
    /* Negative-only digest filter avoids writing an obsolete same-size file
     * to SD when the new hash is definitely absent. A possible match still
     * requires verification of the complete file in file_done(). */
    unsigned tag = 0;
    for (unsigned i = 0; i < 64; ++i)
        tag = (tag * 33u + (unsigned char)f->sha[i]) & 1023u;
    unsigned bit = 1u << (tag & 7);
    pending.seen[tag / 8] |= bit;
    if (retained.state != 'R' || !equals(retained.scope, pending.scope) ||
        !(retained.seen[tag / 8] & bit))
        return;
    char path[160];
    int n = stage_path(path, sizeof(path), roots[retained.slot], "/assets/", f->path);
    aster_stat_t st = {.size = sizeof(st), .version = 1};
    if (n > 0 && !aster_fs_stat(path, n, &st, sizeof(st)) &&
        !(st.mode & ASTER_STAT_DIR) && st.filesize == f->bytes) {
        aster_handle_t input;
        if (!aster_fs_open(path, n, ASTER_FS_O_RDONLY, &input))
            cached_input = input;
    }
}
