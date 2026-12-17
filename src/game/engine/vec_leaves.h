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

// 0x003E2298: out = a x b (the cross product), each component a product less a product, nothing fused.
void cross_product(uint8_t* out, const uint8_t* a, const uint8_t* b);

// 0x003FBE8C: like normalize_or_copy but out is left alone when the squared length is zero, and the answer is whether it wrote (1) or not (0).
int normalize_vector_to(uint8_t* out, const uint8_t* v);

// 0x00408794: unless the byte at +0x80 is set, the vector at +0x74 becomes v less the one at +0x68; then the one at +0x68 becomes v and the byte at +0x80 0.
void move_to_position(uint8_t* self, const uint8_t* v);

// 0x004916EC: out (3 by 3) = a (3 by 4, rows 16 bytes apart; its first three columns) times b (3 by 3), every element computed before any is stored.
void multiply_mtx34_mtx33(uint8_t* out, const uint8_t* a, const uint8_t* b);

// 0x00491AFC: the 12 floats at p are each multiplied by s.
void scale_twelve_floats(uint8_t* p, float s);

// 0x0068B200: grows the box (minimum at +0, maximum at +0xC) to hold the point v: a minimum above the point's component takes it, a maximum not above it takes it
// (so a NaN counts as not above for the minimum and as not above for the maximum, which takes the point's component).
void grow_bounds(uint8_t* box, const uint8_t* v);

}  // namespace albw

#endif
