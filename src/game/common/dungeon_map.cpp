// The map of a dungeon (dungeon_map.h) and the rooms seen on it, decompiled by hand.
#include "game/common/dungeon_map.h"

#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/layout/material.h"
#include "game/layout/pane.h"
#include "game/layout/resource_accessor.h"
#include "game/sdk/gx.h"
#include "game/sead/heap.h"

namespace albw {

DungeonMap::DungeonMap() {
    for (Cover& c : covers)
        c.madeOf.setBuffer(kMost, c.buffer);
}

// 0x0052A378
int32_t MapKind::seenClips(const MapKind* self, MapClipList* out, const Room& room, int32_t floor) {
    if (!out || static_cast<uint32_t>(room.kind - 9) > 0xC)
        return 0;
    out->ptrNum = 0;
    if (!self)
        originalFaults(0x0052A39C, "no current kind: its map's rooms read through null");
    if (!self->clips)
        return 0;
    for (uint32_t i = 0; i < self->clipCount; ++i) {
        if (self->clips[i].m00 != floor)
            continue;
        const uint32_t word = 16 + (i >> 5);
        if (word >= sizeof self->bits11C / sizeof self->bits11C[0])   // FIX (A): docs/fixes.md
            originalFaults(0x0052A3D4, "a room of the map past the kind's flags: the original reads the next kind's");
        if (!(self->bits11C[word] >> (i & 31) & 1))
            continue;
        if (out->ptrNum >= out->ptrNumMax)
            break;
        out->pushBack(&self->clips[i]);
    }
    return out->ptrNum;
}

// 0x00582178
int32_t Object0070C8E0::seenClips(const Object0070C8E0* self, MapClipList* out, int32_t floor) {
    const Object00709DF8* const world = Object00709DF8::sInstance;
    if (!world)   // FIX (A), here and below: docs/fixes.md
        originalFaults(0x00582184, "no world: whether it has a map read through null");
    if (world->m61)
        return 0;
    if (!self)
        originalFaults(0x00582194, "no object at 0x0070C8E0: its kind read through null");
    return MapKind::seenClips(self->m40, out, world->room, floor);
}

// 0x00467704
void DungeonMap::roomChanged() {
    MapClipList seen;
    const int32_t count = Object0070C8E0::seenClips(Object0070C8E0::sInstance, &seen, floorShown);
    coverRooms(count ? &seen : nullptr, floorShown);
}

// 0x00468030
void DungeonMap::coverRooms(const MapClipList* seen, int32_t floor) {
    if (!file)
        return;
    // The original's list stands at 0x0079BAB4, behind a guard, and is emptied here each time.
    sead::PtrArray<uint32_t> wanted{};
    void* buffer[kMost];
    wanted.setBuffer(kMost, buffer);
    for (int32_t i = 0; i < pictureCount; ++i) {
        const Picture& p = pictures[i];
        if (!p.coversRoom || p.floor != floor)
            continue;
        bool isSeen = false;
        for (int32_t k = 0; seen && k < seen->ptrNum && !isSeen; ++k)
            isSeen = seen->at(k)->m02 == p.room;
        if (!isSeen)
            wanted.pushBack(p.pixels);
    }

    const auto isMadeOf = [&](const Cover& c) {
        if (c.madeOf.ptrNum != wanted.ptrNum)
            return false;
        for (int32_t i = 0; i < wanted.ptrNum; ++i)
            if (c.madeOf.at(i) != wanted.at(i))
                return false;
        return true;
    };
    int32_t use = static_cast<int32_t>(1u - static_cast<uint32_t>(last));
    if (isMadeOf(covers[0])) {
        use = 0;
    } else if (isMadeOf(covers[1])) {
        use = 1;
    } else {
        Cover& c = cover(use);
        if (!c.pixels)
            originalFaults(0x001104A8, "a map's cover with no pixels: cleared through null");
        mem_clr(c.pixels, kCoverBytes);
        for (int32_t i = 0; i < wanted.ptrNum; ++i) {
            const uint32_t* const from = wanted.at(i);
            if (!from)
                originalFaults(0x004682AC, "a map's picture with no pixels: read through null");
            for (uint32_t k = 0; k < kCoverWords; ++k)
                c.pixels[k] |= from[k];
        }
        for (int32_t i = 0; i < wanted.ptrNum; ++i)   // 0x0010E3C4
            c.madeOf.ptrs[i] = wanted.ptrs[i];
        if (wanted.ptrNum <= c.madeOf.ptrNumMax)
            c.madeOf.ptrNum = wanted.ptrNum;
    }

    const Cover& shown = cover(use);
    nw::lyt::TexInfo info;
    info.m00 = 1;
    info.width = info.height = info.realWidth = info.realHeight = 0x100;
    info.format = 0x13;
    info.physical = nn::gx::virtualToPhysical(shown.pixels ? sead::Heap::address3ds(shown.pixels) : 0);   // 0x001139F8
    info.loaded = true;
    if (!pane)
        originalFaults(0x00468388, "a map's cover with no picture to show it: its material asked for through null");
    nw::lyt::Material* const material = pane->getMaterial(0);
    if (!material)
        originalFaults(0x0046839C, "the picture of a map's cover with no material: its texture maps read through null");
    if (!material->mem)
        originalFaults(0x00404F34, "the picture of a map's cover with no texture map: written through null");
    nw::lyt::texmap::set(material->mem, &info);
    material->m9E &= 0xFB;   // its rows are to be made again
    last = use;
}

}  // namespace albw
