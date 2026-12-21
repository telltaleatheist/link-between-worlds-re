// The C library's string compares and the bounded format the layout code uses, as the game's runtime has them.
#ifndef ALBW_GAME_CRT_C_STRING_H
#define ALBW_GAME_CRT_C_STRING_H

#include <cstdint>

namespace albw {

// 0x0010FBAC, strcmp, and 0x0011629C, strncmp: the host's (FIX (A), docs/fixes.md). The original's value when the texts
// differ depends on its path: both addresses 4-aligned compare a word at a time and return a rotated difference, any
// other the byte path's difference. Only the sign is the standard's, and every caller ported tests the value only
// against 0, which the host's gives the same.
int32_t gameStrcmp(const char* a, const char* b);
int32_t gameStrncmp(const char* a, const char* b, uint32_t n);

// 0x003E6AA8: `format` and what follows into `out`, at most `capacity` bytes, cut to `limit` + 1 when that is smaller
// (an unsigned compare). The C runtime's vsnprintf (0x0010013C) is the host's (FIX (A), docs/fixes.md).
int32_t boundedFormat(char* out, uint32_t capacity, uint32_t limit, const char* format, ...);

}  // namespace albw

#endif
