/* SPDX-License-Identifier: GPL-3.0-or-later */

/* Aster's WASI-libc adapter implements the sandboxed /data and /assets mounts. */
#define __wasi__ 1
#include "../../OpenOMF/port/wasi_adapter.c"

#define FORWARD(name, parameters, arguments)                                                     \
    uint32_t __imported_wasi_snapshot_preview1_##name parameters                                \
    {                                                                                           \
        return __wasi_##name arguments;                                                         \
    }

FORWARD(fd_prestat_get, (uint32_t fd, __wasi_prestat_t *out), (fd, out))
FORWARD(fd_prestat_dir_name, (uint32_t fd, uint8_t *name, size_t size), (fd, name, size))
FORWARD(fd_close, (uint32_t fd), (fd))
FORWARD(fd_read, (uint32_t fd, const __wasi_iovec_t *vec, size_t count, size_t *out), (fd, vec, count, out))
FORWARD(fd_write, (uint32_t fd, const __wasi_ciovec_t *vec, size_t count, size_t *out), (fd, vec, count, out))
FORWARD(fd_filestat_get, (uint32_t fd, __wasi_filestat_t *out), (fd, out))
FORWARD(fd_fdstat_get, (uint32_t fd, __wasi_fdstat_t *out), (fd, out))
FORWARD(fd_fdstat_set_flags, (uint32_t fd, uint32_t flags), (fd, flags))
FORWARD(fd_seek, (uint32_t fd, int64_t offset, uint32_t whence, uint64_t *out), (fd, offset, whence, out))
FORWARD(fd_tell, (uint32_t fd, uint64_t *out), (fd, out))
FORWARD(fd_readdir, (uint32_t fd, uint8_t *out, size_t length, uint64_t cookie, size_t *used),
        (fd, out, length, cookie, used))
FORWARD(fd_sync, (uint32_t fd), (fd))
FORWARD(fd_datasync, (uint32_t fd), (fd))
FORWARD(args_sizes_get, (size_t *count, size_t *size), (count, size))
FORWARD(args_get, (uint8_t **args, uint8_t *buf), (args, buf))
FORWARD(environ_sizes_get, (size_t *count, size_t *size), (count, size))
FORWARD(environ_get, (uint8_t **env, uint8_t *buf), (env, buf))
FORWARD(clock_res_get, (uint32_t id, uint64_t *out), (id, out))
FORWARD(clock_time_get, (uint32_t id, uint64_t precision, uint64_t *out), (id, precision, out))
FORWARD(sched_yield, (void), ())
#undef FORWARD

static int copy_path(char *out, size_t capacity, const char *path, size_t length)
{
    if (length >= capacity)
        return 0;
    memcpy(out, path, length);
    out[length] = 0;
    return 1;
}

uint32_t __imported_wasi_snapshot_preview1_path_open(uint32_t fd, uint32_t lookup,
                                                     const char *path, size_t length, uint32_t of,
                                                     uint64_t rights, uint64_t inherit,
                                                     uint32_t fl, __wasi_fd_t *out)
{
    char name[512];
    return copy_path(name, sizeof(name), path, length)
               ? __wasi_path_open(fd, lookup, name, of, rights, inherit, fl, out)
               : __WASI_ERRNO_NAMETOOLONG;
}

uint32_t __imported_wasi_snapshot_preview1_path_filestat_get(uint32_t fd, uint32_t flags,
                                                             const char *path, size_t length,
                                                             __wasi_filestat_t *out)
{
    char name[512];
    return copy_path(name, sizeof(name), path, length)
               ? __wasi_path_filestat_get(fd, flags, name, out)
               : __WASI_ERRNO_NAMETOOLONG;
}

#define FORWARD_PATH(name)                                                                       \
    uint32_t __imported_wasi_snapshot_preview1_path_##name(uint32_t fd, const char *path, size_t n) \
    {                                                                                            \
        char local[512];                                                                         \
        return copy_path(local, sizeof(local), path, n) ? __wasi_path_##name(fd, local)            \
                                                         : __WASI_ERRNO_NAMETOOLONG;             \
    }

FORWARD_PATH(create_directory)
FORWARD_PATH(unlink_file)
FORWARD_PATH(remove_directory)
#undef FORWARD_PATH

uint32_t __imported_wasi_snapshot_preview1_random_get(uint8_t *output, size_t length)
{
    /* Best-effort non-cryptographic seeding for WASI libc. */
    uint32_t value = aster_time_now_ms() ^ UINT32_C(0x93c467e3);
    for (size_t i = 0; i < length; ++i) {
        value ^= value << 13;
        value ^= value >> 17;
        value ^= value << 5;
        output[i] = (uint8_t)value;
    }
    return 0;
}

__attribute__((noreturn)) void __imported_wasi_snapshot_preview1_proc_exit(uint32_t code)
{
    aster_errfmt("FREEDOOM guest libc exit %u\n", code);
    __builtin_trap();
}

__wasi_errno_t __wasi_path_readlink(__wasi_fd_t fd, const char *path, uint8_t *output,
                                   size_t size, size_t *written)
{
    (void)fd;
    (void)path;
    (void)output;
    (void)size;
    *written = 0;
    return __WASI_ERRNO_INVAL;
}

__wasi_errno_t __wasi_poll_oneoff(const __wasi_subscription_t *subscriptions,
                                  __wasi_event_t *events, size_t count, size_t *written)
{
    (void)subscriptions;
    (void)events;
    (void)count;
    *written = 0;
    return __WASI_ERRNO_NOSYS;
}
