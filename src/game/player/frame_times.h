// A count of frames (1/60 s) split into the parts a time is shown in, as the player code does it (its callers are at
// 0x001CACAC, 0x002CB878 and 0x00372554), and the record's flags. The object's layout is only what these read: nine frame
// counts at +0x10, flag bytes at +0x34, +0x35 and +0x36, a frame count at +0x2D8 and another at +0x2DC. Each starts from
// its address (USA build); the arithmetic is armcc's (docs/arm-arithmetic.md, "What armcc emitted").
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

// 0x005239DC: the whole minutes of the i-th of the nine frame counts at +0x10, or of 0 when i is 9 or more.
uint32_t frame_record_minutes(const uint8_t* self, uint32_t i);

// Whole seconds of a frame count as a signed 16-bit number: frames x (1/60) converted to a 32-bit integer (toward zero,
// saturating), then cut to 16 bits with its sign, so from 32,768 seconds on (about 9 hours) it wraps negative.
int16_t frame_count_whole_seconds(const uint8_t* self);           // 0x005237A8: the count at +0x2D8
int16_t frame_count_whole_seconds_again(const uint8_t* self);     // 0x00523934: the same code as 0x005237A8
int16_t frame_record0_whole_seconds(const uint8_t* self);         // 0x00523910: the first of the nine at +0x10
int16_t second_count_whole_seconds(const uint8_t* self);          // 0x00523860: the count at +0x2DC; 0xFFFFFFFF (none) gives 0

// 0x00171888: stores v as the n-th of the nine frame counts and marks it: n 0-7 set bit n of +0x34, n 8 sets bit 0 of
// +0x36. n of 9 or more does nothing.
void set_frame_record(uint8_t* self, uint32_t n, uint32_t v);

// 0x00523774: whether frame count n is marked: bit n of +0x34 for n up to 7, bit n - 8 of +0x36 above (none from 40 on,
// where the register shift gives 0).
bool frame_record_marked(const uint8_t* self, uint32_t n);

// 0x0017247C: sets bit n of the flag byte at +0x35, for n 0-2.
void set_record_flag(uint8_t* self, uint32_t n);

// 0x00523ABC: whether bit i of the flag byte at +0x35 is set, by a register shift: none for i of 32-255, and i's low byte
// is all that counts.
bool record_flag(const uint8_t* self, uint32_t i);

}  // namespace albw

#endif
