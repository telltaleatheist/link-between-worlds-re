// The runtime's float to 64-bit integer conversion (USA build), with the routine it calls for the cases that do not fit.
#ifndef ALBW_GAME_CRT_FLOAT_TO_S64_H
#define ALBW_GAME_CRT_FLOAT_TO_S64_H

#include <cstdint>

namespace albw {

// 0x00114608 (and 0x0011466C, 0x00114684 for the cases that do not fit): a float, given as its bits, cut toward zero to a 64-bit
// integer: low word in r0, high word in r1. From 2^63 up (and an infinity) the result is 0x7FFFFFFFFFFFFFFF, from below -2^63 down
// 0x8000000000000000, and any NaN gives 0.
uint64_t float_bits_to_s64(uint32_t bits);

}  // namespace albw

#endif
