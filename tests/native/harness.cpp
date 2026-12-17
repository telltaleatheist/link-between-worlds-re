// The host side of the differential tests: each example function called with the 3DS's floating-point mode set.
// The functions under test are the repo's sources and helpers, built next to this file (tests/differential/native.py).
#include <cstdint>

#include "../../src/crt/arm_float.h"

// Sets the 3DS's float mode for the scope of a call and restores the thread's own after.
struct ArmFpMode {
    uint64_t saved;
    ArmFpMode() : saved(albw_float_mode_set()) {}
    ~ArmFpMode() { albw_float_mode_put(saved); }
};

// A Windows DLL exports only what is marked: the test functions below are the library's entry points.
#ifdef _WIN32
#define ALBW_T __declspec(dllexport)
#else
#define ALBW_T
#endif

// The sources under test.
extern "C" void func_003E2298(void* out, const void* a, const void* b);
extern "C" int albw_f_00103CBC(unsigned char* s);

extern "C" {
ALBW_T void albw_t_cross(float* out, const float* a, const float* b) {
    ArmFpMode mode;
    func_003E2298(out, a, b);
}

// The cross product with every result made canonical: the VFP's NaN pattern on every host.
ALBW_T void albw_t_cross_canon(float* out, const float* a, const float* b) {
    ArmFpMode mode;
    func_003E2298(out, a, b);
    for (int i = 0; i < 3; i++) out[i] = albw_f32_canon(out[i]);
}

// 0x00429F94: seconds to frames. The original's source casts with a plain (s32); this is the same with the helper.
ALBW_T int albw_t_round60(float value) {
    ArmFpMode mode;
    value *= 60.0f;
    if (value >= 0.0f) value += 0.5f; else value -= 0.5f;
    return albw_f32_to_s32(value);
}

ALBW_T int albw_t_strlen(unsigned char* s) {
    ArmFpMode mode;
    return albw_f_00103CBC(s);
}

// One conversion by form number; the input and the result are bit patterns (a float in the low 32 bits).
//  0 f32->s32  1 f32->u32  2 f64->s32  3 f64->u32  4 s32->f32  5 u32->f32  6 s32->f64  7 f32->f64  8 f64->f32
ALBW_T uint64_t albw_t_conv(int form, uint64_t in) {
    ArmFpMode mode;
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

// A single or double product, with the 3DS's mode set (plain_casts.py: where a tiny result is flushed).
ALBW_T uint32_t albw_t_fmul(uint32_t a, uint32_t b) {
    ArmFpMode mode;
    volatile float x = albw_f32_from_bits(a), y = albw_f32_from_bits(b);
    return albw_f32_bits(x * y);
}
ALBW_T uint64_t albw_t_dmul(uint64_t a, uint64_t b) {
    ArmFpMode mode;
    volatile double x = albw_f64_from_bits(a), y = albw_f64_from_bits(b);
    return albw_f64_bits(x * y);
}

// Plain C++ casts, no helper: what a port written without the rule gets (the rule's own test shows them differing).
ALBW_T uint64_t albw_t_plain(int form, uint64_t in) {
    ArmFpMode mode;
    switch (form) {
    case 0: return (uint32_t)(int32_t)albw_f32_from_bits((uint32_t)in);
    case 1: return (uint32_t)albw_f32_from_bits((uint32_t)in);
    }
    return 0;
}
}
