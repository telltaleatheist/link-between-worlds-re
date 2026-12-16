// Small numeric helpers of the game's own code (not the runtime or the SDK) that take and return only numbers. Each starts from its
// address (USA build); integers wrap, floats follow the VFP, nothing is fused.
#ifndef ALBW_GAME_COMMON_NUMERIC_LEAVES_H
#define ALBW_GAME_COMMON_NUMERIC_LEAVES_H

#include <cstdint>

namespace albw {

// 0x003CC140: a float in about -2..2 to a 12-bit fixed-point code. (x + 2) x 2048 is folded into 0..4095: a value under 4096 gets
// 4096 added, one from 4096 to 8191 gets 4096 taken off, one at or over 8192 is held at 8191 first. Zero, an infinity and a NaN give 0.
uint32_t float_to_fixed12(float x);

// 0x004AD7A0: the cell of a 256-cell grid (8 by 32 units of 32) that the point (x, y) falls in: floor((x + 128) / 32) +
// 8 floor((y + 128) / 32), kept to a byte. A NaN counts as a negative non-integer and steps down by one.
uint32_t grid_cell_index(float x, float y);

// 0x003D32CC: a date (year, month 1-12, day) as a day number, 59 + the days since the start of a March-based year count. The year is
// counted from 2000 (a month of January or February belongs to the year before); the leap day is added for every year from 2000 on,
// and for a year before it only when it divides by 400, or by 4 and not by 100.
int32_t date_to_day_number(int32_t year, int32_t month, int32_t day);

// 0x00260C78: whether x lies in a span that may wrap, given three bounds a, b, c. When b is not above a the span is (b, a]. Otherwise it
// is [0, a], and also (b, c] when c is above b. The compares are the VFP's (a NaN follows the original's branch, never "true" by luck).
bool float_in_wrapped_span(float x, float a, float b, float c);

// 0x003239BC: the constant 0x140294 (0x80 + 0xA8 + 0x140000 + 0x16C), a size the enemy code asks for.
uint32_t size_constant_140294();

}  // namespace albw

#endif
