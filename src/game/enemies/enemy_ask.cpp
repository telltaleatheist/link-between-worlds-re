// An enemy (enemy.h): what the kinds ask of the class. Ported: what only sets its fields, decompiled by hand.
#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"

namespace albw {
namespace enemies {

EnemySpec EnemySpec::byIndex(uint32_t, uint32_t, int32_t, int32_t, const Shapes&, uint32_t) { notPorted(0x004FC6FC); }
EnemySpec EnemySpec::byName(uint32_t, uint32_t, int32_t, const sead::SafeString&, const Shapes&, uint32_t) { notPorted(0x004FC5F8); }
void EnemyParts::shake(float) { notPorted(0x004FC994); }
void EnemyParts::setLean(float) { notPorted(0x004FCEDC); }
bool EnemyParts::addTarget2(CollisionTarget*) { notPorted(0x004FCF20); }
void EnemyParts::writeAnew() { notPorted(0x004FD068); }
void Enemy::landed() { notPorted(0x004FB158); }
bool Enemy::dieNow(uint32_t, uint8_t) { notPorted(0x004FD434); }
bool Enemy::inView() { notPorted(0x004FA0B8); }
void Enemy::poseNow() { notPorted(0x004F7CE4); }
bool Enemy::inDungeon() { notPorted(0x004F7D10); }
void Enemy::dieLeaving(uint8_t) { notPorted(0x004F8638); }
// 0x004F86FC
void Enemy::setNear(float past, uint8_t how) {
    const float far = wallRadiusWanted + past;
    m84C = albw_f32_canon(far * far);
    m850 = how;
}
void Enemy::setTouched(TouchListener*) { notPorted(0x004F871C); }
void Enemy::makeModelLater(uint32_t, int32_t, int32_t, uint8_t) { notPorted(0x004F8774); }
void Enemy::setMode(int32_t) { notPorted(0x004F87F8); }
void Enemy::setAttackWay(const float[3]) { notPorted(0x004F9458); }
void Enemy::push(const float[3]) { notPorted(0x004F9F40); }
void Enemy::reflectSoundOf(int32_t, int32_t) { notPorted(0x004FA124); }
// 0x004FA890
void Enemy::clear4FA890() { m58C &= ~0x60u; }
// 0x004FAB0C
void Enemy::setWallRadius(float radius) {
    wallRadius = wallRadiusWanted = radius;
    wallMiddle[0] = wallMiddle[2] = 0.0f;
    wallMiddle[1] = radius;
}
// 0x004FAB30
void Enemy::setFlashTimes(int32_t a, int32_t b, int32_t c) {
    m87C[0] = uint8_t(a == 0 ? 0xA : a);
    m87C[1] = uint8_t(b == 0 ? 0x14 : b);
    m87C[2] = uint8_t(c == 0 ? 0x28 : c);
}
uint32_t Enemy::playMaterials(int32_t, int32_t) { notPorted(0x004FAB60); }
uint32_t Enemy::play(int32_t, int32_t, int32_t) { notPorted(0x004FABDC); }
void Enemy::loadMaterials(int32_t, uint32_t) { notPorted(0x004FAC70); }
void Enemy::loadMotion(int32_t, uint32_t) { notPorted(0x004FACA4); }
void Enemy::stepMaterials(int32_t) { notPorted(0x004FACD4); }
void Enemy::stepMotion() { notPorted(0x004FAD10); }
void Enemy::stopHurting() { notPorted(0x004FAD90); }
void Enemy::notice(float, const float*) { notPorted(0x004FAE78); }
void Enemy::notice(float, uint16_t, const float*) { notPorted(0x004FAF00); }
// 0x004FAFA0
void Enemy::setFlashColor(const Color& color) { flashColor = color; }
// 0x004FAFAC
void Enemy::setTimes87F(int32_t a, int32_t b, int32_t c) {
    m87F[0] = uint8_t(a == 0 ? 0xA : a);
    m87F[1] = uint8_t(b == 0 ? 0xF : b);
    m87F[2] = uint8_t(c == 0 ? 5 : c);
}
// 0x004FAFDC
void Enemy::set798(float to) { m798 = to; }
// 0x004FB024
void Enemy::set4CC4FB024() { m4CC = 0.0f; }
// 0x004FC178
void Enemy::set4CC4FC178() { m4CC = 1.0f; }
// 0x004FB064
void Enemy::set657() { m657 = 1; }
void Enemy::setMaterialSpeed(float) { notPorted(0x004FB070); }
void Enemy::setMotionSpeed(float) { notPorted(0x004FB0A4); }
uint32_t Enemy::call4FB0D8(float*) { notPorted(0x004FB0D8); }
void Enemy::set4FB148(uint8_t, uint8_t) { notPorted(0x004FB148); }
void Enemy::fellInWater() { notPorted(0x004FB19C); }
void Enemy::call4FB208(uint32_t, const float*, uint32_t, uint32_t) { notPorted(0x004FB208); }
uint32_t Enemy::call4FB220(int32_t, int32_t) { notPorted(0x004FB220); }
void Enemy::hurtNoOne() { notPorted(0x004FB2F0); }
void Enemy::hurtAgain() { notPorted(0x004FBCC0); }
void Enemy::setReactions() { notPorted(0x004FC570); }
void Enemy::makeMaterials(uint32_t) { notPorted(0x004FB30C); }
void Enemy::makeMotions(uint32_t) { notPorted(0x004FB344); }
void Enemy::bindMaterials() { notPorted(0x004FB35C); }
void Enemy::bindMotions() { notPorted(0x004FB370); }
void Enemy::startMaterials() { notPorted(0x004FB408); }
void Enemy::startMotions() { notPorted(0x004FB468); }
void Enemy::setMaterialFrame(float) { notPorted(0x004FB4C4); }
void Enemy::setMotionFrame(float) { notPorted(0x004FB4E0); }
void Enemy::call4FBA18() { notPorted(0x004FBA18); }
uint32_t Enemy::playMaterialsOnce(int32_t, int32_t) { notPorted(0x004FBFBC); }
uint32_t Enemy::playOnce(int32_t, int32_t, int32_t) { notPorted(0x004FC07C); }
void Enemy::set4FC168(float) { notPorted(0x004FC168); }
void Enemy::setWait6D0(uint32_t) { notPorted(0x004FC18C); }
void Enemy::setWait6B8(uint32_t) { notPorted(0x004FC510); }
void Enemy::addModel(display::ModelInstance*, uint8_t, float) { notPorted(0x004FC1CC); }
void Enemy::call4FC218(int8_t, uint32_t, uint32_t) { notPorted(0x004FC218); }
// 0x004FC5EC
void Enemy::setBlend(uint8_t frames) { m654 = m655 = frames; }
// 0x004FC78C
void Enemy::setLife(int16_t to) { life = to; }

}  // namespace enemies
}  // namespace albw
