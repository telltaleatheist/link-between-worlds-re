// What Link's states and the enemies do to the actors they meet (met_actors.h).
#include "game/common/met_actors.h"

#include "crt/arm_float.h"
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

// 0x005445F8
void ActorBelt::speed(float out[3]) const {
    out[0] = out[1] = out[2] = 0.0f;   // sead's Vector3f::zero (0x007A9260)
    if (!m47E)
        return;
    out[0] = albw_f32_canon(m474 * m46C[1]);
    out[2] = albw_f32_canon(m474 * m46C[0]);
    if (m42C == 1) {
        out[0] = -out[0];
        out[2] = -out[2];
    }
}

}  // namespace albw
