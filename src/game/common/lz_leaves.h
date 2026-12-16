// Byte and word helpers of the game's own code that work on plain buffers. Each starts from its address (USA build).
#ifndef ALBW_GAME_COMMON_LZ_LEAVES_H
#define ALBW_GAME_COMMON_LZ_LEAVES_H

#include <cstddef>
#include <cstdint>

namespace albw {

// 0x00115E38: unpacks the game's LZ data into `dst` and gives back the unpacked size. The packed block has a 16-byte header whose
// second word is the unpacked size (stored big-endian); then groups of eight items, each led by a flag byte (the top bit first): a
// set bit is one literal byte, a clear one a copy of 3 to 273 bytes from 1 to 4096 bytes back in the output (the two bytes
// `nnnn dddd dddddddd`: nnnn + 2 bytes, or when nnnn is 0 a third byte + 18; the distance is d + 1), copied byte by byte so a copy may
// run over its own output. FIX (A): the original loops until the count reaches exactly zero, so a copy that overshoots the stated size
// runs on past the end of `dst`; here the unpacking stops at the stated size. A copy from before the start of `dst` reads zeros.
uint32_t lz_decompress(uint8_t* dst, const uint8_t* src);

// 0x0010F8B8: stores `value` in every word from `first` up to (not including) `last`.
void fill_words(uint32_t* first, uint32_t* last, uint32_t value);

}  // namespace albw

#endif
