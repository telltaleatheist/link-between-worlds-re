// An enemy (enemy.h): which reaction a hit gives, and which way. None of it is ported.
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"

namespace albw {
namespace enemies {

void Enemy::reflectSound(int32_t, Actor006F64F4*, const float[3], int32_t) { notPorted(0x004F9880); }
void Enemy::wayOf(float[3], const float[3], const HitRecord&, uint32_t, uint32_t, const float[3], int32_t, uint32_t) { notPorted(0x004FA174); }
uint32_t Enemy::reactionTo(const HitRecord&, int32_t) { notPorted(0x004FB4FC); }
void Enemy::waitAfter(int32_t, int32_t) { notPorted(0x004FBA3C); }
void Enemy::call4FBF58() { notPorted(0x004FBF58); }
void Enemy::takeHit(HitRecord&, uint32_t, int32_t, int32_t) { notPorted(0x004FC244); }

}  // namespace enemies
}  // namespace albw
