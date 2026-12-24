// An enemy's reactions to a hit (reactions.h): what they share. Ported: the state None and the two tints, decompiled by hand.
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"
#include "game/enemies/reactions.h"

namespace albw {
namespace enemies {

// 0x002ABD44
void Reactions::startNone() {
    enemy->m5A0 |= 1;
    blow.element = 0;
    blow.m2A = enemy->m5A0 & 0x80 ? 0 : 1;
    enemy->m5A0 |= 0x80;
    enemy->slot60(kNone, blow);
    enemy->m89C = 0;
}

// 0x002AB92C
void Reactions::endNone(int32_t) { enemy->slot64(kNone, blow); }

uint32_t Reactions::call2AB248(const float[3], float*, uint32_t) { notPorted(0x002AB248); }
uint32_t Reactions::isHeldOff(const uint16_t&, int32_t) { notPorted(0x002AB2D8); }
void Reactions::call2AB3E0() { notPorted(0x002AB3E0); }
void Reactions::call2ABDB0(int32_t) { notPorted(0x002ABDB0); }
bool Reactions::start(uint32_t, int32_t, uint32_t, uint32_t, uint32_t, int32_t) { notPorted(0x002ABDE8); }
void Reactions::playDamageSounds(Enemy&, const Blow&) { notPorted(0x002ABEC8); }
void Reactions::stopEffects() { notPorted(0x002AC2D4); }
void Reactions::call2AC858(float) { notPorted(0x002AC858); }
bool Reactions::isInWater(const float[3]) { notPorted(0x002ACC68); }
void Reactions::showBlow(const Blow&) { notPorted(0x002ACC88); }
void Reactions::call2ACD14(int32_t, int32_t) { notPorted(0x002ACD14); }
uint32_t Reactions::call2ACDFC() { notPorted(0x002ACDFC); }
uint32_t Reactions::call2ACE00() { notPorted(0x002ACE00); }
void Reactions::startStun(int32_t, int32_t) { notPorted(0x002AD550); }
void Reactions::tellEnd(uint32_t, uint32_t, uint8_t, uint8_t, int32_t) { notPorted(0x002AD658); }
void Reactions::takeLife(int32_t) { notPorted(0x002ADE0C); }
void Reactions::tellStart(uint32_t, uint8_t, uint8_t, uint32_t) { notPorted(0x002ADFE4); }
void Reactions::showHit(Enemy&, int32_t) { notPorted(0x002AE594); }
void Reactions::showHitAt(Enemy&, uint32_t, const float*) { notPorted(0x002AE620); }
void Reactions::showGuard(Enemy&, const float[3]) { notPorted(0x002AE72C); }
void Reactions::begin() { notPorted(0x002AE780); }
void Reactions::call2AED24() { notPorted(0x002AED24); }
void Reactions::set2AED68(Enemy&, uint16_t) { notPorted(0x002AED68); }
void Reactions::showGuarded(Enemy&, const float[3], int32_t) { notPorted(0x002AF530); }
void Reactions::set2AF5FC(Enemy&, uint16_t, int32_t) { notPorted(0x002AF5FC); }
// 0x002AF830; 0x002AF82C runs on into it
const Color& Reactions::tintFirst() {
    static constexpr Color kTint{0xFF, 0x7F, 0x3F, 0x7F};   // 0x0070AEE8
    return kTint;
}
// 0x002AF840; 0x002AF83C runs on into it
const Color& Reactions::tintSecond() {
    static constexpr Color kTint{0xFF, 0xFF, 0xCC, 0x93};   // 0x0070AEEC
    return kTint;
}
void Reactions::set2AFEC4(Enemy&, int32_t, int32_t) { notPorted(0x002AFEC4); }
void Reactions::startAsBlow(int32_t, int32_t) { notPorted(0x002B05F0); }
void Reactions::set2B06B8(float, float, uint8_t, uint8_t, int32_t, int32_t, uint8_t, uint16_t) { notPorted(0x002B06B8); }
void Reactions::set2B1440(Enemy&, int32_t, uint16_t, uint8_t) { notPorted(0x002B1440); }
uint32_t Reactions::call2B1470() const { notPorted(0x002B1470); }
void Reactions::showCut(float[3], Enemy&, const float[3]) { notPorted(0x002B1514); }
void Reactions::endAsBlow(uint32_t, uint32_t) { notPorted(0x002B1644); }
void Reactions::set2B1FB4(Enemy&, int32_t, uint16_t) { notPorted(0x002B1FB4); }
void Reactions::set2B1FDC(Enemy&, int32_t) { notPorted(0x002B1FDC); }
void Reactions::set2B1FE4(int32_t) { notPorted(0x002B1FE4); }
void Reactions::set2B1FF4(Enemy&, int32_t) { notPorted(0x002B1FF4); }
uint32_t Reactions::call2B200C() { notPorted(0x002B200C); }
bool Reactions::runState() { notPorted(0x002B2018); }

}  // namespace enemies
}  // namespace albw
