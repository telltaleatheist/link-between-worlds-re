// The object at 0x0070BB18 (object_0070bb18.h), decompiled by hand.
#include "game/common/object_0070bb18.h"

namespace albw {

Object70BB18* Object70BB18::sInstance = nullptr;

// 0x00522DDC. The halfword at +0x04 is read as a word (ldr) by the original; its caller keeps the low half.
uint32_t Object70BB18::stateNumber() const {
    if (mF74 && mF74->m14)
        return mF74->m14->m04;
    return 3;
}

}  // namespace albw
