// The 0xA8-byte singleton the render task's prepare makes at 0x0070B850 (0x001664CC): a pair of floats, then an array
// of up to 32 pointers kept inside it, and two flags (docs/startup-world.md, "Start-up E"). What it is for is not known
// yet: the binary has no type names, and these names are ours.
#ifndef ALBW_GAME_COMMON_OBJECT_0070B850_H
#define ALBW_GAME_COMMON_OBJECT_0070B850_H

#include <cstdint>

#include "game/sead/ptr_array.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

class Object70B850 {
public:
    static constexpr uint32_t k3dsSize = 0xA8;

    static Object70B850* sInstance;                                    // 0x0070B850
    static sead::SingletonDisposer<Object70B850>* sSingletonDisposer_;   // 0x0070B854
    // 0x001664CC: made once in `heap` (the current heap when null); with no room, null.
    static Object70B850* createInstance(sead::Heap* heap);
    // 0x001666EC, the disposer's destructor (vtable 0x006EF5E8) past its check: the instance let go.
    static void deleteSingleton_();

    // Inlined in 0x001664CC, after the disposer.
    Object70B850(sead::Heap* disposerHeap, uint32_t address3ds);

    sead::SingletonDisposer<Object70B850> singletonDisposer;   // +0x00
    float m10[2];                                              // +0x10: sead's Vector2f::zero (0x0072599C)
    sead::PtrArrayImpl m18;                                    // +0x18: over the pointers at +0x24
    void* m24[32];                                             // +0x24: left as the heap's memory was
    uint8_t mA4 = 1;                                           // +0xA4
    uint8_t mA5 = 0;                                           // +0xA5
};

}  // namespace albw

#endif
