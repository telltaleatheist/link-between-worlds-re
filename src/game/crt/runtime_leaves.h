// Small helpers of the game's C runtime and SDK that take and return only numbers. Each is the original function's work in plain
// C++: wrapping integers, the ARM core's shifts, the VFP's float rules, no fused multiply-adds. Every one starts with its address
// (USA build) and was run against the original code in Unicorn (tests/differential/test_leaves.py).
#ifndef ALBW_GAME_CRT_RUNTIME_LEAVES_H
#define ALBW_GAME_CRT_RUNTIME_LEAVES_H

#include <cstdint>

namespace albw {

// 0x00106348: a busy wait of `units` steps of two (r0 counts down by 2 while it stays above zero); returns where the count ended.
int32_t busy_wait_countdown(int32_t units);

// 0x00116224: 64-bit arithmetic shift right (the compiler's __aeabi_lasr): the value is hi:lo, the shift amount a register's low byte.
uint64_t shift_right_s64(uint32_t lo, uint32_t hi, uint32_t shift);

// 0x00114E20: the soft-float helper that normalizes a mantissa: counts the leading zeros of `mant` (31 when it is zero, the helper's
// binary search stops one short), and returns exponent - 31 - zeros, the shifted mantissa, and a zero low word.
struct NormalizedMantissa { int32_t exponent; uint32_t mantissa, low; };
NormalizedMantissa normalize_mantissa(int32_t exponent, uint32_t mant);

// 0x00691F18: float to unsigned 32-bit by the VFP's conversion (the argument arrives as bits in r0): NaN gives 0, out of range saturates.
uint32_t float_bits_to_u32(uint32_t float_bits);

// 0x00691F30: signed 64-bit integer (hi:lo) to float, rounded to nearest even; the result as bits.
uint32_t s64_to_float_bits(uint32_t lo, uint32_t hi);

// 0x00300180: unsigned 64-bit divide by 10 by shifts and adds (the quotient estimate n x 0.8 / 8, corrected by one when the
// remainder is 10 or more); a quotient whose estimate runs 64-bit-negative gives the estimate itself.
uint64_t divide_u64_by_10(uint64_t n);

// 0x0059090C and 0x00590D4C: the C library's ceilf and floorf, by the bits: the original raises the inexact flag with a sum
// against 1e30 and decides on the result; the values are those of the standard functions, with a tiny positive input giving 1.0 for
// ceil, a tiny negative giving -0.0 for ceil and -1.0 for floor, and -0.0 staying -0.0.
float game_ceilf(float x);
float game_floorf(float x);

}  // namespace albw

#endif
