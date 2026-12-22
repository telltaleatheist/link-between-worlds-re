// A collider (collider.h), decompiled by hand.
#include "game/collision/collider.h"

#include "game/common/actors.h"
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
    if (ownedShape)
        ownedShape->number = number;
    if (const Actor* const owner = Object00706E20::find(Object00706E20::sInstance, number))
        room = owner->record.room;
}

// 0x004ED9C8
void Collider::update() {
    if (ownedShape)
        ownedShape->update();
    if (shape)
        shape->update();
}

}  // namespace albw
