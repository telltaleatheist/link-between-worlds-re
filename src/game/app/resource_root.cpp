// The resource root's start-up, decompiled by hand.
#include "game/app/resource_root.h"

#include <cstring>
#include <new>

#include "game/app/engine_singleton.h"
#include "game/common/not_ported.h"
#include "game/graphics/gx_allocator.h"
#include "game/sead/exp_heap.h"
#include "game/sead/file_device.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"

namespace albw {

namespace {
const char kCtrDriveName[] = "ctr";        // 0x00104108
const char kResRootName[] = "Res:Root";    // 0x00104114
const char kNoPath[] = "";                 // 0x006C57E0: the text a new load argument's path holds
const char kWorld[] = "World";             // 0x001E0AB4
const char kArcHeapName[] = "ArcHeap";     // 0x001E0AD8
const char kSubHeapName[] = "Sub";         // 0x001E0AE0
const char kSharc[] = "sharc";             // 0x001E14E0
constexpr uint32_t kStackObject3ds = 0;    // objects on the stack are in no heap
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

// 0x001E06D0. The path of the file comes from the number: 0 and 1 the region's and the language's name before the
// file's, 2 and 4 "Archive/" before it, 3 the language's name (and only when the device has the file). Number 4
// makes the archive's heap, and afterwards the heap the root goes on in. Past 4 nothing sets a path.
void ResourceRoot::makeBootRecord(int32_t index, const sead::SafeString& name) {
    using namespace sead;
    ResourceLoadArg arg;
    arg.path = SafeString(kNoPath);
    arg.archiveName = SafeString(kWorld);
    Heap* recordHeap = currentHeap;
    FormatFixedSafeString<256> formatted;
    int8_t exists = 1;
    switch (static_cast<uint32_t>(index)) {
    case 0:
        name.assureTermination();
        if (!EngineSingleton::sInstance)
            originalFaults(0x001E07C8, "no engine singleton: its region name is read at +0x38");
        formatted.format("%s/%s", EngineSingleton::sInstance->locale.region.cstr(), name.cstr());
        arg.path = SafeString(formatted.cstr());
        break;
    case 1:
        name.assureTermination();
        if (!EngineSingleton::sInstance)
            originalFaults(0x001E0824, "no engine singleton: its language name is read at +0x64");
        formatted.format("%s/%s", EngineSingleton::sInstance->locale.language.cstr(), name.cstr());
        arg.path = SafeString(formatted.cstr());
        break;
    case 2:
        name.assureTermination();
        formatted.format("Archive/%s", name.cstr());
        arg.path = SafeString(formatted.cstr());
        break;
    case 3:
        name.assureTermination();
        if (!EngineSingleton::sInstance)
            originalFaults(0x001E0880, "no engine singleton: its language name is read at +0x64");
        formatted.format("%s/%s", EngineSingleton::sInstance->locale.language.cstr(), name.cstr());
        arg.path = SafeString(formatted.cstr());
        if (!anyDevice)
            originalFaults(0x00489CE0, "no 'any' file device: its permission is read through null");
        if (!(anyDevice->tryIsExistFile(&exists, SafeString(formatted.cstr())) & static_cast<uint32_t>(exists)))
            return;
        break;
    case 4:
        name.assureTermination();
        formatted.format("Archive/%s", name.cstr());
        arg.path = SafeString(formatted.cstr());
        recordHeap = ExpHeap::create(0, kArcHeapName, currentHeap, 1, false);
        slot(current).archiveHeap = recordHeap;
        break;
    default:
        break;
    }
    arg.heap = recordHeap;
    arg.heap2 = recordHeap;
    ArchiveRecord* record = makeRecord(arg, nullptr);
    if (!record)
        originalFaults(0x001E0974, "no record was made: its name string is read at +0x58");
    name.assureTermination();
    // The inlined copy of the name into the record's string: at most nameCapacity - 1 characters.
    int32_t length = name.calcLength();
    if (record->nameCapacity <= length)
        length = record->nameCapacity - 1;
    if (length < 0)
        originalFaults(0x0010E4CC, "a negative length is copied into the record's name: the memory copy faults");
    name.assureTermination();
    std::memcpy(record->nameBuffer, name.cstr(), static_cast<std::size_t>(length));   // 0x0010E3C4
    record->nameBuffer[length] = '\0';
    record->slotIndex = static_cast<uint8_t>(current);
    record->index = static_cast<uint8_t>(index);
    if (static_cast<uint32_t>(index) < 7)
        records[index] = record;
    if (currentHeap == recordHeap)
        return;
    if (!recordHeap)
        originalFaults(0x001E0A30, "no archive heap: its vtable is read");
    recordHeap->adjust();
    ExpHeap* sub = ExpHeap::create(0, kSubHeapName, currentHeap, 1, false);
    slot(current).subHeap = sub;
    currentHeap = slot(current).subHeap;
}

// 0x001E1228. The file goes into a buffer from `heap`, the largest it can give (from the end, 128-aligned, less 0x381
// bytes and a multiple of 128) when that is over 0x50000 bytes, otherwise 0x50000 bytes from the argument's heap. The
// factory it builds on its stack is the argument's; the lock and the current heap are held for the load.
ArchiveRecord* ResourceRoot::makeRecord(const sead::ResourceLoadArg& arg, sead::Heap* heap) {
    using namespace sead;
    ResourceLoadArg copy = arg;
    uint32_t size = 0x50000;
    void* buffer;
    uint32_t largest = 0;
    if (heap)
        largest = (heap->getMaxAllocatableSize(0x80) - 0x300 - 0x81) & ~0x7Fu;
    if (heap && largest > 0x50000) {
        size = largest;
        buffer = allocFromHeap(size, heap, -0x80, size);
    } else {
        buffer = allocFromHeap(0x50000, copy.heap, -0x80, 0x50000);
    }
    DirectResource resource(kStackObject3ds, size, buffer);
    ArchiveResourceFactory factory(kStackObject3ds);
    copy.factory = &factory;
    cs.lock();
    Heap* previous = nullptr;
    if (copy.heap)
        previous = HeapMgr::setCurrentHeap_(copy.heap);
    LoadedResource* loaded = ResourceMgr::load(ResourceMgr::sInstance, copy, SafeString(kSharc), &resource);
    ArchiveRecord* record = loaded ? dynamic_cast<ArchiveRecord*>(loaded) : nullptr;
    freeBlock(buffer);
    if (copy.heap)
        HeapMgr::setCurrentHeap_(previous);
    cs.unlock();
    return record;
}

}  // namespace albw
