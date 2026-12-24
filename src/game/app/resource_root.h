// The resource root: the 0x1FF4-byte singleton main makes in the first root heap (0x00101E6C), which makes the
// 26.4 MB "Res:Root" heap, the "ctr" and "any" file devices and the VRAM slots (docs/native-objects.md, "The
// start-up"). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_APP_RESOURCE_ROOT_H
#define ALBW_GAME_APP_RESOURCE_ROOT_H

#include <cstdint>

#include "game/sead/archive_res.h"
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

// A boot archive's record (0x138 bytes, made by the archive factory's slot +0x1C, 0x006894D0, constructor
// 0x0025C060): a disposer, the archive (sead's SHARC resource, +0x10), its name, the two bytes the root writes and the
// "arc" device over the archive (+0xE4). docs/file-devices.md, "The boot archives".
class ArchiveRecord : public sead::IDisposer, public sead::SharcArchiveRes {
public:
    static constexpr uint32_t k3dsSize = 0x138;
    static constexpr uint32_t kDeviceOffset = 0xE4;

    // 0x0025C060: the factory's record's disposer joins the current heap (`heap` null, option CurrentHeap).
    ArchiveRecord(sead::Heap* heap, sead::IDisposer::HeapNullOption option, uint32_t address3ds);
    // 0x0025C204 (and 0x0058E5A8, its entry through the archive's vtable): the root's table forgets the record when
    // it holds it, then the device, the archive and the disposer go.
    ~ArchiveRecord() override;

    sead::FixedSafeString<128> name;   // +0x54
    uint8_t slotIndex = 7;             // +0xE0: the root's slot in use when the record was made
    int8_t index = -1;                 // +0xE1: which boot record it is
    sead::ArchiveFileDevice archiveDevice;   // +0xE4
    // The device the root's load reads the record's archive through and compares a given device with: the original's
    // +0xE4, archiveDevice. Kept apart so the tests of the root's load can give a record a device of their own
    // (tests/objects/resload_ops.cpp).
    sead::FileDevice* device = &archiveDevice;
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
    // 0x001E0B94: the same for a file given by its whole path; inline in findDevice (`at` where the record is read).
    sead::FileDevice* deviceWith(const sead::SafeString& path, int32_t index, uint32_t at = 0x001E0BB4);
    // 0x001E0C5C: the slots after the current one up to `level` opened: each takes all the heap before it has free as a
    // heap of its own ("Res:Game", "Res:Course", "Res:StageHead", then the next table's), empty, and becomes the current
    // one; then the VRAM slots' push. Nothing for 0 or a level already open.
    void openSlots(int32_t level);
    // 0x001E0F00: slot `level`'s heap destroyed, with those made in it; it and every slot after it emptied, the slot
    // before it current; then the VRAM slots' pop. Nothing for 0 or a level not open.
    void closeSlots(int32_t level);
    // 0x001E0EF8: closeSlots(1), at a scene's exit.
    void closeScene() { closeSlots(1); }
    // 0x001E1750, first in a scene's prepare: slot 1 closed and opened again, then three heaps made in it: "Res:Get",
    // "Res:PlayerItem" and "Res:LinkAnm2", each into a slot of its own.
    void openScene();
    // 0x001E18A8, first in a stage's prepare: slot 3 closed and opened again, and from what it has free the slots of a stage: with
    // `two`, slot 6 for what a stage that is left has in VRAM ("Res:Temp") and slots 4 and 5 for two stages, a half each
    // ("Res:Stage0", "Res:Stage1"); else both are slot 3's own heap. The one not in use last becomes the current one. FIX (A):
    // with no current heap the original reads through null.
    void openStages(bool two);
    // 0x001E0AF4, once the stage that was walked out of may go: each of its files told (NamedResource::letGo), then all of them
    // and their heap's blocks dropped at once. FIX (A): with no root, a file missing or no heap the original reads through null.
    static void dropLeftStage(ResourceRoot* self);
    // 0x001E1A88: a neighbor of the stage being played read ahead, into the slot of the stage that was left (5 less +0x1FA0):
    // that heap emptied, "ArcHeap" made in it and the argument's archive read there as boot record 4 would be, then "Sub" made
    // in what is left. The record, in no table yet, or null. `streamed`: through 0x001E14F8, which the game never asks for.
    // FIX (A): no heap in the slot, or none made for a record that was, is read through null.
    ArchiveRecord* readNextStage(const sead::ResourceLoadArg& arg, bool streamed);
    // 0x001E14F8: the archive the argument names read and unpacked 0x25800 bytes at a time, which +0x1FF0 stops while less
    // than 0.3 of it is there. Null when there is no such file, it was stopped or it isn't a Yaz0 file. (Its callers all pass
    // readNextStage no `streamed`: never called; preserved.)
    ArchiveRecord* readStreamed(const sead::ResourceLoadArg& arg);
    // 0x001E1D44, as the player walks over the edge: the slots of the two stages change places, so the current one is the
    // one read ahead, and what the stage being left has in VRAM goes back to main memory (NamedResource::leaveVram, in slot
    // 6's heap, emptied first), then the VRAM slots from 3 on are let go of and opened again for the new stage.
    void changeStages();
    // 0x001E06AC: boot record `i` replaced; the one that was there.
    ArchiveRecord* replaceRecord(int32_t i, ArchiveRecord* record);
    // 0x001E1E84 and 0x001E1EA8: the heap of "Res:LinkAnm2" and of "Res:PlayerItem" emptied, what is in it destroyed. FIX (A):
    // with no scene open there is none, and the original goes through null.
    sead::Heap* emptyLinkAnm2();
    sead::Heap* emptyPlayerItem();
    // Boot record `i` (0 to 6), read for the instruction at `at`; past the table the port stops (FIX (A)).
    ArchiveRecord* record(int32_t i, uint32_t at) const;

    sead::SingletonDisposer<ResourceRoot> singletonDisposer;   // +0x0000
    ResourceSlot slots[kSlots];                                // +0x0010
    ResourceSlot m1628;                                        // +0x1628: "Res:Get"
    ResourceSlot m1950;                                        // +0x1950: "Res:PlayerItem"
    ResourceSlot m1C78;                                        // +0x1C78: "Res:LinkAnm2"
    uint32_t m1FA0 = 0;                                        // +0x1FA0: the slot of the stage being played, less 4 (the other's is 5 less this)
    int32_t current = 0;                                       // +0x1FA4: the slot in use
    sead::Heap* currentHeap = nullptr;                         // +0x1FA8: its heap
    sead::PtrArrayImpl* currentResources = nullptr;            // +0x1FAC: its array
    VramSlots* vramSlots = nullptr;                            // +0x1FB0
    sead::CriticalSection cs;                                  // +0x1FB4
    sead::AnyFileDevice* anyDevice = nullptr;                  // +0x1FD0
    ArchiveRecord* records[7] = {};                            // +0x1FD4: the boot records, by number
    uint8_t stopReading = 0;                                   // +0x1FF0: set to stop readStreamed; the constructor leaves it
};

}  // namespace albw

#endif
