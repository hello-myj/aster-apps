/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef XIAOZHI_PROTOCOL_H
#define XIAOZHI_PROTOCOL_H
#include <aster_imports.h>

#define CONFIG_PATH "/data/xiaozhi.conf"
#define CAPTION 384
#define SESSION 97

typedef struct {
    char url[ASTER_WS_URL_LIMIT + 1], headers[ASTER_WS_HEADERS_LIMIT + 1];
} Profile;

typedef struct {
    char type[32], state[32], session[SESSION], transport[24], format[16], text[CAPTION];
    unsigned rate, channels, version, duration;
} Message;

void forget(void *ptr, unsigned bytes);
int profile_read(Profile *out);
int parse_message(const uint8_t *data, unsigned len, Message *msg);
int protocol_check(void);
#endif
