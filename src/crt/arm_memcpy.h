// Where the runtime's two copies first touch memory that is not mapped: the address of the instruction that faults,
// for a copy whose destination or source is missing (a null pointer, a block that was not made). Ours stops there
// (albw::originalFaults) so the tests can compare. The copies themselves are in src/game/common/mem_copy.h.
#ifndef ALBW_CRT_ARM_MEMCPY_H
#define ALBW_CRT_ARM_MEMCPY_H

#include <cstdint>

namespace albw {
namespace crt {

// Which side of a copy is not mapped.
enum class Missing { Dst, Src };

// 0x0010E3C4, the C library's memcpy (mem_cpy): the first instruction that reads or writes the `missing` side for a
// copy of `count` bytes from `src` to `dst` (3DS addresses); 0 when it touches nothing (`count` 0). Eight bytes or
// fewer are copied by size, each load before its store. More are first brought to a word boundary of `src` a byte
// (src odd) and then two bytes (src & 2); with `src` aligned, a `dst` that is not word aligned has its first word read
// (the bytes before it kept) before the source's words are loaded, eight at a time while 32 bytes remain, else one;
// an aligned `dst` is copied in blocks of 32 bytes, then 16, 8, 4, 2 and 1. More than 8 bytes and fewer than 32
// always have 16 or 8 among them, so the blocks of 4, 2 and 1 are never the first.
inline uint32_t memcpyFirstAccess(uint32_t dst, uint32_t src, uint32_t count, Missing missing = Missing::Dst) {
    const bool d = missing == Missing::Dst;
    switch (count) {
    case 0: return 0;
    case 1: return d ? 0x0010E408 : 0x0010E404;
    case 2: return d ? 0x0010E43C : 0x0010E438;
    case 3: return d ? 0x0010E3F0 : 0x0010E3E8;
    case 4: return d ? 0x0010E448 : 0x0010E444;
    case 5: return d ? 0x0010E458 : 0x0010E450;
    case 6: return d ? 0x0010E46C : 0x0010E464;
    case 7: return d ? 0x0010E424 : 0x0010E41C;
    case 8: return d ? 0x0010E480 : 0x0010E478;
    default: break;
    }
    if (src & 1)
        return d ? 0x0010E498 : 0x0010E494;
    if (src & 2)
        return d ? 0x0010E4AC : 0x0010E4A4;
    const bool blocks = count >= 0x20;
    switch (dst & 3) {
    case 1: return d ? 0x0010E534 : blocks ? 0x0010E54C : 0x0010E5A8;
    case 2: return d ? 0x0010E5D0 : blocks ? 0x0010E5E8 : 0x0010E644;
    case 3: return d ? 0x0010E66C : blocks ? 0x0010E684 : 0x0010E6E0;
    default: break;
    }
    if (blocks)
        return d ? 0x0010E4D8 : 0x0010E4C8;
    if (count & 0x10)
        return d ? 0x0010E4EC : 0x0010E4E8;
    return d ? 0x0010E4F4 : 0x0010E4F0;   // count & 8
}

// 0x001163A0, the other copy (the effect file's set-up, the GX tiling): the same answer. Three bytes or fewer are
// copied two bytes then one, both loaded before either is stored; 0 when it touches nothing. More first bring `dst` to
// a word boundary a byte at a time (the first load at 0x001163B0, the first store at 0x001163C0). From a word-aligned
// `dst`, a `src` that is not word aligned is copied two words at a time while 8 bytes remain, else one; an aligned one
// goes on in 0x00110D44 (mem_copy): blocks of 32 bytes, then 16, 8, 4, 2 and 1. Four bytes or more and fewer than 32
// always have 16, 8 or 4 among them, so the blocks of 2 and 1 are never the first.
inline uint32_t memcpy1163A0FirstAccess(uint32_t dst, uint32_t src, uint32_t count, Missing missing = Missing::Dst) {
    const bool d = missing == Missing::Dst;
    if (count <= 3) {
        if (count & 2)
            return d ? 0x00116418 : 0x0011640C;
        if (count & 1)
            return d ? 0x00116420 : 0x00116414;
        return 0;
    }
    if (dst & 3)
        return d ? 0x001163C0 : 0x001163B0;
    if (src & 3)
        return count >= 8 ? (d ? 0x001163F0 : 0x001163E4) : (d ? 0x00116400 : 0x001163FC);
    if (count >= 0x20)
        return d ? 0x00110D5C : 0x00110D50;
    if (count & 0x10)
        return d ? 0x00110D80 : 0x00110D7C;
    if (count & 8)
        return d ? 0x00110D88 : 0x00110D84;
    return d ? 0x00110D98 : 0x00110D94;   // count & 4
}

}  // namespace crt
}  // namespace albw

#endif
