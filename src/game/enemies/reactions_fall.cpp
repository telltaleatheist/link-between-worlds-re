// An enemy's reactions to a hit (reactions.h): it falls or sinks. None of it is ported.
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"
#include "game/enemies/reactions.h"

namespace albw {
namespace enemies {

void Reactions::startSinkingSand() { notPorted(0x002AE460); }
void Reactions::runSinkingSand() { notPorted(0x002ACBC4); }
void Reactions::endSinkingSand(int32_t) { notPorted(0x002AE14C); }
void Reactions::startFall() { notPorted(0x002AB978); }
void Reactions::runFall() { notPorted(0x002B20B0); }
void Reactions::endFall(int32_t) { notPorted(0x002AB828); }

uint32_t Reactions::startFall(int32_t, const float[3], uint32_t, int32_t) { notPorted(0x002AD0E4); }

}  // namespace enemies
}  // namespace albw
