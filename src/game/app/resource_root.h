// The resource root: the 0x1FF4-byte singleton main makes in the first root heap (0x00101E6C), which makes the
// 26.4 MB "Res:Root" heap, the "ctr" and "any" file devices and the VRAM slots (docs/native-objects.md, "The
// start-up"). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_APP_RESOURCE_ROOT_H
#define ALBW_GAME_APP_RESOURCE_ROOT_H

#include <cstdint>

#include "game/sead/critical_section.h"
#include "game/sead/disposer.h"
#include "game/sead/ptr_array.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace sead {
class AnyFileDevice;
class FileDevice;
class Heap;
class NamedResource;
}  // namespace sead

namespace albw {

class VramSlots;

// One heap and up to 196 things made in it (0x328 bytes; 0x001066DC).
struct ResourceSlot {
    static constexpr int32_t kMaxResources = 0xC4;
    ResourceSlot();

    sead::Heap* heap = nullptr;          // +0x00
    sead::Heap* subHeap = nullptr;       // +0x04: "Sub", made by 0x001E06D0 after an archive heap (0x001E0A40)
    sead::Heap* archiveHeap = nullptr;   // +0x08: "ArcHeap", made by 0x001E06D0 for record 4
    sead::PtrArrayImpl resources;        // +0x0C, over `buffer`
    void* buffer[kMaxResources] = {};    // +0x18
};

// What a boot archive is loaded as (made by a resource factory's create, not ported yet): a disposer with the loaded
// resource's part after it (+0x10), a name kept in a string at +0x54 and the two bytes the root writes. Only what
// the root's 0x001E06D0 touches is here.
class ArchiveRecord : public sead::IDisposer, public sead::LoadedResource {
public:
    ArchiveRecord(uint32_t address3ds, char* nameBuffer_, int32_t nameCapacity_)
        : IDisposer(address3ds), nameBuffer(nameBuffer_), nameCapacity(nameCapacity_) {}

    char* nameBuffer;        // +0x58: the text of the name string at +0x54
    int32_t nameCapacity;    // +0x5C: its room, the last byte for the end
    uint8_t slotIndex = 0;   // +0xE0: the root's slot in use when the record was made
    uint8_t index = 0;       // +0xE1: which boot record it is
    // +0xE4: the archive's file device. The original keeps it inside the record; the root's load compares its
    // address and asks it for files. Set by whoever makes the record (the archive factory's 0x006894D0, not ported).
    sead::FileDevice* device = nullptr;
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

    // 0x001E06D0: record number `index` (0 to 4; larger numbers load nothing of their own) loaded from the path the
    // number and `name` give, and kept in the table at +0x1FD4. The callers' names are plain SafeStrings (0, 1, 2) or
    // formatted ones (3, 4: use the overload, which makes sure the name has its end first).
    void makeBootRecord(int32_t index, const sead::SafeString& name);
    void makeBootRecord(int32_t index, sead::FixedSafeString<256>& name) {
        name.assureTermination();
        makeBootRecord(index, sead::SafeString(name.cstr()));
    }
    // 0x001E1228: the file the argument names loaded into a buffer from `heap` (the argument's heap when null), made
    // into a record by the argument's factory. Null when nothing was made.
    ArchiveRecord* makeRecord(const sead::ResourceLoadArg& arg, sead::Heap* heap);

    // 0x001E1EDC: the resource the argument names (docs/native-objects.md, "The resource root's load"): one already
    // in the slots when the argument's +0x37 and +0x38 are 0, otherwise made by the argument's factory (the load's
    // own, NamedResourceFactory, when it names none) from "<archive name>/<path>" through a boot record's archive or
    // the 'any' device, and kept in the slot the argument's +0x34 names. Null when nothing was made.
    sead::NamedResource* load(const sead::ResourceLoadArg& arg);
    // 0x001E1064: the first resource named `name` in slot `slotIndex` (-1: the current slot; 7: every slot, each
    // stopping at its first match), or, when that slot has resources but not this one, in the slots it falls back
    // to (1 to 0; 2 to 1, else 0; 4 and 5 to 2, else 1, else 0). An empty slot gives null at once.
    sead::NamedResource* findResource(const sead::SafeString& name, int32_t slotIndex);
    // 0x001E2444: the device that has "World/<name>": boot record `index`'s archive when there is one, otherwise the
    // 'any' device (asked under the lock); null when the device has no such file.
    sead::FileDevice* findDevice(const sead::SafeString& name, int32_t index);
    // Boot record `i` (0 to 6), read for the instruction at `at`; past the table the port stops (FIX (A)).
    ArchiveRecord* record(int32_t i, uint32_t at) const;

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
    ArchiveRecord* records[7] = {};                            // +0x1FD4: the boot records, by number
};

}  // namespace albw

#endif
