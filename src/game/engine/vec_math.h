// The engine's 2- and 3-component vector helpers, on arrays of 32-bit floats. Each starts from its address (USA build). Every
// function reads all of its inputs before it writes, so an output may be one of the inputs. Products round on their own and are then
// added (no fused multiply-add); a square root is the VFP's.
#ifndef ALBW_GAME_ENGINE_VEC_MATH_H
#define ALBW_GAME_ENGINE_VEC_MATH_H

namespace albw {

// 0x00115C14: v scaled to length 1 in place, unless its length is 0 or less (or a NaN passes the compare as unordered: it is left).
float vec2_normalize(float v[2]);
// 0x00115DC8: the same for three components; the length is the answer, either way.
float vec3_normalize(float v[3]);
// 0x00115C54, 0x00115C70, 0x00115C8C, 0x00115D54: out = a + b, a - b, a * b, a / b, each component.
void vec3_add(float out[3], const float a[3], const float b[3]);
void vec3_sub(float out[3], const float a[3], const float b[3]);
void vec3_mul(float out[3], const float a[3], const float b[3]);
void vec3_div(float out[3], const float a[3], const float b[3]);
// 0x00115D70: out = v * s.  0x00115D88: out = v * (1 / s), the reciprocal rounded once.  0x00115DAC: out = a + v * s.
void vec3_scale(float out[3], const float v[3], float s);
void vec3_scale_by_reciprocal(float out[3], const float v[3], float s);
void vec3_scale_add(float out[3], const float v[3], float s, const float a[3]);
// 0x00115E10: out = a x b.
void vec3_cross(float out[3], const float a[3], const float b[3]);

}  // namespace albw

#endif
