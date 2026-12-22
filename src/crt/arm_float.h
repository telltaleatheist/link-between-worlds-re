/* The 3DS's floating-point arithmetic on a modern host (docs/arm-arithmetic.md).
 *
 * The game's threads all ran with FPSCR 0x03000000: round to nearest, flush-to-zero, default NaN, no traps
 * (0x00106318). albw_float_mode_set() puts the calling thread in that mode on an ARM64 or x86-64 host; every thread
 * that runs game arithmetic calls it first (the main thread and each thread our thread start creates).
 *
 * What the host still does differently, and the helpers for it:
 *  - float to int: C casts are undefined out of range and for NaN, and x86-64's cvttss2si gives 0x80000000 for all of
 *    them. The VFP saturates and gives 0 for NaN. Use albw_f32_to_s32, albw_f32_to_u32, albw_f64_to_s32,
 *    albw_f64_to_u32 for every cast of a float or double to a 32-bit integer.
 *  - float and double conversions: the VFP flushes a denormal input or result to zero (FZ) and returns the default
 *    NaN for a NaN input (DN). albw_f64_from_f32 and albw_f32_from_f64 do both on every host.
 *  - NaN: x86-64 has no default-NaN mode. A NaN made by an invalid operation (0/0, inf-inf) has its sign bit set
 *    there (0xFFC00000), and a NaN input's payload is passed through; on the VFP the result is always 0x7FC00000.
 *    albw_f32_canon and albw_f64_canon give the VFP's pattern; use them where a float's bit pattern can be seen
 *    (a bit cast to an integer, a float written to a save or sent to a peer, a memcmp).
 * Integer to float casts, + - / and sqrt give the VFP's result on both hosts once the mode is set. So does * but for one
 * known x86-64 divergence: the VFP (and ARM64) decide a result is too small before rounding and flush it to zero; SSE
 * decides after rounding. A product whose exact size is short of the smallest normal number (FLT_MIN) by 2^-151 or less is
 * 0 on the 3DS and FLT_MIN on x86-64 (plain_casts.py shows it); so is a double cut to a single, which albw_f32_from_f64
 * handles. A square, and a product with most constants, can't land there. albw_f32_mul_fz (arm_mul_fz.h) gives the VFP's
 * product; the plain ones left in the game's code are accepted ("Flush to zero after rounding" in the doc).
 */
#ifndef ALBW_CRT_ARM_FLOAT_H
#define ALBW_CRT_ARM_FLOAT_H

#include <stdint.h>
#include <string.h>

#if defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* The calling thread's float control state, as one word: FPCR on ARM64, MXCSR on x86-64. */
static inline uint64_t albw_float_mode_get(void) {
#if defined(__aarch64__)
    uint64_t v;
    __asm__ volatile("mrs %0, fpcr" : "=r"(v));
    return v;
#elif defined(__x86_64__) || defined(_M_X64)
    return _mm_getcsr();
#else
#error "albw_float_mode: only ARM64 and x86-64 hosts are supported"
#endif
}

static inline void albw_float_mode_put(uint64_t v) {
#if defined(__aarch64__)
    __asm__ volatile("msr fpcr, %0" : : "r"(v));
#elif defined(__x86_64__) || defined(_M_X64)
    _mm_setcsr((unsigned)v);
#endif
}

/* The 3DS's mode for the calling thread. Returns the state it replaced (albw_float_mode_put restores it). */
static inline uint64_t albw_float_mode_set(void) {
    uint64_t old = albw_float_mode_get();
#if defined(__aarch64__)
    /* FZ (24) and DN (25) on; RMode (23:22) = nearest; the trap enables (8..12, 15) off. */
    uint64_t v = (old | (1ull << 24) | (1ull << 25)) & ~((3ull << 22) | (0x1Full << 8) | (1ull << 15));
#else
    /* FTZ (15) and DAZ (6) on; RC (14:13) = nearest; all exceptions masked (12:7); no default-NaN mode exists. */
    uint64_t v = (old | (1ull << 15) | (1ull << 6) | (0x3Full << 7)) & ~(3ull << 13);
#endif
    albw_float_mode_put(v);
    return old;
}

static inline uint32_t albw_f32_bits(float x) { uint32_t b; memcpy(&b, &x, 4); return b; }
static inline float albw_f32_from_bits(uint32_t b) { float x; memcpy(&x, &b, 4); return x; }
static inline uint64_t albw_f64_bits(double x) { uint64_t b; memcpy(&b, &x, 8); return b; }
static inline double albw_f64_from_bits(uint64_t b) { double x; memcpy(&x, &b, 8); return x; }

/* VCVT.S32.F32 and its kin: round toward zero, saturate, NaN gives 0. */
static inline int32_t albw_f32_to_s32(float x) {
    if (x != x) return 0;
    if (x >= 2147483648.0f) return INT32_MAX;
    if (x <= -2147483648.0f) return INT32_MIN;
    return (int32_t)x;
}
static inline uint32_t albw_f32_to_u32(float x) {
    if (x != x) return 0;
    if (x >= 4294967296.0f) return UINT32_MAX;
    if (x < 1.0f) return 0; /* below 1 in magnitude or negative */
    return (uint32_t)x;
}
static inline int32_t albw_f64_to_s32(double x) {
    if (x != x) return 0;
    if (x >= 2147483648.0) return INT32_MAX;
    if (x <= -2147483648.0) return INT32_MIN;
    return (int32_t)x;
}
static inline uint32_t albw_f64_to_u32(double x) {
    if (x != x) return 0;
    if (x >= 4294967296.0) return UINT32_MAX;
    if (x < 1.0) return 0;
    return (uint32_t)x;
}

/* The default NaN, and a NaN made canonical. */
static inline float albw_f32_canon(float x) { return x != x ? albw_f32_from_bits(0x7FC00000u) : x; }
static inline double albw_f64_canon(double x) { return x != x ? albw_f64_from_bits(0x7FF8000000000000ull) : x; }

/* VCVT.F64.F32 and VCVT.F32.F64 with FZ and DN: denormals in and out become zeros of the same sign, NaN becomes the
 * default NaN. */
static inline double albw_f64_from_f32(float x) {
    uint32_t b = albw_f32_bits(x);
    if ((b & 0x7F800000u) == 0) return albw_f64_from_bits((uint64_t)(b & 0x80000000u) << 32); /* zero or denormal */
    return albw_f64_canon((double)x);
}
static inline float albw_f32_from_f64(double x) {
    uint64_t b = albw_f64_bits(x);
    /* Flush-to-zero acts on the exact value, before rounding: anything under the single's smallest normal number
     * (0x3810000000000000 as a double) is a zero, even a value that would round up to it. */
    if ((b & 0x7FFFFFFFFFFFFFFFull) < 0x3810000000000000ull) return albw_f32_from_bits((uint32_t)(b >> 32) & 0x80000000u);
    return albw_f32_canon((float)x);
}

#ifdef __cplusplus
}
#endif
#endif
