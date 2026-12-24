// The walls near someone flat, and which way they go on ahead of him (docs/collision.md, "Flat on a wall").
#ifndef ALBW_GAME_PLAYER_FLAT_WALLS_H
#define ALBW_GAME_PLAYER_FLAT_WALLS_H

#include <cstdint>

#include "game/player/player.h"

namespace albw {

class FileShape;
class Shape;
struct NearWall;

namespace player {

// 0x001E98DC and 0x001E9E40: a face of a file, the shape's `face`, or each triangle that stands for a plain shape is put among his walls (PlayerContacts::walls)
// when the box it makes reaches to within mA0 of m94: with those he can go along when it is a wall, else with what is in the way. The one he
// is on, by m3BA4 and m3BA8, becomes `on` when there is none.
void addFace(PlayerContacts& contacts, FileShape& shape);
void addShape(PlayerContacts& contacts, const Shape& shape, uint32_t number);

// A stretch of the way: how long it is, and out of which wall it leads (0x10 bytes).
struct FlatStretch {
    float length = 0.0f;   // +0x00
    float normal[3] = {};  // +0x04
};

// How the way went (0x30 bytes, 0x001FE680).
struct FlatWay {
    struct Stretches {
        static constexpr int32_t kMost = 0x20;
        int32_t count = 0;           // +0x00
        int32_t room = kMost;        // +0x04
        FlatStretch* data = own;     // +0x08
        FlatStretch own[kMost];      // +0x0C
    };
    float left = 0.0f;                       // +0x00: how far there was still to go
    float place[3] = {0.0f, 0.0f, 0.0f};     // +0x04: where it ended
    float along[3] = {0.0f, 0.0f, 0.0f};     // +0x10: which way it went there
    uint32_t m1C = 0;                        // +0x1C
    NearWall* on = nullptr;                  // +0x20: the wall it ended on
    PlayerContacts::List* contacts = nullptr;   // +0x24: told of each corner, when there is one
    int32_t walls = 0;                       // +0x28: how many walls it went over
    Stretches* stretches = nullptr;          // +0x2C: told of each stretch, when there is one
};

// Which way is asked for (0x38 bytes).
struct FlatQuestion {
    NearWall* on = nullptr;                  // +0x00
    float place[3] = {};                     // +0x04
    float along[3] = {};                     // +0x10
    float normal[3] = {};                    // +0x1C: the wall's
    const float* up = nullptr;               // +0x28
    float length = 0.0f;                     // +0x2C
    sead::OffsetList* walls = nullptr;       // +0x30: those that may still be gone to
    int32_t contact = 0;                     // +0x34: which of FlatWay::contacts; the 3DS leaves it unset when there are none
};

// The two ways along the walls, each other's mirror image. Not ported: they stop at their addresses. The tests put their own answers in their place.
struct FlatWallParts {
    int32_t (*along)(PlayerContacts& contacts, FlatWay& way, const FlatQuestion& question);   // 0x00649E18: the way m48 goes
    int32_t (*back)(PlayerContacts& contacts, FlatWay& way, const FlatQuestion& question);    // 0x0064B4A0: against it
};
extern FlatWallParts gFlatWallParts;

// 0x001E9098: what is out of the walls, on average, over the next `far` of his way, corners and all: along m48, or against it when `far` is
// below 0. With `corner` it is what is out of the wall past the corner he is at. False when he is by no wall, or there is no way to go.
bool flatAhead(PlayerContacts& contacts, float out[3], int32_t corner, float far);

}  // namespace player
}  // namespace albw

#endif
