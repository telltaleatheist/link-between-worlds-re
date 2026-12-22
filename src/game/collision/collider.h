// A collider: a shape put where others can touch it (docs/stages.md, "Shapes, colliders and who touches whom").
#ifndef ALBW_GAME_COLLISION_COLLIDER_H
#define ALBW_GAME_COLLISION_COLLIDER_H

#include <cstdint>

#include "game/collision/shape.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"

namespace albw {

// What a collider may have in place of a plain shape (its +0x10): one that knows whose it is. None is ported.
class OwnedShape : public Shape {
public:
    uint32_t number = 0;   // +0x68: its actor's

protected:
    explicit OwnedShape(int16_t type_) : Shape(type_) {}
};

// 0x48 bytes on the 3DS, vtable 0x006ED880. A disposer: the heap it is in takes it out of its list as it goes.
class Collider final : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x48;
    // For a room below 0: the room Link is in (0x004A879C), or no room of its own (0x004A7F00).
    static constexpr int16_t kRoomNow = -100;

    Collider();   // 0x004EDC9C: it joins the current heap. It is where a heap put it.
    ~Collider() override;   // 0x004EDD04: out of the list it is in

    void setActor(uint32_t number);   // 0x004EDAD0: whose it is, and that actor's room when there is one
    void update();                    // 0x004ED9C8: its shapes'

    // The shape it goes by: +0x10 when there, else +0x18.
    Shape* first() const { return ownedShape ? ownedShape : shape; }

    OwnedShape* ownedShape = nullptr;    // +0x10
    void* m14 = nullptr;                 // +0x14
    Shape* shape = nullptr;              // +0x18
    uint32_t layer = 1;                  // +0x1C
    uint32_t actor = 0;                  // +0x20: its actor's number
    uint16_t m24 = 0;                    // +0x24
    uint32_t m28 = 0;                    // +0x28
    int16_t room = 0xFF;                 // +0x2C
    sead::TListMember<Collider> node{this};   // +0x30
    uint32_t m40 = 0;                    // +0x40
    uint8_t on = 1;                      // +0x44
};

}  // namespace albw

#endif
