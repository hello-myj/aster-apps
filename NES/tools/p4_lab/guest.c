#include <aster_imports.h>
#include "../../src/nes.h"

#ifdef NATIVE_MARKER
/* On a regular device there is no privileged native benchmark. */
int aster_app_init(void) { return ASTER_ENOTSUP; }
#else
/* AOT still manages rendering, pacing and verification. The frame state
 * belongs to the device; only its pixels and samples cross the boundary. */
static int host_frame(nes_t *n, unsigned pad)
{
    return aster_gfx_call(ASTER_ROUTE(0xfffe, 1), pad, (uintptr_t)n->samples,
                          sizeof n->samples, (uintptr_t)n->pixels, sizeof n->pixels);
}
#define nes_frame host_frame
#include "../../tests/bench.c"
#endif
