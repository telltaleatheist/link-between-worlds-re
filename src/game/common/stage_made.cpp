// A place coming into being (stage_made.h), decompiled by hand. docs/stages.md, "A place comes into being, ported".
#include "game/common/stage_made.h"

#include <cstring>
#include <new>

#include "game/app/resource_root.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_mgr.h"
#include "game/sead/frame_heap.h"
#include "game/sead/heap.h"

namespace albw {

StageParts gStageParts = {
    [](StageObject*, int32_t&) { notPorted(0x002761A0); },
};

namespace {

constexpr int32_t kDemos = 8;
constexpr uint32_t kMapField = 0x15B;   // the word at 0x006935CC

bool isField(int32_t kind) { return uint32_t(kind) <= 5 || uint32_t(kind) - 0x16 <= 4; }

// The model file a demo's place shares with the dungeon or demo it is set in; empty for none. The texts are in 0x004ABA98's own code.
const char* demoModel(int32_t number) {
    switch (number) {
    case 2: return "Course/dgn_EastCommon.bch";    // 0x004ABDD0
    case 4: return "Course/Demo050_Common.bch";    // 0x004ABDEC
    case 8: return "Course/Demo090_Common.bch";    // 0x004ABE08
    default: return "";                            // 0x006C57E0
    }
}

display::BchResource* loadDemoModel(int32_t number) {
    const char* const path = demoModel(number);
    if (!*path)
        return nullptr;
    display::RenderMgr::LoadArg arg = display::RenderMgr::loadArg(sead::SafeString(path));   // inlined, 0x004ABB78
    if (!ResourceRoot::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x001E24BC, "no resource root: its 'any' device read through null");
    arg.device = ResourceRoot::sInstance->findDevice(sead::SafeString(path), -1);
    if (!arg.device)
        return nullptr;
    return static_cast<display::BchResource*>(display::RenderMgr::load(display::RenderMgr::sInstance, arg));
}

void keepEntrance(Object0070C8E0& map, const StageEntrance& e) {
    std::memcpy(&map.m10[0], e.position, sizeof e.position);
    std::memcpy(&map.m10[3], e.position2, sizeof e.position2);
    map.m28 = e.angle;
    map.m2C = int16_t(e.arg1);
    map.m2E[0] = e.room;
    map.m2E[1] = e.unique;
    map.m2E[2] = e.link;
    map.m34 = e.name;
}

}  // namespace

// 0x001BBF24
void MapKind::setRow(uint32_t number) { m10 = number < count ? rows + number : rows; }

// 0x0052A0A0
void MapKind::stageOrigin(float* out, const sead::SafeString& name) const {
    if (!out)
        return;
    const auto* const found = stages.find(name.cstr());
    const StageOrigin origin = found ? found->value : StageOrigin();
    std::memcpy(out, origin.v, sizeof origin.v);
}

// 0x005821DC
bool Object0070C8E0::isOtherMap(const Object0070C8E0* map, uint32_t id) {
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x005821E0, "no object at 0x0070C8E0: the maps of the field read through null");
    return !(map->mapLeft != 0 && map->mapLeft == id) && !(map->mapHere != 0 && map->mapHere == id);
}

// 0x004D15E8
void ActorMapField::showLow() {
    if (m564 == 0 || m560 == 0)
        return;
    const bool other = Object0070C8E0::isOtherMap(Object0070C8E0::sInstance, m560);
    if (!m530)   // FIX (A): docs/fixes.md
        originalFaults(0x004CF484, "a map with no model: whether it is shown read through null");
    m530->setShown(other);
}

// 0x004AC884
void Object0070C8E0::visitPlace(const Room& place) {
    if (!isField(place.kind))
        return;
    const int32_t number = place.number;
    if (visited.count == 0) {
        visited.pushBack(number);
        return;
    }
    int32_t i = 0;
    do {
        if (visited.at(i) == number) {
            if (visited.count != 1)
                visited.renew(number);
            return;
        }
    } while (++i != visited.count);
    if (visited.count >= visited.most) {
        const uint32_t oldest = uint32_t(visited.count > 0 ? visited.at(0) : visited.buffer[0]);
        if (!states)   // FIX (A): docs/fixes.md
            originalFaults(0x004ACAF4, "no states of the kind's stages: the oldest's cleared through null");
        states[oldest < stateCount ? oldest : 0] = StageState();
        visited.popFront();
        forgetFloorPlaces(int32_t(oldest));
    }
    visited.pushBack(number);
}

// 0x004ABA98
void Object0070C8E0::makeStage() {
    sead::FrameHeap* const heap = sead::FrameHeap::create(0, "MapMgr", sead::HeapMgr::getCurrentHeap(), 1, false);
    sead::Heap* const before = heap ? sead::HeapMgr::setCurrentHeap_(heap) : nullptr;
    m76A4[0] = 0;
    m76A4[1] = 0;
    Object00709DF8* const world = Object00709DF8::sInstance;
    if (!world)   // FIX (A): docs/fixes.md
        originalFaults(0x004ABB14, "no object at 0x00709DF8: its room read through null");
    const Room& room = world->room;
    const int32_t kind = room.kind, number = room.number;

    if (kind == kDemos) {
        bch772C = loadDemoModel(number);
        if (bch772C)
            bch7728 = bch772C;
    }
    if (!Object0070FB60::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x00556E7C, "no object at 0x0070FB60: its part read through null");
    if (Object0070FB60::sInstance->part14Is(0xA6)) {
        if (!Object00706E20::sInstance)   // FIX (A): docs/fixes.md
            originalFaults(0x004ABC58, "no actors' object: its lists of place flags read through null");
        if (!Object00706E20::sInstance->placeFlags)   // FIX (A): docs/fixes.md
            originalFaults(0x004ABC5C, "no lists of place flags: written through null");
        Object00706E20::sInstance->placeFlags->m30 = 0;
    }
    if (!m40)   // FIX (A): docs/fixes.md
        originalFaults(0x001BBF24, "no kind of place: its rows read through null");
    m40->setRow(uint32_t(number));
    stageNumber = uint32_t(number);
    const MapRow* const at = row(kind, number);
    if (!at)   // FIX (A): docs/fixes.md
        originalFaults(0x004ABCB8, "a kind of place with no rows: the first read through null");
    m5B54 = at->group;
    names[0] = at->name;
    names[1] = at->description;
    names[2] = at->author;
    visitPlace(room);
    m40->stageOrigin(origin, names[0]);

    lastStage = stage;
    void* const block = sead::allocFromCurrentHeap(StageObject::k3dsSize, sizeof(StageObject));   // 0x0010BAB4
    stage = block ? new (block) StageObject(sead::Heap::address3ds(block)) : nullptr;   // 0x00277240
    int32_t entrance = room.m08;
    gStageParts.load(stage, entrance);
    if (!stage)   // FIX (A): docs/fixes.md
        originalFaults(entrance >= 0 ? 0x004ABD54 : 0x004ABE4C, "no room for the stage object: its entrance read through null");
    if (entrance >= 0) {
        if (entrance >= StageObject::kEntrances)   // FIX (A): docs/fixes.md
            originalFaults(0x004ABD54, "an entrance past the stage's 64: what lies there is read as one");
        keepEntrance(*this, stage->entrances[entrance]);
    } else {
        keepEntrance(*this, stage->entrances[0]);
        if (placeKept != 0) {
            placeKept = 0;
            m28 = keptAngle;
            std::memcpy(&m10[0], keptPlace, sizeof keptPlace);
            std::memcpy(&m10[3], keptPlace, sizeof keptPlace);
            m2E[0] = int16_t(keptRoom);
            m2E[1] = -1;
        }
    }

    // Where he comes back to: this place, but in a dungeon or a kind from 0x24 on only when the entrance says so ("ARG" 1).
    const int32_t now = room.kind;
    if (uint32_t(now) - 9 <= 0xC || now >= 0x24) {
        if (m2C == 1)
            Object00709DF8::sInstance->room24 = room;
    } else {
        if (Object00706E20* const actors = Object00706E20::sInstance)
            for (Actor** a = actors->findKind(kMapField); a != actors->end; a = actors->findKind(a + 1, kMapField))
                if (*a)
                    static_cast<ActorMapField&>(**a).showLow();
        Object00709DF8::sInstance->room24 = room;
    }
    if (!heap)   // FIX (A): docs/fixes.md
        originalFaults(0x004ABF50, "no room for the map's frame heap: its slot +0x14 read through null");
    heap->adjust();
    sead::HeapMgr::setCurrentHeap_(before);
}

}  // namespace albw
