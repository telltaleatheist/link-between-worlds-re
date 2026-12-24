// Six small kinds of Link's state actions (action_items.h; docs/link.md, "The item kinds").
#include "game/player/action_items.h"

#include <cmath>

#include "crt/arm_arith.h"
#include "game/common/float_leaves.h"
#include "game/common/not_ported.h"
#include "game/engine/vec_math.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"

namespace albw {
namespace player {

namespace {

// The number of an actor just made. FIX (A): with none made it is read through null (docs/fixes.md).
uint32_t numberOf(const Actor* made, uint32_t address) {
    if (!made)
        originalFaults(address, "no room for what Link sends out: read through null");
    return made->m2CC;
}

// An eighth of a turn: 2^28 (0x4D800000) made an integer at run time by 0x00114608.
constexpr uint32_t kEighth = 0x10000000u;

// The way the stick points (0x0054C998), turned to its nearest eighth.
uint32_t stickEighth(StateAction& a) {
    const uint32_t way = a.machine->host.call54C998(a.m48, *a.angle);
    return ((way + kEighth) >> 29) << 29;
}

// Back to Move (1) while the stick is pushed (the +0x5FC part's +0x24 above 0, NaN not), else Wait (0).
void requestWaitOrMove(StateAction& a) {
    requestState(a, albw_fcmp_gt(a.m48->m24, 0.0f) ? 1 : 0);
}

// The stick pushed and the model's second channel (+0x5C) near its end: its frame (0x0053EDAC) less its end
// (0x0053EE30), compared as a signed word with `limit`'s bits.
bool pushedNearEnd(StateAction& a, float limit) {
    StateMachineHost& host = a.machine->host;
    if (!albw_fcmp_gt(a.m48->m24, 0.0f))
        return false;
    const float frame = host.call53EDAC(&a.model->lower);
    const float end = host.call53EE30(&a.model->lower);
    return albw_f32_bits_s(frame - end) <= albw_f32_bits_s(limit);
}

void playSound(StateMachineHost& host, const char* name) {
    host.call4EA104(host.object711F50(), sead::SafeString(name), 0);
}

// The Player's +0x5F8 gauge lowered (0x002D3B74, 0x002D3BB4, 0x002D3BF4 by 150; 0x002D3C14, 0x002D3C54 by 75).
void lowerGauge(Player* player, float amount) {
    lower_value(player->m5F8->m10, player->m5F8->m1C, amount);
}

uint8_t& machineC7(StateAction& a) { return a.machine->mBC[0xC7 - 0xBC]; }

// The actor numbered `id` (0x0052FBA0), when it is of the Sand Rod's type (its vtable +0x00 with the object at
// 0x00725B28, made once under the guard 0x00725B24).
Actor00725B28* sandActor(StateMachineHost& host, uint32_t id) {
    Actor* actor = host.actorById(id);
    return actor && host.isActorType725B28(actor) ? static_cast<Actor00725B28*>(actor) : nullptr;
}

// The same for the Ice Rod's type (the object at 0x007279C4, guarded by 0x007279C0).
Actor007279C4* iceActor(StateMachineHost& host, uint32_t id) {
    Actor* actor = host.actorById(id);
    return actor && host.isActorType7279C4(actor) ? static_cast<Actor007279C4*>(actor) : nullptr;
}

// The frames in this state (the machine's +0x44).
uint32_t framesIn(StateAction& a) { return a.machine->frames; }

}  // namespace

// ---- kind 3: the shield ----

// 0x0034B1C0
ShieldAction::ShieldAction(Player* player_, StateMachine* machine_) : StateAction(player_, machine_) {}

// 0x0034AFD4
void ShieldAction::frame(int16_t state, uint32_t) {
    StateMachineHost& host = machine->host;
    if (state != 0x31 && state != 0x32)
        return;
    if (host.call2D55E8(this) != 0 || host.call2D5A38(this) != 0)
        return;
    if (state == 0x32) {   // ShieldWait
        chase_integer(*angle, int32_t(m58), 0.2f);
        host.call2D56A8(this, 1.0f);
        if (host.shieldPressed(m48) == 0)
            requestWaitOrMove(*this);
        return;
    }
    // ShieldUp: the way taken from the stick for its first six frames
    if (framesIn(*this) <= 5)
        m58 = stickEighth(*this);
    chase_integer(*angle, int32_t(m58), 0.2f);
    host.call2D56A8(this, 1.0f);
    if (host.call53EDBC(&model->upper) != 0) {
        requestState(*this, 0x32);
        return;
    }
    if (host.shieldPressed(m48) == 0)
        requestWaitOrMove(*this);
    else if (framesIn(*this) == 2)
        playSound(host, "SE_PL_Shield_UP");
}

// ---- kind 4: the Fire Rod ----

// 0x00366118
FireRodAction::FireRodAction(Player* player_, StateMachine* machine_) : StateAction(player_, machine_) {}

// 0x0036613C
FireRodAction::~FireRodAction() {
    machineC7(*this) = 1;
}

// 0x00365E40
void FireRodAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    if (change.to == 0x33) {   // FireShotWait
        *angle = host.call54C998(m48, *angle);
        playSound(host, "SE_PL_FireRod_SET");
    } else if (change.to == 0x34) {   // FireShot
        lowerGauge(player, 150.0f);   // 0x002D3BB4
        machineC7(*this) = 0;
    }
}

// 0x00365EE0
void FireRodAction::frame(int16_t state, uint32_t) {
    StateMachineHost& host = machine->host;
    if (host.call52E5E4(player, 8) == 0) {
        requestWaitOrMove(*this);
        return;
    }
    if (state == 0x33) {   // FireShotWait
        if (host.call2D55E8(this) != 0 || host.call2D5A38(this) != 0)
            return;
        chase_integer(*angle, int32_t(((*angle + kEighth) >> 29) << 29), 0.5f);
        host.call2D56A8(this, 1.0f);
        if (m71 == 0 && host.item8Up(m48) != 0)
            m71 = 1;
        if (m71 != 0 && framesIn(*this) >= 5)
            requestState(*this, 0x34);
    } else if (state == 0x34) {   // FireShot
        if (host.call2D55E8(this) != 0)
            return;
        if (pushedNearEnd(*this, 25.0f)) {
            requestState(*this, 1);
            return;
        }
        if (host.call53EDBC(&model->lower) != 0)
            requestWaitOrMove(*this);
        else if (host.call53EE40(&model->lower, 10.0f) != 0)
            host.call18B874(position, player->m3DC, *angle, player->part40C.m28[8] >= 3 ? 1 : 0, player->m2CC);
    }
}

// ---- kind 5: the bow ----

// 0x0028E3D0
BowAction::BowAction(Player* player_, StateMachine* machine_) : StateAction(player_, machine_) {
    EffectSlot* const bow = player->slotAt(0x644);
    m70 = bow && machine->host.isActorType726E8C(bow) ? bow : nullptr;
}

// 0x0028E084
void BowAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    m74 = 0;
    if (change.to == 0x35) {   // BowWait
        uint32_t way = host.call54C998(m48, *angle);
        round_angle(way, 8);
        m58 = way;
        playSound(host, "SE_PL_Arrow_SET");
    } else if (change.to == 0x36) {   // BowShot
        *angle = m58;
        host.call4E2880(m70, m58, 0, 0, -1, 0.0f);
        if (player->part40C.m28[4] == 3) {   // three arrows: the two more a spread either side ([0x00711088])
            // 0x00711088: 10 degrees (0x4CE38E39 cut to an integer by 0x00114608 in the static initializer 0x005C87A0)
            const uint32_t spread = 0x071C71C8u;
            host.call4E2880(m70, *angle + spread, 0, 0, -1, 0.0f);
            host.call4E2880(m70, *angle - spread, 0, 0, -1, 0.0f);
        }
        playSound(host, "SE_PL_Arrow_SHOT");
        lowerGauge(player, 150.0f);   // 0x002D3B74
    }
}

// 0x0028E210
void BowAction::frame(int16_t state, uint32_t) {
    StateMachineHost& host = machine->host;
    if (host.call52E5E4(player, 4) == 0) {
        requestWaitOrMove(*this);
        return;
    }
    if (state == 0x35) {   // BowWait
        if (host.call2D55E8(this) != 0 || host.call2D5A38(this) != 0)
            return;
        chase_integer(*angle, int32_t(m58), 0.2f);
        host.call2D56A8(this, 1.0f);
        if (m74 == 0 && host.item4Up(m48) != 0)
            m74 = 1;
        if (m74 != 0 && framesIn(*this) >= 10)
            requestState(*this, 0x36);
    } else if (state == 0x36) {   // BowShot
        chase_integer(*angle, int32_t(m58), 0.15f);
        if (pushedNearEnd(*this, 4.0f)) {
            requestState(*this, 1);
            return;
        }
        if (framesIn(*this) >= 12 && host.call53EDBC(&model->lower) != 0)
            requestWaitOrMove(*this);
    }
}

// ---- kind 10: the boomerang ----

// 0x0038B648
BoomerangAction::BoomerangAction(Player* player_, StateMachine* machine_)
    : StateAction(player_, machine_), m70(player->slotAt(0x654)) {}

// 0x0038B424
void BoomerangAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    if (change.to == 0x4A) {   // BoomerangWait
        m58 = host.call54C998(m48, *angle);
    } else if (change.to == 0x4B) {   // BoomerangShot
        m58 = host.call54C998(m48, *angle);
        playSound(host, "SE_PL_Boomerang_SHOT");
    }
}

// 0x0038B4C0
void BoomerangAction::frame(int16_t state, uint32_t) {
    StateMachineHost& host = machine->host;
    if (host.call52E5E4(player, 3) == 0) {
        requestWaitOrMove(*this);
        return;
    }
    if (state == 0x4A) {   // BoomerangWait
        if (host.call2D55E8(this) != 0)
            return;
        if ((m50->ground.flags & 1) == 0 && (m50->ground.flags & 8) == 0 && m50->m168 == 0) {
            requestState(*this, 0);
            return;
        }
        host.call2D56A8(this, 1.0f);
        chase_integer(*angle, int32_t(m58), 0.15f);
        if (host.item3Pressed(m48) != 0 && framesIn(*this) >= 10)
            requestState(*this, 0x4B);
    } else if (state == 0x4B) {   // BoomerangShot
        chase_integer(*angle, int32_t(m58), 0.2f);
        if (framesIn(*this) == 5) {
            throwBoomerang(host, player, m58);
            lowerGauge(player, 75.0f);   // 0x002D3C54
        }
        if (host.call53EDBC(&model->upper) != 0)
            requestWaitOrMove(*this);
    }
}

// 0x001DB5B4
bool throwBoomerang(StateMachineHost& host, Player* player, uint32_t angle) {
    if (player->part40C.m28[3] != 3) {
        if (host.actorById(player->m62C) != nullptr)
            return false;
    } else {
        // 0x37: the word at 0x0069313C
        const Object00706E20* actors = host.actors();
        int32_t count = 0;
        Actor** at = host.call5841A8(0x37, actors->begin);
        if (at != actors->end) {
            do {
                ++count;
                at = host.call5841A8(0x37, at + 1);
            } while (at != actors->end);
            if (count >= 3)
                return false;
        }
    }
    const Mtx34* joint = host.call53ED3C(player->model);
    float at[3] = {joint->m[3], joint->m[7], joint->m[11]};
    const float dx = at[0] - player->m3D0[0];
    const float dz = at[2] - player->m3D0[2];
    const float dx2 = dx * dx;
    const float reach = std::sqrt(dx2 + dz * dz);
    host.call4D80A4(at, angle, reach);
    at[1] = 0.0f;
    vec3_add(at, at, player->m3D0);
    at[1] = player->m3D0[1] + 0.8f;
    // 0x35, 0x36 or 0x37: the words at 0x00693134, 0x00693138 and 0x0069313C
    uint32_t kind = 0x35;
    if (player->part40C.m28[3] == 1)
        kind = 0x36;
    else if (player->part40C.m28[3] == 3)
        kind = 0x37;
    Placement spawn;
    spawn.profile = host.actorProfile(kind);
    spawn.position[0] = at[0];
    spawn.position[1] = at[1];
    spawn.position[2] = at[2];
    spawn.angles[1] = angle;
    spawn.m4C = player->m2CC;
    player->m62C = numberOf(host.spawnActor(&spawn, 0), 0x001DB758);
    return true;
}

// ---- kind 12: the Sand Rod ----

// 0x003665B4
SandRodAction::SandRodAction(Player* player_, StateMachine* machine_) : StateAction(player_, machine_) {}

// 0x003665D4
SandRodAction::~SandRodAction() {
    StateMachineHost& host = machine->host;
    if (Actor00725B28* sand = sandActor(host, player->m624))
        host.call147DA0(sand);
    machineC7(*this) = 1;
}

// 0x00366158
void SandRodAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    if (change.to == 0x53) {   // SandRodWait: the way to its nearest quarter
        m58 = (host.call54C998(m48, *angle) + 0x20000000u) & 0xC0000000u;
        player->m624 = raiseSand(host, player->m3D0, m58, player->m624, player->part40C.m28[7] >= 3 ? 1 : 0);
        playSound(host, "SE_PL_SandRod_SET");
    } else if (change.to == 0x54) {   // SandRodShot
        if (Actor00725B28* sand = sandActor(host, player->m624))
            host.call147DBC(sand);
        lowerGauge(player, 75.0f);   // 0x002D3C14
        machineC7(*this) = 0;
    }
}

// 0x003662C8
void SandRodAction::frame(int16_t state, uint32_t) {
    StateMachineHost& host = machine->host;
    if (host.call52E5E4(player, 7) == 0) {
        requestWaitOrMove(*this);
        return;
    }
    if (state == 0x53) {   // SandRodWait
        if (host.call2D55E8(this) != 0 || host.call2D5A38(this) != 0)
            return;
        host.call2D56A8(this, 1.0f);
        chase_integer(*angle, int32_t(m58), 0.15f);
        if (host.item7Up(m48) != 0 && framesIn(*this) >= 10) {
            requestState(*this, 0x54);
            playSound(host, "SE_PL_SandRod_SWING");
        }
    } else if (state == 0x54) {   // SandRodShot
        if (host.call2D55E8(this) != 0)
            return;
        chase_integer(*angle, int32_t(m58), 0.15f);
        const bool nearEnd = pushedNearEnd(*this, 10.0f);
        if ((host.call53EDBC(&model->upper) != 0) | nearEnd)
            requestWaitOrMove(*this);
    } else if (state == 0x55) {   // SandRodDestroy
        if (host.call2D55E8(this) != 0)
            return;
        chase_integer(*angle, int32_t(m58), 0.15f);
        if (framesIn(*this) == 15) {
            if (Actor00725B28* sand = sandActor(host, player->m624))
                host.call148354(sand);
        }
        if (host.call53EDBC(&model->upper) != 0)
            requestWaitOrMove(*this);
    }
}

// 0x001488B8
uint32_t raiseSand(StateMachineHost& host, float* position, uint32_t angle, uint32_t id, int32_t strong) {
    return host.call148724(0, position, angle, id, strong);
}

// ---- kind 13: the Ice Rod ----

// 0x00347F08
IceRodAction::IceRodAction(Player* player_, StateMachine* machine_) : StateAction(player_, machine_) {}

// 0x00347F28
IceRodAction::~IceRodAction() {
    StateMachineHost& host = machine->host;
    if (Actor007279C4* ice = iceActor(host, player->m628))
        host.call510288(ice);
    machineC7(*this) = 1;
}

// 0x00347B98
void IceRodAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    if (change.to == 0x56) {   // IceRodWait
        m58 = stickEighth(*this);
        player->m628 = shootIceRod(host, player->m3D0, m58, player->part40C.m28[9] >= 3);
        playSound(host, "SE_PL_IceRod_SET");
    } else if (change.to == 0x57) {   // IceRodShot
        if (Actor007279C4* ice = iceActor(host, player->m628))
            host.call510388(ice);
        lowerGauge(player, 150.0f);   // 0x002D3BF4
    }
}

// 0x00347D08
void IceRodAction::frame(int16_t state, uint32_t) {
    StateMachineHost& host = machine->host;
    if (host.call52E5E4(player, 9) == 0) {
        requestWaitOrMove(*this);
        return;
    }
    if (state == 0x56) {   // IceRodWait
        if (host.call2D55E8(this) != 0 || host.call2D5A38(this) != 0)
            return;
        host.call2D56A8(this, 1.0f);
        chase_integer(*angle, int32_t(m58), 0.15f);
        if (host.item9Up(m48) != 0 && framesIn(*this) >= 10) {
            requestState(*this, 0x57);
            playSound(host, "SE_PL_IceRod_SWING");
        }
    } else if (state == 0x57) {   // IceRodShot
        if (host.call2D55E8(this) == 0) {
            chase_integer(*angle, int32_t(m58), 0.15f);
            const bool nearEnd = pushedNearEnd(*this, 10.0f);
            if ((host.call53EDBC(&model->upper) != 0) | nearEnd)
                requestWaitOrMove(*this);
        }
        machineC7(*this) = 0;
    }
}

// 0x0051131C
uint32_t shootIceRod(StateMachineHost& host, const float* position, uint32_t angle, bool strong) {
    Placement spawn;
    spawn.profile = host.actorProfile(0x33);   // the word at 0x0069312C
    spawn.position[0] = position[0];
    spawn.position[1] = position[1];
    spawn.position[2] = position[2];
    spawn.angles[1] = angle;
    spawn.room = -1;
    spawn.arg13 = strong ? 1.0f : 0.0f;
    spawn.m4C = 0;
    spawn.m2C0 |= 1;
    float way[3];
    host.call4D80A4(way, angle, 1.0f);
    way[1] = 0.0f;
    float out[3];
    host.call51E5F8(out, way, 1.0f, 0.5f);
    return numberOf(host.spawnActor(&spawn, 0), 0x005113EC);
}

}  // namespace player

// 0x00147DA0
int32_t Actor00725B28::drop() {
    if (m440 != 0)
        return 0;
    m2D7 = 1;
    return 1;
}

}  // namespace albw
