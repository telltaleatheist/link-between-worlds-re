// The object at 0x00709D28: where every collider is, and who is told when a shape is tried against them (docs/stages.md,
// "Shapes, colliders and who touches whom").
#ifndef ALBW_GAME_COLLISION_COLLISION_MGR_H
#define ALBW_GAME_COLLISION_COLLISION_MGR_H

#include <cstdint>

#include "game/collision/collider.h"
#include "game/sead/list.h"

namespace albw {

struct ActorReaction;

// A shape tried against the lists (0x24 bytes on the 3DS; 0x004331A0). Link's own code gives it by the addresses it
// knows (HitQuery, src/game/player/state_machine.h).
struct CollisionQuery {
    float* place = nullptr;        // +0x00: moved out of what it touches; null and nothing is
    const void* m04 = nullptr;     // +0x04
    float m08 = 0.0f;              // +0x08
    uint32_t number = 0;           // +0x0C: whose it is: that actor's own are passed over
    int16_t room = -1;             // +0x10
    uint32_t m14 = 0xFF;           // +0x14
    const ActorReaction* reaction = nullptr;   // +0x18
    Shape* shape = nullptr;        // +0x1C
    uint8_t m20 = 0;               // +0x20
};

// What answers for itself when a shape is tried (its class is not traced; 0x62 bytes or more on the 3DS). Its slot +0x10
// is each kind's own: none is ported.
class CollisionTarget {
public:
    // +0x10: whether the query's shape touches it. `push` (null when the query has no place) takes how far out of it the
    // place is moved: two vectors, both added.
    virtual bool touchedBy(float push[6], const CollisionQuery& query) = 0;

    sead::TListNode<CollisionTarget> node{this};
    uint32_t number = 0;   // +0x14: its actor's
    uint8_t on = 0;        // +0x61

protected:
    ~CollisionTarget() = default;
};

// 0xBFA8 bytes on the 3DS. 0x004A90B8 makes it (not ported); of its constructor, 0x004AB348, what is here is all up to
// 0x004AB3EC, where the loader of the stages' collision files begins.
class CollisionMgr {
public:
    static constexpr uint32_t kCells = 26 * 26;
    static constexpr uint32_t kLayers = 6;
    static constexpr uint32_t kTargetLists = 15;

    // 0x004A879C: a collider put in the list `layer` (6 or more: the first) of the cell its shape stands in. One whose box is
    // more than 2 wide or deep goes to its whole room's (addToRoom).
    static void add(CollisionMgr* mgr, Collider& collider, uint32_t layer);
    // 0x004A7F00: its shapes taken as standing still, it goes in the list `layer` of its room, or of every room when its own
    // is below 0.
    static void addToRoom(CollisionMgr* mgr, Collider& collider, uint32_t layer);
    // 0x00581A18: the cell of a place in a room: 2 by 2 each, 26 by 26 of them about the room's middle; a place outside takes
    // the nearest.
    static uint32_t cellOf(const float place[3], int32_t room);

    // 0x004A8F40: each target there is in the room of the query's actor (Link's when that has none) and in every room, in the
    // lists `mask` has a bit for, asked whether the query's shape touches it, until one ends the asking (`stop`). Whether
    // any did; then the query's place is moved.
    static bool query(CollisionMgr* mgr, const CollisionQuery& query, uint32_t mask);

    sead::ListImpl targets[kTargetLists];      // +0x10: those of every room
    sead::ListImpl everywhere[kLayers];        // +0xC4: the colliders of every room
    int32_t m10C = -1;                         // +0x10C
    uint8_t m110 = 0;                          // +0x110
    uint32_t m114 = 0, m118 = 0;               // +0x114, +0x118
    sead::ListImpl cells[kCells][kLayers];     // +0x11C
    sead::ListImpl mBF3C;                      // +0xBF3C
    uint8_t stop = 0;                          // +0xBF4C: set by a target that is asked: no more are
    uint8_t mBF4D = 0;                         // +0xBF4D

    static CollisionMgr* sInstance;   // 0x00709D28

    // The list `i` (15 or more: the first) of every room, or that of a room and then of every room.
    bool askEverywhere(float push[6], uint32_t i, const CollisionQuery& query);                          // 0x004A9ADC
    bool askRoom(const sead::ListImpl* lists, float push[6], uint32_t i, const CollisionQuery& query);   // 0x004A99FC

private:
    bool ask(const sead::ListImpl& list, float push[6], const CollisionQuery& query);
};

}  // namespace albw

#endif
