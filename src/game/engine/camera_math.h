// The engine's camera and orientation helpers, on arrays of 32-bit floats (a 3x4 matrix is twelve floats, row by row, the last
// column the translation; a 4x4 sixteen). Each starts from its address (USA build). Each reads all of its inputs before it writes, so
// an output may be an input; products round on their own and are then added (no fused multiply-add).
#ifndef ALBW_GAME_ENGINE_CAMERA_MATH_H
#define ALBW_GAME_ENGINE_CAMERA_MATH_H

#include <cstdint>

namespace albw {

// 0x003E1B2C: the view matrix of a camera at `pos` looking at `target`, with `up`: the rows are the x, y and z axes, the last column
// the position taken onto them (negated).
void mtx34_look_at(float out[12], const float pos[3], const float up[3], const float target[3]);

// 0x003E1E9C: the perspective projection of the frustum with left, right, bottom, top at the near plane and the near and far
// distances (the original's argument order l, r, b, t, n, f); only the entries that are not zero are written.
void mtx44_frustum(float out[16], float l, float r, float b, float t, float n, float f);

// 0x003E18CC: the same matrix, then its first two rows turned by `mode` (the screen's orientation).
void mtx44_frustum_oriented(float out[16], uint32_t mode, float l, float r, float b, float t, float n, float f);

// 0x003E1A70: eight floats (two rows of four) turned by a quarter turn or flipped: mode 0 and 4 leave them, 2 negates them, 3 and
// the modes the original does not name (1, 5 and up) turn them the two ways it has.
void quad8_orient(float m[8], uint32_t mode);

// 0x003E1C24: the quaternion (x, y, z, w) of the rotation in a 3x4 matrix, by the largest of the trace and the diagonal.
void mtx34_to_quat(float q[4], const float m[12]);

// 0x00491C08: the same conversion again (a second copy of the code). 0x004914B4: from a 3x3 matrix.
void mtx34_to_quat_copy(float q[4], const float m[12]);
void mtx33_to_quat(float q[4], const float m[9]);

// 0x0048B620: the product of two quaternions (x, y, z, w).
void quat_multiply(float out[4], const float a[4], const float b[4]);

// 0x004918CC: the x, y and z columns of a 3x4's rotation scaled in place by sx, sy, sz.
void mtx34_scale_columns(float m[12], float sx, float sy, float sz);

// 0x001119F4: a 3x4 matrix copied (nothing is done when both are the same one).
void mtx34_copy(float out[12], const float in[12]);

// 0x00491404 and 0x00491B3C: the rotation matrix of a quaternion (x, y, z, w), as a 3x3 and as a 3x4 with a zero translation. The
// quaternion is not made unit length.
void quat_to_mtx33(float out[9], const float q[4]);
void quat_to_mtx34(float out[12], const float q[4]);

// 0x0049EEDC: the square of the distance from the point p to the segment seg (x0, y0, x1, y1). When `t_out` is not null it gets how far
// along the segment the nearest point is: 0 at the first end, 1 at the other.
float point_segment_distance2(const float p[2], const float seg[4], float* t_out);

}  // namespace albw

#endif
