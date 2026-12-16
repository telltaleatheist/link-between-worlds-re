// Integer and floating-point operations of the 3DS's ARM11 core that C does not give the same way: register-specified shifts
// (the amount is the register's low byte), the flags a VFP compare sets and the condition codes read from them.
#ifndef ALBW_CRT_ARM_OPS_H
#define ALBW_CRT_ARM_OPS_H

#include <cstdint>

namespace albw {

// Shifts by a register: only the low byte of the amount counts. A logical shift of 32 or more gives 0; an arithmetic one gives the sign.
inline uint32_t arm_lsl(uint32_t x, uint32_t amount) { amount &= 0xFF; return amount >= 32 ? 0u : x << amount; }
inline uint32_t arm_lsr(uint32_t x, uint32_t amount) { amount &= 0xFF; return amount >= 32 ? 0u : x >> amount; }
inline uint32_t arm_asr(uint32_t x, uint32_t amount) {
    amount &= 0xFF;
    return amount >= 32 ? (uint32_t)((int32_t)x >> 31) : (uint32_t)((int32_t)x >> amount);
}

// The flags a VFP compare (vcmp, vcmpe) leaves in the FPSCR, as vmrs copies them to the core: unordered 0011, less 1000, equal 0110, greater 0010.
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
};
inline ArmFlags arm_fcmp(float a, float b) {
    if (a != a || b != b) return {false, false, true, true};
    if (a < b) return {true, false, false, false};
    if (a == b) return {false, true, true, false};
    return {false, false, true, false};
}

// The VFP's multiply-accumulate family: the product is rounded first, then added (not fused).
inline float vfp_mla(float d, float n, float m) { const float p = n * m; return d + p; }     // vmla:  d + n*m
inline float vfp_mls(float d, float n, float m) { const float p = n * m; return d - p; }     // vmls:  d - n*m
inline float vfp_nmls(float d, float n, float m) { const float p = n * m; return p - d; }    // vnmls: n*m - d

}  // namespace albw

#endif
