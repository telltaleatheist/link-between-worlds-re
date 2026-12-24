// A collider: a shape put where others can touch it (docs/stages.md, "Shapes, colliders and who touches whom").
#ifndef ALBW_GAME_COLLISION_COLLIDER_H
#define ALBW_GAME_COLLISION_COLLIDER_H

#include <cstdint>

#include "game/collision/file_shape.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/safe_string.h"

namespace albw {

class BallShape;
struct LineQuery;

// Told that something touched a collider (its +0x28).
class ColliderWatcher {
public:
    virtual void touched(const uint32_t& number, bool byBall) = 0;   // +0x00: whose it was; a line's is false

protected:
    ~ColliderWatcher() = default;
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

    // The collision file at `path` (CollisionFile::load) as its shape, from the current heap: 0x004EDC5C, one that stands still,
    // 0x004EDB28, one that can be moved, turned and stretched. One there was is let go of, not ended. FIX (A): with no room they stop.
    void makeStill(const sead::SafeString& path);
    void makeMoved(const sead::SafeString& path);
    void setPlace(const float place[3]);   // 0x004EDAB0: of the shape from a file
    void setPart(uint16_t part);           // 0x004EDB1C: its FileShape::part

    // +0x08 (0x005896AC, moved_ball.cpp): whether `ball` meets one of its shapes, on the way the query says; of one with both the shape from a file
    // says, when it is near. `push`, when not null, is made to hold how far each pushes the ball out.
    bool ball(float push[6], const LineQuery& query, const BallShape& ball);
    // +0x0C (0x00589A8C): whether the line meets one of its shapes, and the line's listener takes it (line.h). `push`, when not null, is made
    // to hold how far each moves the line's end.
    bool line(float push[6], const LineQuery& query);

    // The shape it goes by: +0x10 when there, else +0x18.
    Shape* first() const { return fileShape ? static_cast<Shape*>(fileShape) : shape; }

    FileShape* fileShape = nullptr;      // +0x10
    ShapeTransform* transform = nullptr; // +0x14: its transform; null for one that stands still
    Shape* shape = nullptr;              // +0x18
    uint32_t layer = 1;                  // +0x1C
    uint32_t actor = 0;                  // +0x20: its actor's number
    uint16_t m24 = 0;                    // +0x24
    ColliderWatcher* watcher = nullptr;  // +0x28
    int16_t room = 0xFF;                 // +0x2C
    sead::TListMember<Collider> node{this};   // +0x30
    uint32_t m40 = 0;                    // +0x40
    uint8_t on = 1;                      // +0x44
};

}  // namespace albw

#endif
