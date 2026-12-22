// The lights' one block (light_buffers.h) by its 3DS addresses, which its words hold.
#ifndef ALBW_GAME_GRAPHICS_LIGHT_BLOCK_H
#define ALBW_GAME_GRAPHICS_LIGHT_BLOCK_H

#include <cstdint>

#include "game/common/not_ported.h"
#include "game/graphics/light_buffers.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

// The block, its 3DS address and size: a 3DS address in it found from there. FIX (A): the original reads and writes
// wherever a word of the block points; past the block the bytes are not the original's, so ours stops at `pc`, the
// instruction that would have touched them (docs/fixes.md).
struct LightBlock {
    uint8_t* base;
    uint32_t base3ds;
    uint32_t size;
    static LightBlock of(const LightBuffers& b) { return {b.block, sead::Heap::address3dsOf(b.block), b.blockSize}; }
    uint8_t* host(uint32_t at, uint32_t bytes, uint32_t pc) const {
        const uint32_t off = at - base3ds;
        if (off > size || bytes > size - off)
            originalFaults(pc, "a word of the lights' block pointing outside it: read or written where it points");
        return base + off;
    }
    void put8(uint32_t at, uint8_t v, uint32_t pc) const { *host(at, 1, pc) = v; }
    void put16(uint32_t at, uint16_t v, uint32_t pc) const { albw_ctr::putLe16(host(at, 2, pc), v); }
    void put32(uint32_t at, uint32_t v, uint32_t pc) const { albw_ctr::putLe32(host(at, 4, pc), v); }
};

}  // namespace display
}  // namespace albw

#endif
