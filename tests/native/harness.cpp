// The host side of the differential tests: each example function called with the 3DS's floating-point mode set.
// The functions themselves are the repo's sources, built next to this file (tests/differential/native.py).
#include <cstdint>

#if defined(__aarch64__)
// FPCR bit 24 FZ (flush denormals to zero), bit 25 DN (default NaN): the same bits as the 3DS's FPSCR.
struct ArmFpMode {
    uint64_t saved;
    ArmFpMode() {
        __asm__ volatile("mrs %0, fpcr" : "=r"(saved));
        uint64_t m = saved | (1ull << 24) | (1ull << 25);
        __asm__ volatile("msr fpcr, %0" : : "r"(m));
    }
    ~ArmFpMode() { __asm__ volatile("msr fpcr, %0" : : "r"(saved)); }
};
#elif defined(__x86_64__)
// MXCSR bit 15 FTZ and bit 6 DAZ flush denormals; SSE has no default-NaN mode (the tests treat all NaNs alike).
#include <xmmintrin.h>
struct ArmFpMode {
    unsigned saved;
    ArmFpMode() {
        saved = _mm_getcsr();
        _mm_setcsr(saved | 0x8040u);
    }
    ~ArmFpMode() { _mm_setcsr(saved); }
};
#else
struct ArmFpMode {};
#endif

// The sources under test.
extern "C" void func_003E2298(void* out, const void* a, const void* b);
int func_00429F94(float value);
extern "C" int albw_f_00103CBC(unsigned char* s);

extern "C" {
void albw_t_cross(float* out, const float* a, const float* b) {
    ArmFpMode mode;
    func_003E2298(out, a, b);
}
int albw_t_round60(float value) {
    ArmFpMode mode;
    return func_00429F94(value);
}
int albw_t_strlen(unsigned char* s) {
    ArmFpMode mode;
    return albw_f_00103CBC(s);
}
}
