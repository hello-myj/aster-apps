/* Dedicated P4C5 comparison image. Only runs the compiled-in synthetic ROM.
 * No guest instructions or guest pointers are passed into the native core. */
#include "hook.h"
#include "aster_idf_runtime.h"
#include "aster_platform.h"
#include <aster/aster.h>
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <string.h>
#include "../../src/nes.h"

static nes_t *machine;
int __real_aster_idf_run_installed(const char *, const char *, uint32_t);

int32_t nes_lab_step(wasm_exec_env_t env, uint32_t route, uint32_t pad, uint32_t samples,
                     uint32_t nbytes, uint32_t pixels, uint32_t length)
{
    if (!machine || route != ASTER_ROUTE(0xfffe, 1))
        return ASTER_ENOTSUP;
    wasm_module_inst_t module = wasm_runtime_get_module_inst(env);
    if (pad || nbytes != sizeof(machine->samples) || length != sizeof(machine->pixels) ||
        !samples || !pixels ||
        ((uint64_t)samples + nbytes > pixels && (uint64_t)pixels + length > samples) ||
        !wasm_runtime_validate_app_addr(module, samples, nbytes) ||
        !wasm_runtime_validate_app_addr(module, pixels, length))
        return ASTER_EINVAL;
    if (nes_frame(machine, 0))
        return ASTER_EIO;
    memcpy(wasm_runtime_addr_app_to_native(module, pixels), machine->pixels, length);
    memcpy(wasm_runtime_addr_app_to_native(module, samples), machine->samples, nbytes);
    return 0;
}

static int run_native(void)
{
    enum { FRAMES = 240 };
    const unsigned screen_bytes = 480 * 480 * 2;
    uint8_t *black = heap_caps_calloc(1, screen_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!black)
        return ASTER_ENOMEM;
    int rc = aster_plat_display_write_at(black, 0, 0, 480, 480, 480);
    heap_caps_free(black);
    if (rc)
        return rc;

    uint32_t core = 0, present = 0, fract = 0;
    int64_t start = esp_timer_get_time(), next = start, done = start;
    for (unsigned frame = 0; frame < FRAMES; frame++) {
        if (aster_idf_stop_is_requested())
            return ASTER_ECANCELLED;
        int64_t begin = esp_timer_get_time();
        int result = nes_frame(machine, 0);
        int64_t ready = esp_timer_get_time();
        if (result || aster_plat_display_write_at((uint8_t *)machine->pixels,
                                                 112, 120, NES_WIDTH, NES_HEIGHT, NES_WIDTH))
            return ASTER_EIO;
        done = esp_timer_get_time();
        core += (uint32_t)(ready - begin);
        present += (uint32_t)(done - ready);
        next += 1000000 / 60;
        fract += 1000000 % 60;
        if (fract >= 60) {
            next++;
            fract -= 60;
        }
        if (next < done) {
            next = done;
            fract = 0;
        }
        TickType_t wait = pdMS_TO_TICKS((uint32_t)((next - done) / 1000));
        vTaskDelay(wait ? wait : 1);
    }
    unsigned hash = nes_hash(machine), elapsed = (unsigned)((done - start + 500) / 1000);
    unsigned rate = (FRAMES * 100000 + elapsed / 2) / elapsed;
    printf("nes %s frames=%u core_ms=%u present_ms=%u elapsed_ms=%u fps=%u.%02u hash=%08x\n",
           hash == 0xe708183bu ? "PASS" : "FAIL", FRAMES, (unsigned)((core + 500) / 1000),
           (unsigned)((present + 500) / 1000), elapsed, rate / 100, rate % 100, hash);
    return hash == 0xe708183bu ? ASTER_OK : ASTER_ECORRUPT;
}

int __wrap_aster_idf_run_installed(const char *path, const char *id, uint32_t permissions)
{
    bool native = !strcmp(id, "aster.nes.lab.native");
    if (!native && strcmp(id, "aster.nes.lab.hybrid"))
        return __real_aster_idf_run_installed(path, id, permissions);
    const uint32_t caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    machine = heap_caps_malloc(sizeof(*machine), caps);
    uint8_t *rom = heap_caps_malloc(NES_DEMO_SIZE, caps);
    int rc = ASTER_ENOMEM;
    if (machine && rom) {
        nes_demo(rom);
        rc = nes_load(machine, rom, NES_DEMO_SIZE);
    }
    heap_caps_free(rom);
    if (!rc)
        rc = native ? run_native() : __real_aster_idf_run_installed(path, id, permissions);
    heap_caps_free(machine);
    machine = NULL;
    return rc;
}
