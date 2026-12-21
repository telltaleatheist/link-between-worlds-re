// The 0x718-byte singleton the render task's prepare makes first (0x0050450C, at 0x0070B9E8): an array of up to ten
// entries of 0x94 bytes kept inside it, and a perspective projection of 20 degrees (docs/render-task.md, "The camera
// holder"). What the entries hold is not known yet: the names are ours, by the address that makes it.
#ifndef ALBW_GAME_GRAPHICS_HOLDER_50450C_H
#define ALBW_GAME_GRAPHICS_HOLDER_50450C_H

#include <cstdint>

#include "game/graphics/render_cameras.h"
#include "game/sead/obj_array.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

// An entry of the holder's array (0x94 bytes). Nothing in the start-up makes one; 0x005045C4 and 0x0050462C write
// each entry's +0x78 to +0x84.
struct Entry50450C {
    static constexpr uint32_t k3dsSize = 0x94;
};

class Holder50450C {
public:
    static constexpr uint32_t k3dsSize = 0x718;

    static Holder50450C* sInstance;                                    // 0x0070B9E8
    static sead::SingletonDisposer<Holder50450C>* sSingletonDisposer_;   // 0x0070B9EC
    // 0x0050450C: made once in `heap` (the current heap when null); with no room, null.
    static Holder50450C* createInstance(sead::Heap* heap);
    // 0x00504574, the disposer's destructor past its check: the instance let go.
    static void deleteSingleton_();

    // 0x00504698
    Holder50450C(sead::Heap* disposerHeap, uint32_t address3ds);

    sead::SingletonDisposer<Holder50450C> singletonDisposer;   // +0x000 (vtable 0x006F8154)
    const void* m10 = nullptr;                                  // +0x010: the prepare sets it (0x0014BF3C)
    // +0x014 to +0x053 are left as the heap's memory was.
    sead::FixedObjArray<Entry50450C, 10> entries;               // +0x054: slots at +0x068, pointers at +0x630
    uint32_t m658 = 0;                                          // +0x658
    PerspectiveProjection perspective;                         // +0x65C
    uint8_t m714 = 0;                                           // +0x714
};

}  // namespace display
}  // namespace albw

#endif
