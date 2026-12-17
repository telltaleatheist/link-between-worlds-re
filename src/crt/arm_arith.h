/* What armcc's code for the 3DS computes where C, built by clang, may not (docs/arm-arithmetic.md, "What armcc emitted").
 * C and C++. Each helper is tested against the instruction sequence itself in Unicorn (tests/differential/test_arith_helpers.py).
 *
 *  - Shifts by a variable amount: ARM's register shift takes the amount's low byte; from 32 up a logical shift gives 0 and
 *    an arithmetic one the sign. C leaves a shift of 32 or more undefined and the host shifts by the amount modulo 32.
 *    albw_lsl, albw_lsr, albw_asr.
 *  - A float to an 8- or 16-bit integer: armcc converts to 32 bits (vcvt.s32.f32 or vcvt.u32.f32: toward zero, saturating,
 *    NaN 0) and keeps the low bits (sxth, uxth, strh, strb). C leaves an out-of-range value undefined. albw_f32_to_s16,
 *    albw_f32_to_u16, albw_f32_to_s8, albw_f32_to_u8.
 *  - Float compares: after vcmpe, armcc's fast mode reads whichever condition it chose, without regard to NaN (an unordered
 *    compare sets NZCV 0011, so lt, le, hi, hs, ne and vs are true on it). albw_fcmp_<cond>(a, b) is vcmpe a, b then <cond>.
 *    A compare with a constant can also be an integer compare of the bit patterns: albw_f32_bits_s (signed) and
 *    albw_f32_bits (unsigned, arm_float.h) give the words armcc compared.
 *  - A division by a constant: armcc's fast mode multiplies by the rounded reciprocal where it can (vmul with the
 *    reciprocal's bits in the literal pool). albw_f32_mul_recip(x, c) is x * (1/c), the reciprocal rounded to a float first.
 *  - Multiply-accumulate: vmla, vmls and vnmls round the product, then add (no fused multiply-add on VFPv2). albw_vfp_mla,
 *    albw_vfp_mls, albw_vfp_nmls. In C++, albw::arm_fcmp gives a compare's flags as an albw::ArmFlags.
 */
#ifndef ALBW_CRT_ARM_ARITH_H
#define ALBW_CRT_ARM_ARITH_H

#include <stdint.h>

#include "arm_float.h"

#ifdef __cplusplus
extern "C" {
#endif

/* LSL, LSR, ASR by a register (the amount's low byte counts). */
static inline uint32_t albw_lsl(uint32_t x, uint32_t amount) { amount &= 0xFF; return amount >= 32 ? 0u : x << amount; }
static inline uint32_t albw_lsr(uint32_t x, uint32_t amount) { amount &= 0xFF; return amount >= 32 ? 0u : x >> amount; }
static inline int32_t albw_asr(int32_t x, uint32_t amount) {
    amount &= 0xFF;
    return amount >= 32 ? (x < 0 ? -1 : 0) : (int32_t)(x >> amount);
}

/* vcvt.s32.f32 or vcvt.u32.f32, then the low bits (sxth, uxth, strh, strb). */
static inline int16_t albw_f32_to_s16(float x) { return (int16_t)(uint16_t)(uint32_t)albw_f32_to_s32(x); }
static inline uint16_t albw_f32_to_u16(float x) { return (uint16_t)albw_f32_to_u32(x); }
static inline int8_t albw_f32_to_s8(float x) { return (int8_t)(uint8_t)(uint32_t)albw_f32_to_s32(x); }
static inline uint8_t albw_f32_to_u8(float x) { return (uint8_t)albw_f32_to_u32(x); }

/* A float's bits as the signed word a `cmp` reads. */
static inline int32_t albw_f32_bits_s(float x) { return (int32_t)albw_f32_bits(x); }

/* vcmpe.f32 a, b; vmrs APSR_nzcv, fpscr; then the condition. Flags: unordered 0011, less 1000, equal 0110, greater 0010. */
static inline unsigned albw_fcmp_nzcv(float a, float b) {
    if (a != a || b != b) return 0x3;
    if (a < b) return 0x8;
    if (a == b) return 0x6;
    return 0x2;
}
#define ALBW_N(f) (((f) >> 3) & 1)
#define ALBW_Z(f) (((f) >> 2) & 1)
#define ALBW_C(f) (((f) >> 1) & 1)
#define ALBW_V(f) ((f) & 1)
static inline int albw_fcmp_eq(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return ALBW_Z(f); }
static inline int albw_fcmp_ne(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return !ALBW_Z(f); }
static inline int albw_fcmp_hs(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return ALBW_C(f); }
static inline int albw_fcmp_lo(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return !ALBW_C(f); }
static inline int albw_fcmp_mi(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return ALBW_N(f); }
static inline int albw_fcmp_pl(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return !ALBW_N(f); }
static inline int albw_fcmp_vs(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return ALBW_V(f); }
static inline int albw_fcmp_vc(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return !ALBW_V(f); }
static inline int albw_fcmp_hi(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return ALBW_C(f) && !ALBW_Z(f); }
static inline int albw_fcmp_ls(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return !ALBW_C(f) || ALBW_Z(f); }
static inline int albw_fcmp_ge(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return ALBW_N(f) == ALBW_V(f); }
static inline int albw_fcmp_lt(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return ALBW_N(f) != ALBW_V(f); }
static inline int albw_fcmp_gt(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return !ALBW_Z(f) && ALBW_N(f) == ALBW_V(f); }
static inline int albw_fcmp_le(float a, float b) { unsigned f = albw_fcmp_nzcv(a, b); return ALBW_Z(f) || ALBW_N(f) != ALBW_V(f); }
#undef ALBW_N
#undef ALBW_Z
#undef ALBW_C
#undef ALBW_V

/* x / c as armcc's fast mode compiled it: a multiply by the reciprocal, rounded to a float first. */
static inline float albw_f32_mul_recip(float x, float c) {
    const float r = 1.0f / c;       /* rounded on its own, as armcc folded it into the literal pool */
    return x * r;
}

/* The VFP's multiply-accumulate family: the product is rounded first, then added (VFPv2 has no fused form). */
static inline float albw_vfp_mla(float d, float n, float m) { const float p = n * m; return d + p; }    /* vmla:  d + n*m */
static inline float albw_vfp_mls(float d, float n, float m) { const float p = n * m; return d - p; }    /* vmls:  d - n*m */
static inline float albw_vfp_nmls(float d, float n, float m) { const float p = n * m; return p - d; }   /* vnmls: n*m - d */

#ifdef __cplusplus
}

namespace albw {

/* For C++ ports that read several conditions from one compare: the flags vcmp or vcmpe leaves, as vmrs copies them
 * (albw_fcmp_nzcv), with the condition codes as methods. */
struct ArmFlags {
    bool n, z, c, v;
    bool hi() const { return c && !z; }
    bool hs() const { return c; }
    bool lo() const { return !c; }
    bool ls() const { return !c || z; }
    bool ge() const { return n == v; }
    bool lt() const { return n != v; }
    bool gt() const { return !z && n == v; }
    bool le() const { return z || n != v; }
    bool eq() const { return z; }
    bool ne() const { return !z; }
    bool mi() const { return n; }
    bool pl() const { return !n; }
    bool vs() const { return v; }
    bool vc() const { return !v; }
};
inline ArmFlags arm_fcmp(float a, float b) {
    const unsigned f = albw_fcmp_nzcv(a, b);
    return {((f >> 3) & 1) != 0, ((f >> 2) & 1) != 0, ((f >> 1) & 1) != 0, (f & 1) != 0};
}

}  // namespace albw
#endif

#endif
