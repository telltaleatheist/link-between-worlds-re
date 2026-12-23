// A collider (collider.h), decompiled by hand.
#include "game/collision/collider.h"

#include <cstring>

#include "game/collision/collision_file.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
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

}  // namespace albw
