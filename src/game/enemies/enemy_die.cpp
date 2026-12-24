// An enemy (enemy.h): it dies and leaves something. None of it is ported.
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"

namespace albw {
namespace enemies {

void EnemyParts::uncolor(int32_t) { notPorted(0x004FD130); }
void EnemyParts::color4FD268(uint32_t, uint32_t, uint32_t) { notPorted(0x004FD268); }
void EnemyParts::color(const Color&, int32_t) { notPorted(0x004FD348); }
void Enemy::dyingFrame(int32_t) { notPorted(0x004F499C); }
uint32_t Enemy::die(int32_t, uint32_t, int32_t) { notPorted(0x004F8660); }
void Enemy::deathEffect(uint32_t, int32_t) { notPorted(0x004F9728); }
void Enemy::call4FD0B4() { notPorted(0x004FD0B4); }

}  // namespace enemies
}  // namespace albw
