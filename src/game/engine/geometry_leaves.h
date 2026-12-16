// Small geometry helpers on arrays of floats. Each function starts from its address (USA build); each reads all its inputs before it
// writes, so an output may overlap an input. Products round on their own before they are added (no fused multiply-add).
#ifndef ALBW_GAME_ENGINE_GEOMETRY_LEAVES_H
#define ALBW_GAME_ENGINE_GEOMETRY_LEAVES_H

namespace albw {

// 0x005500C0: which side of the segment a (its two points are floats 0..2 and 3..5) the end of the segment b (floats 3..5) lies on,
// looking down the y axis: the cross product, in x and z, of a's direction and the step from a's end to b's end. Positive and
// negative are the two sides; zero is on the line.
float segment_turn_xz(const float a[6], const float b[6]);

// 0x0068B294: the box around a center with the given full widths: out[0..2] is the lower corner, out[3..5] the upper one.
void box_from_center_size(float out[6], const float center[3], float size_x, float size_y, float size_z);

// 0x003FB540: a rotation about z, written into the left three columns of a 3x4 (row 0: v u 0, row 1: -u v 0, row 2: 0 0 1; the
// translation column is left alone), where (u, v) is the direction (m[1], m[5]) of the second column of the 3x4 `m`, scaled to
// length 1; (u, v) is (0, 1) when that column has no x or y.
void mtx34_z_rotation_of_column1(float out[12], const float m[12]);

// 0x003FBC88: the same rotation, from the direction of a x-y pair that is the second column of b multiplied from the left by rows 0
// and 1 of the 3x4 `a`: u = a[0]*b[1] + a[1]*b[5] + a[2]*b[9], v = a[4]*b[1] + a[5]*b[5] + a[6]*b[9], then scaled to length 1
// ((0, 1) when both are zero); row 0 is v u 0, row 1 is -u v 0 and row 2 is 0 0 1 as above.
void mtx34_z_rotation_of_product_column1(float out[12], const float a[12], const float b[12]);

}  // namespace albw

#endif
