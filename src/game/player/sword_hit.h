// What the actor that Link's sword touches does at once (docs/link.md, "What his sword touches"): the ring of it, a flash of light and an effect.
#ifndef ALBW_GAME_PLAYER_SWORD_HIT_H
#define ALBW_GAME_PLAYER_SWORD_HIT_H

#include <cstdint>

namespace albw {

class Actor006F64F4;
struct LineAnswer;

namespace player {

// 0x0014FF9C: `rebound` for whose shape it is, when there is such an actor and the shape's mark has not bit 4. `part`: the sword's
// CollisionTarget::m38 as a word, whose bits 26 and 27 are which sword it is.
void swordTouches(const LineAnswer& answer, uint32_t part);

// 0x0014E9A0: the actor's answer to a sword, by what its shape is of; once in 22 of its frames.
void rebound(Actor006F64F4& actor, const LineAnswer& answer, uint32_t part);

}  // namespace player
}  // namespace albw

#endif
