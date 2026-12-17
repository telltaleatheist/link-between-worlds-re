// Vector helpers of the game's own code that work on three floats in an object's memory. Each starts from its address (USA build);
// floats follow the VFP (flush to zero, the default NaN, nothing fused), so a NaN comes out as 0x7FC00000 on every host.
#ifndef ALBW_GAME_ENGINE_VEC_LEAVES_H
#define ALBW_GAME_ENGINE_VEC_LEAVES_H

#include <cstdint>

namespace albw {

// 0x00524898, 0x0052B2BC and 0x00551D70 (three copies of one routine): when out is not null, copies the three floats at +0x3D0 of self
// into out as they are and then writes y + 0.5 over out's y.
void copy_position_raised(const uint8_t* self, uint8_t* out);

// 0x003E1980: out = v / |v| when v's squared length is not zero (a NaN counts as not zero); otherwise out = a copy of fallback.
void normalize_or_copy(uint8_t* out, const uint8_t* v, const uint8_t* fallback);

// 0x0068A3EC: scales v to the given length and returns true when v's length is above zero; otherwise leaves v alone and returns
// whether length is zero.
bool set_vector_length(uint8_t* v, float length);

// 0x0068A458: writes in / |in| into out when |in| is above zero (out is left alone otherwise) and returns |in|.
float normalize_vector_into(uint8_t* out, const uint8_t* in);

// 0x0068A560: out = a + (b - a) * t, a component at a time.
void lerp_vector(uint8_t* out, const uint8_t* a, const uint8_t* b, float t);

// 0x003EE36C: the position at +0x44 moves by the velocity at +0x50.
void add_velocity(uint8_t* self);

// 0x0014D994: one step of a spring on (position, velocity) at p: d = vel + (target - pos) * rate; pos += d; vel = d * drag.
void spring_step(uint8_t* p, float target, float rate, float drag);

// 0x001215C0: copies the vectors at +0xC8 and +0xD4 to +0x1B0 and +0x1BC, stores their distance at +0xE4, copies the word at +0xE0 to
// +0xE8 and the vector at +0x1CC to +0x198.
void copy_segment_and_measure(uint8_t* self);

// 0x00689F5C: a curve of count (byte at +3 of curve) float values, sampled at x in 0..1 with linear interpolation. Below 0 gives the
// first value; at or past the last index the value at that index.
float sample_curve(const uint8_t* curve, const uint8_t* values, float x);

}  // namespace albw

#endif
