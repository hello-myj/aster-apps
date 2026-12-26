#include "shell.h"

#define FOLDER "/sd/nes"
static shell_t ui;
static nes_t nes;
/* Loading and playback are disjoint. nes_load copies the cartridge, so the
 * same space can hold the unaccepted audio tail up to the prefill depth. */
static union {
    uint8_t rom[NES_MAX_SIZE + 1];
    int16_t retry[3 * NES_SAMPLES];
} staging;
static aster_handle_t surface, stream, directory, file;
static uint32_t received, pending, blocked, retry_limit;
static uint8_t touch[10], keys, tapped;
static int dirty, mute;

static void sound_close(void)
{
    if (stream) aster_pcm_close(stream);
    stream = pending = blocked = ui.audio = 0;
    dirty = 1;
}

static void sound_open(void)
{
    if (mute || stream) return;
    aster_svc_info_t info;
    int rc = aster_svc_query(ASTER_SVC_PCM, ASTER_SVC_MAJOR, 0, &info);
    uint32_t ops = (1u << ASTER_PCM_OPEN) | (1u << ASTER_PCM_CLOSE) | (1u << ASTER_PCM_WRITE);
    if (rc < 0 || (info.op_mask & ops) != ops || info.max_io_bytes < sizeof nes.samples)
        return;
    retry_limit = info.max_io_bytes < sizeof staging.retry ? info.max_io_bytes : sizeof staging.retry;
    aster_pcm_config_t cfg = {
        .rate = NES_RATE, .channels = 1, .capacity_frames = 6 * NES_SAMPLES,
        .prefill_frames = 3 * NES_SAMPLES
    };
    rc = aster_pcm_open(&cfg, &stream);
    if (rc < 0) {
        stream = 0;
        aster_printf("nes audio unavailable rc=%d\n", rc);
    }
    ui.audio = stream != 0;
    dirty = 1;
}

/* Normal writes use the core buffer directly. Only the unaccepted suffix
 * needs storage between callbacks, including a short write during a retry. */
static void sound_write(void)
{
    const int16_t *data = pending ? staging.retry : nes.samples;
    uint32_t bytes = pending ? pending : sizeof nes.samples;
    int rc = aster_pcm_write(stream, data, bytes);
    if (rc == ASTER_EAGAIN && ++blocked < 30) {
        rc = 0;
    } else if (rc <= 0 || rc % 2 || (uint32_t)rc > bytes) {
        aster_printf("nes audio stopped rc=%d\n", rc);
        sound_close();
        return;
    } else {
        blocked = 0;
    }
    pending = bytes - (uint32_t)rc;
    if (pending) memmove(staging.retry, data + rc / 2, pending);
}

static void close_files(void)
{
    if (file) aster_fs_close(file);
    if (directory) aster_fs_closedir(directory);
    file = directory = 0;
}

static void release_keys(void)
{
    memset(touch, 0, sizeof touch);
    ui.buttons = keys = tapped = 0;
}

static void page(int screen, const char *message)
{
    sound_close();
    close_files();
    release_keys();
    ui.page = screen;
    ui.message = message;
    dirty = 1;
}

static void launch(uint32_t bytes)
{
    int rc = nes_load(&nes, staging.rom, bytes);
    if (rc) {
        page(FAULT, rc == NES_UNSUPPORTED ? "ONLY INES MAPPER 0 IS SUPPORTED" :
                    rc == NES_SHORT ? "TRUNCATED CARTRIDGE" : "INVALID INES HEADER");
        return;
    }
    page(PLAY, NULL);
    sound_open();
}

static void browse(void)
{
    page(LIBRARY, "SCANNING");
    ui.first = ui.count = 0;
    int rc = aster_fs_opendir(FOLDER, sizeof FOLDER - 1, &directory);
    if (rc < 0) {
        directory = 0;
        ui.message = rc == ASTER_ENOENT ? "FOLDER NOT FOUND" : "SD UNAVAILABLE";
    }
}

static int cartridge(const char *name, int len)
{
    if (len < 5 || len >= NAME_CAP || name[0] == '.') return 0;
    for (int i = 0; i < len; ++i)
        if (!name[i] || name[i] == '/' || name[i] == '\\' || name[i] == ':') return 0;
    return name[len - 4] == '.' && (name[len - 3] | 32) == 'n' &&
           (name[len - 2] | 32) == 'e' && (name[len - 1] | 32) == 's';
}

static void scan(void)
{
    for (int i = 0; i < 8; ++i) {
        char name[256];
        uint32_t is_dir = 0;
        int len = aster_fs_dir_next(directory, name, sizeof name, &is_dir);
        if (len <= 0) {
            close_files();
            ui.message = len < 0 ? "SD READ FAILED" : NULL;
            dirty = 1;
            return;
        }
        if (is_dir || !cartridge(name, len)) continue;
        name[len] = '\0';
        memcpy(ui.names[ui.count++], name, len + 1);
        dirty = 1;
        if (ui.count == MAX_FILES) {
            close_files();
            return;
        }
    }
}

static void open_path(const char *path, uint32_t len)
{
    page(LOADING, "READING CARTRIDGE");
    int rc = aster_fs_open(path, len, ASTER_FS_O_RDONLY, &file);
    if (rc < 0) {
        file = 0;
        page(FAULT, "CANNOT OPEN FILE");
    }
    received = 0;
}

static void open_file(int index)
{
    char path[sizeof FOLDER + NAME_CAP];
    aster_snprintf(path, sizeof path, FOLDER "/%s", ui.names[index]);
    open_path(path, strlen(path));
}

static void read_file(void)
{
    uint32_t bytes = sizeof staging.rom - received;
    if (bytes > 4096) bytes = 4096;
    int rc = aster_fs_read(file, staging.rom + received, bytes);
    if (rc < 0 || (uint32_t)rc > bytes) {
        page(FAULT, "SD READ FAILED");
        return;
    }
    received += (uint32_t)rc;
    if (received > NES_MAX_SIZE) page(FAULT, "FILE TOO LARGE FOR NROM");
    else if (!rc) launch(received);
}

/* A tick that only retries the previous audio buffer has no new pixels. */
static int advance_game(void)
{
    if (pending) {
        sound_write();
        if (pending && pending + sizeof nes.samples > retry_limit) return 0;
    }
    uint8_t buttons = keys | tapped;
    tapped = 0;
    for (unsigned i = 0; i < sizeof touch; ++i) buttons |= touch[i];
    ui.changed_buttons = buttons ^ ui.buttons;
    ui.buttons = buttons;
    int rc = nes_frame(&nes, buttons);
    if (rc) {
        aster_errfmt("nes unsupported opcode=%02x pc=%04x\n", nes.fault, nes.pc);
        page(FAULT, "UNSUPPORTED CPU OPCODE");
        return 0;
    }
    if (pending) {
        /* Preserve ordering without polling a busy service twice. */
        memcpy(staging.retry + pending / 2, nes.samples, sizeof nes.samples);
        pending += sizeof nes.samples;
    } else if (stream) {
        sound_write();
    }
    return 1;
}

static void contact(int x, int y, unsigned slot, unsigned action)
{
    if (slot >= sizeof touch) return;
    if (action == ASTER_TOUCH_UP || x < 0 || y < 0 || x >= 480 || y >= 480) {
        touch[slot] = 0;
        return;
    }
    if (ui.page == PLAY && (y >= 310 || action == ASTER_TOUCH_MOVE)) {
        touch[slot] = nes_pad_at(x, y);
        if (action == ASTER_TOUCH_DOWN) tapped |= touch[slot];
        return;
    }
    if (action != ASTER_TOUCH_DOWN) return;
    if (ui.page == PLAY) {
        if (x < 100 && y < 96) page(HOME, NULL);
        else if (x >= 380 && y < 96) {
            mute = stream != 0;
            if (mute) sound_close();
            else sound_open();
        }
    } else if (x >= 340 && y < 74) {
        if (ui.page == HOME) aster_app_exit(ASTER_OK);
        else page(HOME, NULL);
    } else if (ui.page == HOME && x >= 24 && x < 456) {
        if (y >= 80 && y < 320) {
            nes_demo(staging.rom);
            launch(NES_DEMO_SIZE);
        } else if (y >= 336 && y < 426) browse();
    } else if (ui.page == LIBRARY && x >= 24 && x < 456) {
        if (y >= 112 && y < 112 + 57 * PER_PAGE && (y - 112) % 57 < 50) {
            int index = ui.first + (y - 112) / 57;
            if (index < ui.count) open_file(index);
        } else if (y >= 410 && y < 460) {
            if (x < 228 && ui.first) ui.first -= PER_PAGE;
            if (x >= 252 && ui.first + PER_PAGE < ui.count) ui.first += PER_PAGE;
            dirty = 1;
        }
    } else if (ui.page == FAULT && x >= 116 && x < 364 && y >= 304 && y < 362) {
        browse();
    }
}

static void key(unsigned code, int down)
{
    if (code == 1 && down) {
        if (ui.page == HOME) aster_app_exit(ASTER_OK);
        else page(HOME, NULL);
        return;
    }
    if (ui.page != PLAY) return;
    uint8_t bit = code == 44 ? NES_A : code == 45 ? NES_B : code == 57 ? NES_SELECT :
                  code == 28 ? NES_START : code == 103 ? NES_UP : code == 108 ? NES_DOWN :
                  code == 105 ? NES_LEFT : code == 106 ? NES_RIGHT : 0;
    if (down) {
        keys |= bit;
        tapped |= bit;
    } else keys &= ~bit;
}

ASTER_APP_EXPORT int aster_app_init(void)
{
    aster_display_info_t info = {.size = sizeof info, .version = 1};
    int rc = aster_display_get_info(0, &info, sizeof info);
    if (rc < 0) return rc;
    if (info.app_width != 480 || info.app_height != 480) return ASTER_ENOTSUP;
    rc = aster_app_set_framerate(60);
    if (rc < 0) return rc;
    aster_surface_desc_t desc = {
        .size = sizeof desc, .version = 1, .width = 480, .height = 480,
        .format = ASTER_PIXEL_RGB565
    };
    page(HOME, NULL);
    rc = aster_surface_create(&desc, sizeof desc, &surface);
    if (rc < 0) return rc;
    aster_launch_t request;
    if (aster_launch_read(&request, sizeof request) == ASTER_OK &&
        request.kind == ASTER_LAUNCH_FILE && request.length > 4 &&
        request.length < sizeof(request.path) && !request.path[request.length])
        open_path(request.path, request.length);
    return ASTER_OK;
}

ASTER_APP_EXPORT void aster_app_event(const aster_event_t *event)
{
    if (event->type == ASTER_EVENT_TOUCH) {
        contact(event->u.touch.x, event->u.touch.y, event->u.touch.slot, event->u.touch.action);
        return;
    }
    if (event->type == ASTER_EVENT_KEY) {
        key(event->u.key.code, event->u.key.pressed);
        return;
    }
    if (event->type != ASTER_EVENT_FRAME || !surface) return;
    int advanced = 0;
    if (ui.page == LIBRARY) {
        if (directory) scan();
        if (aster_gfx_fonts_pending()) dirty = 1;
    } else if (ui.page == LOADING) read_file();
    else if (ui.page == PLAY) advanced = advance_game();

    int rc = 0;
    if (dirty || ui.changed_buttons) {
        if (dirty) ui.changed_buttons = 0; /* A page or audio change needs a full paint. */
        rc = nes_paint(surface, &ui, &nes);
        ui.changed_buttons = 0;
        dirty = 0;
    } else if (advanced)
        rc = aster_surface_flush(surface, nes.pixels, VIEW_X, VIEW_Y, 256, 240, 256);
    if (rc < 0) {
        aster_errfmt("nes display error rc=%d\n", rc);
        aster_app_exit(rc);
    }
}

ASTER_APP_EXPORT void aster_app_pause(void)
{
    sound_close();
    release_keys();
    if (file || directory) page(HOME, NULL);
}

ASTER_APP_EXPORT void aster_app_resume(void)
{
    if (ui.page == PLAY) sound_open();
    dirty = 1;
}

ASTER_APP_EXPORT void aster_app_stop(void)
{
    close_files();
    sound_close();
}

ASTER_APP_EXPORT void aster_app_destroy(void)
{
    aster_app_stop();
    if (surface) aster_surface_destroy(surface);
    surface = 0;
}
