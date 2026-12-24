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
const char kArchivePath[] = "%s/%s";       // 0x001E2360
const char kWorldPath[] = "World/%s";      // 0x001E251C
// The slots' heaps (the table at 0x007967EC, texts at 0x001E0E34 on), and the table after it (0x0079680C), which a slot
// past the fourth would take its name from.
const char* const kSlotNames[] = {"Res:Root", "Res:Game", "Res:Course", "Res:StageHead",
                                  "Dbg:Root", "Dbg:Game", "Dbg:Course", "Dbg:StageHead"};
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

// 0x0025C060
ArchiveRecord::ArchiveRecord(sead::Heap* heap, sead::IDisposer::HeapNullOption option, uint32_t address3ds)
    : IDisposer(heap, option, address3ds), archiveDevice(this, address3ds + kDeviceOffset) {}

// 0x0025C204
ArchiveRecord::~ArchiveRecord() {
    if (index >= 0) {
        if (!ResourceRoot::sInstance)
            originalFaults(0x0025C238, "no resource root: its boot records are read through null");
        if (ResourceRoot::sInstance->record(index, 0x0025C238) == this)
            ResourceRoot::sInstance->records[index] = nullptr;
    }
}

namespace {
// A boot archive's record, from `heap` (the current heap when null) at `alignment`; null when there is no room.
ArchiveRecord* newArchiveRecord(sead::Heap* heap, int32_t alignment) {
    void* const block = sead::allocFromHeap(ArchiveRecord::k3dsSize, heap, alignment, sizeof(ArchiveRecord));
    if (!block)
        return nullptr;
    return new (block)
        ArchiveRecord(nullptr, sead::IDisposer::HeapNullOption::CurrentHeap, sead::Heap::address3ds(block));
}
}  // namespace

}  // namespace albw

namespace sead {

// 0x006894D0
LoadedResource* ArchiveResourceFactory::newResource_(Heap* heap, int32_t alignment) {
    return albw::newArchiveRecord(heap, alignment);
}

}  // namespace sead

namespace albw {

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
    // The inlined copy of the name into the record's string: at most 127 characters.
    record->name.copy(name);
    record->slotIndex = static_cast<uint8_t>(current);
    record->index = static_cast<int8_t>(index);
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
    SZSDecompressor decompressor(kStackObject3ds, size, buffer);
    ArchiveResourceFactory factory(kStackObject3ds);
    copy.factory = &factory;
    cs.lock();
    Heap* previous = nullptr;
    if (copy.heap)
        previous = HeapMgr::setCurrentHeap_(copy.heap);
    LoadedResource* loaded = ResourceMgr::load(ResourceMgr::sInstance, copy, SafeString(kSharc), &decompressor);
    ArchiveRecord* record = loaded ? dynamic_cast<ArchiveRecord*>(loaded) : nullptr;
    freeBlock(buffer);
    if (copy.heap)
        HeapMgr::setCurrentHeap_(previous);
    cs.unlock();
    return record;
}

// 0x001E18A8; the heaps' names are at 0x001E1A74 and in the table at 0x00712548.
void ResourceRoot::openStages(bool two) {
    using namespace sead;
    static const char* const kStages[2] = {"Res:Stage0", "Res:Stage1"};
    closeSlots(3);
    openSlots(3);
    const auto give = [](ResourceSlot& s, Heap* heap) {
        s.heap = heap;
        s.subHeap = heap;
        s.archiveHeap = nullptr;
        s.resources.ptrNum = 0;
    };
    if (two) {
        ResourceSlot& left = slots[6];
        left.heap = ExpHeap::create(0x50000, "Res:Temp", currentHeap, 1, false);
        left.resources.ptrNum = 0;
        if (!currentHeap)
            originalFaults(0x001E1928, "no current heap for the stages: its vtable is read through null");
        const uint32_t each = (currentHeap->getMaxAllocatableSize(0x80) >> 1) - 0x80;
        for (int32_t i = 0; i < 2; ++i)
            give(slots[4 + i], ExpHeap::create(each, kStages[i], currentHeap, 1, false));
    } else {
        for (int32_t i = 0; i < 2; ++i)
            give(slots[4 + i], slot(current).heap);
    }
    m1FA0 = 1u - m1FA0;
    current = static_cast<int32_t>(m1FA0 + 4u);
    currentHeap = slot(current).heap;
    currentResources = &slot(current).resources;
    currentResources->ptrNum = 0;
}

// 0x001E1A88; the heaps' names are at 0x001E1D30 and 0x001E1D40.
ArchiveRecord* ResourceRoot::readNextStage(const sead::ResourceLoadArg& arg, bool streamed) {
    using namespace sead;
    ResourceSlot& s = slot(static_cast<int32_t>(5u - m1FA0));
    if (!s.heap)
        originalFaults(0x001E1AC8, "a stage's slot with no heap: its vtable is read through null");
    s.heap->freeAll();
    s.archiveHeap = ExpHeap::create(0, kArcHeapName, s.heap, 1, false);
    ResourceLoadArg copy = arg;
    copy.heap = copy.heap2 = s.archiveHeap;
    ArchiveRecord* record;
    if (streamed) {
        stopReading = 0;
        record = readStreamed(copy);
    } else {
        record = makeRecord(copy, currentHeap);
    }
    if (!record)
        return nullptr;
    arg.path.assureTermination();
    record->name.copy(arg.path);   // inlined, as in makeBootRecord
    record->slotIndex = 3;
    record->index = 4;
    if (!s.archiveHeap)
        originalFaults(0x001E1CB8, "no archive heap: its vtable is read through null");
    s.archiveHeap->adjust();
    s.subHeap = ExpHeap::create(0, kSubHeapName, s.heap, 1, false);
    return record;
}

// 0x001E14F8. Nothing reads the header's third word it asks for. FIX (A): no room for the work buffer, the unpacked file
// or the record is read or written through null, and no 'any' device too.
ArchiveRecord* ResourceRoot::readStreamed(const sead::ResourceLoadArg& arg) {
    using namespace sead;
    constexpr uint32_t kPiece = 0x25800;
    FileHandle handle;
    if (!anyDevice)
        originalFaults(0x00489F34, "no 'any' file device: its permission is read through null");
    ArchiveRecord* record = nullptr;
    if (anyDevice->tryOpen(&handle, arg.path, 0, 0)) {
        uint8_t* const work = static_cast<uint8_t*>(allocFromHeap(kPiece, arg.heap, -0x80, kPiece));
        uint32_t got = handle.read(work, kPiece);
        if (!work)
            originalFaults(0x00492D58, "no room for the work buffer: a packed file's header is read through null");
        const uint32_t unpacked = SZSDecompressor::unpackedSize(work);
        if (!stopReading) {
            const uint32_t rounded = (unpacked + 0x7F) & ~0x7Fu;
            uint8_t* const dest = static_cast<uint8_t*>(allocFromHeap(rounded, arg.heap2, 0x80, rounded));
            SZSDecompressor::StreamContext context;   // 0x00492D20
            context.dest = dest;
            context.destStart = dest;
            context.forceDestCount = int32_t(unpacked);
            uint32_t total = got;
            const auto stopped = [&] { return stopReading && 0.3f > float(total) / float(unpacked); };
            bool done = false;
            while (got && !stopped()) {
                const int32_t left = SZSDecompressor::streamDecomp(context, work, got);
                done = left == 0;
                if (left <= 0 || stopped())
                    break;
                got = handle.read(work, kPiece);
                total += got;
            }
            if (done) {
                record = newArchiveRecord(arg.heap, 4);
                if (!record)
                    originalFaults(0x0048FAFC, "no room for an archive's record: its bytes are read through null");
                record->setBytes(dest, unpacked, rounded, true, arg.heap);
            } else {
                freeBlock(dest);
            }
        }
        freeBlock(work);
        stopReading = 0;
    }
    // Closed, then only the handle's disposer goes (0x004A1520): cleared here, or its own destructor would close it again.
    if (handle.originalDevice)
        handle.originalDevice->tryClose(&handle);
    handle.device = nullptr;
    handle.originalDevice = nullptr;
    return record;
}

// 0x001E1D44
void ResourceRoot::changeStages() {
    const uint32_t left = m1FA0;
    m1FA0 = 1u - left;
    current = static_cast<int32_t>(m1FA0 + 4u);
    currentResources = &slot(current).resources;
    currentHeap = slot(current).subHeap;
    const sead::PtrArrayImpl& leaving = slot(static_cast<int32_t>(left + 4u)).resources;
    sead::Heap* const heap = slots[6].heap;
    if (!heap)
        originalFaults(0x001E1E0C, "no heap for what a stage has in VRAM: its vtable is read through null");
    heap->freeAll();
    for (int32_t i = 0; i < leaving.ptrNum; ++i) {
        sead::NamedResource* const resource = static_cast<sead::NamedResource*>(leaving.ptrs[i]);
        if (!resource)
            originalFaults(0x001E1E3C, "a null entry in a resource slot: its vtable is read through null");
        resource->leaveVram(heap);   // slot +0x1C
    }
    if (!vramSlots)
        originalFaults(0x00133C7C, "no VRAM slots: their level is read through null");
    vramSlots->pop(3);
    vramSlots->push(3);
}

// 0x001E06AC
ArchiveRecord* ResourceRoot::replaceRecord(int32_t i, ArchiveRecord* with) {
    ArchiveRecord* const before = record(i, 0x001E06BC);
    records[i] = with;
    return before;
}

// 0x001E1064's comparison (0x00437144): the resource's name made sure of its end, twice, then compared as SafeString's
// operator== does. A null entry in a slot is read through.
namespace {
bool sameName(void* entry, const sead::SafeString& name) {
    if (!entry)
        originalFaults(0x00437148, "a null entry in a resource slot: its name is read");
    sead::NamedResource* resource = static_cast<sead::NamedResource*>(entry);
    resource->name.assureTermination();
    resource->name.assureTermination();
    name.assureTermination();
    return sead::SafeString(resource->name.cstr()).isEqual(name);
}
}  // namespace

ArchiveRecord* ResourceRoot::record(int32_t i, uint32_t at) const {
    if (static_cast<uint32_t>(i) >= 7)
        originalFaults(at, "a boot record past the table's seven is read");
    return records[i];
}

// 0x001E1064
sead::NamedResource* ResourceRoot::findResource(const sead::SafeString& name, int32_t slotIndex) {
    for (;;) {
        if (slotIndex == -1)
            slotIndex = static_cast<int8_t>(current);
        if (slotIndex == 7) {
            for (int32_t s = 0; s < kSlots; ++s) {
                const sead::PtrArrayImpl& a = slots[s].resources;
                for (int32_t i = 0; i < a.ptrNum; ++i) {
                    if (sameName(a.ptrs[i], name)) {
                        if (a.ptrs[i])
                            return static_cast<sead::NamedResource*>(a.ptrs[i]);
                        break;
                    }
                }
            }
            return nullptr;
        }
        const sead::PtrArrayImpl& a = slot(slotIndex).resources;
        if (a.ptrNum == 0)
            return nullptr;
        for (int32_t i = 0; i < a.ptrNum; ++i) {
            if (sameName(a.ptrs[i], name)) {
                if (a.ptrs[i])
                    return static_cast<sead::NamedResource*>(a.ptrs[i]);
                break;
            }
        }
        // The fall-backs: each only to a slot with resources.
        const int32_t from = slotIndex;
        slotIndex = -2;
        if ((from == 4 || from == 5) && slots[2].resources.ptrNum != 0)
            slotIndex = 2;
        else if ((from == 2 || from == 4 || from == 5) && slots[1].resources.ptrNum != 0)
            slotIndex = 1;
        else if ((from == 1 || from == 2 || from == 4 || from == 5) && slots[0].resources.ptrNum != 0)
            slotIndex = 0;
        if (slotIndex == -2)
            return nullptr;
    }
}

// 0x001E1EDC. `copy` is the argument as the factory gets it.
sead::NamedResource* ResourceRoot::load(const sead::ResourceLoadArg& arg) {
    using namespace sead;
    ResourceLoadArg copy = arg;
    if (copy.b37 == 0 && copy.b38 == 0) {
        NamedResource* found = findResource(copy.path, static_cast<int8_t>(current));
        if (found)
            return found;
    }
    arg.path.assureTermination();
    arg.archiveName.assureTermination();
    FormatFixedSafeString<256> path;
    path.format(kArchivePath, arg.archiveName.cstr(), arg.path.cstr());   // 0x00689650
    copy.path = SafeString(path.cstr());

    // The device: the given one (its record's number when it is a record's archive), the 'any' device for a
    // negative +0x35, else the first record from +0x35 down whose archive has the file.
    int8_t recordIndex = static_cast<int8_t>(copy.b35);
    if (copy.device) {
        for (int32_t i = 0; i < 7; ++i) {
            if (records[i] && copy.device == records[i]->device) {
                recordIndex = static_cast<int8_t>(i);
                break;
            }
        }
    } else if (recordIndex < 0) {
        copy.device = anyDevice;
    } else {
        FileDevice* found = nullptr;
        for (int32_t i = recordIndex; i >= 0; --i) {
            ArchiveRecord* r = record(i, 0x001E206C);
            if (!r)
                continue;
            int8_t exists = 0;
            if (r->device->tryIsExistFile(&exists, copy.path) && exists) {
                recordIndex = static_cast<int8_t>(i);
                found = r->device;
                break;
            }
        }
        copy.device = found;
        if (!found) {
            copy.device = anyDevice;
            recordIndex = -1;
        }
    }
    if (copy.device == anyDevice)
        recordIndex = -1;

    // The heaps: the slot +0x34 names (slot 0 for a negative one), or the current slot's for those not given.
    int32_t slotIndex = 7;
    const int8_t wanted = static_cast<int8_t>(copy.b34);
    if (wanted < 7) {
        slotIndex = wanted;
        copy.heap2 = slot(wanted).heap;
        copy.heap = slot(wanted).heap;
    } else {
        if (!copy.heap2) {
            copy.heap2 = currentHeap;
            slotIndex = static_cast<int8_t>(current);
        }
        if (!copy.heap) {
            copy.heap = currentHeap;
            slotIndex = static_cast<int8_t>(current);
        }
    }
    bool locked = true;
    if (copy.device != anyDevice && copy.b37 == 0) {
        locked = false;
        copy.heap2 = nullptr;
        copy.loadBuffer = nullptr;
    }

    NamedResourceFactory factory(kStackObject3ds);
    if (!copy.factory)
        copy.factory = &factory;
    if (locked)
        cs.lock();
    Heap* previous = nullptr;
    if (copy.heap)
        previous = HeapMgr::setCurrentHeap_(copy.heap);
    LoadedResource* loaded = ResourceMgr::loadNoBuffer(ResourceMgr::sInstance, copy);
    NamedResource* resource = loaded ? dynamic_cast<NamedResource*>(loaded) : nullptr;
    if (copy.heap)
        HeapMgr::setCurrentHeap_(previous);
    if (locked)
        cs.unlock();
    if (resource) {
        arg.path.assureTermination();
        resource->name.copy(arg.path);
        resource->slotIndex = static_cast<uint8_t>(slotIndex);
        resource->recordIndex = recordIndex;
        if (copy.b38 == 0 && recordIndex >= -1 && slotIndex < 7) {
            sead::PtrArrayImpl& a = slot(slotIndex).resources;
            if (a.ptrNum < a.ptrNumMax) {
                a.ptrs[a.ptrNum] = resource;
                ++a.ptrNum;
            }
        }
    }
    return resource;
}

// 0x001E2444
sead::FileDevice* ResourceRoot::findDevice(const sead::SafeString& name, int32_t index) {
    name.assureTermination();
    sead::FormatFixedSafeString<256> path;
    path.format(kWorldPath, name.cstr());   // 0x00689650
    return deviceWith(sead::SafeString(path.cstr()), index, 0x001E2494);
}

// 0x001E0B94
sead::FileDevice* ResourceRoot::deviceWith(const sead::SafeString& path, int32_t index, uint32_t at) {
    using namespace sead;
    FileDevice* device = anyDevice;
    bool locked = true;
    if (index >= 0) {
        ArchiveRecord* r = record(index, at);
        if (r) {
            device = r->device;
            locked = false;
        }
    }
    if (locked)
        cs.lock();
    if (!device)
        originalFaults(0x00489CE0, "no 'any' file device: its permission is read through null");
    int8_t exists = 0;
    if (!device->tryIsExistFile(&exists, path) || !exists)
        device = nullptr;
    if (locked)
        cs.unlock();
    return device;
}

// 0x001E0C5C
void ResourceRoot::openSlots(int32_t level) {
    if (current >= level || level == 0)
        return;
    do {
        ++current;
        if (uint32_t(current) >= sizeof(kSlotNames) / sizeof(kSlotNames[0]))
            originalFaults(0x001E0DB4, "a resource slot past the names' tables");
        ResourceSlot& s = slot(current);
        s.heap = sead::ExpHeap::create(0, kSlotNames[current], currentHeap, 1, false);
        s.subHeap = nullptr;
        s.archiveHeap = nullptr;
        s.resources.ptrNum = 0;
        currentHeap = s.heap;
        currentResources = &s.resources;
    } while (current < level);
    if (!vramSlots)
        originalFaults(0x001339AC, "no VRAM slots: their level is read through null");
    vramSlots->push(level);
}

// 0x001E0F00
void ResourceRoot::closeSlots(int32_t level) {
    if (level > current || level == 0)
        return;
    sead::Heap* heap = slot(level).heap;
    if (!heap)
        originalFaults(0x001E0F44, "a resource slot with no heap: its vtable is read through null");
    heap->destroy();   // slot +0x10
    for (int32_t i = level; i < kSlots; ++i) {
        ResourceSlot& s = slot(i);
        s.heap = nullptr;
        s.subHeap = nullptr;
        s.archiveHeap = nullptr;
        s.resources.ptrNum = 0;
    }
    current = level - 1;
    currentHeap = slot(current).heap;
    currentResources = &slot(current).resources;
    if (!vramSlots)
        originalFaults(0x00133C7C, "no VRAM slots: their level is read through null");
    vramSlots->pop(level);
}

// 0x001E1750; the names' texts are at 0x001E182C, 0x001E1838 and 0x001E1848.
void ResourceRoot::openScene() {
    closeSlots(1);
    openSlots(1);
    const struct {
        ResourceSlot& slot;
        uint32_t size;
        const char* name;
    } heaps[] = {{m1628, 0xF000, "Res:Get"}, {m1950, 0xB4000, "Res:PlayerItem"}, {m1C78, 0x18000, "Res:LinkAnm2"}};
    for (const auto& h : heaps) {
        h.slot.heap = sead::ExpHeap::create(h.size, h.name, currentHeap, 1, false);
        h.slot.resources.ptrNum = 0;
    }
}

// 0x001E1E84
sead::Heap* ResourceRoot::emptyLinkAnm2() {
    if (!m1C78.heap)
        originalFaults(0x001E1E94, "no heap for a stage's motions: emptied through null");
    m1C78.heap->freeAll();   // its slot +0x28
    return m1C78.heap;
}

// 0x001E1EA8
sead::Heap* ResourceRoot::emptyPlayerItem() {
    if (!m1950.heap)
        originalFaults(0x001E1EB8, "no heap for the models of Link's items: emptied through null");
    m1950.heap->freeAll();   // its slot +0x28
    return m1950.heap;
}

}  // namespace albw
