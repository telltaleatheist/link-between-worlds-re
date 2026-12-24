// The object at 0x00709D28 (collision_mgr.h), decompiled by hand.
#include "game/collision/collision_mgr.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/collision/line.h"
#include "game/collision/wall_shapes.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/stage_lookups.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/engine/vec_math.h"

namespace albw {

CollisionMgr* CollisionMgr::sInstance;
sead::SingletonDisposer<CollisionMgr>* CollisionMgr::sSingletonDisposer_;
CollisionFileFactory* CollisionMgr::sLoader;
CollisionMgr::CellLists CollisionMgr::sLineCells;
Collider* CollisionMgr::sAsked;

namespace {

constexpr int32_t kTwo = 0x40000000;   // the bits of 2.0, compared as numbers

bool overTwo(float high, float low) { return albw_f32_bits_s(albw_f32_canon(high - low)) > kTwo; }

int32_t cellStep(float place, float low, float high) {
    const int32_t step = albw_f32_to_s32((place - (low + high) * 0.5f + 26.0f) * 0.5f);
    return step <= 0 ? 0 : step >= 26 ? 25 : step;
}

CollisionMgr& there(CollisionMgr* mgr, uint32_t at) {
    if (!mgr)   // FIX (A): docs/fixes.md
        originalFaults(at, "no object at 0x00709D28");
    return *mgr;
}

void standStill(Collider& collider, uint32_t layer) {
    collider.layer = layer;
    for (Shape* const shape : {static_cast<Shape*>(collider.fileShape), collider.shape})
        if (shape) {
            std::memcpy(shape->last, shape->position, 12);
            std::memcpy(shape->from, shape->position, 12);
        }
}

// The list `layer` (6 or more: the first) of the collider's room, or of every room when its own is below 0.
sead::ListImpl& listOf(CollisionMgr* mgr, const Collider& collider, uint32_t layer, uint32_t atMap, uint32_t atList) {
    const uint32_t i = layer < CollisionMgr::kLayers ? layer : 0;
    return collider.room < 0 ? there(mgr, atList).everywhere[i]
                             : stageRoom(Object0070C8E0::sInstance, collider.room, atMap, atList, atList).m4B4[i];
}

}  // namespace

// 0x004EE484
CollisionTarget::CollisionTarget(uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds) {}

// 0x004EE540
CollisionTarget::~CollisionTarget() {
    for (sead::TListMember<CollisionTarget>* const n : {&node50, &node})
        if (sead::ListImpl* const in = n->list) {
            n->list = nullptr;
            in->erase(n);
        }
}

// 0x004EDEA0
void CollisionTarget::setActor(uint32_t actor) {
    number = actor;
    if (const Actor* const owner = Object00706E20::find(Object00706E20::sInstance, actor))
        room = static_cast<uint16_t>(owner->record.room);
}

bool CollisionTarget::touchedBy(float*, const CollisionQuery&) { notPorted(0x004EDD4C); }

// 0x004AB3EC
void CollisionMgr::makeLoader() {
    loader.emplace(singletonDisposer.objectAddress3ds + 0xBF50);
    numberWallCorners();
    WallMemory::create();
    makeWallShapes();
    if (!sead::ResourceMgr::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x0010F1DC, "no resource manager: the loader of collision files put in its list");
    sead::ResourceMgr::sInstance->registerFactory(&*loader, sead::SafeString("kcl"));   // 0x0048B8B8
    sLoader = &*loader;
    mBF48 = 0x104;
}

// 0x004A9948
void CollisionMgr::addTarget(CollisionTarget& target, uint32_t i) {
    target.list = static_cast<uint8_t>(i);
    targets[i < kTargetLists ? i : 0].pushBackMember(&target.node);
}

// 0x004A8304
void CollisionMgr::remove(Collider& collider) {
    sead::ListImpl* const in = collider.node.list;
    if (!in)
        return;
    collider.node.list = nullptr;
    in->erase(&collider.node);
}

// 0x00581A18
uint32_t CollisionMgr::cellOf(const float place[3], int32_t room) {
    const StageRoom& r = stageRoom(Object0070C8E0::sInstance, room, 0x00581A30, 0x00581A40, 0x00581A40);
    const int32_t x = cellStep(place[0], r.boxMin[0], r.boxMax[0]);
    const int32_t z = cellStep(place[2], r.boxMin[2], r.boxMax[2]);
    return uint32_t(x + 26 * z);
}

// 0x004A8610. FIX (A): docs/fixes.md.
void CollisionMgr::addRooms(CollisionMgr* mgr, StageObject& stage) {
    if (!mgr)
        originalFaults(0x004A8640, "no object at 0x00709D28: its list of rooms read through null");
    const auto add = [&](int32_t number, uint32_t at) {
        if (static_cast<uint32_t>(number) >= static_cast<uint32_t>(StageObject::kRooms))
            originalFaults(at, "a room past the stage's 64: its place in the list read past the rooms");
        sead::ListNode& node = stage.rooms[number].node504;
        if (!node.next && !node.prev)
            mgr->mBF3C.pushBack(&node);
    };
    add(stage.room, 0x004A8650);
    const StageRoomList& lead = stage.rooms[stage.room].namedBy;
    for (int32_t i = 0; i < lead.size(); ++i)
        add(lead.at(i)->number, 0x004A86C4);
}

// 0x004A872C. FIX (A): docs/fixes.md.
void CollisionMgr::startRooms(CollisionMgr* mgr, StageObject& stage) {
    const int16_t room = stage.room;
    if (!mgr)
        originalFaults(0x004A8748, "no object at 0x00709D28: where a room's place in its list is read through null");
    if (!mgr->node114.next && !mgr->node114.prev)
        mgr->mBF3C.pushBack(&mgr->node114);
    if (room >= 0)
        addRooms(mgr, stage);
}

// 0x004A879C
void CollisionMgr::add(CollisionMgr* mgr, Collider& collider, uint32_t layer) {
    collider.layer = layer;
    const Shape* const shape = collider.first();
    if (!shape)   // FIX (A): docs/fixes.md
        originalFaults(0x004A8858, "a collider with no shape: its box read through null");
    if (overTwo(shape->boxMax[0], shape->boxMin[0]) || overTwo(shape->boxMax[2], shape->boxMin[2])) {
        addToRoom(mgr, collider, layer);
        return;
    }
    if (collider.room < 0) {
        const bool fromFile = collider.fileShape != nullptr;
        stageRoom(Object0070C8E0::sInstance, -1, fromFile ? 0x004A8810 : 0x004A889C, fromFile ? 0x004A8814 : 0x004A88A0, 0x00581A40);
    }
    const uint32_t cell = cellOf(shape->position, collider.room);
    there(mgr, 0x0010F1DC).cells[cell][layer < kLayers ? layer : 0].pushBackMember(&collider.node);
}

// 0x004A7F00
void CollisionMgr::addToRoom(CollisionMgr* mgr, Collider& collider, uint32_t layer) {
    standStill(collider, layer);
    listOf(mgr, collider, layer, 0x004A7FC8, 0x0010F1DC).pushBackMember(&collider.node);
}

// 0x004A9510
void CollisionMgr::addToRoomFirst(CollisionMgr* mgr, Collider& collider, uint32_t layer) {
    standStill(collider, layer);
    listOf(mgr, collider, layer, 0x004A95D8, 0x0049F6DC).pushFrontMember(&collider.node);
}

bool CollisionMgr::ask(const sead::ListImpl& list, float push[6], const CollisionQuery& query) {
    bool any = false;
    for (const sead::ListNode* node = list.front(); node != list.end(); node = node->next) {
        CollisionTarget& target = *static_cast<const sead::TListMember<CollisionTarget>*>(node)->data;
        if (query.number == target.number || target.on == 0)
            continue;
        if (target.touchedBy(query.place ? push : nullptr, query))
            any = true;
        if (stop != 0)
            break;
    }
    return any;
}

bool CollisionMgr::askEverywhere(float push[6], uint32_t i, const CollisionQuery& query) {
    stop = 0;
    return ask(targets[i < kTargetLists ? i : 0], push, query);
}

bool CollisionMgr::askRoom(const sead::ListImpl* lists, float push[6], uint32_t i, const CollisionQuery& query) {
    stop = 0;
    const bool any = ask(lists[i < kTargetLists ? i : 0], push, query);
    if (stop != 0)
        return any;
    return askEverywhere(push, i, query) || any;
}

// 0x004A8F40
bool CollisionMgr::query(CollisionMgr* mgr, const CollisionQuery& query, uint32_t mask) {
    float push[6] = {};   // 0x0068B2DC on zeros
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    const Actor* const actor = Object00706E20::find(Object00706E20::sInstance, query.number);
    int32_t room = actor ? actor->record.room : -1;
    if (room < 0) {
        if (!map)   // FIX (A): docs/fixes.md
            originalFaults(0x004A8FAC, "no object at 0x0070C8E0");
        if (!map->stage)   // FIX (A): docs/fixes.md
            originalFaults(0x004A8FB8, "no stage");
        room = map->stage->room;
    }
    if (room >= 0 && !map)   // FIX (A): docs/fixes.md
        originalFaults(0x004A8FD4, "no object at 0x0070C8E0");
    bool any = false;
    for (uint32_t i = 0; i < kTargetLists; ++i) {
        if ((mask & (1u << i)) == 0)
            continue;
        CollisionMgr& m = there(mgr, room < 0 ? 0x004A9AF8 : 0x004A9A24);
        if (room < 0 ? m.askEverywhere(push, i, query)
                     : m.askRoom(stageRoom(map, room, 0, 0x004A9A3C, 0x004A9A3C).m400, push, i, query))
            any = true;
        if (m.stop != 0)
            break;
    }
    if (any && query.place) {
        vec3_add(query.place, query.place, push);
        vec3_add(query.place, query.place, push + 3);
    }
    return any;
}

// 0x004A97F8. From the square before the lower of the two numbers on, row by row: as wide as what is left of their difference past whole rows,
// so a line toward lower x and higher z has all but whole rows (docs/collision.md, "Which squares").
void CollisionMgr::gatherCells(CollisionMgr* mgr, const float from[3], const float to[3], CellLists& out, uint32_t layer) {
    constexpr int32_t kRow = 26;
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x004A9818, "no object at 0x0070C8E0");
    if (!map->stage)   // FIX (A): docs/fixes.md
        originalFaults(0x004A981C, "no stage");
    if (!from)   // FIX (A): docs/fixes.md
        originalFaults(0x00581A24, "a line without a start: read through null");
    const int32_t a = int32_t(cellOf(from, map->stage->room)), b = int32_t(cellOf(to, map->stage->room));
    const int32_t first = std::min(a, b), rows = std::abs((b - a) / kRow) + 2, columns = std::abs((b - a) % kRow) + 2;
    int32_t taken = 0;
    for (int32_t row = -1; row < rows; ++row) {
        const int32_t start = first + kRow * row;
        if (start < 0 || start >= int32_t(kCells))
            continue;
        for (int32_t cell = start - 1; cell < start + columns; ++cell) {
            if (cell < 0 || cell >= int32_t(kCells))
                continue;
            if (++taken >= CellLists::kMost)
                return;
            if (out.count < CellLists::kMost)
                out.lists[out.count++] = &mgr->cells[cell][layer < kLayers ? layer : 0];
        }
    }
}

bool CollisionMgr::askLine(const sead::ListImpl& list, float push[6], const LineQuery& query) {
    bool any = false;
    for (const sead::ListNode* node = list.front(); node != list.end(); node = node->next) {
        Collider& collider = *static_cast<const sead::TListMember<Collider>*>(node)->data;
        sAsked = &collider;
        if (query.number != collider.actor && collider.on != 0) {
            if (collider.line(query.place ? push : nullptr, query))
                any = true;
            if (stop != 0) {
                sAsked = nullptr;
                break;
            }
        }
        sAsked = nullptr;
    }
    return any;
}

// 0x004A8030
bool CollisionMgr::line(CollisionMgr* mgr, const LineQuery& query, uint32_t layers) {
    float push[6] = {};   // 0x0068B2DC on zeros
    CollisionMgr& m = there(mgr, 0x004A80B4);
    m.stop = 0;
    bool any = false;
    const auto ask = [&](const sead::ListImpl& list) {
        if (m.askLine(list, push, query))
            any = true;
        return m.stop == 0;
    };
    const auto askLayer = [&](uint32_t layer) {
        for (const sead::ListNode* node = m.mBF3C.front(); node != m.mBF3C.end(); node = node->next)
            if (!ask(static_cast<const sead::TListNode<sead::ListImpl>*>(node)->data[layer]))
                return false;
        sLineCells.count = 0;
        if (query.to)
            gatherCells(mgr, query.from, query.to, sLineCells, layer);
        const int32_t count = sLineCells.count;
        for (int32_t i = 0; i < count; ++i) {
            if (i >= sLineCells.count)   // FIX (A): docs/fixes.md
                originalFaults(0x004A8228, "a line asked within another left fewer squares: a list read through null");
            if (!ask(*sLineCells.lists[i]))
                return false;
        }
        return true;
    };
    for (uint32_t layer = 0; layer < kLayers; ++layer)
        if ((layers >> layer & 1) != 0 && !askLayer(layer))
            break;
    if (any && query.place) {
        vec3_add(query.place, query.place, push);
        vec3_add(query.place, query.place, push + 3);
    }
    return any;
}

}  // namespace albw
