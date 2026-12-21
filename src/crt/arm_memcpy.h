// Where the C library's memcpy (0x0010E3C4) first touches its destination, for a copy whose destination is not
// mapped: the address of the instruction that faults. src/game/common/mem_copy.h has the copy itself, and
// memcpy_null_store_pc, the same answer for the other copy, 0x001163A0.
#ifndef ALBW_CRT_ARM_MEMCPY_H
#define ALBW_CRT_ARM_MEMCPY_H

#include <cstdint>

namespace albw {
namespace crt {

// The first instruction of 0x0010E3C4 that reads or writes `dst` for a copy of `count` bytes from `src` (both 3DS
// addresses); 0 when it touches nothing (`count` 0). Eight bytes or fewer are stored by size. More are first brought
// to a word boundary of `src` a byte (src odd) and then two bytes (src & 2); with `src` aligned, a `dst` that is not
// word aligned is read first (the bytes before it kept), and an aligned one is stored in blocks of 32 bytes, then 16,
// 8, 4, 2 and 1.
inline uint32_t memcpyFirstAccess(uint32_t dst, uint32_t src, uint32_t count) {
    switch (count) {
    case 0: return 0;
    case 1: return 0x0010E408;
    case 2: return 0x0010E43C;
    case 3: return 0x0010E3F0;
    case 4: return 0x0010E448;
    case 5: return 0x0010E458;
    case 6: return 0x0010E46C;
    case 7: return 0x0010E424;
    case 8: return 0x0010E480;
    default: break;
    }
    if (src & 1)
        return 0x0010E498;
    if (src & 2)
        return 0x0010E4AC;
    switch (dst & 3) {
    case 1: return 0x0010E534;
    case 2: return 0x0010E5D0;
    case 3: return 0x0010E66C;
    default: break;
    }
    if (count >= 0x20)
        return 0x0010E4D8;
    if (count & 0x10)
        return 0x0010E4EC;
    if (count & 8)
        return 0x0010E4F4;
    if (count & 4)
        return 0x0010E504;
    return (count & 2) ? 0x0010E518 : 0x0010E51C;
}

}  // namespace crt
}  // namespace albw

#endif
