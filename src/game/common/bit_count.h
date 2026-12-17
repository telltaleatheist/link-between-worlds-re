// Bit counting in the game's own code. Each starts from its address (USA build).
#ifndef ALBW_GAME_COMMON_BIT_COUNT_H
#define ALBW_GAME_COMMON_BIT_COUNT_H

#include <cstdint>

namespace albw {

// 0x0048ACAC: how many bits of x are set from bit 0 up to bit n, counted the classic way (pairs, nibbles, bytes). The
// mask is (1 << n) - 1 | (1 << n) shifted as ARM's register shift does: only n's low byte counts, and from 32 up the
// shift gives 0 and the mask every bit (docs/arm-arithmetic.md, "Shifts by a register").
uint32_t count_bits_through(uint32_t x, uint32_t n);

}  // namespace albw

#endif
