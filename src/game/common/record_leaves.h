// Small routines of the game's own code that read or clear fields of a record in memory, and the string hash. Each starts from its
// address (USA build); integers wrap.
#ifndef ALBW_GAME_COMMON_RECORD_LEAVES_H
#define ALBW_GAME_COMMON_RECORD_LEAVES_H

#include <cstdint>

namespace albw {

// 0x0056B678: self holds an offset at +4 to an entry (a count, then up to four words); out gets the entry's first four words, each
// one 0xFFFFFFFF when the count does not reach it.
void read_entry_words(const uint8_t* self, uint8_t* out);

// 0x0040D0F0: when the byte at +0x10E is set, clears it and zeroes five word arrays (at +0x44 and +0x54 by 4, +0x64 and +0x68 by 8,
// +0x84 by 4) for as many entries as the byte at +0x10D says. The word at +0x64 + 8 * 21 is the one at +0x10C, which holds that count: an
// object with 22 or more entries zeroes its own count on its 22nd entry, so no more than 22 entries are ever cleared.
void clear_entry_arrays(uint8_t* self);

// 0x0011F198: the string's hash (h = h * 1170 + the byte as a signed char, over each byte up to the zero), modulo mod. A mod of 0
// gives the hash itself: the runtime's unsigned divide returns the dividend as the remainder (its zero hook, 0x00110384, does nothing).
uint32_t string_hash_mod(const int8_t* s, uint32_t mod);

}  // namespace albw

#endif
