// A count of frames (1/60 s) split into the parts a time is shown in, as the player code does it (its callers are at
// 0x001CACAC and 0x002CB878). The object's layout is only what these read: a frame count at +0x2D8 and nine more at
// +0x10. Each starts from its address (USA build); the arithmetic is armcc's (docs/arm-arithmetic.md, "What armcc emitted").
#ifndef ALBW_GAME_PLAYER_FRAME_TIMES_H
#define ALBW_GAME_PLAYER_FRAME_TIMES_H

#include <cstdint>

namespace albw {

// 0x00523894: the hundredths of a second of the frame count at +0x2D8: frames x (1/60) x 100, converted to a 32-bit
// integer (toward zero, saturating), cut to 16 bits with its sign, then the remainder by 100 (C's, with the sign).
int32_t frame_count_hundredths(const uint8_t* self);

// 0x00523A1C: the seconds part (0-59) of the i-th of the nine frame counts at +0x10, or of 0 when i is 9 or more.
uint32_t frame_record_seconds(const uint8_t* self, uint32_t i);

// 0x00523BD0: the seconds part (0-59) of the frame count at +0x2D8.
uint32_t frame_count_seconds(const uint8_t* self);

}  // namespace albw

#endif
