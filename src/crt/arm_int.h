/* 32-bit integer arithmetic as the 3DS's ARM code does it, in plain C++ (docs/native-objects.md, "Built to last"). */
#ifndef ALBW_CRT_ARM_INT_H
#define ALBW_CRT_ARM_INT_H

#include <stdint.h>

/* A u32's bits read as an s32, as the ARM's signed compares read a register. This cast is the one place a
   two's-complement target is assumed (defined from C++20 on; every compiler we build with does it already). */
static inline int32_t albw_s32_from_u32(uint32_t v) { return (int32_t)v; }

/* add, sub, mul and rsb #0 on s32: the result wraps at 32 bits. */
static inline int32_t albw_s32_add(int32_t a, int32_t b) { return albw_s32_from_u32((uint32_t)a + (uint32_t)b); }
static inline int32_t albw_s32_sub(int32_t a, int32_t b) { return albw_s32_from_u32((uint32_t)a - (uint32_t)b); }
static inline int32_t albw_s32_mul(int32_t a, int32_t b) { return albw_s32_from_u32((uint32_t)a * (uint32_t)b); }
static inline int32_t albw_s32_neg(int32_t a) { return albw_s32_from_u32(0u - (uint32_t)a); }

/* The runtime's signed divide (0x001104E4): the quotient truncated toward zero, the remainder with the dividend's sign.
   A divisor of 0 gives the quotient 0 and the dividend as the remainder (its handler 0x00110384 returns); INT32_MIN / -1
   gives INT32_MIN and 0. */
typedef struct {
    int32_t quotient, remainder;
} albw_s32_divmod_t;
static inline albw_s32_divmod_t albw_s32_divmod(int32_t a, int32_t b) {
    albw_s32_divmod_t r;
    if (b == 0) {
        r.quotient = 0;
        r.remainder = a;
    } else if (b == -1) {
        r.quotient = albw_s32_neg(a);
        r.remainder = 0;
    } else {
        r.quotient = a / b;
        r.remainder = a % b;
    }
    return r;
}

#endif
