// The resource root's start-up, decompiled by hand.
#include "game/app/resource_root.h"

#include <new>

#include "game/common/not_ported.h"
#include "game/graphics/gx_allocator.h"
#include "game/sead/exp_heap.h"
#include "game/sead/file_device.h"
#include "game/sead/heap.h"

namespace albw {

namespace {
const char kCtrDriveName[] = "ctr";        // 0x00104108
const char kResRootName[] = "Res:Root";    // 0x00104114
}  // namespace

ResourceRoot* ResourceRoot::sInstance;
sead::SingletonDisposer<ResourceRoot>* ResourceRoot::sSingletonDisposer_;

// 0x001066DC
ResourceSlot::ResourceSlot() {
    resources.ptrNum = 0;
    resources.ptrNumMax = 0;
    resources.ptrs = nullptr;
    resources.setBuffer(kMaxResources, buffer);
}

// 0x00101E6C
ResourceRoot* ResourceRoot::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(ResourceRoot));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            return nullptr;
        }
        ResourceRoot* r = new (block) ResourceRoot(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &r->singletonDisposer;
        sInstance = r;
    }
    return sInstance;
}

void ResourceRoot::deleteSingleton_() {
    notPorted(0x001E1858);
}

// 0x00103E9C: the slots and the lock, then the "ctr" device inside the "any" device, the VRAM slots and "Res:Root"
// (in the current heap, from its start), which becomes slot 0's heap.
ResourceRoot::ResourceRoot(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds), cs(address3ds + 0x1FB4) {
    void* block = sead::allocFromCurrentHeap(sead::CtrFileDevice::k3dsSize, sizeof(sead::CtrFileDevice));
    sead::CtrFileDevice* ctr =
        block ? new (block) sead::CtrFileDevice(sead::SafeString(kCtrDriveName), sead::Heap::address3ds(block))
              : nullptr;
    block = sead::allocFromCurrentHeap(sead::AnyFileDevice::k3dsSize, sizeof(sead::AnyFileDevice));
    anyDevice = block ? new (block) sead::AnyFileDevice(1, nullptr, 4, sead::Heap::address3ds(block)) : nullptr;
    if (!anyDevice)
        originalFaults(0x00109470, "no room for the 'any' file device: its device count is read through null");
    anyDevice->addDevice(ctr);
    block = sead::allocFromCurrentHeap(VramSlots::k3dsSize, sizeof(VramSlots));
    vramSlots = block ? new (block) VramSlots : nullptr;
    sead::Heap* heap = sead::ExpHeap::create(kResRootSize, kResRootName, nullptr, 1, false);
    slot(current).heap = heap;
    currentHeap = heap;
    slot(current).resources.ptrNum = 0;
    currentResources = &slot(current).resources;
}

}  // namespace albw
