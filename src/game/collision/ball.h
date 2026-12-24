// A ball against the faces of a collision file: what keeps all that moves out of the walls and on the floor (docs/collision.md, "A ball
// against a file"). The binary has no names for these: they follow what the code does.
#ifndef ALBW_GAME_COLLISION_BALL_H
#define ALBW_GAME_COLLISION_BALL_H

#include <cstdint>

namespace albw {

class LineListener;

// A ball that is asked, as it goes from one place to another (0x3C bytes on the 3DS, laid out as LineQuery is).
struct BallQuery {
    LineListener* listener = nullptr;   // +0x04: told of each face it meets
    uint32_t mask = 0;                  // +0x14: a face whose kind's bit isn't in it isn't there
    const float* to = nullptr;          // +0x1C
    const float* from = nullptr;        // +0x20
    float length = 0.0f;                // +0x24: of its way
    uint8_t gathered = 0;               // +0x28: only the faces gathered before are asked, if it lies in their ball
    uint8_t steep = 1;                  // +0x29: beside a face it is pushed only if it is higher over the face than it is out to the side
    float radius = 0.0f;                // +0x2C
    float offset[3] = {};               // +0x30: its center from the place that is asked
};

}  // namespace albw

#endif
