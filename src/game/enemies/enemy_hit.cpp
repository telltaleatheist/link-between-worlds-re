// An enemy (enemy.h): what may hit it, and what is noted of a hit. None of it is ported.
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"

namespace albw {
namespace enemies {

int32_t Enemy::metGround(const LineAnswer*) { notPorted(0x004F4A68); }
int32_t Enemy::foundLink(const LineAnswer*) { notPorted(0x004F7E8C); }
int32_t Enemy::foundWeapon(const LineAnswer*) { notPorted(0x004F8254); }

}  // namespace enemies
}  // namespace albw
