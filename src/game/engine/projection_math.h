// The projection objects' matrix builders, on the object's own bytes (the struct is the game's, the fields are read where the game keeps
// them). A projection object has a vtable at +0, a dirty flag at +4, the base matrix (sixteen floats) at +8 and the finished matrix at +0x48,
// a pivot byte at +0x88 and two floats at +0x8c and +0x90 (the 3DS's z flip: -1 and 0 as the game starts them, 0x00715164, 0x00715168,
// 0x0071516C); a perspective one keeps its near plane at +0x94, far plane at +0x98, the field of view at +0x9c, its sine, cosine and tangent
// of half of it at +0xa0, +0xa4 and +0xa8, the aspect at +0xac and a lens shift at +0xb0 and +0xb4; the frustum and orthographic ones keep
// near, far, then bottom/top at +0x9c/+0xa0 and left/right at +0xa4/+0xa8. docs/cpu-render.md has the whole chain.
// Each builder rounds every product and sum on its own (no fused multiply-add), in the order the code does.
#ifndef ALBW_GAME_ENGINE_PROJECTION_MATH_H
#define ALBW_GAME_ENGINE_PROJECTION_MATH_H

#include <cstdint>

namespace albw {

// 0x0057F6C0: the perspective matrix from the object's near, far, tangent, aspect and lens shift: a frustum of height 2 * near * tan and
// width height * aspect, shifted by the lens shift (as fractions of the width and height).
void projection_perspective_matrix(const uint8_t* object, float out[16]);

// 0x0057EFC0: the frustum matrix from near, far and the four side values.
void projection_frustum_matrix(const uint8_t* object, float out[16]);

// 0x0057EAFC: the orthographic matrix from the same fields.
void projection_ortho_matrix(const uint8_t* object, float out[16]);

// 0x0057D3E0: the finished matrix from the base one: copied, then turned for the screen's pivot (0 and 6 up: left as it is; 1: the first two
// rows swapped with the first negated; 2: swapped with the second negated; 3: both negated; 4: the first negated; 5: the second negated), then
// the third row scaled by the object's +0x8c (the z flip) and the 0x90 term added into the third and fourth entries of that row.
void projection_finish_matrix(const uint8_t* object, float out[16], const float base[16], uint32_t pivot);

// 0x0049AFD0: the first two rows of a matrix swapped.
void mtx44_swap_first_rows(float m[16]);

}  // namespace albw

#endif
