// Kind 18 of Link's state actions (action_door.h; docs/link.md, "Doors").
#include "game/player/action_door.h"

#include <cmath>

#include "crt/arm_arith.h"
#include "game/common/float_leaves.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"

namespace albw {
namespace player {

namespace {

constexpr uint32_t kHalfTurn = 0x80000000u;

// The two kinds of door that wait for the object at 0x0070B728 (the words at 0x00693318 and 0x0069331C).
constexpr uint32_t kDoorKindA = 0xAE;
constexpr uint32_t kDoorKindB = 0xAF;

// Back to Move (1) while the stick is pushed (the +0x5FC part's +0x24 above 0, NaN not), else Wait (0).
void requestWaitOrMove(StateAction& a) {
    requestState(a, albw_fcmp_gt(a.m48->m24, 0.0f) ? 1 : 0);
}

// The place `length` from the door along `way`, level with it: the door's +0x3D0 plus 0x004D80A4's vector, its y 0.
void besideDoor(StateMachineHost& host, const FoundActor* door, uint32_t way, float length, float out[3]) {
    float v[3];
    host.call4D80A4(v, way, length);
    v[1] = 0.0f;
    vec3_add(out, door->m3D0, v);
}

}  // namespace

// 0x002DADA4
DoorAction::DoorAction(Player* player_, StateMachine* machine_) : StateAction(player_, machine_), m78(*angle) {}

// 0x002DA530
void DoorAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    m34[0] = 0.0f;
    m34[2] = 0.0f;
    switch (change.to) {
    case 0x78:   // OpenDoorSuccess
    case 0x79: {   // OpenDoorFailure
        m70 = change.params.get32(0x00);
        if (change.to == 0x79)
            host.call587F74(host.object711F50(), sead::SafeString("SE_PL_OPEN_DOOR_NG"), 0);
        FoundActor* door = host.actorById(m70);
        if (door && !host.isActorType726A64(door))
            door = nullptr;
        if (door) {
            m78 = door->m3E8 + kHalfTurn;
            besideDoor(host, door, door->m3E8, 0.7f, m88);
        }
        break;
    }
    case 0x7A: {   // DoorMove
        FoundActor* door = host.actorById(m70);
        if (door && !host.isActorType726A64(door))
            door = nullptr;
        if (door) {
            besideDoor(host, door, door->m3E8 + kHalfTurn, 3.0f, m7C);
            m94 = 0;
            m78 = door->m3E8 + kHalfTurn;
            m98 = 0;
        }
        break;
    }
    default:
        break;
    }
}

// 0x002DA848
void DoorAction::frame(int16_t state, uint32_t) {
    StateMachineHost& host = machine->host;
    switch (state) {
    case 0x78: {   // OpenDoorSuccess
        chase_integer(*angle, int32_t(m78), 0.2f);
        if (host.call53EDBC(&model->upper) != 0) {
            FoundActor* door = host.actorById(m70);
            if (door && !host.isActorType7260C8(door))
                door = nullptr;
            if (door && (host.call588BE4(door) == kDoorKindA || host.call588BE4(door) == kDoorKindB)) {
                if (host.object70B728()->m44 == nullptr)
                    requestState(*this, 0x7A);
                return;
            }
            if (m74 == 2 && host.object70B728()->m44 == nullptr) {
                requestState(*this, 0x7A);
                return;
            }
            requestWaitOrMove(*this);
            return;
        }
        if (host.call53EE40(&model->upper, 10.0f) != 0) {
            FoundActor* door = host.actorById(m70);
            if (door && !host.isActorType726A64(door))
                door = nullptr;
            if (door) {
                ActorArg50 arg;
                m74 = uint8_t(host.actorCall50(door, &arg));
                *m44 = 0;
            }
        }
        return;
    }
    case 0x79:   // OpenDoorFailure
        chase_integer(*angle, int32_t(m78), 0.2f);
        if (host.call53EDBC(&model->upper) != 0)
            requestWaitOrMove(*this);
        return;
    case 0x7A: {   // DoorMove
        FoundActor* door = host.actorById(m70);
        if (door && !host.isActorType7260C8(door))
            door = nullptr;
        if (door && door->m494 != 0)
            m94 = 1;
        if (m94 == 0) {
            host.playAnim(&model->upper, 0, 1, true, 6);
            host.playAnim(&model->lower, 0, 1, true, 6);
            return;
        }
        chase_integer(*angle, int32_t(m78), 0.1f);
        // From +0x88 to +0x7C over 15 frames (1/15 a frame, at most 1.0 as the float's bits compare).
        float t = float(m98) * 0.06666667f;
        if (albw_f32_bits_s(t) > 0x3F800000)
            t = 1.0f;
        float from[3], to[3], at[3];
        vec3_scale(to, m7C, t);
        vec3_scale(from, m88, 1.0f - t);
        vec3_add(at, to, from);
        const float dx = position[0] - at[0];
        const float dz = position[2] - at[2];
        const float gap = std::sqrt(albw_vfp_mla(dx * dx, dz, dz));
        uint32_t way = *angle;
        float speed = 0.0f;
        const bool there = !albw_fcmp_hi(gap, 0.1f);
        if (!there) {
            way = host.call4D80EC(position, at, way);
            speed = 0.1f;
        }
        float x, z;
        angle_table_pair(host.sinCos(), &x, &z, way);
        m34[1] = 0.0f;
        m38[0] = speed * x;
        m38[2] = speed * z;
        host.call2D5350(this, 0, 7, speed);
        if (there && m98 >= 15) {
            requestWaitOrMove(*this);
            return;
        }
        ++m98;
        return;
    }
    default:
        return;
    }
}

}  // namespace player
}  // namespace albw
