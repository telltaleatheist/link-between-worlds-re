/* A float product the way the VFP rounds it with flush-to-zero on (docs/arm-arithmetic.md, arm_float.h): a result whose exact value is under the smallest normal
 * number is a zero, even when it would round up to that number. SSE decides after rounding, so on x86-64 the plain `a * b` gives the smallest normal number for
 * such a product; this gives the zero. Denormal inputs are zeros, as FZ reads them; a NaN takes the plain product. The exact product of two floats fits a double, so
 * the one rounding is the float conversion. */
#ifndef ALBW_CRT_ARM_MUL_FZ_H
#define ALBW_CRT_ARM_MUL_FZ_H

#include <math.h>
#include <stdint.h>

#include "arm_float.h"

static inline float albw_f32_mul_fz(float a, float b) {
    if (a != a || b != b) return a * b;
    if ((albw_f32_bits(a) & 0x7F800000u) == 0) a = copysignf(0.0f, a);
    if ((albw_f32_bits(b) & 0x7F800000u) == 0) b = copysignf(0.0f, b);
    const double p = (double)a * (double)b;
    if (fabs(p) < 1.1754943508222875e-38 /* FLT_MIN */) return copysignf(0.0f, (float)p);
    return (float)p;
}

#endif
