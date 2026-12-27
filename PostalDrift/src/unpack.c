// P4Z1 decoder, paired with tools/pack_graphics.cjs. Pages never share a
// dictionary. The destination is the history window, even across SD reads.
#include "unpack.h"
#include <stdint.h>

extern bool read_file(const char *, int, void *, int);

enum { PAGES = 32, WINDOW = 60 * 1024, MAX_BYTES = 16 * 1024 * 1024 };
typedef struct {
    uint32_t offset, stored, raw, hash;
} Entry;
typedef struct {
    uint32_t magic, count;
    Entry page[PAGES];
} Directory;
_Static_assert(sizeof(Directory) == 520, "P4Z1 directory layout");

// Aster's WASM and RV32 targets are little endian. One app worker at a time.
static union {
    Directory dir;
    uint8_t in[WINDOW];
} scratch;

static bool lookup(const char *file, int index, Entry *entry) {
    Directory *dir = &scratch.dir;
    if (!file || (unsigned)index >= PAGES || !read_file(file, 0, dir, sizeof *dir)) return false;
    if (dir->magic != 0x315a3450u || dir->count > PAGES || (unsigned)index >= dir->count) return false;
    *entry = dir->page[index];
    return entry->stored && entry->stored <= entry->raw && entry->raw <= MAX_BYTES &&
           entry->offset >= sizeof *dir && entry->offset <= MAX_BYTES - entry->stored;
}

int unpack_length(const char *file, int index) {
    Entry e;
    return lookup(file, index, &e) ? (int)e.raw : 0;
}

static uint32_t checksum(const uint8_t *p, uint32_t bytes) {
    // FNV-style word checksum of the decoded page. Read exactly four bytes
    // per pass, without aliasing or alignment assumptions on the destination.
    uint32_t h = 2166136261u;
    while (bytes >= 4) {
        uint32_t word;
        __builtin_memcpy(&word, p, 4);
        h = (h ^ word) * 16777619u;
        p += 4;
        bytes -= 4;
    }
    while (bytes--) h = (h ^ *p++) * 16777619u;
    return h;
}

static bool expand(const char *file, const Entry *e, uint8_t *out) {
    uint32_t consumed = 0, produced = 0;
    const uint8_t *in = scratch.in;
    while (consumed < e->stored) {
        uint32_t size = e->stored - consumed;
        if (size > WINDOW) size = WINDOW;
        if (!read_file(file, e->offset + consumed, scratch.in, size)) return false;
        uint32_t p = 0;
        while (p < size) {
            uint32_t token = in[p];
            // At most 64 bytes of a partial command are re-read next window.
            uint32_t width = token < 64 ? token + 2 : token < 192 ? 2 : 3;
            if (width > size - p) break;
            uint32_t len = token < 64 ? token + 1 : token < 192 ? 3 + ((token - 64) >> 4) : 4 + token - 192;
            if (len > e->raw - produced) return false;
            uint8_t *dst = out + produced;
            if (token < 64) {
                __builtin_memcpy(dst, in + p + 1, len);
            } else {
                uint32_t d = token < 192 ? 1 + ((token & 15) << 8) + in[p + 1]
                                         : in[p + 1] + ((uint32_t)in[p + 2] << 8);
                if (!d || d > produced) return false;
                if (d >= len)
                    __builtin_memcpy(dst, dst - d, len);
                else if (d == 1)
                    __builtin_memset(dst, dst[-1], len);
                else {
                    // A short match can generate bytes used later in this
                    // same match. Double the valid prefix without overlap.
                    uint32_t left = len;
                    while (left) {
                        uint32_t n = d < left ? d : left;
                        __builtin_memcpy(dst, dst - d, n);
                        dst += n;
                        left -= n;
                        d *= 2;
                    }
                }
            }
            produced += len;
            p += width;
        }
        if (!p) return false;
        consumed += p;
    }
    return produced == e->raw;
}

bool unpack_asset(const char *file, int index, void *dst, int bytes) {
    Entry e;
    if (!dst || bytes <= 0 || !lookup(file, index, &e) || e.raw != (uint32_t)bytes) return false;
    bool ok = e.raw == e.stored ? read_file(file, e.offset, dst, bytes) : expand(file, &e, dst);
    return ok && checksum(dst, e.raw) == e.hash;
}
