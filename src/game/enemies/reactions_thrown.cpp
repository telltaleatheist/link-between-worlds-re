// An enemy's reactions to a hit (reactions.h): it is thrown up and comes back. None of it is ported.
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"
#include "game/enemies/reactions.h"

namespace albw {
namespace enemies {

void Reactions::startSandPillarLiftUp() { notPorted(0x002AF688); }
void Reactions::runSandPillarLiftUp() { notPorted(0x002AEB10); }
void Reactions::endSandPillarLiftUp(int32_t) { notPorted(0x002AF644); }
void Reactions::startComeback() { notPorted(0x002ACF44); }
void Reactions::runComeback() { notPorted(0x002AB61C); }
void Reactions::endComeback(int32_t) { notPorted(0x002ACE74); }
void Reactions::startLaunch() { notPorted(0x002AC514); }
void Reactions::runLaunch() { notPorted(0x002AAD94); }
void Reactions::endLaunch(int32_t) { notPorted(0x002AC420); }

void Reactions::throwUp(float, int32_t, uint32_t, int32_t) { notPorted(0x002B0D7C); }
void Reactions::flyUp(float, int32_t) { notPorted(0x002B193C); }

}  // namespace enemies
}  // namespace albw
