// Sets of flag bits in the game's own code, each read or set by a shift by a register (docs/arm-arithmetic.md, "Shifts by
// a register"). Each starts from its address (USA build). The objects' layouts are only what these read.
#ifndef ALBW_GAME_COMMON_BIT_FLAGS_H
#define ALBW_GAME_COMMON_BIT_FLAGS_H

#include <cstdint>

namespace albw {

// 0x00259CC4: sets flag `bit` of the three words at +0x58, +0x5C and +0x60; -1 sets every flag, and anything else
// outside 0-63 does nothing. A quirk of the original: flags 32-63 copy the word at +0x5C over the one at +0x58 and set
// the bit there, so the second word is never changed and the third can only be filled by -1 (docs/discoveries.md).
void set_flag_of_96(uint8_t* self, int32_t bit);

// Whether bit i of a 256-bit set (eight words) is on: word i >> 5, bit i & 31. An i of 256 or more reads past the set,
// as the original does. The set is at +0x11C (0x0052A05C), +0x13C (0x0052A1B4) or +0x48 (0x00584A80).
bool flag_on_at_11c(const uint8_t* self, uint32_t i);
bool flag_on_at_13c(const uint8_t* self, uint32_t i);
bool flag_on_at_48(const uint8_t* self, uint32_t i);

// 0x0054D758: whether the bit of the mask word at +8 that the low five bits of `item`'s 16-bit value at +0x20 name is
// clear.
bool mask_bit_clear(const uint8_t* self, const uint8_t* item);

// 0x003CD95C: turns off flag *n of the sixteen in the global g_0071612C (a number of 16 or more does nothing); returns n.
uint32_t* clear_flag_0071612C(uint32_t* n);

}  // namespace albw

#endif
