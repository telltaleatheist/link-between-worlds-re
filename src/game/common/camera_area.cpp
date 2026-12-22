// The camera's limit areas (camera_area.h), decompiled by hand.
#include "game/common/camera_area.h"

#include <cfloat>
#include <cmath>
#include <new>

#include "crt/arm_arith.h"
#include "game/app/resource_root.h"
#include "game/common/byaml_iter.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/stage_file.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/engine/vec_math.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"

namespace albw {

namespace {

constexpr float kUp[3] = {0.0f, 1.0f, 0.0f};   // sead's Vector3f::ey (0x007A923C)
constexpr float kFar = 5000.0f;                // 0x00394B88

// A room's rail; null when the stage has none of that number.
const Rail* railOf(const StageRails& rails, const Placement::RailUse& use) {
    return uint32_t(use.rail) < uint32_t(rails.ptrNum) ? rails.at(use.rail) : nullptr;
}

const Rail& needRail(const StageRails& rails, const Placement::RailUse& use, uint32_t at) {
    const Rail* const rail = railOf(rails, use);
    if (!rail)   // FIX (A): docs/fixes.md
        originalFaults(at, "a room's rail that the stage does not have");
    return *rail;
}

// The rail's first point; null with no points.
const RailPoint* firstPoint(const Rail& rail) {
    return rail.points.ptrs && rail.points.ptrNum ? rail.points.at(0) : nullptr;
}

// a.z * b.x - a.x * b.z.
float turn(const float a[3], const float b[3]) { return albw_vfp_mls(a[2] * b[0], a[0], b[2]); }

}  // namespace

// --- the type checks ---

bool CameraBox::isClass(Class c) const { return c == Class::Box || c == Class::Area; }
bool CameraPath::isClass(Class c) const { return c == Class::Path || c == Class::Area; }
bool CameraRing::isClass(Class c) const { return c == Class::Ring || c == Class::Area; }

// --- a ring ---

// 0x003A1FB0
CameraRing::CameraRing(const StageRoom& of, const StageRails& rails) : CameraArea(1, of.entry.unique) {
    int32_t total = 0;
    for (int32_t i = 0; i < of.railCount; ++i)
        total += needRail(rails, of.rails[i], 0x003A204C).points.ptrNum;
    if (total > 0) {
        // Their memory is as the heap had it in the original, 0 here: an edge of no length keeps the direction it had.
        void* const block = sead::allocFromHeap(uint32_t(total) * Edge::k3dsSize, nullptr, 4,
                                                std::size_t(total) * sizeof(Edge));   // 0x0010CEE0
        if (block) {
            edges = static_cast<Edge*>(block);
            for (int32_t i = 0; i < total; ++i)
                new (&edges[i]) Edge();
            edgeMost = total;
        }
    }
    for (int32_t i = 0; i < of.railCount; ++i) {
        const Rail& rail = *railOf(rails, of.rails[i]);
        const int32_t start = edgeCount;
        for (int32_t k = 0; k < rail.points.ptrNum; ++k) {
            if (edgeCount >= edgeMost)   // FIX (A): docs/fixes.md
                originalFaults(0x003A2124, "no room for a ring's edges: written through null");
            edges[edgeCount++].point = rail.points.ptrs ? rail.points.at(k) : nullptr;
        }
        // The count of turns begins at the number of edges before this rail's, not at 0, and the last edge meets the first
        // of all the rails, not this rail's: both are the original's (docs/stages.md).
        int32_t turns = start;
        for (int32_t k = start; k < edgeCount; ++k) {
            Edge& edge = edges[k];
            const RailPoint* const point = edge.point;
            if (!point)   // FIX (A): docs/fixes.md
                originalFaults(0x003A2170, "a ring's point that is none");
            const RailPoint* const next = point->next.ptrNum ? point->next.at(0) : nullptr;
            if (!next)   // FIX (A): docs/fixes.md
                originalFaults(0x00115C70, "a ring's point with none after it");
            float d[3];
            vec3_sub(d, next->position, point->position);
            float rise = d[0] * kUp[0];
            rise = albw_vfp_mla(rise, d[1], kUp[1]);
            rise = albw_vfp_mla(rise, d[2], kUp[2]);
            float up[3];
            vec3_scale(up, kUp, rise);
            vec3_sub(d, d, up);
            float square = d[0] * d[0];
            square = albw_vfp_mla(square, d[1], d[1]);
            square = albw_vfp_mla(square, d[2], d[2]);
            const float length = std::sqrt(square);
            if (length > 0.0f) {   // not a NaN (0x003A2230)
                const float inverse = 1.0f / length;
                for (int j = 0; j < 3; ++j)
                    edge.direction[j] = d[j] * inverse;
            }
            edge.length = length;
            vec3_cross(edge.normal, kUp, edge.direction);
            vec3_normalize(edge.normal);
            float distance = edge.normal[0] * point->position[0];
            distance = albw_vfp_mla(distance, edge.normal[1], point->position[1]);
            edge.distance = albw_vfp_mla(distance, edge.normal[2], point->position[2]);
            if (k != start && turn(edges[k - 1].direction, edge.direction) < 0.0f)
                ++turns;
        }
        if (!edges)   // FIX (A): docs/fixes.md
            originalFaults(0x003A237C, "a ring with no points at all: its first edge read through null");
        if (edgeCount == 0)   // FIX (A): no edge before the first; a later rail's points set `turned` again
            continue;
        if (turn(edges[edgeCount - 1].direction, edges[0].direction) < 0.0f)
            ++turns;
        turned = turns != 0 && (turns == edgeCount || turns >= edgeCount / 2);
    }
}

// --- a path ---

CameraSegment::CameraSegment(const RailPoint& from_, const RailPoint& to_) : from(&from_), to(&to_) {
    data = this;
    vec3_sub(direction, to->position, from->position);
    direction[1] = 0.0f;
    length = vec3_normalize(direction);
    inverseLength = 1.0f / length;
    fromXz[0] = from->position[0];
    fromXz[1] = from->position[2];
    toXz[0] = to->position[0];
    toXz[1] = to->position[2];
    vec3_cross(normal, kUp, direction);
    vec3_normalize(normal);
}

namespace {

// A point on the way to the one counted, and the one before it.
struct Way {
    const RailPoint* point;
    const Way* before;
};

// 0x0043781C: a stretch counted for each point after `point`, by every way there is to it.
void countPoints(int32_t& count, const RailPoint* point, const Way* before) {
    if (!point)   // FIX (A): docs/fixes.md
        originalFaults(0x00437824, "a point after a path's that is none");
    for (const Way* w = before; w; w = w->before)
        if (w->point == point)   // FIX (A): docs/fixes.md
            originalFaults(0x0043781C, "a path that comes back to a point of its own: the call never ends");
    const Way way{point, before};
    for (int32_t i = 0; i < point->next.ptrNum; ++i) {
        countPoints(count, point->next.at(i), &way);
        ++count;
    }
}

}  // namespace

// 0x0037DCFC
void CameraPath::addSegments(const RailPoint& from, const RailPoint* to) {
    bool made = false;
    for (int32_t i = 0; i < segments.ptrNum && !made; ++i)
        made = segments.at(i)->from == &from && segments.at(i)->to == to;
    if (!made) {
        void* const block = sead::allocFromCurrentHeap(CameraSegment::k3dsSize, sizeof(CameraSegment));   // 0x0010BAB4
        if (!block)   // FIX (A): docs/fixes.md
            originalFaults(0x0037DDAC, "no room for a path's stretch: written through null");
        segments.pushBack(new (block) CameraSegment(from, *to));
    }
    for (int32_t i = 0; i < to->next.ptrNum; ++i)
        addSegments(*to, to->next.at(i));
}

// Inlined at 0x0037E3C0.
void CameraPath::joinSegments() {
    for (int32_t i = 0; i < segments.ptrNum; ++i) {
        CameraSegment* const a = segments.at(i);
        for (int32_t k = i + 1; k < segments.ptrNum; ++k) {
            CameraSegment* const b = segments.at(k);
            if (a->from == b->from)
                a->pushBackSibling(b);
            else if (a->from != b->to && a->to != b->to && a->to == b->from)
                a->pushBackChild(b);
        }
        if (!a->parent)
            roots.pushBack(a);
    }
}

// 0x0037E190
CameraPath::CameraPath(const StageRoom& of, const StageRails& rails) : CameraArea(2, of.entry.unique) {
    int32_t count = 0;
    for (int32_t i = 0; i < of.railCount; ++i) {
        const RailPoint* const first = firstPoint(needRail(rails, of.rails[i], 0x0037E22C));
        if (!first)   // FIX (A): docs/fixes.md
            originalFaults(0x0037E244, "a path's rail with no points");
        const Way way{first, nullptr};
        for (int32_t k = 0; k < first->next.ptrNum; ++k) {
            const RailPoint* const second = first->next.at(k);
            if (!second)   // FIX (A): docs/fixes.md
                originalFaults(0x0037E268, "a point after a path's first that is none");
            countPoints(count, second, &way);
            ++count;
        }
    }
    segments.allocBuffer(count, nullptr, 4);   // 0x0010B380
    if (of.railCount > 0) {
        void* const buffer = sead::allocFromHeap(uint32_t(of.railCount) * 4, nullptr, 4,
                                                 std::size_t(of.railCount) * sizeof(void*));   // 0x0010CEE0
        if (buffer)
            roots.setBuffer(of.railCount, static_cast<void**>(buffer));
    }
    for (int32_t i = 0; i < of.railCount; ++i) {
        const RailPoint& first = *firstPoint(*railOf(rails, of.rails[i]));
        for (int32_t k = 0; k < first.next.ptrNum; ++k)
            addSegments(first, first.next.at(k));
    }
    joinSegments();
    m24 = FLT_MAX;
}

// --- the list ---

CameraAreas* CameraAreas::sInstance;
sead::SingletonDisposer<CameraAreas>* CameraAreas::sSingletonDisposer_;

// 0x003947D0
CameraAreas* CameraAreas::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* const block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(CameraAreas));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            return nullptr;
        }
        sInstance = new (block) CameraAreas(heap, sead::Heap::address3ds(block));
    }
    return sInstance;
}

// 0x00394B90
void CameraAreas::deleteSingleton_() { sInstance = nullptr; }

// 0x00394D28
CameraAreas::CameraAreas(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    sSingletonDisposer_ = &singletonDisposer;   // 0x00394818
    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString("Byaml/CameraLimitArea.byaml");   // 0x006945E8
    arg.alignment = 0x20;
    arg.archiveName = sead::SafeString("World");   // 0x00694604
    arg.b34 = 7;
    arg.b35 = 4;
    arg.b36 = 0xF;
    arg.b37 = 1;
    arg.b38 = 1;
    if (!ResourceRoot::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x001E1F8C, "no resource root: its load reads its slot through null");
    file = ResourceRoot::sInstance->load(arg);   // 0x001E1EDC
}

// Inlined at 0x00394A38, 0x00394B0C and 0x00394C24: a new place at the end of the list; null when it is full or no slot is
// free, and a list with a place left then holds that null.
CameraAreas::Slot* CameraAreas::addSlot() {
    if (slots.ptrNum >= slots.ptrNumMax)
        return nullptr;
    Slot* slot = nullptr;
    if (auto* const free = slots.freeHead) {
        slots.freeHead = free->next;
        slot = new (static_cast<void*>(free)) Slot;
    }
    slots.pushBack(slot);
    return slot;
}

// The first part of 0x00394834: whether the file gives the room a box, and the box, null with no room for it.
bool CameraAreas::makeFileBox(CameraBox*& made, const StageRoom& of) const {
    const Object00709DF8* const place = Object00709DF8::sInstance;
    if (!place)   // FIX (A): docs/fixes.md
        originalFaults(0x00394868, "no object at 0x00709DF8: the game's place read through null");
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x00582278, "no object at 0x0070C8E0: its rows read through null");
    const MapRow* const row = map->row(place->room.kind, place->room.number);
    if (!row)   // FIX (A): docs/fixes.md
        originalFaults(0x00394880, "a kind with no rows: its name read through null");
    if (!file)   // FIX (A): docs/fixes.md
        originalFaults(0x00394898, "no CameraLimitArea.byaml: its bytes read through null");
    const ByamlIter top(file->data);
    ByamlIter list;
    if (!top.tryGetIterByKey(&list, row->name.cstr()))
        return false;
    ByamlIter entry;
    for (int32_t i = 0; i < list.getSize(); ++i) {
        int32_t unique = 0, type = 0;
        if (!list.tryGetIterByIndex(&entry, i) || !entry.tryGetIntByKey(&unique, "uniqId") || of.entry.unique != unique ||
            !entry.tryGetIntByKey(&type, "type"))
            continue;
        ByamlIter box;
        if (type != 0 || !entry.tryGetIterByKey(&box, "AABB"))
            return false;
        float v[6] = {};   // FIX (A): docs/fixes.md: a number the file leaves out is 0
        for (int32_t k = 0; k < 6; ++k)
            box.tryGetFloatByIndex(&v[k], k);
        void* const block = sead::allocFromCurrentHeap(CameraBox::k3dsSize, sizeof(CameraBox));   // 0x0010BAB4
        made = block ? new (block) CameraBox(unique) : nullptr;
        for (int k = 0; made && k < 3; ++k) {
            const float a = v[k], b = v[3 + k];
            const bool rising = a < b;   // not when one is a NaN (0x003949FC)
            made->min[k] = rising ? a : b;
            made->max[k] = rising ? b : a;
        }
        return true;
    }
    return false;
}

// 0x00394834
CameraArea* CameraAreas::makeArea(const StageRoom& of, const StageRails& rails) {
    if (of.railCount > 0)
        return makeRailArea(of, rails);
    CameraBox* made = nullptr;
    if (makeFileBox(made, of)) {
        Slot* const slot = addSlot();
        if (!slot)   // FIX (A): docs/fixes.md
            originalFaults(0x00394A88, "no place for a room's area from the file: written through null");
        slot->area = made;
        if (made)
            return made;   // with no room for it, its place stays taken by none and the room gets the plain box too
    }
    void* const block = sead::allocFromCurrentHeap(CameraBox::k3dsSize, sizeof(CameraBox));   // 0x0010BAB4
    made = block ? new (block) CameraBox(of.entry.unique) : nullptr;
    for (int k = 0; made && k < 3; ++k) {
        made->min[k] = -kFar;
        made->max[k] = kFar;
    }
    Slot* const slot = addSlot();
    if (!slot)   // FIX (A): docs/fixes.md
        originalFaults(0x00394B58, "no place for a room's area: written through null");
    slot->area = made;
    return made;
}

// 0x00394BC4
CameraArea* CameraAreas::makeRailArea(const StageRoom& of, const StageRails& rails) {
    Slot* slot = nullptr;
    for (int32_t i = 0; i < slots.ptrNum && !slot; ++i) {
        const CameraArea* const area = slots.at(i)->area;
        if (!area)   // FIX (A): docs/fixes.md
            originalFaults(0x00394BF8, "a place whose area had no room: its room's number read through null");
        if (area->unique == of.entry.unique)
            slot = slots.at(i);
    }
    if (!slot)
        slot = addSlot();
    bool ring = false, open = false;
    for (int32_t i = 0; i < of.railCount; ++i)
        (needRail(rails, of.rails[i], 0x00394CA8).ring ? ring : open) = true;
    CameraArea* made = nullptr;
    if (ring) {
        void* const block = sead::allocFromCurrentHeap(CameraRing::k3dsSize, sizeof(CameraRing));   // 0x0010BAB4
        made = block ? new (block) CameraRing(of, rails) : nullptr;
    } else if (open) {
        void* const block = sead::allocFromCurrentHeap(CameraPath::k3dsSize, sizeof(CameraPath));   // 0x0010BAB4
        made = block ? new (block) CameraPath(of, rails) : nullptr;
    }
    if (!slot)   // FIX (A): docs/fixes.md
        originalFaults(ring || open ? 0x00394D1C : 0x00394D20, "no place for a room's area: used through null");
    if (ring || open)
        slot->area = made;
    return slot->area;
}

// 0x00394794
void CameraAreas::clear() {
    for (int32_t i = 0; i < slots.ptrNum; ++i)
        slots.freeHead = new (static_cast<void*>(slots.at(i))) sead::ObjArray<Slot>::FreeSlot{slots.freeHead};
    slots.ptrNum = 0;
}

}  // namespace albw
