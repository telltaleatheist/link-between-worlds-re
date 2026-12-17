// The native side of tests/differential/test_arith_helpers.py: each helper of src/crt/arm_arith.h behind a C function that
// takes and returns words (floats as their bits), with the 3DS's float mode set around the call.
#include <cstdint>

#include "../../src/crt/arm_arith.h"

// A Windows DLL exports only what is marked.
#ifdef _WIN32
#define ALBW_X __declspec(dllexport)
#else
#define ALBW_X
#endif

// An exported function that switches the float mode must run its float operations between the two switches. The compiler
// does not know the switch (an inline asm) changes what a float operation does, so at -O2 it moves the operations out
// (clang on Linux put a multiply before the switch on and the add after the switch off, and the flush never happened);
// optnone keeps them in program order. The helpers it calls are still compiled with the test's own flags.
#define ALBW_XM ALBW_X __attribute__((optnone, noinline))

namespace {
struct Mode {
    uint64_t old;
    Mode() : old(albw_float_mode_set()) {}
    ~Mode() { albw_float_mode_put(old); }
};
}  // namespace

extern "C" {
ALBW_X uint32_t arith_shift(int kind, uint32_t x, uint32_t amount) {
    switch (kind) {
    case 0: return albw_lsl(x, amount);
    case 1: return albw_lsr(x, amount);
    default: return (uint32_t)albw_asr((int32_t)x, amount);
    }
}

ALBW_XM uint32_t arith_narrow(int kind, uint32_t bits) {
    Mode m;
    const float x = albw_f32_from_bits(bits);
    switch (kind) {
    case 0: return (uint32_t)(int32_t)albw_f32_to_s16(x);       // sign-extended, as sxth leaves it
    case 1: return albw_f32_to_u16(x);
    case 2: return (uint8_t)albw_f32_to_s8(x);                  // the byte strb stores
    case 3: return albw_f32_to_u8(x);
    case 4: return (uint16_t)albw_f32_to_s16(x);                // the halfword strh stores
    default: return (uint16_t)albw_f32_to_u16(x);
    }
}

ALBW_XM int arith_fcmp(int cond, uint32_t a, uint32_t b) {
    Mode m;
    const float x = albw_f32_from_bits(a), y = albw_f32_from_bits(b);
    switch (cond) {   // ARM's condition numbers
    case 0: return albw_fcmp_eq(x, y);
    case 1: return albw_fcmp_ne(x, y);
    case 2: return albw_fcmp_hs(x, y);
    case 3: return albw_fcmp_lo(x, y);
    case 4: return albw_fcmp_mi(x, y);
    case 5: return albw_fcmp_pl(x, y);
    case 6: return albw_fcmp_vs(x, y);
    case 7: return albw_fcmp_vc(x, y);
    case 8: return albw_fcmp_hi(x, y);
    case 9: return albw_fcmp_ls(x, y);
    case 10: return albw_fcmp_ge(x, y);
    case 11: return albw_fcmp_lt(x, y);
    case 12: return albw_fcmp_gt(x, y);
    default: return albw_fcmp_le(x, y);
    }
}

ALBW_X int arith_bits_cmp(int cond, uint32_t a, uint32_t b) {
    const float x = albw_f32_from_bits(a), y = albw_f32_from_bits(b);
    switch (cond) {   // the integer compares of the words: signed gt ge lt le, unsigned hi hs lo ls
    case 8: return albw_f32_bits(x) > albw_f32_bits(y);
    case 2: return albw_f32_bits(x) >= albw_f32_bits(y);
    case 3: return albw_f32_bits(x) < albw_f32_bits(y);
    case 9: return albw_f32_bits(x) <= albw_f32_bits(y);
    case 12: return albw_f32_bits_s(x) > albw_f32_bits_s(y);
    case 10: return albw_f32_bits_s(x) >= albw_f32_bits_s(y);
    case 11: return albw_f32_bits_s(x) < albw_f32_bits_s(y);
    default: return albw_f32_bits_s(x) <= albw_f32_bits_s(y);
    }
}

ALBW_XM uint32_t arith_recip(uint32_t c_bits) {    // the reciprocal's bits, as the helper rounds it
    Mode m;
    const float r = 1.0f / albw_f32_from_bits(c_bits);
    return albw_f32_bits(r);
}

ALBW_XM uint32_t arith_mul_recip(uint32_t x_bits, uint32_t c_bits) {
    Mode m;
    return albw_f32_bits(albw_f32_mul_recip(albw_f32_from_bits(x_bits), albw_f32_from_bits(c_bits)));
}

ALBW_XM int arith_fcmp_flags(int cond, uint32_t a, uint32_t b) {   // the same conditions through C++'s albw::arm_fcmp
    Mode m;
    const albw::ArmFlags f = albw::arm_fcmp(albw_f32_from_bits(a), albw_f32_from_bits(b));
    switch (cond) {
    case 0: return f.eq();
    case 1: return f.ne();
    case 2: return f.hs();
    case 3: return f.lo();
    case 4: return f.mi();
    case 5: return f.pl();
    case 6: return f.vs();
    case 7: return f.vc();
    case 8: return f.hi();
    case 9: return f.ls();
    case 10: return f.ge();
    case 11: return f.lt();
    case 12: return f.gt();
    default: return f.le();
    }
}

ALBW_XM uint32_t arith_vfp_mac(int kind, uint32_t d, uint32_t n, uint32_t mm) {   // 0 vmla, 1 vmls, 2 vnmls
    Mode m;
    const float x = albw_f32_from_bits(d), y = albw_f32_from_bits(n), z = albw_f32_from_bits(mm);
    switch (kind) {
    case 0: return albw_f32_bits(albw_vfp_mla(x, y, z));
    case 1: return albw_f32_bits(albw_vfp_mls(x, y, z));
    default: return albw_f32_bits(albw_vfp_nmls(x, y, z));
    }
}
}
