// A walk over a GPU command list (command_iterator.h), decompiled by hand.
#include "game/sdk/command_iterator.h"

#include <cstdint>

namespace albw {
namespace display {

// 0x003FAFD8. The list's words are read where the list is: a header past its end is the caller's list running on.
void CommandIterator::next() {
    const uint32_t* const end = base + count;
    if (cur == end) {
        valid = 0;
        return;
    }
    valid = 1;
    param = cur;
    const uint32_t* const after = cur + 2;
    cur = after;
    const uint32_t header = param[1];
    reg = uint16_t(header);
    mask = uint8_t((header >> 16) & 0xF);
    extra = uint8_t(header >> 20);
    consecutive = uint8_t(header >> 31);
    extraParams = extra ? after : nullptr;
    // the next header by index: the original's unsigned address compare, for any list in our memory
    const uint32_t at = uint32_t(after - base) + extra;
    if (at >= count)
        cur = end;
    else
        cur = base + at + (at & 1);
}

}  // namespace display
}  // namespace albw
