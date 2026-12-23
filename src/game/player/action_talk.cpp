// Kind 21 of Link's state actions (action_talk.h; docs/link.md, "Talking, reading and following a path").
#include "game/player/action_talk.h"

#include <cfloat>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/common/float_leaves.h"
#include "game/common/object_00709df8.h"
#include "game/engine/vec_math.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"
#include "game/sead/mathf.h"

namespace albw {
namespace player {

namespace {

// An eighth of a turn: 2^28 (0x4D800000) made an integer at run time by 0x00114608.
constexpr uint32_t kEighth = 0x10000000u;

// sead's Vector3f::zero (0x007A9260).
constexpr float kZero[3] = {0.0f, 0.0f, 0.0f};

float fromBits(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// Back to Move (1) while the stick is pushed (the +0x5FC part's +0x24 above 0, NaN not), else Wait (0).
void requestWaitOrMove(StateAction& a) {
    requestState(a, albw_fcmp_gt(a.m48->m24, 0.0f) ? 1 : 0);
}

// The state asked for at +0x90, as a signed halfword: -1 asks nothing (0x002D55D0).
void requestM90(StateAction& a, int16_t state) {
    requestState(a, uint32_t(int32_t(state)));
}

uint8_t& machineByte(StateMachine* m, uint32_t at) { return m->mBC[at - 0xBC]; }

}  // namespace

// 0x002DE8E4
TalkAction::TalkAction(Player* player_, StateMachine* machine_)
    : StateAction(player_, machine_), rail(&player_->m6E4) {}

// 0x002DE970
TalkAction::~TalkAction() {
    machine->host.setLookAt(model, false, kZero, 0.1f, 0.5f);
    machineByte(machine, 0xC7) = 1;
    player->m6C6 = 0;
}

// 0x001E6720
bool railPlace(const PlayerRail* r, float out[3]) {
    const Rail* rail = r->m00;
    if (!rail || r->m20 < 0)
        return false;
    if (!rail->m28 || rail->m20 == 0)
        return false;
    const RailPoint* p = rail->m28[0];
    if (!p)
        return false;
    out[0] = p->m18[0];
    out[1] = p->m18[1];
    out[2] = p->m18[2];
    return true;
}

// 0x002DD4B0: `anim` on both channels (blended over 6 frames, none while the first plays 0xAC), and the model's mode by
// the animation (0x0028C8EC).
void TalkAction::playAnim(int32_t anim) {
    StateMachineHost& host = machine->host;
    const int32_t frames = model->upper.number == 0xAC ? 0 : 6;
    host.playAnim(&model->upper, anim, 1, true, frames);
    host.playAnim(&model->lower, anim, 1, true, frames);
    int32_t mode;
    switch (anim) {
    case 0x9F: mode = 0; break;
    case 0x96: case 0xA0: mode = 1; break;
    case 0xA7: case 0xAC: mode = 2; break;
    case 0x9E: mode = 7; break;
    case 0xA1: case 0xA2: mode = 8; break;
    case 0xAD: case 0xAE: mode = 9; break;
    default: return;
    }
    host.call28C8EC(model, mode);
}

// 0x002DD8F8: Link's look turned to what the Player's +0x610 holds, and with its +0x10 set his way too; with nothing to
// look at, his look is let go unless the Player's +0x6BF is set.
void TalkAction::lookAtTarget() {
    StateMachineHost& host = machine->host;
    PlayerPart610* p = player->m610;
    const auto looked = [p](FoundActor* t) { return t && static_cast<void*>(t) != static_cast<void*>(p); };
    if (!looked(p->m18) || host.refindActor(p->m18) == 0) {
        if (player->m6BF == 0)
            host.setLookAt(model, false, kZero, 0.1f, 0.5f);
        return;
    }
    // FIX (A): the place stays zero when the second check fails; the original reads its stack's leftovers then
    // (docs/fixes.md).
    float at[3] = {};
    FoundActor* t = p->m18;
    if (looked(t) && host.refindActor(t) != 0)
        host.actorPlace20(t, at);
    float d[3];
    vec3_sub(d, at, position);
    if (p->m10 != 0)
        m58 = sead::angleIdx(d[2], d[0]);
    if (!(m7C[0] == at[0] && m7C[1] == at[1] && m7C[2] == at[2]))
        m78 = 0;
    m7C[0] = at[0];
    m7C[1] = at[1];
    m7C[2] = at[2];
    host.setLookAt(model, true, at, 0.1f, 0.5f);
    ++m78;
}

// 0x002DDBA0: with +0x8B set, the sword put away (animation 0x88 and its sound) unless the machine's +0x84 says it is
// not out, then the machine's own animation once 0x88 ends; the machine's +0xC7 cleared meanwhile.
void TalkAction::putSwordAway() {
    if (m8B == 0)
        return;
    StateMachineHost& host = machine->host;
    machineByte(machine, 0xC7) = 0;
    if (model->upper.number == 0x88) {
        if (host.call53EDBC(&model->upper) == 0) {
            if (albw_fcmp_ge(host.call53EE30(&model->upper), 0.0f))
                machine->m84 = 0xFF;
            return;
        }
        machineByte(machine, 0xC7) = 1;
    } else {
        const int8_t out = int8_t(machine->m84);
        if (out == 0) {
            host.playAnim(&model->upper, 0x88, 1, true, 6);
            host.playAnim(&model->lower, 0x88, 1, true, 6);
            host.playSwordPutIn(host.object711F50());
            return;
        }
        if (out != -1)
            machine->m84 = 0xFF;
    }
    const int32_t anim = host.machineAnim(machine);
    host.playAnim(&model->upper, anim, 1, true, 6);
    host.playAnim(&model->lower, anim, 1, true, 6);
}

// 0x002DDCE0: FlowRailMove's animation by its speed: standing (0) at 0, else walking (7) or running (10) by +0x98, its
// rate the speed times 16 times 2.7 or 2.1 (at least 1.0 as a word), or 0x002D5350 with +0x98 another value.
void TalkAction::railAnim(float speed) {
    StateMachineHost& host = machine->host;
    if (speed == 0.0f) {
        host.playAnim(&model->upper, 0, 1, true, 6);
        host.playAnim(&model->lower, 0, 1, true, 6);
    } else if (m98 == 1 || m98 == 0) {
        const int32_t anim = m98 == 1 ? 10 : 7;
        host.playAnim(&model->upper, anim, 1, true, 6);
        host.playAnim(&model->lower, anim, 1, true, 6);
        float rate = speed * 16.0f * fromBits(m98 == 1 ? 0x40066666u : 0x402CCCCCu);   // 2.1, and 2.7 a bit under
        if (albw_f32_bits_s(rate) < 0x3F800000)
            rate = 1.0f;
        host.call28D7A4(&model->upper, rate);
        host.call28D7A4(&model->lower, rate);
        host.footstepSounds(this, anim, 1.0f);
    } else {
        host.call2D5350(this, 0, 7, m94);
    }
    if (*m44 != 0)
        host.playAnim(&model->upper, 0x59, 1, true, 6);
}

// 0x002DD5B0
void TalkAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    m34[0] = 0.0f;
    m34[2] = 0.0f;
    m78 = 0;
    const bool settle = !host.mapFlag(0x8A, 3) || host.mapFlag(0x8B, 3);
    switch (change.to) {
    case 0x91: case 0x92: case 0x93: case 0x94: case 0x95:   // Talk, Read, Look, Check, Touch
        if (change.fromKind != 0x15) {
            m89 = change.fromKind == 0x13 ? 1 : 0;
            m74 = change.params.get32(0x00);
            uint8_t& sword = machineByte(machine, 0xCB);
            const uint8_t was = sword;
            sword = 0;
            m8B = was ^ 1;
            FoundActor* actor = host.actorById(m74);
            if (actor && !host.isActorType726A64(actor))
                actor = nullptr;
            if (actor)
                m58 = (host.call4D80EC(position, actor->m3D0, *angle) + kEighth) & 0xE0000000u;
        }
        break;
    case 0x96: {   // AnmFromFlow
        const uint32_t anims = change.params.get32(0x08);
        m8C = int16_t(anims);
        m8E = int16_t(anims >> 16);
        m8A = 1;
        playAnim(m8C);
        m90 = change.from == 0x96 ? int16_t(-1) : change.from;
        machineByte(machine, 0xCC) = 0;
        break;
    }
    case 0x97: {   // FlowRailMove
        m94 = 0.0f;
        host.setLookAt(model, false, kZero, 0.1f, 0.5f);
        host.call1E6778(rail, player, change.params.get8(0x0C), int8_t(change.params.get8(0x0D)), 0, 0.1f);
        if (Object00709DF8::sInstance->room.kind == 0x10) {
            player->m6C6 = 1;
            mA8 = 1;
            // FIX (A): the height stays 0 when the rail has no point; the original reads its stack's leftovers then
            // (docs/fixes.md).
            float place[3] = {};
            railPlace(rail, place);
            mA4 = place[1];
        }
        const int16_t from = change.from;
        if (from != 0x97) {
            if (change.fromKind == 0x15) {
                m90 = from;
            } else if (from == 0x58) {
                m90 = 0x91;
                m74 = change.params.get32(0x00);
                m8B = 1;
            } else {
                m90 = 0;
            }
        }
        if (from == 0x96 && (m8C == 10 || m8E == 10))
            m98 = 1;
        uint8_t& run = machineByte(machine, 0xCC);
        if (run != 0) {
            m98 = 1;
            run = 0;
        }
        const float speed = change.params.getF(0x10);
        if (albw_fcmp_gt(speed, 0.0f)) {
            mA0 = speed;
            m98 = 2;
        }
        m8C = -1;
        m8E = -1;
        m9C = -1;
        break;
    }
    default:
        return;
    }
    if (settle)
        host.call1DC3C4(player, kZero, 1);
}

// 0x002DDF58 to 0x002DE5A0: Talk, Read, Look, Check and Touch. On frame 10 the actor talked to (+0x74) is asked
// (its vtable +0x50) whether the talk goes on; when it does not, Link goes back to Wait or Move.
void TalkAction::talkFrame(int16_t state) {
    StateMachineHost& host = machine->host;
    if (state != 0x95) {
        putSwordAway();
        if (state == 0x91 && model->upper.number == 0x63)
            host.call28D7A4(&model->upper, 0.6f);
    }
    chase_integer(*angle, int32_t(m58), 0.1f);
    if (state != 0x95)
        lookAtTarget();
    if (m88 != 0) {
        if (state == 0x91)
            host.setLookAt(model, false, kZero, 0.1f, 0.5f);
        requestWaitOrMove(*this);
        return;
    }
    if (state == 0x91 && (m74 == 0 || m89 != 0))
        return;
    if (machine->frames != 10)
        return;
    FoundActor* actor = host.actorById(m74);
    if (actor && !host.isActorType726A64(actor))
        actor = nullptr;
    if (actor) {
        ActorArg50 arg;
        if (host.actorCall50(actor, &arg) != 0) {
            *m44 = 0;
            return;
        }
    }
    requestWaitOrMove(*this);
}

// 0x002DDEFC
void TalkAction::frame(int16_t state, uint32_t) {
    StateMachineHost& host = machine->host;
    switch (state) {
    case 0x91: case 0x92: case 0x93: case 0x94: case 0x95:
        talkFrame(state);
        return;
    case 0x96:   // AnmFromFlow: its first animation, then its second, then the state at +0x90 (or the machine's)
        m34[0] = 0.0f;
        m34[1] = 0.0f;
        m34[2] = 0.0f;
        if (m88 != 0) {
            requestWaitOrMove(*this);
            return;
        }
        chase_integer(*angle, int32_t(m58), 0.15f);
        lookAtTarget();
        if (host.call53EDBC(&model->upper) == 0)
            return;
        if (m8A != 0) {
            if (m8E != -1) {
                playAnim(m8E);
                m8A = 0;
            } else if (m90 != -1) {
                requestM90(*this, m90);
            } else {
                playAnim(host.machineAnim(machine));
            }
        } else if (m8C != -1) {
            playAnim(m8C);
            m8A = 1;
        } else if (m90 != -1) {
            requestM90(*this, m90);
        }
        return;
    case 0x97: {   // FlowRailMove
        const int32_t step = host.call1E5FC4(rail, position, angle, 0, 0, m94);
        if (mA8 != 0)
            position[1] = albw_vfp_mla(position[1], mA4 - position[1], 0.1f);
        if (m9C < 0) {
            railAnim(m94);
        } else {
            if (m9C == 0) {
                playAnim(m8C);
                m9C = 1;
            } else if (m9C == 1) {
                if (host.call53EDBC(&model->upper) != 0 && m8E != -1) {
                    playAnim(m8E);
                    m9C = 2;
                }
            } else if (m9C == 2) {
                host.call53EDBC(&model->upper);
            }
            if (*m44 != 0)
                host.playAnim(&model->upper, 0x59, 1, true, 6);
        }
        lookAtTarget();
        switch (uint32_t(step)) {
        case 0: case 1: case 2: case 3:
            if (m98 == 0) {
                if (step == 3)
                    host.chaseByRate(&m94, 0.018f, 0.02f, 0.0003f, FLT_MAX);
                else
                    host.chaseByRate(&m94, 0.02f, 0.1f, 0.001f, FLT_MAX);
            } else if (m98 == 1) {
                host.chaseByRate(&m94, 0.06f, 0.1f, 0.001f, FLT_MAX);
            } else if (m98 == 2) {
                host.chaseByRate(&m94, mA0, 0.1f, 0.001f, FLT_MAX);
            }
            return;
        case 4:   // the rail's end
            m94 = 0.0f;
            player->m6C6 = 0;
            requestM90(*this, m90);
            return;
        default:
            return;
        }
    }
    default:
        return;
    }
}

}  // namespace player
}  // namespace albw
