// Rotation matrices from three Euler angles. An angle is a 32-bit turn (0x100000000 is a full circle), turned into a sine and a
// cosine by the table at 0x006C3AB8 (angle_table_pair, 0x00115154). Two products of the three rotations are built, told apart by
// the angle whose sine stands alone in the matrix: the first has -sin y at row 2 column 0 ("pitch y"), the second -sin x at row 1
// column 2 ("pitch x"). With sx, cx, sy, cy, sz, cz the sines and cosines of the three angles (x, y, z), row by row:
//   pitch y:  cy*cz   sx*sy*cz - cx*sz   sx*sz + cx*cz*sy
//             cy*sz   cx*cz + sx*sy*sz   sy*cx*sz - sx*cz
//             -sy     sx*cy              cx*cy
//   pitch x:  cy*cz + sx*sy*sz   sx*sy*cz - cy*sz   cx*sy
//             cx*sz              cx*cz              -sx
//             sx*cy*sz - sy*cz   sy*sz + sx*cy*cz   cx*cy
// The 3x3 forms are nine floats; the 3x4 forms twelve, a row's last float being the translation. Each product is rounded on its
// own and then added (no fused multiply-add), in the order the code does it. A translation is copied as it is, after the matrix
// is written.
#ifndef ALBW_GAME_ENGINE_EULER_ANGLES_H
#define ALBW_GAME_ENGINE_EULER_ANGLES_H

#include <cstdint>

#include "mtx_math.h"

namespace albw {

void mtx33_from_euler_pitch_y(const SinCosTable& table, float out[9], uint32_t ax, uint32_t ay, uint32_t az);   // 0x00491624
void mtx33_from_euler_pitch_x(const SinCosTable& table, float out[9], uint32_t ax, uint32_t ay, uint32_t az);   // 0x00491338

// 3x4, translation zero: 0x00491E80 (pitch y). The translation column is written as +0.0.
void mtx34_from_euler_pitch_y(const SinCosTable& table, float out[12], uint32_t ax, uint32_t ay, uint32_t az);
// 3x4 with the angles read from three words at `angles` and the translation from three floats at `translation`:
// 0x0049216C (pitch y), 0x00491A18 (pitch x).
void mtx34_from_euler_pitch_y_translation(const SinCosTable& table, float out[12], const uint32_t angles[3], const float translation[3]);
void mtx34_from_euler_pitch_x_translation(const SinCosTable& table, float out[12], const uint32_t angles[3], const float translation[3]);

}  // namespace albw

#endif
