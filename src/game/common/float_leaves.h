// Small float routines of the game's own code that work on an object's memory or on numbers. Each starts from its address (USA build);
// floats follow the VFP: flush to zero, the default NaN (0x7FC00000) on every host, a float cut to an integer saturates and a NaN gives 0.
#ifndef ALBW_GAME_COMMON_FLOAT_LEAVES_H
#define ALBW_GAME_COMMON_FLOAT_LEAVES_H

#include <cstdint>

namespace albw {

// The float at +0x10 goes down by 300, 150 or 75, and the word at +0x1C becomes 60: by 300 at 0x002D3B08 and 0x002D3B94, by 150 at 0x002D3B54,
// 0x002D3B74, 0x002D3BB4, 0x002D3BD4 and 0x002D3BF4, by 75 at 0x002D3C14, 0x002D3C34 and 0x002D3C54.
void lower_value_by_300(uint8_t* self);
void lower_value_by_150(uint8_t* self);
void lower_value_by_75(uint8_t* self);
// Their body, on a native object's fields (the Player's +0x5F8: its +0x10 and +0x1C).
void lower_value(float& value, uint32_t& timer, float amount);

// 0x0051D134: the angle to the nearest of n equal steps of a turn (360 / n degrees, times 2^32 / 360 as 11930465.0, cut
// to an integer by 0x00114608); a step that cuts to 0 leaves it as it was. The divide is the runtime's unsigned one
// (0x00110710).
void round_angle(uint32_t& angle, int32_t n);

// 0x0037C320: when the byte at +0x48 is not zero, the floats at +0x40 and +0x44 are multiplied by scale, the byte at +0x49 becomes 1
// and the byte at +0x48 becomes 2.
void scale_pair_when_active(uint8_t* self, float scale);

// 0x0041F5E4: appends a vertex to the batch: the 16-byte slot at +0x88 + 16 * count (count: the byte at +0x30) gets the base at
// +0x5FC (x, y, z, weight at +0x608); each of the delta bytes at +0x5F8, +0x5F9, +0x5FA, and +0x5FB (when the weight is above 1)
// adds delta * 1/256, 1/16, 1/64 and 1/4 to its component; the count goes up by one (a byte, so 255 wraps to 0).
void append_vertex(uint8_t* self);

// 0x004F86FC: the square of (the float at +0x4C4 + x), stored at +0x84C, and the byte at +0x850 set to flag.
void set_squared_radius(uint8_t* self, float x, uint8_t flag);

// 0x00280948: the three floats at +0x458 get a scale from d = (float at +0x3D4) - (float at +0x468): 1.0 when d is at most 0, 1.2 from
// 5, and in between 1 + 0.2 * d / 5.
void set_scale_from_distance(uint8_t* self);

// 0x002B8AFC: the three floats at +0x4E4 get x + (1 - x) * 0.05, x being the first of them.
void ease_scale_toward_one(uint8_t* self);

// 0x0031A110: when the signed word at +0x420 is above 20, the byte at +0x7C4 becomes 1; otherwise the float at +0x478 moves a tenth of
// the way to 0.8 and the float at +0x3D4 goes down by 0.2.
void settle_value_478(uint8_t* self);

// 0x00224FB8: a score from a counter at +0x468 against k + 15: 0 when the counter is lower, the constant 0xFE93E93F below
// 50 past it, the float cut to an integer from 60 past it, and a ramp between.
int32_t counter_score(const uint8_t* self, int32_t k, float v);

// 0x00429F94: value * 60 rounded away from zero by adding or taking off 0.5, then cut to an integer.
int32_t round_times_60(float value);

// 0x0040D914: the float at +0xC4 becomes x, or 0 when x is below 0.
void set_nonnegative_c4(uint8_t* self, float x);

// 0x002AB1CC: for a of 14..17 and b not zero (a is not 30): a steps by b + 1, held at 17 at most and at (c ^ 1) + 14 at least, less one.
// Anything else comes back as it was.
uint8_t step_index(uint8_t a, int32_t b, int32_t c);

// 0x002F14EC: starts a turn: the float at +0xC70 becomes distance, the word at +0xC68 the low word of degrees * 2^32 / 360 cut to a
// 64-bit integer, the word at +0xC78 duration, +0xC7C 1 / duration (0 for 0) and the word at +0xC74 0.
void start_turn(uint8_t* self, float distance, float degrees, uint32_t duration);

// 0x0051D2CC: the integer moves toward target by (target - value) * rate, cut toward zero.
void chase_integer(uint32_t& value, int32_t target, float rate);

// 0x005142F8: the integer at +0x3E8 moves toward 0 by 0.18 of the way (chase_integer with target 0 and rate 0.18).
void chase_angle_toward_zero(uint8_t* self);

// 0x00489A8C: aims the float at +0x4 to reach a in steps of b: the word at +0x10 gets the number of steps (0 when already there).
void start_ramp(uint8_t* self, float a, float b);

// 0x001E5B90: sets the byte at +0x475 to v; the vector (a, b, c) goes to +0x478, +0x484, +0x490 and +0x49C, with +0x4A4 then c + d;
// the floats at +0x3DC and +0x3E0 become 0 and the one at +0x3E4 e.
void init_motion_vectors(uint8_t* self, uint8_t v, float a, float b, float c, float d, float e);

// 0x00407F88: the float at +0x3C becomes x, or 0 when x is below 0.
void set_nonnegative_3c(uint8_t* self, float x);

// 0x0068C7E0: the cubic Hermite value at x between (x0, y0, tangent t0) and (x1, y1, tangent t1).
float hermite_segment(float x, float x0, float y0, float t0, float x1, float y1, float t1);

// 0x0051D3EC: each of the four bytes of dst is the Hermite blend (hermite_segment) from the byte of p1 to the byte of p2 at t, cut to an integer and then to a byte.
void blend_bytes(uint8_t* dst, const uint8_t* p1, const uint8_t* p2, float t);

// 0x00688C34: `value` moved `step` toward `target`; true once it is there (also when the two do not compare).
bool step_toward(float& value, float target, float step);
// 0x0068C794: the same by `rate` of what is left, at least `minStep` and at most `maxStep`.
bool approach(float& value, float target, float rate, float minStep, float maxStep);

}  // namespace albw

#endif
