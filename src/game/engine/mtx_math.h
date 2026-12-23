// The engine's matrix helpers, on arrays of 32-bit floats: a 3x3 matrix is nine floats, a 3x4 twelve (three rows of four, the last
// column the translation), a 4x4 sixteen, all row by row. Each function starts from its address (USA build). Each reads all of its
// inputs before it writes, so an output may be an input; products round on their own and are then added (no fused multiply-add).
// Moves of whole matrices keep the floats' bits as they are.
#ifndef ALBW_GAME_ENGINE_MTX_MATH_H
#define ALBW_GAME_ENGINE_MTX_MATH_H

#include <cstdint>

namespace albw {

struct SinCosTable;   // 256 rows of four floats, read from the player's code at 0x006C3AB8

// Whole-matrix moves and fills.
void mtx33_zero(float out[9]);                                          // 0x00115570
void mtx34_zero(float out[12]);                                         // 0x0011591C
void mtx34_identity(float out[12]);                                     // 0x0011593C
void mtx44_zero(float out[16]);                                         // 0x00115B14
void mtx44_identity(float out[16]);                                     // 0x00115B3C
void mtx33_from_mtx34(float out[9], const float m[12]);                 // 0x001151D8: the left three columns
void mtx34_from_mtx33_translation(float out[12], const float m[9], const float t[3]);   // 0x001151F8
void mtx44_from_mtx34_row(float out[16], const float m[12], const float row[4]);        // 0x00115234 (bottom row given)
void mtx44_from_mtx33_translation_row(float out[16], const float m[9], const float t[3], const float row[4]);   // 0x00115244
void mtx34_transpose_rotation(float out[12], const float m[12]);        // 0x001158E0: transposed 3x3, zero translation
void mtx44_transpose(float m[16]);                                      // 0x00115A90: in place

// The 3DS shader-constant layout: the rows of a 3x4 (or 4x4) matrix go out last column first, after a word the caller supplies at
// index 1 (the word is stored as it is).
void mtx34_to_shader_constants(uint32_t out[13], const float m[12], uint32_t word);   // 0x001150CC
void mtx44_to_shader_constants(uint32_t out[17], const float m[16], uint32_t word);   // 0x00115108

// 0x00491D78: a 3x4 that scales, then turns by `turn` (radians about x, then y, then z), then moves. 0x0068B134: one
// that scales, then moves.
void mtx34_from_srt(float out[12], const float scale[3], const float turn[3], const float move[3]);
void mtx34_from_scale(float out[12], const float scale[3], const float move[3]);

// Points and vectors by a 3x4: the first with the translation (0x00115074 and its copy 0x00115CA8), the second without it
// (0x00115D18), then a 3x3 by a vector (0x00115CE4).
void mtx34_transform_point(float out[3], const float m[12], const float v[3]);
void mtx34_transform_point_copy(float out[3], const float m[12], const float v[3]);
void mtx34_transform_vector(float out[3], const float m[12], const float v[3]);
void mtx33_transform_vector(float out[3], const float m[9], const float v[3]);

// 0x00115268: 2x2 product out = a b.
void mtx22_multiply(float out[4], const float a[4], const float b[4]);
// 0x0011549C: 3x3 product, 0x001157FC: 3x4 product (the translations added; 0x00114E74 is a copy of it, the same
// arithmetic in the same order), 0x00115960: 4x4 product.
void mtx33_multiply(float out[9], const float a[9], const float b[9]);
void mtx34_multiply(float out[12], const float a[12], const float b[12]);
void mtx44_multiply(float out[16], const float a[16], const float b[16]);

// 0x0011529C and 0x001153A0: the inverse of a 3x3 by its cofactors, or its transpose; a determinant that is zero (+0 or -0, after
// the VFP flushes a tiny one) gives the identity. 0x0011558C: the inverse of a 3x4's rotation with the translation carried
// through, 0x001156D4: the transposed inverse of its rotation with no translation; the identity again for a zero determinant.
void mtx33_inverse(float out[9], const float m[9]);
void mtx33_inverse_transpose(float out[9], const float m[9]);
void mtx34_inverse(float out[12], const float m[12]);
// 0x00114F58: the same inverse as 0x0011558C, but a zero determinant writes nothing and answers false.
bool mtx34_try_inverse(float out[12], const float m[12]);
void mtx34_inverse_transpose_rotation(float out[12], const float m[12]);

// 0x00491F5C: a 3x3 times a 3x4 (the 3x4's translation column carried through the product); 0x00492078: a 3x4 times a 3x3 (the left
// matrix's translation column copied as it is); 0x00492604: a 4x4 times a 3x4 (as if the 3x4 had a bottom row 0 0 0 1; the right
// column of each row sums its two products first and then adds the rest).
void mtx33_mul_mtx34(float out[12], const float a[9], const float b[12]);
void mtx34_mul_mtx33(float out[12], const float a[12], const float b[9]);
void mtx44_mul_mtx34(float out[16], const float a[16], const float b[12]);

// 0x00115154: a pair of values from a 32-bit angle: the top byte picks a table row, the low 24 bits (as a fraction of 2^24) go along the
// row's two slopes, each value being the row's value plus the fraction times its slope. 0x00115194 divides them.
void angle_table_pair(const SinCosTable& table, float* sin_out, float* cos_out, uint32_t angle);
float angle_table_tangent(const SinCosTable& table, uint32_t angle);   // 0x00115194: the first over the second
// 0x0048B5D4: the quaternion (x, y, z, w) of a turn by `angle` about `axis`, not made unit length: the axis times the
// table's sine of half the angle, and its cosine.
void quat_from_axis_angle(const SinCosTable& table, float out[4], const float axis[3], uint32_t angle);
// 0x0048B57C: the same with the angle in radians, by the library's sine and cosine.
void quat_from_axis_radians(float out[4], const float axis[3], float angle);

struct SinCosTable {
    float row[256][4];   // value a, slope a, value b, slope b
};

}  // namespace albw

#endif
