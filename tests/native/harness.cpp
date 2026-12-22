// The host side of the differential tests: each example function called with the 3DS's floating-point mode set.
// The functions under test are the repo's sources and helpers, built next to this file (tests/differential/native.py).
#include <cstdint>

#include "../../src/crt/arm_float.h"

// Calls f with the 3DS's float mode set and restores the thread's own after. Everything a function here works out in that mode
// goes through it: the compiler knows nothing of what the mode changes, so arithmetic written between the two switches can be
// moved out of them (g++ put a multiply after the second). f is read from a volatile, so the call is to a function the compiler
// can't see, and it stays between them.
template <class R, class... P, class... A>
R in_arm_mode(R (*f)(P...), A... args) {
    struct Mode {
        uint64_t saved = albw_float_mode_set();
        ~Mode() { albw_float_mode_put(saved); }
    };
    R (*volatile call)(P...) = f;
    const Mode mode;
    return call(args...);
}

// A Windows DLL exports only what is marked: the test functions below are the library's entry points.
#ifdef _WIN32
#define ALBW_T __declspec(dllexport)
#else
#define ALBW_T
#endif

// The sources under test.
extern "C" void func_003E2298(void* out, const void* a, const void* b);
extern "C" int albw_f_00103CBC(unsigned char* s);

namespace {

// The cross product with every result made canonical: the VFP's NaN pattern on every host.
void cross_canon(float* out, const float* a, const float* b) {
    func_003E2298(out, a, b);
    for (int i = 0; i < 3; i++) out[i] = albw_f32_canon(out[i]);
}

// 0x00429F94: seconds to frames. The original's source casts with a plain (s32); this is the same with the helper.
int round60(float value) {
    value *= 60.0f;
    if (value >= 0.0f) value += 0.5f; else value -= 0.5f;
    return albw_f32_to_s32(value);
}

// One conversion by form number; the input and the result are bit patterns (a float in the low 32 bits).
//  0 f32->s32  1 f32->u32  2 f64->s32  3 f64->u32  4 s32->f32  5 u32->f32  6 s32->f64  7 f32->f64  8 f64->f32
uint64_t conv(int form, uint64_t in) {
    switch (form) {
    case 0: return (uint32_t)albw_f32_to_s32(albw_f32_from_bits((uint32_t)in));
    case 1: return albw_f32_to_u32(albw_f32_from_bits((uint32_t)in));
    case 2: return (uint32_t)albw_f64_to_s32(albw_f64_from_bits(in));
    case 3: return albw_f64_to_u32(albw_f64_from_bits(in));
    case 4: return albw_f32_bits((float)(int32_t)in);
    case 5: return albw_f32_bits((float)(uint32_t)in);
    case 6: return albw_f64_bits((double)(int32_t)in);
    case 7: return albw_f64_bits(albw_f64_from_f32(albw_f32_from_bits((uint32_t)in)));
    case 8: return albw_f32_bits(albw_f32_from_f64(albw_f64_from_bits(in)));
    }
    return 0;
}

// A single or double product (harness_products, and plain_casts.py: where a tiny result is flushed).
uint32_t fmul(uint32_t a, uint32_t b) { return albw_f32_bits(albw_f32_from_bits(a) * albw_f32_from_bits(b)); }
uint64_t dmul(uint64_t a, uint64_t b) { return albw_f64_bits(albw_f64_from_bits(a) * albw_f64_from_bits(b)); }

// Plain C++ casts, no helper: what a port written without the rule gets (the rule's own test shows them differing).
uint64_t plain(int form, uint64_t in) {
    switch (form) {
    case 0: return (uint32_t)(int32_t)albw_f32_from_bits((uint32_t)in);
    case 1: return (uint32_t)albw_f32_from_bits((uint32_t)in);
    }
    return 0;
}

}  // namespace

extern "C" {
ALBW_T void albw_t_cross(float* out, const float* a, const float* b) { in_arm_mode(func_003E2298, out, a, b); }
ALBW_T void albw_t_cross_canon(float* out, const float* a, const float* b) { in_arm_mode(cross_canon, out, a, b); }
ALBW_T int albw_t_round60(float value) { return in_arm_mode(round60, value); }
ALBW_T int albw_t_strlen(unsigned char* s) { return in_arm_mode(albw_f_00103CBC, s); }
ALBW_T uint64_t albw_t_conv(int form, uint64_t in) { return in_arm_mode(conv, form, in); }
ALBW_T uint32_t albw_t_fmul(uint32_t a, uint32_t b) { return in_arm_mode(fmul, a, b); }
ALBW_T uint64_t albw_t_dmul(uint64_t a, uint64_t b) { return in_arm_mode(dmul, a, b); }
ALBW_T uint64_t albw_t_plain(int form, uint64_t in) { return in_arm_mode(plain, form, in); }
}
