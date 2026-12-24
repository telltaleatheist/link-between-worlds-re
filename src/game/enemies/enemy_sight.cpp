// An enemy (enemy.h): it sees Link. None of it is ported.
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"

namespace albw {
namespace enemies {

int32_t Enemy::touchedBody(const LineAnswer*) { notPorted(0x004F7A60); }
int32_t Enemy::foundOther(const LineAnswer*) { notPorted(0x004F7BB8); }
bool Enemy::byNet(const LineAnswer&) { notPorted(0x004FA8A0); }

}  // namespace enemies
}  // namespace albw
