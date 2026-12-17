/* 32-bit integer arithmetic as the 3DS's ARM code does it, in plain C++ (docs/native-objects.md, "Built to last"). */
#ifndef ALBW_CRT_ARM_INT_H
#define ALBW_CRT_ARM_INT_H

#include <stdint.h>

/* add on two s32: the sum wraps at 32 bits. The cast back to int32_t is the one place a two's-complement target is
   assumed (defined from C++20 on; every compiler we build with does it already). */
static inline int32_t albw_s32_add(int32_t a, int32_t b) { return (int32_t)((uint32_t)a + (uint32_t)b); }

#endif
