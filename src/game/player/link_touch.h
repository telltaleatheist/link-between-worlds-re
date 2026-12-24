// The Sand Rod's sand, as far as Link's move part asks it (0x0052EA80, link_touch.cpp; docs/link.md, "What each thing he
// meets is to him"). Its actors are not ported.
#ifndef ALBW_GAME_PLAYER_LINK_TOUCH_H
#define ALBW_GAME_PLAYER_LINK_TOUCH_H

#include <cstdint>

namespace albw {
namespace player {

struct SandBox {
    float min[3] = {};   // +0x34
    float max[3] = {};   // +0x40
};
// One piece of the sand (an actor of the type at 0x00726388).
struct SandTile {
    uint8_t m48E = 0;                 // +0x48E: 0, nothing is on it
    uint8_t m492 = 0;                 // +0x492: which of the two boxes counts
    const SandBox* m460 = nullptr;    // +0x460
    const SandBox* m464 = nullptr;    // +0x464
};
// What one use of the rod raised (an actor of the type at 0x00725B28).
struct SandPatch {
    static constexpr int32_t kRoom = 16;
    int16_t count = 0;            // +0x49C
    uint32_t tiles[kRoom] = {};   // +0x4AC: the pieces' numbers
};

// The actor of a number as each of the two, null when there is none of it or it is of another type. The game's own stop
// at the type's address once there is an actor to ask; the tests put their answers in their place.
struct SandParts {
    const SandPatch* (*patch)(uint32_t number);
    const SandTile* (*tile)(uint32_t number);
};
extern SandParts gSandParts;

// 0x005373A0: whether `at` is over the piece: within its box in x and z, and in height.
bool sandTileHas(const SandTile& tile, const float at[3]);
// 0x00145B68: whether a piece of the sand numbered `number` (0: none) has `at`.
bool sandUnder(const float at[3], uint32_t number);

}  // namespace player
}  // namespace albw

#endif
