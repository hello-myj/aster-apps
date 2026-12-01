/* SPDX-License-Identifier: GPL-3.0-or-later */

#define OMF_HEAP_BYTES (12u * 1024u * 1024u)
#define __wasi__ 1
#include "../../OpenOMF/port/allocator.c"

int omf_renderer_drop_cache(void)
{
    return 0;
}
