// The place of a room's lists of the collision, or of those of every room, in the list of whose are asked (CollisionMgr::mBF3C).
#ifndef ALBW_GAME_COLLISION_ROOM_LISTS_H
#define ALBW_GAME_COLLISION_ROOM_LISTS_H

#include "game/sead/list.h"

namespace albw {

// Its element is the six lists of colliders; the fifteen of targets stand before them on the 3DS (0xB4 bytes).
struct RoomLists : sead::TListNode<sead::ListImpl> {
    RoomLists(sead::ListImpl* colliders, sead::ListImpl* targets_) : TListNode(colliders), targets(targets_) {}
    sead::ListImpl* targets;
};

}  // namespace albw

#endif
