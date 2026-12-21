// Kind 14 of Link's state actions (action_stage.h; docs/link.md, "Entering and leaving areas").
#include "game/player/action_stage.h"

#include <cmath>

#include "crt/arm_arith.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/crt/float_to_s64.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"

namespace albw {
namespace player {

namespace {

constexpr uint32_t kHalfTurn = 0x80000000u;
// sead's Vector3f::ey (0x007A923C).
constexpr float kEy[3] = {0.0f, 1.0f, 0.0f};
// 0.01 as a float's bits: the stick's squared length is compared with it as a signed word.
constexpr int32_t kStickRest = 0x3C23D70A;

uint8_t& machineByte(StateMachine* m, uint32_t at) { return m->mBC[at - 0xBC]; }

// 0x005400C4: whether StageIn walks Link in: the room (at [0x00709DF8]+0x18) of kind 0x18, 0x19 or 0x1A and number 0.
// The machine it is given is not read.
bool walksIn() {
    const Room& room = Object00709DF8::sInstance->room;
    if (room.kind == 0x18 || room.kind == 0x19 || room.kind == 0x1A)
        return room.number == 0;
    return false;
}

// 0x0014A204: each of the 15 entries of the object at [0x00712450] with its +0x1E9 set given `flag` (its vtable
// +0x10).
void tellEntries(StateMachineHost& host, Object712450* object, uint32_t flag) {
    for (uint32_t i = 0; i < 15; ++i)
        if (object->m10[i]->m1E9 != 0)
            host.entryCall10(object->m10[i], flag);
}

// 0x003057B4: StageIn's actor at frame 16 (one of the type at 0x00726954).
void actorAt16(StateMachineHost& host, FoundActor* actor) {
    host.call1E4090(actor, 1);
    host.call3249B4(actor);
    host.call4A8304(host.object709D28(), actor->m484);
}

// 0x0030598C: StageIn's actor at frame 45: its +0x4A8 set to 2, the door's closing played (the small Hyrule door's
// for the actor kind at 0x00693350, a house's for any other), its +0x4AA set.
void actorAt45(StateMachineHost& host, FoundActor* actor) {
    actor->m4A8 = 2;
    if (host.call588BE4(actor) == gameTables().actorKind00693350)
        host.call150A84Name(actor, sead::SafeString("SE_DoorHyruleSmall_CLOSE"), 0);
    else
        host.call150A84Name(actor, sead::SafeString("SE_DoorHouse_CLOSE"), 0);
    actor->m4AA = 1;
    host.call1E4090(actor, 1);
}

// The actor of the number at [0x0070C8E0]+0x32 when the room's +0x08 is not negative and it is of the type at
// 0x00726954; none otherwise.
FoundActor* doorOfRoom(StateMachineHost& host) {
    if (Object00709DF8::sInstance->room.m08 < 0)
        return nullptr;
    FoundActor* actor = host.actorByNumber(host.object70C8E0()->m32, 0);
    if (actor && !host.isActorType726954(actor))
        actor = nullptr;
    return actor;
}

// The stick at rest: its squared length (the object at [0x0070B728]'s +0xC8) at most 0.01, compared as words.
bool stickPushed(StateMachineHost& host) {
    const Object70B728C8* s = host.object70B728()->mC8;
    const float sq = albw_vfp_mla(s->m118 * s->m118, s->m11C, s->m11C);
    return albw_f32_bits_s(sq) > kStickRest;
}

// The row's push on Link's speed's y, and with its clamp his height held between its two (NaN passes).
void applyRow(StateAction& a, const StageRow& row) {
    a.m34[1] = a.m34[1] + row.yAdd;
    if (row.clamp == 0)
        return;
    float y = a.position[1];
    if (albw_fcmp_gt(row.low, y))
        y = row.low;
    else if (albw_fcmp_gt(y, row.high))
        y = row.high;
    a.position[1] = y;
}

// Link put `scale` above his place (sead's ey times it), at his way (0x001DE378).
void raise(StateAction& a, float scale) {
    float d[3], at[3];
    vec3_scale(d, kEy, scale);
    vec3_add(at, a.position, d);
    a.machine->host.call1DE378(a.player, at, *a.angle);
}

bool p604Busy(const Player604* g) { return (g->m324 & 1) != 0 || (g->m324 & 8) != 0 || g->m168 != 0; }

}  // namespace

// 0x003A9BC8
StageAction::StageAction(Player* player_, StateMachine* machine_)
    : StateAction(player_, machine_), m90(player_->m61C) {
    mF0.m0 = 0;   // 0x002E1BB4 (the handle, 0)
    mF0.m6 = 0;
}

// 0x003A9CAC
StageAction::~StageAction() {
    StateMachineHost& host = machine->host;
    void* part = machine->parts[4];
    if (part && host.part70Byte7C(part) != 2)
        host.call2FD11C(part, 1);
    if (machineByte(machine, 0xC8) == 0) {
        if (machine->current == 0x61) {
            // The +0x61C machine changed to state 0 unless it is there (0x0010BB50's change, inlined).
            if (m90->current != 0)
                m90->changeState(0);
            host.call2D3110(m50->m28, 0);
        }
        host.call1DC928(player, 1);
        m50->m166 = 1;
    }
    host.call2E1B70(&mF0);
}

// 0x003A762C
bool StageAction::walkToward(float speed, uint32_t keepWay) {
    StateMachineHost& host = machine->host;
    bool there = false;
    uint32_t way = *angle;
    const float dx = position[0] - m70[0];
    const float dz = position[2] - m70[2];
    const float gap = std::sqrt(albw_vfp_mla(dx * dx, dz, dz));
    if (albw_fcmp_ls(gap, speed)) {
        speed = 0.0f;
        there = true;
    } else {
        const uint32_t toward = host.call4D80EC(position, m70, *angle);
        // to the nearest eighth of a turn: an eighth's half (0x114608 of 2^28) added, the rest cut off
        way = ((uint32_t(float_bits_to_s64(0x4D800000u)) + toward) >> 29) << 29;
        if (keepWay == 0)
            *angle = way;
    }
    float a, b;
    angle_table_pair(host.sinCos(), &a, &b, way);
    m34[1] = 0.0f;
    m38[0] = speed * a;
    m38[2] = speed * b;
    if (m89 == 0 && m8C == 0)
        host.call2D5350(this, 0, 7, speed);
    return there;
}

// 0x003A78A8
bool StageAction::partLetsGo() {
    StateMachineHost& host = machine->host;
    void* part = machine->parts[4];
    if (!part || host.call2FD11C(part, 0) == 0)
        return false;
    if (!stickPushed(host)) {
        m34[0] = 0.0f;
        m34[2] = 0.0f;
    }
    return true;
}

// 0x003A7730
void StageAction::slot18() {
    StateMachineHost& host = machine->host;
    if (mB8 != 0 && mB9 == 0 && m98 != nullptr && host.call5416A0(m98) != 0) {
        mB9 = 1;
        Player5F4* p = player->m5F4;
        for (float& f : p->m3B4C)
            f = -f;
        for (float& f : p->m3B64)
            f = -f;
    }
    if (mE0 != 0) {
        FoundActor* actor = host.actorById(mBC);
        if (actor && !host.isActorType72665C(actor))
            actor = nullptr;
        if (actor && host.call5416A0(actor) != 0)
            mE0 = 0;
    }
    if (mE1 != 0 && machine->parts[4] && host.call2FDB08(machine->parts[4], 0) != 0)
        mE1 = 0;
}

// 0x003A5EA4
void StageAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    host.call4CDB2C(host.object70B728(), machine->parts[5]);
    machineByte(machine, 0xBE) = 0;
    m8C = 0;
    m50->m166 = 0;
    switch (change.to) {
    case 0x58: {   // StageIn
        host.call28C76C(model);
        Object70BB18* g = host.object70BB18();
        // (the inlined bounds check of the entries cannot fail: the loop runs while the count is above i, signed)
        for (int32_t i = 0; g->m90 > i; ++i) {
            Object70BB18Entry* e = g->m98[i];
            if (e->m20)
                host.call3879AC(e->m20, position);
            if (e->m24)
                host.call3879AC(e->m24, position);
        }
        m70[0] = position[0];
        m70[1] = position[1];
        m70[2] = position[2];
        if (mE4 == 0)
            mE4 = walksIn() ? 1 : 0;
        if (mE4 != 0) {
            float v[3], at[3];
            host.call4D80A4(v, *angle + kHalfTurn, 3.0f);
            v[1] = 0.0f;
            vec3_add(at, position, v);
            host.call1DE378(player, at, *angle);
        } else {
            const int32_t anim = host.machineAnim(machine);
            host.playAnim(&model->m3C, anim, 1, true, 6);
            host.playAnim(&model->m5C, anim, 1, true, 6);
        }
        mEC = 0;
        if (mE4 != 0) {
            const Room& room = Object00709DF8::sInstance->room;
            for (uint16_t i = 0; i < 13; ++i) {
                const StageRow& row = gameTables().stageInRows[i];
                if (room.kind == row.kind && room.number == row.number && int32_t(room.m08) == row.m08) {
                    mEE = i;
                    mEC = 1;
                    break;
                }
            }
            if (mEC != 0)
                raise(*this, gameTables().stageInRows[mEE].scale);
        }
        mE8 = 0;
        break;
    }
    case 0x59:   // StageInFalling
        host.call28C76C(model);
        m8B = 0;
        host.call2919DC(machine);
        break;
    case 0x5A:   // StageInSwim
        m34[0] = 0.0f;
        m34[1] = 0.0f;
        m34[2] = 0.0f;
        host.call28C76C(model);
        host.call28D7A4(&model->m3C, 1.0f);
        host.call28D7A4(&model->m5C, 1.0f);
        break;
    case 0x5B: {   // StageInTornadeJump
        host.call28C76C(model);
        const Object70C8E0* g = host.object70C8E0();
        m70[0] = g->m10[0];
        m70[1] = g->m10[1];
        m70[2] = g->m10[2];
        *angle = g->m28;
        float v[3], at[3];
        host.call4D80A4(v, g->m28 + kHalfTurn, 2.75f);
        v[1] = 0.0f;
        vec3_add(at, m70, v);
        m7C[0] = at[0];
        m7C[1] = at[1] + -3.0f;
        m7C[2] = at[2];
        position[0] = m7C[0];
        position[1] = m7C[1];
        position[2] = m7C[2];
        break;
    }
    case 0x5C: {   // StageOut
        m70[0] = position[0];
        m70[1] = position[1];
        m70[2] = position[2];
        float a, b;
        angle_table_pair(host.sinCos(), &a, &b, machine->m88);
        m70[0] = albw_vfp_mla(m70[0], a, 4.0f);
        m70[2] = albw_vfp_mla(m70[2], b, 4.0f);
        if (change.fromKind == 8) {
            m89 = 1;
            const int32_t frames = uint16_t(change.from) == 0x42 ? 0x1E : 6;
            host.playAnim(&model->m3C, 0x63, 1, true, frames);
            host.playAnim(&model->m5C, 0x63, 1, true, frames);
        }
        machineByte(machine, 0xBE) = 0;
        const float none[3] = {0.0f, 0.0f, 0.0f};
        host.call1DC3C4(player, none, 1);
        mE4 = 1;
        mEC = 0;
        FoundActor* actor = host.actorById(change.params.get32(0x08));
        if (actor && !host.isActorType72665C(actor))
            actor = nullptr;
        StageQuery q;
        host.call52138C(actor, &q);
        if (q.m0 == 4 && q.m4 == 0x11 && q.m8 == 0) {
            mEC = 1;
            mEE = 0;
        } else if (q.m0 == 0x17 && q.m4 == 1 && q.m8 == 0) {
            mEC = 1;
            mEE = 1;
        }
        if (mEC != 0)
            raise(*this, gameTables().stageOutRows[mEE].scale);
        break;
    }
    case 0x5D:   // StageOutFalling
        if (uint16_t(change.from) == 2) {
            host.playAnim(&model->m3C, 0x11, 0, true, 6);
            host.playAnim(&model->m5C, 0x11, 0, true, 6);
        }
        host.call4EA104(host.object711F50(), sead::SafeString("SE_PL_FALL_FLOOR"), 0);
        machineByte(machine, 0xBE) = 0;
        break;
    case 0x5E:   // StageOutTornade
        machineByte(machine, 0xBE) = 0;
        break;
    case 0x5F: notPorted(0x003A65B8);   // ZeldaScroll
    case 0x60: notPorted(0x003A689C);
    case 0x61: notPorted(0x003A68D8);
    case 0x62: notPorted(0x003A6D74);
    case 0x63: notPorted(0x003A70F0);
    case 0x64: notPorted(0x003A7264);
    case 0x65: notPorted(0x003A73BC);
    case 0x66: notPorted(0x003A7504);
    default:
        break;
    }
}

// 0x003A7A14
void StageAction::frame(int16_t state, uint32_t) {
    StateMachineHost& host = machine->host;
    m50->m166 = 0;
    switch (state) {
    case 0x58: {   // StageIn
        if (m89 == 0)
            m34[1] = 0.0f;
        if (machine->frames == 0x10) {
            if (FoundActor* actor = doorOfRoom(host))
                actorAt16(host, actor);
        }
        Object712450* o = host.object712450();
        if (host.call520A8C(o) != 0 && mE4 != 0)
            return;
        ++mE8;
        host.call1DC928(player, 0);
        tellEntries(host, host.object712450(), mE8 == 0 ? 1 : 0);
        if (mE8 <= 0xF)
            return;
        if (mE8 == 0x2D) {
            if (FoundActor* actor = doorOfRoom(host))
                actorAt45(host, actor);
        }
        bool there;
        if (mE4 != 0) {
            there = walkToward(0.08f, 0);
            if (mEC != 0)
                applyRow(*this, gameTables().stageInRows[mEE]);
        } else {
            there = mE8 >= 0x2D;
        }
        if (mE8 >= 0xF0) {
            requestState(*this, 0);
            return;
        }
        if (!there || !partLetsGo())
            return;
        if (mE4 != 0) {
            position[0] = m70[0];
            position[1] = m70[1];
            position[2] = m70[2];
        }
        requestState(*this, stickPushed(host) ? 1 : 0);
        return;
    }
    case 0x59:   // StageInFalling
        host.call28D700(&model->m3C, 4.0f, 1.0f);
        host.call28D700(&model->m5C, 4.0f, 1.0f);
        if (p604Busy(m50) && m8B == 0) {
            if (player->m344 != 0)
                host.call4A1B9C(player->m344, "Land");
            m8B = 1;
        }
        if (machine->frames >= 0xF0) {
            requestState(*this, 0);
            return;
        }
        if (host.call520B48(host.object712450()) != 0 || !partLetsGo())
            return;
        if (RequestParams* p = requestState(*this, 7))
            p->bytes[1] = mBA;
        return;
    case 0x5A:   // StageInSwim
        if (machine->frames < 0xF0 && (host.call520B48(host.object712450()) != 0 || !partLetsGo()))
            return;
        requestState(*this, 0x3F);
        return;
    case 0x5B: {   // StageInTornadeJump
        const uint32_t f = machine->frames;
        if (f < 0xF) {
            position[0] = m7C[0];
            position[1] = m7C[1];
            position[2] = m7C[2];
            m34[0] = 0.0f;
            m34[1] = 0.0f;
            m34[2] = 0.0f;
        } else if (f < 0x1E) {
            const float up[3] = {0.0f, 0.055f, 0.0f};
            vec3_add(m34, m34, up);
        } else if (f < 0x27) {
            float a, b;
            angle_table_pair(host.sinCos(), &a, &b, *angle);
            const float push[3] = {a * 0.01f, 0.015f, b * 0.01f};
            vec3_add(m34, m34, push);
        }
        model->mFC = 0.25f * ((position[1] - m7C[1]) - 0.0f) / 5.0f + 1.0f;
        if (machine->frames >= 0xF0) {
            requestState(*this, 0);
            return;
        }
        if (machine->frames < 0x27 || !p604Busy(m50))
            return;
        if (host.call520B48(host.object712450()) != 0 || !partLetsGo())
            return;
        requestState(*this, 7);
        return;
    }
    case 0x5C:   // StageOut
        tellEntries(host, host.object712450(), machine->frames <= 0xF ? 1 : 0);
        host.call1DC928(player, 0);
        if (machine->frames >= 0x190) {
            requestState(*this, 0);
            return;
        }
        walkToward(0.1f, 0);
        if (mEC != 0)
            applyRow(*this, gameTables().stageOutRows[mEE]);
        return;
    case 0x5D:   // StageOutFalling
        m34[0] = albw_vfp_mla(m34[0], -m34[0], 0.1f);
        m34[2] = albw_vfp_mla(m34[2], -m34[2], 0.1f);
        if (!p604Busy(m50))
            model->mC8 = 1;
        host.call1DC928(player, 0);
        if (machine->frames >= 0x190)
            requestState(*this, 0);
        return;
    case 0x5E:   // StageOutTornade
        if (machine->frames >= 0x190)
            requestState(*this, 0);
        return;
    case 0x5F: notPorted(0x003A8234);   // ZeldaScroll
    case 0x60: return;                  // its case is the handler's return (0x003A7E80)
    case 0x61: notPorted(0x003A8538);
    case 0x62: notPorted(0x003A8880);
    case 0x63: notPorted(0x003A8FF0);
    case 0x64: notPorted(0x003A91E8);
    case 0x65: notPorted(0x003A9418);
    case 0x66: notPorted(0x003A97F4);
    default:
        return;
    }
}

}  // namespace player
}  // namespace albw
