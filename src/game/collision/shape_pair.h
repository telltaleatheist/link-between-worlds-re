// Whether two plain shapes touch (docs/collision.md, "A ball against a plain shape"). The binary has no names for these: they follow what the
// code does.
#ifndef ALBW_GAME_COLLISION_SHAPE_PAIR_H
#define ALBW_GAME_COLLISION_SHAPE_PAIR_H

#include "game/collision/line.h"
#include "game/collision/shape.h"

namespace albw {

// 0x0042DD38: whether `a` touches `b`; false for a pair there is no function for. `answer`, when not null, is given the way out for `a`, how far
// it is to be moved along it (LineAnswer::m1C), and the place on `a` that is deepest in `b`. Only the pairs with a ball are ported.
bool shapesTouch(const Shape& a, const Shape& b, LineAnswer* answer);

// What it asks, each as the ball sees it.
bool ballTouchesPlane(const BallShape& ball, const PlaneShape& plane, LineAnswer* answer);         // 0x0042AD18
bool ballTouchesBall(const BallShape& ball, const BallShape& other, LineAnswer* answer);           // 0x0042B5DC
bool ballTouchesBox(const BallShape& ball, const BoxShape& box, LineAnswer* answer);               // 0x0042A260
bool ballTouchesCapsule(const BallShape& ball, const CapsuleShape& capsule, LineAnswer* answer);   // 0x0042B9C8
bool ballTouchesCylinder(const BallShape& ball, const TurnedShape& cylinder, LineAnswer* answer);  // 0x0042C2DC
bool ballTouchesPlace(const BallShape& ball, const float place[3], LineAnswer* answer);            // 0x0042D668

}  // namespace albw

#endif
