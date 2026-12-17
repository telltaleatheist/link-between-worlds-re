// The float mode each thread of the program runs in (docs/arm-arithmetic.md, "Our program's threads").
//
// The game's threads all ran with the VFP in flush-to-zero, default-NaN, round-to-nearest mode, and albw_game is built with
// -fdenormal-fp-math=preserve-sign, which promises the compiler exactly that. So every thread that runs the game's code (today
// the main thread: the game loop, its sound sequencer and mixer) enters that mode first, through enter_game_float_mode.
// Threads that run none of the game's code (SDL's audio device callback) take the host's default mode instead, set
// explicitly: on Linux a new thread inherits its creator's mode, on macOS it starts in the default (measured, ALBW-96).
#ifndef ALBW_PLATFORM_SYSTEM_FLOAT_MODE_H
#define ALBW_PLATFORM_SYSTEM_FLOAT_MODE_H

#include <string>

#include "../../crt/arm_float.h"

namespace albw {

// Whether the calling thread flushes denormals as the 3DS's VFP does: the denormal 0x00400000 (half the smallest normal)
// times 3 gives 0 when the operand is flushed, and 1.5 times the smallest normal when not. Read through volatiles, so the
// compiler cannot fold it.
inline bool float_mode_flushes() {
    volatile float d = albw_f32_from_bits(0x00400000u);
    volatile float k = 3.0f;
    volatile float r = d * k;
    return albw_f32_bits(r) == 0;
}

// The 3DS's mode for the calling thread (albw_float_mode_set: FPCR FZ and DN on ARM64, MXCSR FTZ and DAZ on x86-64, round to
// nearest, no traps), then read back: false, with a message for the player in `why`, when the host did not take it.
inline bool enter_game_float_mode(std::string* why) {
    albw_float_mode_set();
    if (float_mode_flushes()) return true;
    if (why)
        *why = "This computer's processor did not switch to the 3DS's way of rounding very small numbers, so the game would "
               "not run exactly as it does on the 3DS. Stopping.";
    return false;
}

// The host's default mode for the calling thread: no flushing, round to nearest, every exception masked.
inline void enter_platform_float_mode() {
    const uint64_t m = albw_float_mode_get();
#if defined(__aarch64__)
    albw_float_mode_put(m & ~((1ull << 24) | (1ull << 25) | (3ull << 22)));   // FZ, DN off; RMode nearest
#else
    albw_float_mode_put((m | (0x3Full << 7)) & ~((1ull << 15) | (1ull << 6) | (3ull << 13)));   // FTZ, DAZ off; RC nearest
#endif
}

}  // namespace albw

#endif
