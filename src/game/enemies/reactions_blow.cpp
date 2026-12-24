// An enemy's reactions to a hit (reactions.h): it is knocked back. None of it is ported.
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"
#include "game/enemies/reactions.h"

namespace albw {
namespace enemies {

void Reactions::startAttackBack() { notPorted(0x002ADF60); }
void Reactions::runAttackBack() { notPorted(0x002AC3FC); }
void Reactions::endAttackBack(int32_t) { notPorted(0x002ADF54); }
void Reactions::startBoyoyon() { notPorted(0x002ACBAC); }
void Reactions::runBoyoyon() { notPorted(0x002AB2B4); }
void Reactions::endBoyoyon(int32_t) { notPorted(0x002B05E4); }
void Reactions::startZeroKnockBack() { notPorted(0x002AF4DC); }
void Reactions::runZeroKnockBack() { notPorted(0x002ADDA0); }
void Reactions::endZeroKnockBack(int32_t) { notPorted(0x002AEE8C); }
void Reactions::startSmallKnockBack() { notPorted(0x002AF59C); }
void Reactions::runSmallKnockBack() { notPorted(0x002ADF78); }
void Reactions::endSmallKnockBack(int32_t) { notPorted(0x002AF570); }
void Reactions::startKnockBack() { notPorted(0x002AD8A0); }
void Reactions::runKnockBack() { notPorted(0x002AC268); }
void Reactions::endKnockBack(int32_t) { notPorted(0x002AD730); }
void Reactions::startBigKnockBack() { notPorted(0x002AE9F8); }
void Reactions::runBigKnockBack() { notPorted(0x002ACE08); }
void Reactions::endBigKnockBack(int32_t) { notPorted(0x002AE9B8); }
void Reactions::startIceKnockBack() { notPorted(0x002AEA54); }
void Reactions::runIceKnockBack() { notPorted(0x002ACF20); }
void Reactions::endIceKnockBack(int32_t) { notPorted(0x002AE9E0); }
void Reactions::startSpecialDieKnockBack() { notPorted(0x002B0584); }
void Reactions::runSpecialDieKnockBack() { notPorted(0x002AF63C); }
void Reactions::endSpecialDieKnockBack(int32_t) { notPorted(0x002B1638); }

void Reactions::takeBlow(const Blow&, int32_t, int32_t) { notPorted(0x002AFA70); }
void Reactions::flyBack(float, float, uint32_t, uint32_t, int32_t) { notPorted(0x002AFEF0); }
void Reactions::startFlyBack(int32_t) { notPorted(0x002B0754); }

}  // namespace enemies
}  // namespace albw
