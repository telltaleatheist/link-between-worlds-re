// Two slots of a value and a position that the enemy code fills (28 calls, most from its functions). Each starts from its
// address (USA build). The layout is only what this writes: two 16-byte slots at +0x748 (a float, then three floats) and
// a flag byte at +0x768.
#ifndef ALBW_GAME_ENEMIES_POINT_SLOTS_H
#define ALBW_GAME_ENEMIES_POINT_SLOTS_H

#include <cstdint>

namespace albw {

// 0x004F8864: fills slot index & 1 with `value` and the three floats at `position`, and sets bit `index` of the flag
// byte. The bit is a register shift of the whole index: from 8 up it falls outside the byte, from 32 it is 0, and only the
// index's low byte counts.
void set_point_slot(uint8_t* self, const uint8_t* position, uint32_t index, float value);

}  // namespace albw

#endif
