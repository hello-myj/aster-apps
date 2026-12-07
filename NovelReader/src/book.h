/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef READER_BOOK_H
#define READER_BOOK_H

#include <aster_imports.h>

/* Freestanding Aster libc imports. */
void *malloc(size_t size);
void *realloc(void *ptr, size_t size);
void free(void *ptr);

#define BOOK_TEXT_BYTES 240
#define BOOK_PATH_BYTES 320

typedef struct {
    aster_handle_t file;
    uint32_t size, first, block_start, block_length;
    uint8_t bytes[4096];
    int gbk;
    uint32_t scan_at;
    uint32_t *chapters;
    size_t chapter_count, chapter_capacity;
    int scan_done;
} Book;

int book_open(Book *book, const char *path);
void book_close(Book *book);
void book_release_encoding(void);
int book_is_paragraph_start(Book *book, uint32_t offset);
int book_is_chapter(const char *text);
void book_index_step(Book *book);
size_t book_chapter_at(const Book *book, uint32_t offset);
void book_chapter_title(Book *book, size_t chapter, char text[BOOK_TEXT_BYTES]);
uint32_t book_previous_anchor(Book *book, uint32_t offset);

/* Decode a bounded source fragment and map UTF-8 character boundaries back to
 * their original file offsets. A newline is included and normalized to LF. */
size_t book_fragment(Book *book, uint32_t at, uint32_t limit,
                     char text[BOOK_TEXT_BYTES], uint32_t origin[BOOK_TEXT_BYTES]);

#endif
