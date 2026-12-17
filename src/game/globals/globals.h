// The game's global variables that ported code reaches by name. Each holds no pointer and its address is never stored, so
// code reaches it the same way under every 64-bit plan (docs/64bit.md; the ALBW-102 ruling). Each starts at the original's
// load-time value (its .data word) until its initializer runs. Addresses are the USA build's.
#ifndef ALBW_GAME_GLOBALS_GLOBALS_H
#define ALBW_GAME_GLOBALS_GLOBALS_H

#include <cstdint>

namespace albw {

extern uint32_t g_00709A38;   // 0x00709A38: the fading wave's angle step per frame (0x00394E74); 0x27100000 once initialized
extern int64_t g_00709A40;    // 0x00709A40: -1 once initialized (upstream calls it an invalid id)
extern int64_t g_00709A48;    // 0x00709A48: 0 once initialized

// 0x005F3414: the start-up initializer of the three above (armcc's code for upstream's static members Tuning_00709A38,
// invalid_00709A40 and zero_00709A48).
void init_globals_005F3414();

}  // namespace albw

#endif
