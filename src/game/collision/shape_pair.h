// Whether two plain shapes touch (docs/collision.md, "A ball against a plain shape", "Two plain shapes, neither a ball"). The binary has
// no names for these: they follow what the code does.
#ifndef ALBW_GAME_COLLISION_SHAPE_PAIR_H
#define ALBW_GAME_COLLISION_SHAPE_PAIR_H

#include "game/collision/line.h"
#include "game/collision/shape.h"

namespace albw {

// 0x0042DD38: whether `a` touches `b`; false for a pair there is no function for. `answer`, when not null, is given the way out for `a`, how far
// it is to be moved along it (LineAnswer::m1C), and the place on `a` that is deepest in `b`. It may be written on a miss too.
bool shapesTouch(const Shape& a, const Shape& b, LineAnswer* answer);

// What it asks, each as the ball sees it.
bool ballTouchesPlane(const BallShape& ball, const PlaneShape& plane, LineAnswer* answer);           // 0x0042AD18
bool ballTouchesBall(const BallShape& ball, const BallShape& other, LineAnswer* answer);             // 0x0042B5DC
bool ballTouchesBox(const BallShape& ball, const BoxShape& box, LineAnswer* answer);                 // 0x0042A260
bool ballTouchesCapsule(const BallShape& ball, const CapsuleShape& capsule, LineAnswer* answer);     // 0x0042B9C8
bool ballTouchesCylinder(const BallShape& ball, const CylinderShape& cylinder, LineAnswer* answer);  // 0x0042C2DC
bool ballTouchesPlace(const BallShape& ball, const float place[3], LineAnswer* answer);              // 0x0042D668

// Those without a ball, each as the first of the two sees it.
bool cylinderTouchesPlane(const CylinderShape& cylinder, const PlaneShape& plane, LineAnswer* answer);        // 0x0042B834
bool cylinderTouchesCylinder(const CylinderShape& one, const CylinderShape& other, LineAnswer* answer);       // 0x0042D064
bool cylinderTouchesBox(const CylinderShape& cylinder, const BoxShape& box, LineAnswer* answer);              // 0x0042B128
bool cylinderTouchesPlace(const CylinderShape& cylinder, const float place[3], LineAnswer* answer);           // 0x0042D784
bool boxTouchesPlane(const BoxShape& box, const PlaneShape& plane, LineAnswer* answer);                       // 0x0042E2E8
bool boxTouchesBox(const BoxShape& one, const BoxShape& other, LineAnswer* answer);                           // 0x0042E170
// 0x0042CBE4: of a box `margin` larger on each side.
bool boxTouchesPlace(const BoxShape& box, const float place[3], float margin, LineAnswer* answer);
bool capsuleTouchesPlane(const CapsuleShape& capsule, const PlaneShape& plane, LineAnswer* answer);           // 0x0042ADDC
bool capsuleTouchesCylinder(const CapsuleShape& capsule, const CylinderShape& cylinder, LineAnswer* answer);  // 0x0042C7B8
bool capsuleTouchesBox(const CapsuleShape& capsule, const BoxShape& box, LineAnswer* answer);                 // 0x0042A9F0
bool capsuleTouchesCapsule(const CapsuleShape& one, const CapsuleShape& other, LineAnswer* answer);           // 0x0042BB2C

}  // namespace albw

#endif
