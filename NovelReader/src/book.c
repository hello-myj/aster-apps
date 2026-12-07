/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "book.h"

#include <aster_text.h>

#define GBK_SIZE (126u * 190u * 2u)
static uint8_t *gbk_map;

static int read_byte(Book *book, uint32_t at)
{
    if (at >= book->size)
        return -1;
    if (at < book->block_start || at - book->block_start >= book->block_length) {
        uint32_t start = at & ~4095u;
        int rc = aster_fs_seek(book->file, (int32_t)start, ASTER_FS_SEEK_SET);
        if (rc < 0)
            return -1;
        rc = aster_fs_read(book->file, book->bytes, sizeof(book->bytes));
        book->block_start = start;
        book->block_length = rc > 0 ? (uint32_t)rc : 0;
        if (at - start >= book->block_length)
            return -1;
    }
    return book->bytes[at - book->block_start];
}

static unsigned utf8_length(int byte)
{
    if (byte < 0 || byte < 0x80) return byte < 0 ? 0 : 1;
    if (byte >= 0xc2 && byte <= 0xdf) return 2;
    if (byte >= 0xe0 && byte <= 0xef) return 3;
    if (byte >= 0xf0 && byte <= 0xf4) return 4;
    return 0;
}

static unsigned utf8_read(Book *book, uint32_t at, uint32_t limit, uint32_t *value)
{
    int lead = read_byte(book, at);
    unsigned length = utf8_length(lead);
    if (!length || length > limit - at)
        return 0;
    uint32_t cp = length == 1 ? (uint32_t)lead : (uint32_t)lead & (0x7fu >> length);
    for (unsigned i = 1; i < length; i++) {
        int byte = read_byte(book, at + i);
        if (byte < 0x80 || byte > 0xbf)
            return 0;
        cp = (cp << 6) | (uint32_t)(byte & 63);
    }
    static const uint32_t minimum[] = {0, 0, 0x80, 0x800, 0x10000};
    if (cp < minimum[length] || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
        return 0;
    *value = cp;
    return length;
}

static int load_gbk(void)
{
    if (gbk_map)
        return 0;
    const char path[] = "/assets/text/gbk.bin";
    aster_handle_t file;
    if (aster_fs_open(path, sizeof(path) - 1, ASTER_FS_O_RDONLY, &file) < 0)
        return ASTER_EIO;
    uint8_t *map = malloc(GBK_SIZE);
    size_t total = 0;
    if (map) {
        while (total < GBK_SIZE) {
            int rc = aster_fs_read(file, map + total, GBK_SIZE - total);
            if (rc <= 0)
                break;
            total += (size_t)rc;
        }
    }
    aster_fs_close(file);
    if (total != GBK_SIZE) {
        free(map);
        return ASTER_EIO;
    }
    gbk_map = map;
    return 0;
}

void book_release_encoding(void)
{
    free(gbk_map);
    gbk_map = NULL;
}

int book_open(Book *book, const char *path)
{
    book_close(book);
    aster_stat_t stat = {.size = sizeof(stat), .version = 1};
    int rc = aster_fs_stat(path, strlen(path), &stat, sizeof(stat));
    if (rc < 0)
        return rc;
    if (!stat.filesize || stat.filesize > INT32_MAX || (stat.mode & ASTER_STAT_DIR))
        return ASTER_EINVAL;
    rc = aster_fs_open(path, strlen(path), ASTER_FS_O_RDONLY, &book->file);
    if (rc < 0)
        return rc;
    book->size = (uint32_t)stat.filesize;
    if (read_byte(book, 0) == 0xef && read_byte(book, 1) == 0xbb && read_byte(book, 2) == 0xbf)
        book->first = 3;
    else {
        uint32_t sample = book->size < 2048 ? book->size : 2048;
        for (uint32_t at = 0, cp; at < sample;) {
            unsigned n = utf8_read(book, at, book->size, &cp);
            if (!n) {
                book->gbk = 1;
                rc = load_gbk();
                if (rc < 0) {
                    book_close(book);
                    return rc;
                }
                break;
            }
            at += n;
        }
    }
    book->scan_at = book->first;
    return 0;
}

void book_close(Book *book)
{
    if (book->file != ASTER_HANDLE_INVALID)
        aster_fs_close(book->file);
    free(book->chapters);
    *book = (Book){.file = ASTER_HANDLE_INVALID};
}

static uint32_t next_codepoint(Book *book, uint32_t *at, uint32_t limit)
{
    uint32_t start = *at;
    int first = read_byte(book, start);
    *at = start + 1;
    if (first == '\r') {
        if (*at < limit && read_byte(book, *at) == '\n')
            ++*at;
        return '\n';
    }
    if (first >= 0 && first < 0x80)
        return first == 0 || first == '\t' ? ' ' : (uint32_t)first;
    if (book->gbk && *at < limit) {
        int second = read_byte(book, *at);
        if (first >= 0x81 && first <= 0xfe && second >= 0x40 && second <= 0xfe && second != 0x7f) {
            unsigned row = (unsigned)(first - 0x81);
            unsigned column = (unsigned)(second - (second > 0x7f ? 0x41 : 0x40));
            unsigned index = (row * 190 + column) * 2;
            uint32_t cp = gbk_map[index] | ((uint32_t)gbk_map[index + 1] << 8);
            ++*at;
            return cp ? cp : '?';
        }
    } else if (!book->gbk) {
        uint32_t cp;
        unsigned n = utf8_read(book, start, limit, &cp);
        if (n) {
            *at = start + n;
            return cp;
        }
    }
    return '?';
}

static unsigned encode(uint32_t cp, char *out)
{
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    }
    unsigned length = cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
    for (unsigned n = length - 1; n > 0; n--) {
        out[n] = (char)(0x80u | (cp & 63));
        cp >>= 6;
    }
    out[0] = (char)((0xffu << (8u - length)) | cp);
    return length;
}

size_t book_fragment(Book *book, uint32_t at, uint32_t limit,
                     char text[BOOK_TEXT_BYTES], uint32_t origin[BOOK_TEXT_BYTES])
{
    size_t len = 0;
    while (at < limit && len + 4 < BOOK_TEXT_BYTES) {
        uint32_t next = at;
        uint32_t cp = next_codepoint(book, &next, limit);
        unsigned n = encode(cp, text + len);
        for (unsigned i = 0; i < n; i++)
            origin[len + i] = at;
        len += n;
        at = next;
        if (cp == '\n')
            break;
    }
    text[len] = '\0';
    origin[len] = at;
    return len;
}

int book_is_paragraph_start(Book *book, uint32_t offset)
{
    if (offset <= book->first)
        return 1;
    int before = read_byte(book, offset - 1);
    return before == '\n' || before == '\r';
}

int book_is_chapter(const char *s)
{
    while (*s == ' ' || !strncmp(s, "　", 3))
        s += *s == ' ' ? 1 : 3;
    if (strncmp(s, "第", 3))
        return 0;
    s += 3;
    for (unsigned i = 0; *s && *s != '\n' && i < 12; i++) {
        if (i && (!strncmp(s,"章",3) || !strncmp(s,"节",3) || !strncmp(s,"回",3) || !strncmp(s,"卷",3)))
            return 1;
        s += aster_utf8_len(s);
    }
    return 0;
}

void book_index_step(Book *book)
{
    if (book->scan_done)
        return;
    uint32_t stop = book->scan_at + 16384;
    char text[BOOK_TEXT_BYTES];
    uint32_t origin[BOOK_TEXT_BYTES];
    while (book->scan_at < stop && book->scan_at < book->size) {
        uint32_t start = book->scan_at++;
        int first = read_byte(book, start);
        if (first < 0) {
            book->scan_done = 1;
            return;
        }
        /* Decode only likely headings. The remaining bytes are scanned for
         * line breaks without translating the entire book to UTF-8. */
        if (first != ' ' && first != '\t' && first != (book->gbk ? 0xb5 : 0xe7) &&
            first != (book->gbk ? 0xa1 : 0xe3))
            continue;
        if (!book_is_paragraph_start(book, start))
            continue;
        book_fragment(book, start, book->size, text, origin);
        if (!book_is_chapter(text))
            continue;
        if (book->chapter_count == book->chapter_capacity) {
            size_t capacity = book->chapter_capacity ? book->chapter_capacity * 2 : 16;
            uint32_t *next = realloc(book->chapters, capacity * sizeof(*next));
            if (!next) {
                book->scan_done = 1;
                return;
            }
            book->chapters = next;
            book->chapter_capacity = capacity;
        }
        book->chapters[book->chapter_count++] = start;
    }
    if (book->scan_at >= book->size)
        book->scan_done = 1;
}

size_t book_chapter_at(const Book *book, uint32_t offset)
{
    size_t low = 0, high = book->chapter_count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (book->chapters[mid] <= offset)
            low = mid + 1;
        else
            high = mid;
    }
    return low ? low - 1 : 0;
}

void book_chapter_title(Book *book, size_t chapter, char text[BOOK_TEXT_BYTES])
{
    uint32_t origin[BOOK_TEXT_BYTES];
    size_t length = book_fragment(book, book->chapters[chapter], book->size, text, origin);
    if (length && text[length - 1] == '\n')
        text[length - 1] = '\0';
}

uint32_t book_previous_anchor(Book *book, uint32_t offset)
{
    uint32_t floor = offset > book->first + 1400 ? offset - 1400 : book->first;
    for (uint32_t at = floor; at + 1 < offset; at++) {
        int byte = read_byte(book, at);
        if (byte == '\n')
            return at + 1;
    }
    if (floor == book->first || book->gbk)
        return floor;
    while (floor < offset && (read_byte(book, floor) & 0xc0) == 0x80)
        floor++;
    return floor;
}
