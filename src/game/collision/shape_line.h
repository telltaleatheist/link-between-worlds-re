// A line against the plain shapes (docs/collision.md, "A line against a plain shape"). The binary has no names for these: they follow what the
// code does.
#ifndef ALBW_GAME_COLLISION_SHAPE_LINE_H
#define ALBW_GAME_COLLISION_SHAPE_LINE_H

#include "game/collision/line.h"
#include "game/collision/shape.h"

namespace albw {

// 0x0042AFC4: whether the line from `from` to `to` meets the shape: a plane, a ball, a turned box or a capsule; no other is ever met. `answer`,
// when not null, is given the direction, the place and how far the line's end is moved along that direction (LineAnswer::m1C).
bool lineMeetsShape(const float from[3], const float to[3], const Shape& shape, LineAnswer* answer);

// What it asks, each of a line from `from` along `way`, of length 1, as far as `length`.
bool lineMeetsBall(const BallShape& ball, const float from[3], const float way[3], float length, LineAnswer* answer);           // 0x0042D218
bool lineMeetsCapsule(const CapsuleShape& capsule, const float from[3], const float way[3], float length, LineAnswer* answer);   // 0x0042D464
// 0x0042BD5C: of a line as thick as `radius`. When the box is only met past one of its edges it may be missed with `answer` written all the same.
bool lineMeetsTurnedBox(const BoxShape& box, const float from[3], const float way[3], float length, float radius, LineAnswer* answer);

// 0x0042D8F4: the square of how far `place` is from the line from `a` to `b`. `part`, when not null: how far along it the nearest place is, 0 to
// 1; `way`: the line's direction.
float distanceToLine(const float place[3], const float a[3], const float b[3], float* part, float way[3]);

// 0x0042DA98: the square of how far two lines are from each other, and how far along each the nearest places are; each may be null.
float distanceOfLines(const float a0[3], const float a1[3], const float b0[3], const float b1[3], float* partA, float* partB);

// 0x004363B4: the answer as seen from the other of the two: its place moved along its direction by m1C, and the direction turned round.
void turnAnswer(LineAnswer& answer);

}  // namespace albw

#endif
