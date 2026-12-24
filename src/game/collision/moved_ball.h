// A ball moved through the world: how all that moves is kept out of what is in its way (docs/collision.md, "A ball"). The binary has no names
// for these: they follow what the code does. CollisionMgr::ball and ballInRoom ask it, Collider::ball answers.
//
// Of the LineQuery: `to` and `from` are where its place is to be and was, `m24` is made how long that way is, `m2C` is its radius, `m30` its
// middle from its place, `m29` whether only steep pushes count, `m10` the room (ballInRoom's), `place` what is moved out.
#ifndef ALBW_GAME_COLLISION_MOVED_BALL_H
#define ALBW_GAME_COLLISION_MOVED_BALL_H

#include <cstdint>

#include "game/collision/gathered.h"
#include "game/collision/line.h"

namespace albw {

class FileShape;

// The original's four, once made: a ball that is asked within another of the same way writes over them. First without a room (0x007AF404 in
// steps, 0x007342CC in one go), then with one (0x007AF3D4, 0x0073429C).
extern NearSquares gBallSquares[2][2];

// What a moved ball asks of the faces of a shape from a file; the tests can put their own answer in its place.
struct BallParts {
    // The shape's slot +0x14, 0x0042E4CC or 0x00433D60: whether the ball meets one of its faces; `push`, when not null, is made to hold each push.
    bool (*faces)(FileShape& shape, float push[6], const LineQuery& query);
};
extern BallParts gBallParts;

}  // namespace albw

#endif
