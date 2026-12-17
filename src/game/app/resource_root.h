// The resource root: the 0x1FF4-byte singleton main makes in the first root heap (0x00101E6C), which makes the
// 26.4 MB "Res:Root" heap, the "ctr" and "any" file devices and the VRAM slots (docs/native-objects.md, "The
// start-up"). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_APP_RESOURCE_ROOT_H
#define ALBW_GAME_APP_RESOURCE_ROOT_H

#include <cstdint>

#include "game/sead/critical_section.h"
#include "game/sead/ptr_array.h"
#include "game/sead/singleton.h"

namespace sead {
class AnyFileDevice;
class Heap;
}  // namespace sead

namespace albw {

class VramSlots;

// One heap and up to 196 things made in it (0x328 bytes; 0x001066DC).
struct ResourceSlot {
    static constexpr int32_t kMaxResources = 0xC4;
    ResourceSlot();

    sead::Heap* heap = nullptr;          // +0x00
    uint32_t m04 = 0;                    // +0x04
    uint32_t m08 = 0;                    // +0x08
    sead::PtrArrayImpl resources;        // +0x0C, over `buffer`
    void* buffer[kMaxResources] = {};    // +0x18
};

class ResourceRoot {
public:
    static constexpr uint32_t k3dsSize = 0x1FF4;
    static constexpr uint32_t kResRootSize = 0x1A60000;
    static constexpr int32_t kSlots = 7;

    static ResourceRoot* sInstance;                                 // 0x00712538
    static sead::SingletonDisposer<ResourceRoot>* sSingletonDisposer_;   // 0x0071253C
    // 0x00101E6C: made once in `heap` (the current heap when null); with no room, null. Its parts come from the
    // current heap.
    static ResourceRoot* createInstance(sead::Heap* heap);
    // What the singleton disposer's destructor (0x001E1858) does past its check. Not ported, stops the program.
    static void deleteSingleton_();

    ResourceRoot(sead::Heap* disposerHeap, uint32_t address3ds);   // 0x00103E9C
    ResourceRoot(const ResourceRoot&) = delete;
    ResourceRoot& operator=(const ResourceRoot&) = delete;

    // The slot at `i`, or slot 0 when i is outside 0..6 (inlined three times in 0x00103E9C).
    ResourceSlot& slot(int32_t i) { return slots[uint32_t(i) < uint32_t(kSlots) ? i : 0]; }

    sead::SingletonDisposer<ResourceRoot> singletonDisposer;   // +0x0000
    ResourceSlot slots[kSlots];                                // +0x0010
    ResourceSlot m1628;                                        // +0x1628
    ResourceSlot m1950;                                        // +0x1950
    ResourceSlot m1C78;                                        // +0x1C78
    uint32_t m1FA0 = 0;                                        // +0x1FA0
    int32_t current = 0;                                       // +0x1FA4: the slot in use
    sead::Heap* currentHeap = nullptr;                         // +0x1FA8: its heap
    sead::PtrArrayImpl* currentResources = nullptr;            // +0x1FAC: its array
    VramSlots* vramSlots = nullptr;                            // +0x1FB0
    sead::CriticalSection cs;                                  // +0x1FB4
    sead::AnyFileDevice* anyDevice = nullptr;                  // +0x1FD0
    uint32_t m1FD4[7] = {};                                    // +0x1FD4
};

}  // namespace albw

#endif
