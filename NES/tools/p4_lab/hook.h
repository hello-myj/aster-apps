/* Compiled into the lab's runtime.c only. Never registered as a guest import. */
#pragma once
#include <wasm_export.h>
#include <stdint.h>
#define SVC_BENCH nes_lab_step
int32_t nes_lab_step(wasm_exec_env_t, uint32_t, uint32_t, uint32_t,
                     uint32_t, uint32_t, uint32_t);
