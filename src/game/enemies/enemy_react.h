// What an enemy's answer to a hit (enemy_react.cpp) asks of its reactions and of the blow; the tests put their own answers in their place.
#ifndef ALBW_GAME_ENEMIES_ENEMY_REACT_H
#define ALBW_GAME_ENEMIES_ENEMY_REACT_H

#include <cstdint>

#include "game/enemies/enemy.h"

namespace albw {
namespace enemies {

struct ReactParts {
    void (*showGuarded)(Enemy& enemy, const float place[3], int32_t weapon);   // 0x002AF530
    void (*stopEffects)(Reactions& reactions);                                 // 0x002AC2D4
    void (*take)(Blow& blow, float m2C, const HitRecord& hit, const float way[3], uint8_t m27, uint32_t m34);   // 0x004F5390
    void (*takeBlow)(Reactions& reactions, const Blow& blow, int32_t a, int32_t b);   // 0x002AFA70
    void (*stopHurting)(Enemy& enemy);                                         // 0x004FAD90
    void (*sound)(Actor006F64F4& actor, const char* name, const float place[3]);   // 0x0014DBF4, with no record
};
extern ReactParts gReactParts;

}  // namespace enemies
}  // namespace albw

#endif
