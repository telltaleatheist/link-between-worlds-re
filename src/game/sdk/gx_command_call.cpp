#include "game/sdk/gx_command_call.h"

#include "game/sdk/gx.h"
#include "game/sead/heap.h"

namespace nn {
namespace gx {

// 0x003CC1E4
uint32_t* padList(uint32_t* out, uint32_t bytes) {
    if (bytes & 0xF)
        for (uint32_t n = 4 - (bytes >> 2 & 3); n; --n)
            *out++ = 0;
    return out;
}

// 0x003CC230
uint32_t* callList(uint32_t* out, uint32_t*& lengthSlot, const uint32_t* target, uint32_t bytes) {
    auto physical = [](const void* p) { return virtualToPhysical(sead::Heap::address3dsOf(p)); };
    out[0] = bytes >> 3;
    out[1] = 0x804F0238;
    lengthSlot = out + 2;
    out[2] = 0;
    out[3] = physical(target) >> 3;
    out[4] = physical(out + 6) >> 3;
    out[5] = 1;
    return out + 6;
}

}  // namespace gx
}  // namespace nn
