// What Link's sword does as it touches something (docs/link.md, "What his sword touches"), decompiled by hand.
#include "game/player/sword_hit.h"

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/collision/line.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_0070bb18.h"
#include "game/common/way_math.h"
#include "game/effect/link_read.h"
#include "game/engine/vec_math.h"
#include "game/graphics/light_ctrl.h"
#include "game/player/action_sword.h"
#include "game/player/player.h"
#include "game/player/state_machine.h"

namespace albw {
namespace player {

using links::there;

namespace {

// The kind's states that matter here.
constexpr int16_t kSwing = 0x2A, kDrawnBack = 0x2B, kWalk = 0x2C, kCompete = 0x2D;

// Of LineAnswer::m24, the mark of the shape it touched.
constexpr uint32_t kNotStopped = 1;           // the sword goes through it
constexpr uint32_t kHeldGoesOn = 4;           // held out, it is not stopped by it
constexpr uint32_t kNoRebound = 0x10;
constexpr uint32_t kNotUnderHim = 0x800000;   // it isn't touched while he stands on it

constexpr uint8_t kReboundFrames = 22;
constexpr uint8_t kReboundLights[2] = {2, 3};   // "rebound_swordA" and "rebound_swordB" of LightCtrl's effects

}  // namespace

// 0x0014E9A0
void rebound(Actor006F64F4& actor, const LineAnswer& answer, uint32_t part) {
    if (actor.m390[5] != 0)
        return;
    actor.m390[5] = kReboundFrames;
    const uint32_t sword = part >> 26 & 3, surface = answer.surface();
    const bool rings = surface == 5 || surface == 7 || surface == 9;
    if (rings || surface == 3)
        actor.playSoundAt(sead::SafeString(rings ? "SE_OBJ_REFLECT_SWORD" : "SE_OBJ_REFLECT_SWORD_WOOD"), answer.place, nullptr);
    if (rings && sword < 2)
        there(there(Object70BB18::sInstance, 0x0014EA80 + 0x14 * sword).lights[0], 0x0026F4F0).start(kReboundLights[sword], answer.place);
    // The original gives the effect a copy of the place at 0x00727A10, which nothing else reads.
    Object70A500::CommonArg effect;
    effect.name = sead::SafeString("ReactInvalid");
    effect.position = answer.place;
    effect.ground = int32_t(surface);
    there(Object70A500::sInstance, 0x004C8B28).startCommon(effect);
}

// 0x0014FF9C
void swordTouches(const LineAnswer& answer, uint32_t part) {
    if (answer.m24 & kNoRebound)
        return;
    // FIX (A): an actor that is not of this class has no such byte, sounds or effects; the original takes what is there for them.
    if (auto* const actor = dynamic_cast<Actor006F64F4*>(Object00706E20::find(Object00706E20::sInstance, answer.number)))
        rebound(*actor, answer, part);
}

// 0x0031EBA0. The original also looks up whose shape it is and asks that actor's class, and uses neither.
int32_t SwordAction::touches(const LineAnswer* told_) {
    const LineAnswer& answer = *told_;
    if (answer.number == m50->ground.actor && (answer.m24 & kNotUnderHim))
        return 0;
    const auto state = [&] { return machine->current; };
    if (state() == kSwing || state() == kDrawnBack || state() == kWalk || state() == kCompete) {   // nothing behind him; what is not a number is before him
        float way[3], ahead[3];
        vec3_sub(way, answer.at, position);
        vec3_normalize(way);
        way_along(ahead, *angle, 1.0f);
        ahead[1] = 0.0f;
        const float forward = albw_vfp_mla(albw_vfp_mla(way[0] * ahead[0], way[1], ahead[1]), way[2], ahead[2]);
        if (arm_fcmp(forward, 0.0f).lo())
            return 0;
    }
    const uint32_t surface = answer.surface();
    player->m390[3] = uint8_t(surface);
    if (surface != 0 && surface != 4)
        swordTouches(answer, albw_f32_bits(target.m38));
    switch (state()) {
    case kSwing:
        m156 = !(answer.m24 & kNotStopped);
        break;
    case kDrawnBack:
    case kWalk:
        m156 = !(answer.m24 & kNotStopped);
        if (answer.m24 & kHeldGoesOn)
            break;
        if (m156) {
            charge.fadeOut();
            charged.fadeOut();
        }
        requestState(*this, kCompete);
        break;
    default:
        break;
    }
    return 1;
}

}  // namespace player
}  // namespace albw
