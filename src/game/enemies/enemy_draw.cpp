// An enemy (enemy.h): it is drawn, and its frame ends. None of it is ported.
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"

namespace albw {
namespace enemies {

void Enemy::afterCalc(int32_t) { notPorted(0x004F68AC); }
void Enemy::poseModel(const float*, int32_t) { notPorted(0x004F5BD8); }
void Enemy::colorModels(int32_t) { notPorted(0x004F95A0); }

}  // namespace enemies
}  // namespace albw
