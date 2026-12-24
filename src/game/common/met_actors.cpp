// What Link's states do to the actors he meets (met_actors.h).
#include "game/common/met_actors.h"

#include "game/common/not_ported.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"

namespace albw {

// 0x001E4090
void Actor00726954::play(int32_t animation) {
    if (!animator)
        originalFaults(0x001689B0, "a door with no animations");   // FIX (A): docs/fixes.md
    if (!instance)
        originalFaults(0x00169228, "a door with no model");   // FIX (A): docs/fixes.md
    animator->playAgain(display::AnimatorRequest(animation, 0, 0));   // 0x002C11E8, 0x0016898C
    animator->apply(*instance, 0);
}

// 0x003249B4
void Actor00726954::stopAsking() {
    if (!m474)
        return;
    m474 = 0;
    CollisionMgr::removeTarget(target);
}

}  // namespace albw
