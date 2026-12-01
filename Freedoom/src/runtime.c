/* SPDX-License-Identifier: GPL-3.0-or-later */

#include <aster_imports.h>

static const char app_wad[] = "/data/freedoom1.wad";
static const char shared_wad[] = "/sd/freedoom1.wad";

static int32_t wad_open(const char *path, uint32_t length, uint32_t flags, aster_handle_t *handle)
{
    const int32_t status = aster_fs_open(path, length, flags, handle);
    if (status == ASTER_ENOENT && flags == ASTER_FS_O_RDONLY && length == sizeof(app_wad) - 1 &&
        memcmp(path, app_wad, length) == 0)
        return aster_fs_open(shared_wad, sizeof(shared_wad) - 1, flags, handle);
    return status;
}

static int32_t wad_stat(const char *path, uint32_t length, aster_stat_t *result, uint32_t size)
{
    const int32_t status = aster_fs_stat(path, length, result, size);
    if (status == ASTER_ENOENT && length == sizeof(app_wad) - 1 && memcmp(path, app_wad, length) == 0)
        return aster_fs_stat(shared_wad, sizeof(shared_wad) - 1, result, size);
    return status;
}

#define aster_fs_open wad_open
#define aster_fs_stat wad_stat
#include "wasi_bridge.inc"
#undef aster_fs_open
#undef aster_fs_stat

/* DoomGeneric's optional desktop error dialog uses system(). */
int system(const char *command)
{
    (void)command;
    return -1;
}
