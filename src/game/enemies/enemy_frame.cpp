// An enemy (enemy.h): its frame begins: hit, held or dead. None of it is ported.
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"

namespace albw {
namespace enemies {

void Blow::take(float, const HitRecord&, const float[3], uint8_t, uint32_t) { notPorted(0x004F5390); }
void Blow::clear() { notPorted(0x004F5494); }
uint32_t Enemy::beginFrame() { notPorted(0x004F70A8); }
uint32_t Enemy::react(int32_t, uint8_t*) { notPorted(0x004F8998); }
void Enemy::stepCounters() { notPorted(0x004F6B28); }
int32_t Enemy::start4F8DF4(int32_t) { notPorted(0x004F8DF4); }
uint32_t Enemy::startReaction(uint32_t, const float[3]) { notPorted(0x004F8EA8); }
void Enemy::take4FBD44(HitRecord&, int32_t, int32_t) { notPorted(0x004FBD44); }

}  // namespace enemies
}  // namespace albw
