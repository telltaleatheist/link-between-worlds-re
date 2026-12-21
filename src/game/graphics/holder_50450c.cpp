// The camera holder (holder_50450c.h), decompiled by hand.
#include "game/graphics/holder_50450c.h"

#include <cstring>
#include <new>

#include "game/sead/heap.h"

namespace albw {
namespace display {

namespace {

float bits(uint32_t b) {
    float f;
    std::memcpy(&f, &b, sizeof f);
    return f;
}

}  // namespace

Holder50450C* Holder50450C::sInstance;
sead::SingletonDisposer<Holder50450C>* Holder50450C::sSingletonDisposer_;

// 0x0050450C
Holder50450C* Holder50450C::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Holder50450C));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        Holder50450C* h = new (block) Holder50450C(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &h->singletonDisposer;
        sInstance = h;
    }
    return sInstance;
}

// 0x00504574
void Holder50450C::deleteSingleton_() { sInstance = nullptr; }

// 0x00504698. The projection is made as 0x00498624 makes it, then given the fields of one 0x00498564 makes on the
// stack: near 0.2, far 5000, a field of view of 20 degrees and an aspect of 5/3. Its two matrices (+0x08, +0x48) are
// copied from that one's, which no constructor writes: whatever the stack held (render_cameras.h keeps neither).
Holder50450C::Holder50450C(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    perspective = PerspectiveProjection(bits(0x3E4CCCCD), bits(0x459C4000), bits(0x3EB2B8C2), bits(0x3FD55555));
}

}  // namespace display
}  // namespace albw
