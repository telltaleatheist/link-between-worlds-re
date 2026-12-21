// The singleton at 0x0070B850 (object_0070b850.h), decompiled by hand.
#include "game/common/object_0070b850.h"

#include <new>

#include "game/sead/heap.h"

namespace albw {

Object70B850* Object70B850::sInstance;
sead::SingletonDisposer<Object70B850>* Object70B850::sSingletonDisposer_;

// 0x001664CC
Object70B850* Object70B850::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Object70B850));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        Object70B850* o = new (block) Object70B850(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &o->singletonDisposer;
        sInstance = o;
    }
    return sInstance;
}

// 0x001666EC
void Object70B850::deleteSingleton_() { sInstance = nullptr; }

// 0x00166510 to 0x00166550: sead's Vector2f::zero copied, the array emptied and given the 32 pointers (0x0010B3EC).
Object70B850::Object70B850(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds), m10{0.0f, 0.0f} {
    m18.ptrNum = 0;
    m18.ptrNumMax = 0;
    m18.ptrs = nullptr;
    m18.setBuffer(32, m24);
}

}  // namespace albw
