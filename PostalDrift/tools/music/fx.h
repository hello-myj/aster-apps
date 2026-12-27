// Generated with res/snd/fx.bin by tools/music/effects.py
#pragma once

enum {
    FX_TAP, FX_BACK, FX_ERR, FX_COIN,
    FX_MAIL, FX_REV, FX_SKID, FX_BOOST,
    FX_CRASH, FX_GO, FX_COUNTIN, FX_STAR,
    FX_WIN, FX_LOSE, FX_UNLOCK, FX_JUMP,
    FX_NEAR, FX_TURN, FX_STAMP, FX_CHIME,
    FX_COUNT
};
#define FX_BYTES 340316u

// Byte offsets. Each slice includes a 44-byte PCM WAV header.
static const unsigned int fx_start[FX_COUNT + 1] = {
    0u, 4364u, 10140u, 18120u, 29364u,
    48020u, 64824u, 79068u, 105220u, 122948u,
    139840u, 147204u, 161800u, 214896u, 249340u,
    279768u, 294188u, 305388u, 312752u, 321308u,
    340316u,
};
