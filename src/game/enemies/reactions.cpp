// An enemy's reactions to a hit, made (reactions.h), and a blow (enemy.h). None of it is ported.
#include "game/enemies/reactions.h"

#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"

namespace albw {
namespace enemies {

Reactions::Reactions(Enemy&) { notPorted(0x002B2590); }

Blow::Blow() { notPorted(0x004F5520); }

}  // namespace enemies
}  // namespace albw
