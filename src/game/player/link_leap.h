// How far down Link leaps from a ledge: a ball sent ahead of him and then down, and what counts of all it meets (docs/link.md, "Off a
// ledge"), decompiled by hand.
#ifndef ALBW_GAME_PLAYER_LINK_LEAP_H
#define ALBW_GAME_PLAYER_LINK_LEAP_H

#include <cstdint>

#include "game/collision/line.h"

namespace albw {
namespace player {

class StateAction;

// The ball, and what it met (0x34 bytes on its caller's stack, vtable 0x006E58AC).
class LeapProbe {
public:
    LeapProbe() = default;
    LeapProbe(const LeapProbe&) = delete;
    LeapProbe& operator=(const LeapProbe&) = delete;

    // 0x00377220: `number` is whose it is.
    void begin(uint32_t number, float radius_, bool edgesOnly_, bool notWalls_);
    // 0x00377288: one for which an edge marked "Jump" that faces the way `way_` doesn't count.
    void beginFacing(uint32_t way_);
    // 0x00376DF8: the ball goes from one place to the other, two of its radii at a time. Whether something that counts moved it.
    bool goes(const float from[3], const float to[3]);
    // +0x00 (0x0037709C): whether what the ball meets counts. The edges marked for leaping ("Jump") do, as does what is not flat.
    int32_t counts(const LineAnswer* answer);

    LineDelegate<LeapProbe> told;   // +0x04: `counts`
    uint32_t number = 0;       // +0x14
    float radius = 0.0f;       // +0x18
    uint8_t surface = 0;       // +0x1C: of the last that counted, not set before: what the ground is,
    uint16_t kind = 0x1F;      // +0x1E: its kind
    float normal[3] = {};      // +0x20: and the way out of it; not set before
    uint32_t way = 0;          // +0x2C: with `facing`, the way an edge must not face
    uint8_t edgesOnly = 0;     // +0x30: of what is marked "Jump" only faces of type 2 count
    uint8_t notWalls = 0;      // +0x31: what does not look up by a tenth or more doesn't count
    uint8_t facing = 0;        // +0x32
};

// 0x005465D0: with a ball 0.4 wide from Link's place `length` ahead toward `angle`, and when it met nothing there from that place
// `down` below. Whether it met something.
bool leapMeets(const StateAction& action, LeapProbe& probe, const uint32_t& angle, float length, float down);

}  // namespace player
}  // namespace albw

#endif
