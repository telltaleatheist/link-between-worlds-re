// The GPU commands that set the viewport, from a screen rectangle (0x00563A5C). The rectangle's x and y are the words at +0 and +4 and its
// width and height the words at +8 and +0xC. The ten words written are, in order, a register's data then its header (the PICA200's command
// format: the header holds the register, a byte mask and a count):
//   [0] 0x41 data: half the width as a 24-bit float   [1] header 0x00070041
//   [2] 0x42 data: two over the width as a 31-bit float, shifted left one   [3] header 0x000F0042
//   [4] 0x43 data: half the height as a 24-bit float  [5] header 0x00070043
//   [6] 0x44 data: two over the height, the same way  [7] header 0x000F0044
//   [8] 0x68 data: x in the low 16 bits, y in the high   [9] header 0x000F0068
// The conversions are the game's own, inline: a 32-bit float's exponent less 0x40 and its top 16 mantissa bits make the 24-bit one (a value
// whose exponent is below 0x40 becomes a signed zero), and its low 23 mantissa bits with the same exponent make the 31-bit one.
#ifndef ALBW_GAME_ENGINE_VIEWPORT_MATH_H
#define ALBW_GAME_ENGINE_VIEWPORT_MATH_H

#include <cstdint>

namespace albw {

// 0x00563A5C: `rect` is the 16-byte rectangle; out receives the ten words.
void viewport_commands(const uint8_t* rect, uint32_t out[10]);

// The two float conversions the function does inline, exposed so a test can work each on its own.
uint32_t viewport_f24(uint32_t float_bits);
uint32_t viewport_f31(uint32_t float_bits);

}  // namespace albw

#endif
