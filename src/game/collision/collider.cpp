// A collider (collider.h), decompiled by hand.
#include "game/collision/collider.h"

#include <cfloat>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/collision/collision_file.h"
#include "game/collision/line.h"
#include "game/collision/shape_line.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"
#include "game/sead/heap.h"

namespace albw {

Collider::Collider()
    : sead::IDisposer(nullptr, HeapNullOption::CurrentHeap, sead::Heap::address3ds(this)) {}

Collider::~Collider() {
    if (sead::ListImpl* const list = node.list) {
        node.list = nullptr;
        list->erase(&node);
    }
}

// 0x004EDAD0
void Collider::setActor(uint32_t number) {
    actor = number;
    if (fileShape)
        fileShape->number = number;
    if (const Actor* const owner = Object00706E20::find(Object00706E20::sInstance, number))
        room = owner->record.room;
}

// 0x004ED9C8
void Collider::update() {
    if (fileShape)
        fileShape->update();
    if (shape)
        shape->update();
}

// 0x004EDC5C
void Collider::makeStill(const sead::SafeString& path) {
    CollisionFile* const file = CollisionFile::load(path);
    fileShape = game_new<FileShape>();
    transform = nullptr;
    if (!fileShape)   // FIX (A): docs/fixes.md
        originalFaults(file ? 0x00431F2C : 0x00431F38, "no room for a shape: its file written through null");
    fileShape->setFile(file);
}

// 0x004EDB28
void Collider::makeMoved(const sead::SafeString& path) {
    CollisionFile* const file = CollisionFile::load(path);
    auto* const made = game_new<MovedFileShape>();
    if (!made)   // FIX (A): docs/fixes.md
        originalFaults(file ? 0x00431F2C : 0x00431F38, "no room for a shape: its file written through null");
    fileShape = made;
    transform = &made->transform;
    made->setFile(file);
}

// 0x004EDAB0
void Collider::setPlace(const float place[3]) {
    if (!fileShape)   // FIX (A): docs/fixes.md
        originalFaults(0x004EDAB8, "a collider with no shape from a file: its place written through null");
    std::memcpy(fileShape->position, place, 12);
}

// 0x004EDB1C
void Collider::setPart(uint16_t part) {
    if (!fileShape)   // FIX (A): docs/fixes.md
        originalFaults(0x004EDB20, "a collider with no shape from a file: its part written through null");
    fileShape->part = part;
}

namespace {

void hold(float box[6], const float place[3]) {
    grow_bounds(reinterpret_cast<uint8_t*>(box), reinterpret_cast<const uint8_t*>(place));
}

// Whether the shape's box meets the one about the line; not when a number of theirs does not compare.
bool boxesMeet(const Shape& shape, const float box[6]) {
    for (int i = 0; i < 3; ++i)
        if (arm_fcmp(shape.boxMin[i], box[3 + i]).hi() || arm_fcmp(shape.boxMax[i], box[i]).lt())
            return false;
    return true;
}

bool hasBox(const Shape& shape) {
    for (int i = 0; i < 3; ++i)
        if (arm_fcmp(shape.boxMin[i], shape.boxMax[i]).gt())
            return false;
    return true;
}

}  // namespace

// 0x00589A8C
bool Collider::line(float push[6], const LineQuery& query) {
    const auto check = [&](uint32_t from, uint32_t to) {   // FIX (A): docs/fixes.md
        if (!query.from || !query.to)
            originalFaults(query.from ? to : from, "a line without one of its ends: read through null");
    };
    bool met = false;
    if (fileShape) {
        check(0x0068B204, 0x0068B204);
        float box[6] = {FLT_MAX, FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
        hold(box, query.from);
        hold(box, query.to);
        if (!(query.gathered && fileShape->nearFaces[0] == 0) && boxesMeet(*fileShape, box))
            met = fileShape->line(push, query);
    }
    if (shape && (query.mask >> (shape->flags & 0x1F) & 1) != 0) {
        const float box[6] = {shape->boxMin[0], shape->boxMin[1], shape->boxMin[2], shape->boxMax[0], shape->boxMax[1], shape->boxMax[2]};
        LineAnswer answer;
        const bool asked = push || query.listener, boxed = hasBox(*shape);
        check(boxed ? 0x00589C04 : 0x00589C7C, boxed ? 0x00589C18 : 0x00589C94);
        if ((!boxed || lineMeetsBox(query.from, query.to, box, nullptr, nullptr))
            && lineMeetsShape(query.from, query.to, *shape, asked ? &answer : nullptr)) {
            answer.number = actor;
            answer.kind = shape->flags;
            answer.m24 = shape->m2C;
            answer.part = m24;
            // One that is refused takes back what the shape from a file said too.
            if (query.listener && !query.listener->met(answer))
                return false;
            met = true;
            if (push) {
                float way[3];
                vec3_scale(way, answer.normal, answer.m1C);
                hold(push, way);
            }
        }
    }
    if (met && watcher)
        watcher->touched(query.number, false);
    return met;
}

}  // namespace albw
