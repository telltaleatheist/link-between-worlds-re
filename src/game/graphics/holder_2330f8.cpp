// The render task's second singleton (holder_2330f8.h), decompiled by hand.
#include "game/graphics/holder_2330f8.h"

#include "game/common/not_ported.h"
#include "game/sead/heap.h"

namespace albw {
namespace display {

Holder2330F8* Holder2330F8::sInstance;
sead::SingletonDisposer<Holder2330F8>* Holder2330F8::sSingletonDisposer_;

// 0x002330F8
Holder2330F8* Holder2330F8::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Holder2330F8));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        Holder2330F8* h = new (block) Holder2330F8(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &h->singletonDisposer;
        sInstance = h;
    }
    return sInstance;
}

// 0x00233214, the disposer's slot 0 (vtable 0x006EF67C), past its check.
void Holder2330F8::deleteSingleton_() { notPorted(0x00233214); }

Holder2330F8::Holder2330F8(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds),
      halves(address3ds + 0x10),
      lockA(address3ds + 0xB8CC),
      lockB(address3ds + 0xB8E8) {}

// 0x00232CA8
void Holder2330F8::reset(sead::Heap* heap) {
    sead::ScopedCurrentHeapSetter current(heap);
    for (int i = 0; i < 2; ++i) {
        Half2334E0& h = halves[i];
        h.count = 0;
        h.m7C = 1;
        h.m7D = 0;
        h.count2 = 0;
        h.m1608 = 1;
        h.m1609 = 0;
    }
}

}  // namespace display
}  // namespace albw
