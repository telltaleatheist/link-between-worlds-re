// An enemy (enemy.h): it moves, stands on ground and against walls. None of it is ported.
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"

namespace albw {
namespace enemies {

void Enemy::moveBySpeed() { notPorted(0x004F48F0); }
void Enemy::standOnGround() { notPorted(0x004F5588); }
void Enemy::easeWall() { notPorted(0x004F7D3C); }

}  // namespace enemies
}  // namespace albw
