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

#endif
