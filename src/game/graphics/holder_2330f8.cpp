// The render task's second singleton (holder_2330f8.h), decompiled by hand.
#include "game/graphics/holder_2330f8.h"

#include <cstring>

#include "game/common/not_ported.h"
#include "game/graphics/model_instance.h"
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

// 0x002335E0. A half with no room gives its last entry again, taken or not. FIX (A): with no room for the byte array
// and an older one too small, the original clears bytes through null (docs/fixes.md).
int32_t Holder2330F8::claimSlot(ModelInstance* instance, sead::Heap* heap, sead::Heap* heap2) {
    sead::ScopedCurrentHeapSetter current(heap);
    int32_t answer = -1;
    for (int h = 0; h < 2; ++h) {
        sead::Heap* const hp = h ? heap2 : heap;
        Half2334E0& half = halves[h];
        int32_t found = -1;
        for (int32_t i = 0; i < int32_t(half.count); ++i)
            if (!half.array[i].m6C) {
                found = i;
                break;
            }
        if (found < 0) {
            const int32_t count = int32_t(half.count);
            if (count < int32_t(half.capacity)) {
                half.count = uint32_t(count + 1);
                found = count;
            } else {
                found = count - 1;
            }
        }
        Entry1B80C0& e = half.array[uint32_t(found) < half.count ? uint32_t(found) : 0];
        e.lock.lock();
        if (e.m6D) {
            e.m6D = 0;
            e.owner = nullptr;
            if (e.visible) {
                e.visibleCount = 0;
                e.visible = nullptr;
                e.visibleAt = 0;
                e.visibleRoom = 0;
            }
            e.culling = BchCulling();
        }
        instance->model->buildCulling(e.culling, hp, hp);   // 0x00522FA4
        const uint32_t runs = e.culling.runCount;
        void* const block = sead::allocFromHeap(runs, hp, 4, runs);   // 0x0010CEE0
        if (int32_t(runs) > 0 && block) {
            e.visible = static_cast<uint8_t*>(block);
            e.visibleAt = sead::Heap::address3ds(block);
            e.visibleCount = 0;
            e.visibleRoom = runs;
        }
        if (e.visibleRoom >= runs)
            e.visibleCount = runs;
        if (int32_t(e.visibleCount) > 0) {
            if (!e.visible)
                originalFaults(e.visibleCount & 1 ? 0x00233798 : 0x002337B0, "no room for a slot's bytes: cleared through null");
            for (uint32_t k = 0; k < e.visibleCount; ++k)
                e.visible[k] = 0;
        }
        e.m6C = 1;
        e.owner = instance;
        e.m6D = 0;
        e.lock.unlock();
        if (answer < 0)
            answer = found;
    }
    return answer;
}

namespace {

// Half `h`'s entry `slot` of the first array, the first entry when past its count.
Entry1B80C0& firstArrayEntry(Half2334E0& h, int32_t slot) {
    return h.array[h.count > uint32_t(slot) ? uint32_t(slot) : 0];
}

}  // namespace

// 0x001B8048. FIX (A): a skinned instance with no skeleton or no inverses is read through null (docs/fixes.md).
void Holder2330F8::setSlotOwner(int half, ModelInstance* instance, int32_t slot) {
    Entry1B80C0& e = firstArrayEntry(halves[half], slot);
    e.owner = instance;
    e.m6C = 1;
    const float* from = instance->matrix104;
    if (instance->skinned) {
        if (!instance->skeleton)
            originalFaults(0x001B8080, "a skinned instance with no skeleton: read through null");
        if (!instance->skeleton->inverses)
            originalFaults(0x001B8084, "a skinned instance's skeleton with no inverses: read through null");
        from = instance->skeleton->inverses[0];
    }
    std::memcpy(e.matrix, from, sizeof e.matrix);
    e.matrixWritten = true;
}

// 0x001B7F54. The view is the function's stack: its box and planes are left as they were, and neither is used.
void Holder2330F8::cullSlot(int half, int32_t slot) {
    Entry1B80C0& e = firstArrayEntry(halves[half], slot);
    if (!e.m6C || !e.owner)
        return;
    e.owner->model->cullMeshes(e.culling, H3dCullView(), 0x001B8028);
}

// 0x00232D34
bool Holder2330F8::begin(const CullingVolume& space, uint8_t m78, uint8_t m79, bool still) {
    ++mB8C8;
    volume = space;
    mB8C4 = m78;
    mB8C5 = m79;
    mB904 = still;
    const auto give = [&](Half2334E0& half, bool locked) {
        half.volume = space;
        half.m78 = m78;
        half.m79 = m79;
        if (locked)
            lockA.lock();
        for (uint32_t i = 0; int32_t(i) < int32_t(half.count); ++i)
            half.array[i].owner = nullptr;
        if (locked)
            lockA.unlock();
        half.volume2 = space;
        half.m1604 = m78;
        half.m1605 = m79;
    };
    if (still) {
        lockB.lock();
        mB848 = halves[0].m5C18 <= halves[1].m5C18;
        lockB.unlock();
        Half2334E0& half = halves[1 - mB848];
        if (!half.m7C || !half.m1608)
            return false;
        give(half, true);
        return true;
    }
    Half2334E0& half = halves[mB848];
    half.m5C18 = mB8C8;
    give(half, false);
    return true;
}

// 0x00233828
void Holder2330F8::handOver() {
    Half2334E0& half = halves[mB904 ? 1 - mB848 : mB848];
    half.m7C = 0;
    half.m7D = 1;
    half.m1608 = 0;
    half.m1609 = 1;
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
