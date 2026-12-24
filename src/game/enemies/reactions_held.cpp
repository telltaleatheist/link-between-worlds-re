// An enemy's reactions to a hit (reactions.h): it is frozen, stunned, flattened or broken. None of it is ported.
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"
#include "game/enemies/reactions.h"

namespace albw {
namespace enemies {

void Reactions::startHammerShockFreeze() { notPorted(0x002AF894); }
void Reactions::runHammerShockFreeze() { notPorted(0x002AEEB4); }
void Reactions::endHammerShockFreeze(int32_t) { notPorted(0x002AF84C); }
void Reactions::startTornadoFreeze() { notPorted(0x002AF168); }
void Reactions::runTornadoFreeze() { notPorted(0x002AD8FC); }
void Reactions::endTornadoFreeze(int32_t) { notPorted(0x002AEDC0); }
void Reactions::startBoomerangHookshotFreeze() { notPorted(0x002B1710); }
void Reactions::runBoomerangHookshotFreeze() { notPorted(0x002B0514); }
void Reactions::endBoomerangHookshotFreeze(int32_t) { notPorted(0x002B1704); }
void Reactions::startSandRodFaint() { notPorted(0x002AEA9C); }
void Reactions::runSandRodFaint() { notPorted(0x002AD088); }
void Reactions::endSandRodFaint(int32_t) { notPorted(0x002AE9EC); }
void Reactions::startShadowLinkFaint() { notPorted(0x002AF624); }
void Reactions::runShadowLinkFaint() { notPorted(0x002AE550); }
void Reactions::endShadowLinkFaint(int32_t) { notPorted(0x002AF618); }
void Reactions::startDalianFaint() { notPorted(0x002AE1BC); }
void Reactions::runDalianFaint() { notPorted(0x002AC924); }
void Reactions::endDalianFaint(int32_t) { notPorted(0x002AE0B0); }
void Reactions::startIceFreeze() { notPorted(0x002AD758); }
void Reactions::runIceFreeze() { notPorted(0x002ABFDC); }
void Reactions::endIceFreeze(int32_t) { notPorted(0x002AD6C0); }
void Reactions::startHammerFlatDie() { notPorted(0x002AF108); }
void Reactions::runHammerFlatDie() { notPorted(0x002B074C); }
void Reactions::endHammerFlatDie(int32_t) { notPorted(0x002AED7C); }
void Reactions::startDrinkPurple() { notPorted(0x002AE214); }
void Reactions::runDrinkPurple() { notPorted(0x002AC998); }
void Reactions::endDrinkPurple(int32_t) { notPorted(0x002AE0BC); }
void Reactions::startIceBreak() { notPorted(0x004FB274); }
void Reactions::runIceBreak() { notPorted(0x002AB948); }
void Reactions::endIceBreak(int32_t) { notPorted(0x002ACEE4); }
void Reactions::startHammerBreak() { notPorted(0x002AE274); }
void Reactions::runHammerBreak() { notPorted(0x002ACA04); }
void Reactions::endHammerBreak(int32_t) { notPorted(0x002AE0E8); }

}  // namespace enemies
}  // namespace albw
