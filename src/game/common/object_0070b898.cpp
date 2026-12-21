// The singleton at 0x0070B898 (object_0070b898.h), decompiled by hand.
#include "game/common/object_0070b898.h"

#include <new>

#include "game/common/not_ported.h"
#include "game/sead/heap.h"

namespace albw {

Object70B898* Object70B898::sInstance;
sead::SingletonDisposer<Object70B898>* Object70B898::sSingletonDisposer_;

// 0x00503BE4
Object70B898* Object70B898::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Object70B898));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        Object70B898* o = new (block) Object70B898(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &o->singletonDisposer;
        sInstance = o;
    }
    return sInstance;
}

void Object70B898::deleteSingleton_() { notPorted(0x00503C48); }

// 0x003FE194 (the base's vtable), then 0x00503E60 to 0x00503EC0. The ring's buffer is set only when its address is not
// 0 (sead's RingBuffer::setBuffer, inlined); it never is.
Ring0070B898::Ring0070B898() : ringBuffer(ring), ringSize(kEntries) {
    for (void*& e : entries)
        e = nullptr;
}

// 0x006892D0
sead::LoadedResource* Factory0070B898::newResource_(sead::Heap*, int32_t) {
    notPorted(0x006892D0);
    return nullptr;
}

// 0x00503E54: the ring (+0x54), the pair (0x003FE044 at +0xF0), the factory at +0x120 (its node, then 0x0010CE7C: it
// joins the heap holding it; its extension empty) and the interface at +0x16C.
Object70B898::Object70B898(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds), factory(address3ds + 0x120) {}

}  // namespace albw
