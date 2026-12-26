/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <aster_imports.h>

extern uint32_t cartridge[];
int lab_init(unsigned bytes);
const uint16_t *lab_frame(unsigned keys);
unsigned lab_pool(void);
void lab_stop(void);

static const char path[] = "/sd/voxelburg.gba";
static aster_handle_t screen;
static unsigned keys;
static int initialized;

int aster_app_init(void)
{
    aster_stat_t info = {.size = sizeof(info), .version = 1};
    int rc = aster_fs_stat(path, sizeof(path) - 1, &info, sizeof(info));
    if (rc < 0) return rc;
    if (info.filesize != 827676 || (info.mode & ASTER_STAT_DIR)) return ASTER_ECORRUPT;
    aster_handle_t f;
    rc = aster_fs_open(path, sizeof(path) - 1, ASTER_FS_O_RDONLY, &f);
    if (rc < 0) return rc;
    unsigned n = 0;
    while (n < info.filesize) {
        unsigned left = info.filesize - n;
        int r = aster_fs_read(f, (uint8_t *)cartridge + n, left < 4096 ? left : 4096);
        if (r <= 0 || (unsigned)r > left) break;
        n += r;
    }
    aster_fs_close(f);
    if (n != info.filesize || lab_init(n)) return ASTER_ECORRUPT;
    initialized = 1;
    const aster_surface_desc_t desc = {sizeof(desc), 1, 240, 160, ASTER_PIXEL_RGB565, ASTER_SURFACE_F_SCALE_FIT};
    rc = aster_surface_create(&desc, sizeof(desc), &screen);
    if (rc < 0) return rc;
    aster_app_set_framerate(60);
    aster_printf("lab ready pool=%u", lab_pool());
    return 0;
}

void aster_app_event(const aster_event_t *e)
{
    if (e->type == ASTER_EVENT_KEY) {
        static const unsigned codes[] = {44, 45, 14, 28, 106, 105, 103, 108, 17, 16};
        for (unsigned i = 0; i < 10; ++i) if (e->u.key.code == codes[i]) {
            if (e->u.key.pressed) keys |= 1u << i;
            else keys &= ~(1u << i);
        }
    }
    if (e->type == ASTER_EVENT_FRAME) {
        const uint16_t *rgb = lab_frame(keys);
        if (!rgb || aster_surface_flush(screen, rgb, 0, 0, 240, 160, 240) < 0) aster_app_exit(1);
    }
}
void aster_app_pause(void) { keys = 0; }
void aster_app_destroy(void)
{
    if (screen) aster_surface_destroy(screen);
    if (initialized) {
        aster_printf("lab stopped pool=%u", lab_pool());
        lab_stop();
    }
    screen = initialized = 0;
}
