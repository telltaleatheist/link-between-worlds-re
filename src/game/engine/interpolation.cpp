#include "interpolation.h"

#include "../../crt/arm_float.h"
#include "../../crt/arm_arith.h"

namespace albw {
// the original compares the float's bits as a signed integer with 1.0's (cmp r0, #0x3f800000; ble)
static float held_at_one(float v) {
    v = albw_f32_canon(v);   // a NaN is the VFP's default NaN, whose bits are above 1.0's, whatever sign the host gives one (arm_float.h)
    return (int32_t)albw_f32_bits(v) <= 0x3F800000 ? v : 1.0f;
}
}  // namespace albw

namespace albw {

float hermite_blend(float p0, float m0, float p1, float m1, float t) {   // 0x003E19E8
    const float two = 2.0f;
    float t2 = t * t;
    float t2_minus_t = albw_vfp_nmls(t, t, t);       // vnmls: t*t - t
    float t3_minus_t2 = t2_minus_t * t;
    t2 = albw_vfp_mls(t2, t3_minus_t2, two);         // t^2 - 2 (t^3 - t^2): the weight of p1
    const float tangent0 = t3_minus_t2 - t2_minus_t;  // t^3 - 2 t^2 + t
    float r = p0;
    r = albw_vfp_mls(r, t2, p0);
    r = albw_vfp_mla(r, t2, p1);
    r = albw_vfp_mla(r, tangent0, m0);
    r = albw_vfp_mla(r, t3_minus_t2, m1);
    return r;
}

float smoothed_lerp(float a, float b, float t) {   // 0x00245484, 0x002CEFDC
    const float zero = 0.0f, one = 1.0f, one_half = 1.5f, two = 2.0f;
    // first pass: the parameter u from a Hermite weight (start 0, end 1, tangents 0 and 1.5)
    float x = t / one;
    float x2 = x * x;
    float x2_minus_x = albw_vfp_nmls(x, x, x);
    float x3_minus_x2 = x2_minus_x * x;
    x2 = albw_vfp_mls(x2, x3_minus_x2, two);
    const float tangent = x3_minus_x2 - x2_minus_x;
    float acc = zero;
    acc = albw_vfp_mls(acc, x2, zero);
    acc = albw_vfp_mla(acc, x2, one);
    acc = albw_vfp_mla(acc, tangent, one_half);
    acc = albw_vfp_mla(acc, x3_minus_x2, zero);
    const float u = acc / one;
    // second pass: the weight 3 u^2 - 2 u^3 blends a to b
    float u2 = u * u;
    float u2_minus_u = albw_vfp_nmls(u, u, u);
    float u3_minus_u2 = u2_minus_u * u;
    u2 = albw_vfp_mls(u2, u3_minus_u2, two);
    const float u_tangent = u3_minus_u2 - u2_minus_u;
    float r = a;
    r = albw_vfp_mls(r, u2, a);
    r = albw_vfp_mla(r, u2, b);
    r = albw_vfp_mla(r, u_tangent, zero);
    r = albw_vfp_mla(r, u3_minus_u2, zero);
    return r;
}

float eased_progress(float t, float start, float end, float ramp_in, float ramp_out) {   // 0x004BDFFC
    const float zero = 0.0f, one = 1.0f, two = 2.0f;
    if (arm_fcmp(t, start).ls()) return zero;      // vmovls + bls: t <= start
    if (arm_fcmp(t, end).ge()) return one;
    const float span = end - start;
    const float x = t - start;
    if (arm_fcmp(ramp_in + ramp_out, span).gt()) return one;   // the ramps do not fit in the move
    const float inv = one / (albw_vfp_nmls(ramp_in, span, two) - ramp_out);   // 1 / (2 span - ramp_in - ramp_out)
    float r = zero;
    if (!arm_fcmp(ramp_in, zero).eq()) {
        if (!arm_fcmp(x, ramp_in).hi()) {          // inside the speed-up: inv x^2 / ramp_in
            float a = inv * x;
            a = a * x;
            return held_at_one(a / ramp_in);
        }
        r = inv * ramp_in;
    }
    if (!arm_fcmp(span - ramp_out, x).lt()) {      // cruising
        const float d = x - ramp_in;
        const float s = inv * two;
        return held_at_one(albw_vfp_mla(r, s, d));
    }
    // inside the slow-down
    const float c = span - ramp_in;
    const float s = inv * two;
    const float e = c - ramp_out;
    r = albw_vfp_mla(r, s, e);
    if (!arm_fcmp(ramp_out, zero).eq()) {
        r = albw_vfp_mla(r, inv, ramp_out);
        if (!arm_fcmp(span, x).le()) {
            const float rem = span - x;
            float q = inv * rem;
            q = q * rem;
            q = q / ramp_out;
            r = r - q;
        }
    }
    return held_at_one(r);
}

}  // namespace albw
