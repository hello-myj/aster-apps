#pragma once

#include <stdbool.h>

// Zero indicates an invalid page or a read error. Supply the exact expected
// length to unpack_asset, and discard the destination on any failure.
int unpack_length(const char *file, int index);
bool unpack_asset(const char *file, int index, void *dst, int bytes);
