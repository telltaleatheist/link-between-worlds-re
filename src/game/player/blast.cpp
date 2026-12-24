// The blast of the purple potion (blast.h; docs/link.md, "The sword"), decompiled by hand.
#include "game/player/blast.h"

#include <algorithm>

#include "crt/arm_arith.h"
#include "game/common/actors.h"
#include "game/common/met_actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/enemies/enemy.h"
#include "game/player/state_machine.h"

namespace albw {
namespace player {

namespace {

constexpr float kReach = 40.0f;
constexpr uint32_t kTold = 0x11;   // the word at 0x006930A4

template <class T>
T& there(T* object, uint32_t at) {   // FIX (A): docs/fixes.md
    if (!object)
        originalFaults(at, "something a blast asks of is not there: read through null");
    return *object;
}

// Whether two places are within its reach on the ground: the length compared as a word.
bool near(const float a[3], const float b[3]) {
    const float x = a[0] - b[0], z = a[2] - b[2];
    return albw_f32_bits_s(__builtin_sqrtf(albw_vfp_mla(x * x, z, z))) <= albw_f32_bits_s(kReach);
}

// As strong as Link's sword is good, from 2 to 5; half of it where the battles against others are.
int32_t bySword(const Object0070FB60* link) {
    int32_t strength = std::clamp(Object0070FB60::itemLevel(link, 0), 2, 5) * 4 - 4;
    const Object00709DF8* const world = Object00709DF8::sInstance;
    if (world && (world->room.kind == 7 || world->room.kind == 0x25))
        strength /= 2;
    return strength;
}

// 0x00120C28: an enemy told of it, unless it is its own.
void tell(Actor* actor, const Actor* by, int32_t strength) {
    enemies::Enemy* const enemy = dynamic_cast<enemies::Enemy*>(actor);   // of the class 0x007278F4
    if (!enemy || enemy == by)
        return;
    enemy->notice(kReach, uint16_t(strength), by ? by->m3D0 : nullptr);
}

}  // namespace

// 0x004CD1D8. What it is told is kept at 0x0070ADA8 for 0x00120C28, which alone reads it.
void blast(StateMachineHost& host, const Actor* by, int32_t strength) {
    Object0070FB60* const link = Object0070FB60::sInstance;
    strength = (strength > 0 ? strength : bySword(link)) << 2;
    Object00706E20& actors = there(host.actors(), 0x004CD27C);
    for (Actor** at = actors.begin; at != actors.end; ++at)   // 0x0052FD7C
        if (*at && (*at)->m2D7 == 0)
            tell(*at, by, strength);

    // FIX (A): with none of the kind the original looks at what is past the last actor (docs/fixes.md).
    Actor** const at = host.call5841A8(kTold, actors.begin);
    if (auto* const one = at != actors.end ? dynamic_cast<Actor007261C0*>(*at) : nullptr) {
        const float* const from = by ? by->m3D0 : there(link, 0x004CD348).m1C;
        if (near(one->m3D0, from))
            one->m748 = uint8_t(strength);
    }
    if (by && link && near(link->m1C, by->m3D0))
        there(link->m14, 0x002920F0).hurt(-strength);   // 0x002920E0
}

}  // namespace player
}  // namespace albw
