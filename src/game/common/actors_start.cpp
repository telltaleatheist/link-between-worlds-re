// The object at 0x00706E20 (actors.h) made, given its heaps, and deleted, decompiled by hand. docs/stages.md, "Who makes the
// actors' object".
#include <new>

#include "game/actor/actor_profile.h"
#include "game/app/resource_root.h"
#include "game/common/actors.h"
#include "game/common/byaml_iter.h"
#include "game/common/not_ported.h"
#include "game/sead/archive_res.h"
#include "game/sead/exp_heap.h"
#include "game/sead/unit_heap.h"

namespace albw {

sead::SingletonDisposer<Object00706E20>* Object00706E20::sSingletonDisposer_;

// 0x004AD590
void addPlaceFlags(Object0070C8E0* map, PlaceFlagList& list) {
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x004AD59C, "no object at 0x0070C8E0: its lists of place flags read through null");
    if (map->placeFlags.indexOf(&list) < 0)
        map->placeFlags.pushBack(&list);
}

// 0x002E011C, four times
PlaceFlagGroup::PlaceFlagGroup() {
    for (PlaceFlagList& list : lists)
        addPlaceFlags(Object0070C8E0::sInstance, list);
}

// 0x001E5A50
void Object00706E20::makeTable(int32_t count) {
    begin = nullptr;
    slotCount = 0;
    if (count > 0) {
        const uint32_t n = uint32_t(count);
        begin = static_cast<Actor**>(sead::allocFromHeap(4 * n, sead::HeapMgr::getCurrentHeap(), 4, n * sizeof(Actor*)));
        if (begin)
            slotCount = n;
    }
    for (uint32_t i = 0; i < slotCount; ++i)
        begin[i] = nullptr;
    end = begin;
    firstFree = 0;
    serial = 1;
    serialsWrapped = false;
}

// 0x004C5B2C
Object00706E20::Object00706E20(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds), queue(records), queueRoom(kMost) {
    makeTable(kMost);
}

// 0x004C4808
void Object00706E20::createInstance(sead::Heap* heap) {
    if (sInstance)
        return;
    void* const block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Object00706E20));
    if (!block) {
        sSingletonDisposer_ = nullptr;
        return;
    }
    auto* const actors = new (block) Object00706E20(heap, sead::Heap::address3ds(block));
    sSingletonDisposer_ = &actors->singletonDisposer;
    sInstance = actors;
}

void Object00706E20::deleteSingleton_() {
    sInstance->deleteAll();
    sInstance = nullptr;
}

// 0x004C5C80, with 0x004C5080 and 0x001E5B00: every actor there is deleted, those not set up yet first, then the table.
void Object00706E20::deleteAll() {
    for (sead::ListImpl* const list : {&fresh, &living})
        while (list->front() != list->end()) {
            sead::ListNode* const node = list->front();
            list->erase(node);
            gone.pushBack(node);
        }
    deleteGone();
    if (begin) {
        sead::freeBlock(begin);
        begin = nullptr;
        slotCount = 0;
    }
}

// 0x004C58F0
void Object00706E20::makeHeaps(sead::Heap* heap) {
    playerHeaps = sead::UnitHeap::create(0x24000, 1, "PlayerUnitHeap", 4, heap, false);
    smallHeaps = sead::UnitHeap::create(0x1800, 0x78, "SmallUnitHeap", 4, heap, false);
    actorHeaps = sead::UnitHeap::create(0x8000, 0xD8, "ActorUnitHeap", 4, heap, false);

    // Shift-JIS, "profile parameters"
    sead::ExpHeap* const reading = sead::ExpHeap::create(
        0, "\x83\x76\x83\x8D\x83\x74\x83\x42\x81\x5B\x83\x8B\x83\x70\x83\x89\x83\x81\x81\x5B\x83\x5E", heap, 1, false);
    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString("Archive/ActorProfile.szs");
    arg.heap = reading;
    arg.heap2 = reading;
    arg.archiveName = sead::SafeString("World");
    arg.b37 = 1;
    arg.b38 = 1;
    if (!ResourceRoot::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x0010C0CC, "no resource root at 0x00712538: its lock taken through null");
    ArchiveRecord* const files = ResourceRoot::sInstance->makeRecord(arg, nullptr);
    for (uint32_t id = 0; id < kActorIds; ++id) {   // 0x00325004 for each
        const sead::FormatFixedSafeString<64> path("%s.byaml", actorName(*actorProfile(id)));
        if (!files)   // FIX (A): docs/fixes.md
            originalFaults(0x00325034, "no archive of the actors' profiles: read through null");
        const int32_t entry = files->convertPathToEntryID(sead::SafeString(path.cstr()));
        const uint8_t* const file = entry >= 0 ? files->getFileFastImpl(entry, nullptr) : nullptr;
        if (!file)
            continue;
        sead::ArchiveRes::FileInfo info;   // for our reader, which stays inside the file
        files->getFileFastImpl(entry, &info);
        readActorProfile(*actorProfile(id), ByamlIter(file, info.length));
    }
    if (!reading)   // FIX (A): docs/fixes.md
        originalFaults(0x004C5A60, "no heap to read the actors' profiles in: destroyed through null");
    reading->destroy();
}

// 0x004C4708
void Object00706E20::makeKindHeaps(bool byLinks) {
    placeFlags = game_new<PlaceFlagGroup>();
    if (byLinks) {
        massHeaps = sead::ExpHeap::create(0xB0000, "MassExpHeap", nullptr, 1, false);
        return;
    }
    if (!ResourceRoot::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x004C47B4, "no resource root at 0x00712538: its current heap read through null");
    massUnits = sead::UnitHeap::create(0x2A800, 8, "MassUnitHeap", 4, ResourceRoot::sInstance->currentHeap, false);
}

}  // namespace albw
