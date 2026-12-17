#include "bit_count.h"

#include "../../crt/arm_arith.h"

namespace albw {

uint32_t count_bits_through(uint32_t x, uint32_t n) {   // 0x0048ACAC
    const uint32_t top = albw_lsl(1u, n);                 // lsl r1, r2, r1
    uint32_t v = x & ((top - 1u) | top);
    v = v - ((v >> 1) & 0x55555555u);
    v = (v & 0x33333333u) + ((v >> 2) & 0x33333333u);
    v = (v + (v >> 4)) & 0x0F0F0F0Fu;
    v = v + (v >> 8);
    v = v + (v >> 16);
    return v & 0x3Fu;
}

}  // namespace albw
