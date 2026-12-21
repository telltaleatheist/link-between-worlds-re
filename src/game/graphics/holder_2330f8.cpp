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

// 0x0023328C
int32_t Holder2330F8::claimShadowSlot(ModelInstance* instance) {
    int32_t answer = -1;
    for (int h = 0; h < 2; ++h) {
        Half2334E0& half = halves[h];
        const int32_t count = int32_t(half.count2);
        int32_t found = -1;
        for (int32_t i = 0; i < count; ++i)
            if (!half.array2[i].used) {
                found = i;
                break;
            }
        if (found < 0 && count < int32_t(half.capacity2)) {
            half.count2 = uint32_t(count + 1);
            found = count;
        }
        if (found >= 0) {
            Entry3A40D0& e = half.array2[uint32_t(found) < half.count2 ? found : 0];
            e.m35 = 0;
            e.used = 1;
            e.m36 = 0;
            e.owner = instance;
        }
        if (answer < 0)
            answer = found;
    }
    return answer;
}

// 0x00232C04
void Holder2330F8::releaseSlot(int32_t slot) {
    for (int h = 0; h < 2; ++h) {
        Half2334E0& half = halves[h];
        Entry1B80C0& e = half.array[half.count > uint32_t(slot) ? uint32_t(slot) : 0];
        if (!e.m6C)
            continue;
        e.lock.lock();
        e.m6D = 1;
        e.m6C = 0;
        e.lock.unlock();
    }
}

// 0x00233370
void Holder2330F8::releaseShadowSlot(int32_t slot) {
    for (int h = 0; h < 2; ++h) {
        Half2334E0& half = halves[h];
        Entry3A40D0& e = half.array2[half.count2 > uint32_t(slot) ? uint32_t(slot) : 0];
        if (!e.used)
            continue;
        e.m36 = 1;
        e.used = 0;
    }
}

}  // namespace display
}  // namespace albw
