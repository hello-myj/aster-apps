/* SPDX-License-Identifier: GPL-3.0-or-later */

#include <stdbool.h>

#include <aster_imports.h>

#ifndef FREEDOOM_SAVE_LIMIT
#define FREEDOOM_SAVE_LIMIT (512u * 1024u)
#endif

enum {
    SAVE_SLOTS = 6, DOOM_EOF = 0x1d, DOOM_HEADER_BYTES = 50,
    TRAILER_BYTES = 28, TRAILER_VERSION = 1, BLOCK_BYTES = 8192,
};

#define BANK_PATHS(slot) {"/data/freedoom-save-" #slot "a.dsg", "/data/freedoom-save-" #slot "b.dsg"}
static char bank_paths[SAVE_SLOTS][2][sizeof("/data/freedoom-save-1a.dsg")] = {
    BANK_PATHS(1), BANK_PATHS(2), BANK_PATHS(3), BANK_PATHS(4), BANK_PATHS(5), BANK_PATHS(6),
};
#undef BANK_PATHS

static const char temp_path[] = "/data/freedoom-save.tmp";
static char absent_path[] = "/data/.freedoom-absent";
static uint8_t block[BLOCK_BYTES];
static uint32_t crc_table[256];
static bool crc_ready;

typedef struct {
    uint32_t generation, bytes, crc;
} SaveMeta;

static uint32_t read_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void write_u32(uint8_t *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i)
        p[i] = (uint8_t)(value >> (8 * i));
}

static uint32_t crc_update(uint32_t crc, const uint8_t *data, uint32_t count)
{
    if (!crc_ready) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t x = i;
            for (unsigned bit = 0; bit < 8; ++bit)
                x = (x >> 1) ^ (x & 1 ? UINT32_C(0xedb88320) : 0);
            crc_table[i] = x;
        }
        crc_ready = true;
    }
    for (uint32_t i = 0; i < count; ++i)
        crc = crc_table[(crc ^ data[i]) & 255u] ^ (crc >> 8);
    return crc;
}

static int32_t read_all(aster_handle_t file, uint8_t *data, uint32_t count)
{
    while (count) {
        const int32_t rc = aster_fs_read(file, data, count);
        if (rc < 0)
            return rc;
        if (!rc || (uint32_t)rc > count)
            return ASTER_EIO;
        data += rc;
        count -= (uint32_t)rc;
    }
    return ASTER_OK;
}

static int32_t write_all(aster_handle_t file, const uint8_t *data, uint32_t count)
{
    while (count) {
        const int32_t rc = aster_fs_write(file, data, count);
        if (rc < 0)
            return rc;
        if (!rc || (uint32_t)rc > count)
            return ASTER_EIO;
        data += rc;
        count -= (uint32_t)rc;
    }
    return ASTER_OK;
}

static bool valid_length(uint64_t bytes)
{
    return bytes > DOOM_HEADER_BYTES && bytes <= FREEDOOM_SAVE_LIMIT;
}

static int32_t file_size(const char *path, uint64_t *bytes)
{
    aster_stat_t stat = {.size = sizeof(stat), .version = 1};
    const int32_t rc = aster_fs_stat(path, strlen(path), &stat, sizeof(stat));
    if (rc < 0)
        return rc;
    if (stat.mode & ASTER_STAT_DIR)
        return ASTER_EEXIST;
    *bytes = stat.filesize;
    return ASTER_OK;
}

static int32_t close_result(aster_handle_t file, int32_t result)
{
    const int32_t close = aster_fs_close(file);
    return result < 0 ? result : close;
}

static void make_trailer(uint8_t trailer[TRAILER_BYTES], int slot, SaveMeta meta)
{
    memcpy(trailer, "FDSV", 4);
    write_u32(trailer + 4, TRAILER_VERSION);
    write_u32(trailer + 8, (uint32_t)slot);
    write_u32(trailer + 12, meta.generation);
    write_u32(trailer + 16, meta.bytes);
    write_u32(trailer + 20, meta.crc);
    write_u32(trailer + 24, crc_update(UINT32_MAX, trailer, 24) ^ UINT32_MAX);
}

static int32_t peek_bank(int slot, unsigned bank, SaveMeta *meta)
{
    const char *path = bank_paths[slot][bank];
    uint64_t bytes;
    int32_t rc = file_size(path, &bytes);
    if (rc < 0)
        return rc;
    if (bytes < TRAILER_BYTES || !valid_length(bytes - TRAILER_BYTES))
        return ASTER_ECORRUPT;

    aster_handle_t file;
    rc = aster_fs_open(path, strlen(path), ASTER_FS_O_RDONLY, &file);
    if (rc < 0)
        return rc;
    uint8_t trailer[TRAILER_BYTES];
    rc = aster_fs_seek(file, (int32_t)(bytes - TRAILER_BYTES), ASTER_FS_SEEK_SET);
    if (rc >= 0)
        rc = read_all(file, trailer, sizeof(trailer));
    rc = close_result(file, rc);
    if (rc < 0)
        return rc;
    if (memcmp(trailer, "FDSV", 4) || read_u32(trailer + 4) != TRAILER_VERSION ||
        read_u32(trailer + 8) != (uint32_t)slot || !read_u32(trailer + 12) ||
        read_u32(trailer + 16) != bytes - TRAILER_BYTES ||
        read_u32(trailer + 24) != (crc_update(UINT32_MAX, trailer, 24) ^ UINT32_MAX))
        return ASTER_ECORRUPT;

    *meta = (SaveMeta){read_u32(trailer + 12), read_u32(trailer + 16), read_u32(trailer + 20)};
    return ASTER_OK;
}

// Copy or verify the Doom portion in bounded chunks, leaving the trailer out.
static int32_t stream_payload(aster_handle_t source, aster_handle_t destination, SaveMeta *meta)
{
    uint32_t crc = UINT32_MAX;
    uint8_t last = 0;
    for (uint32_t remaining = meta->bytes; remaining;) {
        const uint32_t count = remaining < sizeof(block) ? remaining : sizeof(block);
        int32_t rc = read_all(source, block, count);
        if (rc < 0)
            return rc;
        if (remaining == meta->bytes && memcmp(block + 24, "version ", 8))
            return ASTER_ECORRUPT;
        if (destination) {
            rc = write_all(destination, block, count);
            if (rc < 0)
                return rc;
        }
        crc = crc_update(crc, block, count);
        last = block[count - 1];
        remaining -= count;
    }
    if (last != DOOM_EOF)
        return ASTER_ECORRUPT;
    crc ^= UINT32_MAX;
    if (!destination && crc != meta->crc)
        return ASTER_ECORRUPT;
    meta->crc = crc;
    return ASTER_OK;
}

static int32_t verify_bank(int slot, unsigned bank, SaveMeta meta)
{
    const char *path = bank_paths[slot][bank];
    aster_handle_t file;
    const int32_t rc = aster_fs_open(path, strlen(path), ASTER_FS_O_RDONLY, &file);
    if (rc < 0)
        return rc;
    return close_result(file, stream_payload(file, 0, &meta));
}

static bool generation_after(uint32_t left, uint32_t right)
{
    return left != right && left - right < UINT32_C(0x80000000);
}

static bool damaged_or_missing(int32_t rc)
{
    return rc == ASTER_ENOENT || rc == ASTER_ECORRUPT;
}

static int latest_bank(int slot, bool writing, SaveMeta *newest)
{
    SaveMeta candidates[2];
    int32_t state[2];
    for (unsigned i = 0; i < 2; ++i) {
        state[i] = peek_bank(slot, i, &candidates[i]);
        // On writes, unknown I/O state is not permission to overwrite a bank.
        if (writing && state[i] < 0 && !damaged_or_missing(state[i]))
            return state[i];
    }
    const unsigned first = state[1] >= 0 && (state[0] < 0 ||
        generation_after(candidates[1].generation, candidates[0].generation)) ? 1 : 0;
    for (unsigned i = 0; i < 2; ++i) {
        const unsigned bank = first ^ i;
        if (state[bank] < 0)
            continue;
        const int32_t rc = verify_bank(slot, bank, candidates[bank]);
        if (rc >= 0) {
            *newest = candidates[bank];
            return (int)bank;
        }
        if (writing && !damaged_or_missing(rc))
            return rc;
    }
    return ASTER_ENOENT;
}

char *freedoom_save_path(int slot)
{
    if ((unsigned)slot >= SAVE_SLOTS)
        return absent_path;
    SaveMeta latest;
    const int bank = latest_bank(slot, false, &latest);
    return bank >= 0 ? bank_paths[slot][bank] : absent_path;
}

static int32_t verify_commit(int slot, unsigned bank, SaveMeta written)
{
    SaveMeta readback;
    const int32_t rc = peek_bank(slot, bank, &readback);
    if (rc < 0)
        return rc;
    if (readback.generation != written.generation || readback.bytes != written.bytes ||
        readback.crc != written.crc)
        return ASTER_ECORRUPT;
    return verify_bank(slot, bank, readback);
}

int freedoom_commit_save(int slot, const char *temporary_path)
{
    if ((unsigned)slot >= SAVE_SLOTS || !temporary_path || strcmp(temporary_path, temp_path))
        return ASTER_EINVAL;
    uint64_t bytes;
    int32_t rc = file_size(temp_path, &bytes);
    if (rc < 0)
        return rc;
    if (!valid_length(bytes))
        return ASTER_ECORRUPT;

    SaveMeta latest = {0};
    const int newest = latest_bank(slot, true, &latest);
    if (newest < 0 && newest != ASTER_ENOENT)
        return newest;
    const unsigned bank = newest < 0 ? 0 : (unsigned)newest ^ 1;
    const char *target = bank_paths[slot][bank];
    SaveMeta written = {.generation = latest.generation + 1, .bytes = (uint32_t)bytes};
    if (!written.generation)
        written.generation = 1;

    aster_handle_t source, destination;
    rc = aster_fs_open(temp_path, strlen(temp_path), ASTER_FS_O_RDONLY, &source);
    if (rc < 0)
        return rc;
    // Check the temporary EOF before touching even the older bank.
    uint8_t end;
    rc = aster_fs_seek(source, (int32_t)(bytes - 1), ASTER_FS_SEEK_SET);
    if (rc >= 0)
        rc = read_all(source, &end, 1);
    if (rc >= 0)
        rc = end == DOOM_EOF ? aster_fs_seek(source, 0, ASTER_FS_SEEK_SET) : ASTER_ECORRUPT;
    if (rc < 0)
        return close_result(source, rc);

    rc = aster_fs_open(target, strlen(target), ASTER_FS_O_WRONLY | ASTER_FS_O_CREAT | ASTER_FS_O_TRUNC,
                       &destination);
    if (rc < 0)
        return close_result(source, rc);
    rc = close_result(source, stream_payload(source, destination, &written));
    if (rc >= 0) {
        // A complete, self-checked trailer makes a generation visible to readers.
        uint8_t trailer[TRAILER_BYTES];
        make_trailer(trailer, slot, written);
        rc = write_all(destination, trailer, sizeof(trailer));
    }
    rc = close_result(destination, rc);
    if (rc >= 0)
        rc = verify_commit(slot, bank, written);
    if (rc < 0) {
        // The current generation was untouched. Remove the failed write, if possible.
        aster_fs_unlink(target, strlen(target));
        return rc;
    }

    aster_printf("FREEDOOM_SAVE_COMMIT slot=%d bank=%u generation=%u bytes=%u\n",
                 slot + 1, bank, written.generation, written.bytes);
    return ASTER_OK;
}
