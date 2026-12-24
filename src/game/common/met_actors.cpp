// What Link's states and the enemies do to the actors they meet (met_actors.h).
#include "game/common/met_actors.h"

#include "crt/arm_arith.h"
#include "game/actor/actor_profile.h"
#include "game/common/game_tables.h"
#include "game/engine/mtx_math.h"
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

// 0x0051228C
void ActorIcicle::breakUp(int32_t shown) {
    if (shown)
        effects.play(sead::SafeString("ac_Break"), 0.0f, ActorEffects::kNow);   // its part's slot +0x30, 0x002C42D0
    m2D7 = 1;
    playSound(sead::SafeString("SE_Icicle_BREAK"), nullptr);
}

// 0x0018E508
bool ActorHookshot::caught() {
    if (state.current == kFlies) {
        if (m55D || int32_t(state.count) > 1)
            return false;
        m55D = 1;
        return true;
    }
    if (state.current != kWaits && state.current != kComesBack)
        return false;
    if (state.current == kComesBack) {
        float sine, cosine;
        angle_table_pair(gameTables().sinCos, &sine, &cosine, m3E8);
        const float fast = m55E ? 0.7f : 0.4f;
        m3DC[0] = albw_f32_canon(sine * fast);
        m3DC[1] = 0.0f;
        m3DC[2] = albw_f32_canon(cosine * fast);
    }
    state.changeState(kFlies);   // 0x00659688
    m55D = 1;
    return true;
}

// 0x0018C364
int32_t ActorFireBall::metUnder(const LineAnswer* answer) {
    overWater = answer->surface() == 0xC;
    return 1;
}

// 0x0018B718
void ActorFireBall::hitSomething() {
    LineDelegate<ActorFireBall> under(this, &ActorFireBall::metUnder);
    const float low[3] = {m3D0[0], m3D0[1] - 3.0f, m3D0[2]};
    LineQuery query;
    query.listener = &under;
    query.number = m2CC;
    query.mask = 0xD9F;
    query.to = low;
    query.from = m3D0;
    CollisionMgr::line(CollisionMgr::sInstance, query, 0xF);
    if (overWater) {
        if (effects.m20)
            startEffect(*effects.m20, "Break");
        m2D7 = 1;
        return;
    }
    const float x = m3D0[0] - from[0], z = m3D0[2] - from[2];
    if (albw_f32_bits_s(albw_f32_canon(albw_vfp_mla(x * x, z, z))) < albw_f32_bits_s(4.0f))
        m539 = 1;
    else
        leavePillar();
}

// 0x0018BC14
void ActorFireBall::leavePillar() {
    if (m53A)
        return;
    Placement p;   // 0x002DFF7C
    p.profile = actorProfile(0x2E);   // "ObjFirePillar"
    p.position[0] = m3D0[0];
    p.position[1] = albw_f32_canon(m3D0[1] - 0.49f);
    p.position[2] = m3D0[2];
    p.angles[1] = m3E8;
    p.arg0 = m4EC ? 2 : 1;
    p.m4C = m50C;
    p.arg13 = record.arg13;
    p.m2C0 |= 1;
    if (Actor* const pillar = Object00706E20::spawnActor(Object00706E20::sInstance, p, 0))
        pillar->m2E0 |= m2E0 & 2;
    m2D7 = 1;
}

}  // namespace albw
