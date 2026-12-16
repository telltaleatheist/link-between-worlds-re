// Float interpolation helpers of the game's engine, taking and returning only floats. Each starts from its address (USA build) and
// repeats the original's order of operations: every multiply and add rounds on its own (no fused multiply-add).
#ifndef ALBW_GAME_ENGINE_INTERPOLATION_H
#define ALBW_GAME_ENGINE_INTERPOLATION_H

namespace albw {

// 0x003E19E8: cubic Hermite blend of p0 to p1 at t, with the tangents m0 and m1:
// p0 + h(t) (p1 - p0) + (t^3 - 2 t^2 + t) m0 + (t^3 - t^2) m1, where h = 3 t^2 - 2 t^3 as the original builds it.
float hermite_blend(float p0, float m0, float p1, float m1, float t);

// 0x00245484 and 0x002CEFDC (the same code twice): a lerp from a to b whose parameter goes through two smoothing passes (a Hermite
// weight with a zero start tangent and a 1.5 end tangent, then the 3 t^2 - 2 t^3 weight); t is divided by 1.0 first.
float smoothed_lerp(float a, float b, float t);

// 0x004BDFFC: how far an eased move has gone at time t, 0 to 1. The move runs from `start` to `end`, speeds up over `ramp_in` and
// slows down over `ramp_out` (a piecewise quadratic, the speed the same at the joins). Before the start it is 0, at the end or when
// the ramps do not fit in the move it is 1, and a result above 1.0 (by the sign-and-magnitude compare of its bits) is held at 1.
float eased_progress(float t, float start, float end, float ramp_in, float ramp_out);

}  // namespace albw

#endif
