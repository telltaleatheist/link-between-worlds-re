// The faces around someone gathered once, so that the balls and the lines of one step needn't go down the trees again (docs/collision.md,
// "The faces gathered"). What is gathered lies in each shape from a file (FileShape::nearFaces).
#ifndef ALBW_GAME_COLLISION_GATHERED_H
#define ALBW_GAME_COLLISION_GATHERED_H

#include <cstdint>

#include "game/sead/list.h"

namespace albw {

class Collider;
class CollisionMgr;
class FileShape;
class BallShape;
struct BallQuery;

// The lists of colliders of the squares about a place (0x10 bytes and room for 9 pointers on the 3DS).
struct NearSquares {
    static constexpr int32_t kMost = 9;
    int32_t count = 0;                        // +0x00
    const sead::ListImpl* lists[kMost] = {};  // where +0x08 points
};

// 0x004A8930: the lists `layer` (6 or more: the first) of the square `place` is in, in the room Link is in, and of the eight around it, put
// last in `out`. A square past the end of a row is the next row's first.
void gatherSquares(CollisionMgr& mgr, const float place[3], NearSquares& out, uint32_t layer);

// 0x0042E7F4: the shape's faces near each of `count` balls gathered, in place of those it had. For one ball its place and radius are kept
// too, and only one who asks within it is given them; for any other count they are for whoever asks. Whether there is one.
bool gatherFaces(FileShape& shape, const BallQuery* queries, int32_t count);

// 0x004ED9F4: the same for the collider's shape from a file, when its box meets the box of `ball`, made larger by how far the first of
// the balls goes.
void gatherFromCollider(Collider& collider, const BallQuery* queries, int32_t count, const BallShape& ball);

// 0x004A8334: that for each collider in the lists `layers` has a bit for, from 5 down to 0: of the rooms that are asked, then of the
// squares about `ball`. `number`'s own are passed over.
void gatherColliders(CollisionMgr* mgr, const BallQuery* queries, int32_t count, uint32_t number, const BallShape& ball, uint32_t layers);

// 0x004AA9FC: the same with the lists of one room in place of those of the rooms that are asked. `room` 0xFF: `number`'s, or the one Link is in;
// below 0, or when he is in none: 0x004A8334.
void gatherInRoom(CollisionMgr* mgr, const BallQuery* queries, int32_t count, uint32_t number, int16_t room, const BallShape& ball, uint32_t layers);

// 0x004A8564: what Link's step asks before it moves him: the faces around one ball, from where it starts to where it goes.
void gatherAround(CollisionMgr* mgr, const BallQuery& query, uint32_t number, uint32_t layers);

// 0x004AACA0: the same in one room, as 0x004AA9FC has it: what the camera asks.
void gatherAroundInRoom(CollisionMgr* mgr, const BallQuery& query, uint32_t number, int16_t room, uint32_t layers);

}  // namespace albw

#endif
