// Kind 8 of Link's state actions, swimming (action_swim.h; docs/link.md, "Swimming"), decompiled by hand.
#include "game/player/action_swim.h"

#include <cmath>

#include "crt/arm_arith.h"
#include "crt/arm_int.h"
#include "game/common/float_leaves.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/player/link_leap.h"
#include "game/player/player.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"
#include "game/sead/controller_mgr.h"

namespace albw {
namespace player {

namespace {

// The states of this kind.
enum : int16_t { kWait = 0x3F, kStroke, kLand, kDive, kFlow };

constexpr uint16_t kDashShot = 0x45;
constexpr uint32_t kDiveButton = 1, kStrokeButton = 2;
constexpr uint8_t kJump = 0x13;   // groundMaterialName: "Jump"

// What was pressed this frame.
uint32_t pressed(const PlayerPart5FC& part) { return static_cast<const sead::ControllerBase*>(part.input)->padTrig; }

// An edge marked "Jump" of type 2, over which he can leave the water.
bool isWayOut(const LeapProbe& met) { return met.surface == kJump && (met.kind & 0x1F) == 2; }

}  // namespace

// 0x002DD468
SwimAction::SwimAction(Player* player_, StateMachine* machine_) : StateAction(player_, machine_) {}

// 0x002DD494
SwimAction::~SwimAction() { m50->m166 = 1; }

bool SwimAction::inDeepWater() const { return (m50->ground.m04 & 0x80) != 0 && m50->ground.kind == 0xC; }

void SwimAction::standOrMove() { requestState(*this, albw_fcmp_gt(m48->m24, 0.0f) ? 1 : 0); }

float SwimAction::steer() {
    StateMachineHost& host = machine->host;
    const uint32_t way = host.call54C998(m48, *angle);
    chase_integer(*angle, int32_t(way), 0.125f);
    const float push = m48->m24 * 0.075f;
    float x, z;
    angle_table_pair(host.sinCos(), &x, &z, way);
    m38[0] = push * x;
    m38[2] = push * z;
    return push;
}

bool SwimAction::meetsEdge(LeapProbe& probe) { return machine->host.call5465D0(this, &probe, angle, 0.5f, 0.1f) != 0; }

// Turned to face it.
void SwimAction::leaveOver(const LeapProbe& edge) {
    m58 = machine->host.call68C690(edge.normal) + 0x80000000u;
    m50->m166 = 0;
    requestState(*this, kLand);
}

// 0x002DCAE4
void SwimAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    const auto letGo = [&] {
        const float none[3] = {0.0f, 0.0f, 0.0f};
        host.call1DC3C4(player, none, 0);
    };
    const auto stop = [&] { m34[0] = m34[1] = m34[2] = 0.0f; };
    switch (change.to) {
    case kWait:
        if (change.fromKind != 8)
            stop();
        letGo();
        m70 = -1;
        m74 = 0;
        break;
    case kStroke:
        m74 = 15;
        m70 = -1;
        m78 = uint16_t(change.from) == kDashShot;
        break;
    case kLand:
        stop();
        break;
    case kDive:
        host.call4EAF8C(host.object711F50(), sead::SafeString("SE_PV_SWIM_IN_WATER"), 0);
        break;
    case kFlow:
        machine->mA8 = 0;
        m58 = *angle;
        letGo();
        host.call28C8EC(model, 1);
        break;
    default:
        break;
    }
}

// 0x002DCC3C
void SwimAction::frame(int16_t state, uint32_t) {
    switch (state) {
    case kWait: return frameWait();
    case kStroke: return frameStroke();
    case kLand: return frameLand();
    case kDive: return frameDive();
    case kFlow: return frameFlow();
    default: return;
    }
}

// 0x002DCCA4
void SwimAction::frameWait() {
    StateMachineHost& host = machine->host;
    if (!inDeepWater() && m50->stands() && machine->frames >= 15)
        return standOrMove();
    machine->m20 = 10;
    if (!albw_fcmp_eq(steer(), 0.0f))
        host.call4E9BEC(host.object711F50(), sead::SafeString("SE_PL_SWIM_WAVE"), 0);

    LeapProbe probe;
    probe.beginFacing(*angle);
    if (albw_f32_bits_s(m48->m24) > albw_f32_bits_s(0.8f) && meetsEdge(probe)) {
        // Ten steps against an edge: the first must be a way out, the rest may be anything he meets.
        if (m70 >= 0 || (m70 == -1 && isWayOut(probe))) {
            m70 = albw_s32_add(m70, 1);
            if (m70 >= 10)
                return leaveOver(probe);
        }
    }

    const uint32_t buttons = pressed(*m48);
    if (buttons & kStrokeButton) {
        requestState(*this, kStroke);
        return;
    }
    if (buttons & kDiveButton) {
        requestState(*this, kDive);
        return;
    }
    // The faster he goes, the faster he paddles.
    const float speed = std::sqrt(albw_vfp_mla(m34[0] * m34[0], m34[2], m34[2]));
    const float rate = albw_vfp_mla(1.0f, speed, 10.0f);
    host.call28D7A4(&model->upper, rate);
    host.call28D7A4(&model->lower, rate);
}

// 0x002DCEE4
void SwimAction::frameStroke() {
    if (!inDeepWater() && m50->stands())
        return standOrMove();
    machine->m20 = 10;
    m50->m500 = 5.0f;
    if (machine->frames < 5) {
        LeapProbe probe;
        probe.beginFacing(*angle);
        if (meetsEdge(probe) && isWayOut(probe))
            return leaveOver(probe);
    }
    if (pressed(*m48) & kDiveButton) {
        requestState(*this, kDive);
        return;
    }
    const bool pushed = m74 > 0;
    if (pushed) {
        --m74;
        float x, z;
        angle_table_pair(machine->host.sinCos(), &x, &z, *angle);
        float push[3] = {x * 0.0125f, 0.0f, z * 0.0125f};
        if (m78)
            vec3_scale(push, push, 1.4f);
        vec3_add(m34, m34, push);
    }
    if (m74 == 0 && machine->frames > 28) {
        requestState(*this, kWait);
        return;
    }
    if (!pushed && m78 == 0)
        steer();
}

// 0x002DD228
void SwimAction::frameLand() {
    chase_integer(*angle, int32_t(m58), 0.1f);
    m50->m166 = 0;
    if (machine->frames < 11) {   // up,
        const float up[3] = {0.0f, 0.042f, 0.0f};
        vec3_add(m34, m34, up);
    } else if (machine->frames < 21) {   // and over the edge
        float x, z;
        angle_table_pair(machine->host.sinCos(), &x, &z, *angle);
        const float over[3] = {x * 0.009f, 0.011f, z * 0.009f};
        vec3_add(m34, m34, over);
    }
    if (!m50->stands() || machine->frames < 21)
        return;
    m50->m166 = 1;
    if (inDeepWater())
        requestState(*this, kWait);
    else
        standOrMove();
}

// 0x002DD150
void SwimAction::frameDive() {
    if (machine->host.call53EDBC(&model->upper) != 0) {
        requestState(*this, kWait);
        return;
    }
    if (!inDeepWater())
        return standOrMove();
    if (machine->frames < 200)
        steer();
    m50->m4D0 = 0.2f;
}

// 0x002DD384
void SwimAction::frameFlow() {
    StateMachineHost& host = machine->host;
    chase_integer(*angle, int32_t(m58), 0.02f);
    host.call4E9BEC(host.object711F50(), sead::SafeString("SE_PL_DRIFT"), 0);
    if (m50->m529 != 0) {
        m58 = host.call68C690(m50->m51C);
        machine->mA8 = 0;
        return;
    }
    if (int32_t(machine->mA8) <= 5)
        return;
    if (inDeepWater())
        requestState(*this, kWait);
    else
        standOrMove();
}

}  // namespace player
}  // namespace albw
