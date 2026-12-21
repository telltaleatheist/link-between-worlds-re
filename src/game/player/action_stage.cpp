// Kind 14 of Link's state actions (action_stage.h; docs/link.md, "Entering and leaving areas").
#include "game/player/action_stage.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/common/float_leaves.h"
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
constexpr float kTwoPi = 6.2831854820251465f;   // 0x40C90FDB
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

// The kind of actor the stairs look for among the game's actors (the word at 0x006935FC).
constexpr uint32_t kStairKind = 0x167;

// One degree in the game's angle units: [0x00711D18], which its static initializer (0x005F77F0) sets from the float
// 11930465.0 (0x4B360B61).
uint32_t oneDegree() { return uint32_t(float_bits_to_s64(0x4B360B61u)); }

float fromBits(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

// The squared distance from `a` to the place `b`, x then y then z.
float distanceSquared(const float* a, const float* b) {
    const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return albw_vfp_mla(albw_vfp_mla(dx * dx, dy, dy), dz, dz);
}

// The game's actors of the stairs' kind and of the type at 0x0072665C whose +0x2E is `which`, the nearest to `from`
// (the first found at any distance, then any strictly nearer; a NaN distance is never nearer).
FoundActor* nearestStairs(StateMachineHost& host, const float* from, int32_t which) {
    ActorListEnds* ends = host.actorListEnds();
    FoundActor* best = nullptr;
    float bestDistance = fromBits(0x461C3F9Au);   // 9999.9 as the original loads it; the first found replaces it
    const void* at = host.call5841A8(kStairKind, ends->first);
    const void* end = ends->end;
    while (at != end) {
        FoundActor* actor = *static_cast<FoundActor* const*>(at);
        if (actor && !host.isActorType72665C(actor))
            actor = nullptr;
        if (actor && actor->m2E == which) {
            const float d = distanceSquared(from, actor->m3D0);
            if (!best || albw_fcmp_gt(bestDistance, d)) {
                best = actor;
                bestDistance = d;
            }
        }
        at = host.call5841A8(kStairKind, static_cast<FoundActor* const*>(at) + 1);   // the next slot (4 bytes on)
    }
    return best;
}

// 0x003A5CFC: the stair actor `which` nearest Link.
FoundActor* stairsNearLink(StageAction& a, int32_t which) { return nearestStairs(a.machine->host, a.position, which); }

// The sine of `way` from the table, as the stairs' cases inline it (the first of the pair).
float tableSine(StateMachineHost& host, uint32_t way) {
    float a, b;
    angle_table_pair(host.sinCos(), &a, &b, way);
    return a;
}

// The Player's +0x618's +0x30 raised to 1.
void raise618(Player* player) {
    Player618* p = player->m618;
    if (p->m30 <= 1)
        p->m30 = 1;
}

// Each entry of [0x0070BB18] (+0x90 of them at +0x98) given `place` at its +0x20 and +0x24 (0x003879AC) where set.
void tellPlace(StateMachineHost& host, const float* place) {
    Object70BB18* g = host.object70BB18();
    // (the inlined bounds check of the entries cannot fail: the loop runs while the count is above i, signed)
    for (int32_t i = 0; g->m90 > i; ++i) {
        Object70BB18Entry* e = g->m98[i];
        if (e->m20)
            host.call3879AC(e->m20, place);
        if (e->m24)
            host.call3879AC(e->m24, place);
    }
}

// 0x00121E74, running on into 0x00121E7C: the stairs' view. The stair actor nearest the place at [0x0070FB60]+0x1C
// (its +0x2E 2 when exactly one of `a` and `b` is set, else 3); the middle of its box at that place's height, moved
// half the box's depth along the actor's way turned half round; the row 0x23 (`a`) or 0x24 of the table at 0x00708AA0,
// its +0x08 turned by that way and, when the way is exactly 0, its +0x1C moved by the object's +0x1BC less the box's
// middle x; all handed to 0x00120FBC, the row's +0x28 too unless `b`. The answer is the row's +0x2A.
uint16_t stairView(StateMachineHost& host, Object708998* view, StageHandle* out, uint32_t a, uint32_t b) {
    Object708998Part18* object = view->m18;
    const float* from = host.object70FB60()->m1C;
    const float y = from[1];
    const int16_t which = (b != 0) == (a != 0) ? 3 : 2;
    FoundActor* best = nearestStairs(host, from, which);
    // FIX (A): with no stair actor the original reads its +0x40C through null (docs/fixes.md).
    if (!best)
        originalFaults(0x00121FE8, "no stair actor: the original reads its +0x40C through a null pointer");
    const float* box = best->m40C->m18->m34;
    float at[3] = {(box[0] + box[3]) * 0.5f, (box[1] + box[4]) * 0.5f, (box[2] + box[5]) * 0.5f};
    const float middleX = at[0];
    const float depth = box[5] - at[2];
    const uint32_t way = best->m3E8 + kHalfTurn;
    float sa, sb;
    angle_table_pair(host.sinCos(), &sa, &sb, way);
    const float push[3] = {sa * depth, 0.0f, sb * depth};
    vec3_add(at, at, push);
    CameraRow row = *host.cameraRow(a != 0 ? 0x23 : 0x24);
    at[1] = y;
    if (way == 0)
        row.m1C = row.m1C + (object->m1BC - middleX);
    row.m08 += way;
    const float v[3] = {-1.0f, 0.0f, -1.0f};
    host.call120FBC(object, out, at, &row, b == 0 ? row.m28 : 0, 0, v);
    return row.m2A;
}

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

// 0x003A7928
bool StageAction::stairWalk(const float* at, uint32_t stop, float ySpeed) {
    StateMachineHost& host = machine->host;
    const float dx = position[0] - at[0];
    const float dz = position[2] - at[2];
    const float gap = std::sqrt(albw_vfp_mla(dx * dx, dz, dz));
    float speed = 0.02f;
    bool there = false;
    uint32_t way = *angle;
    if (albw_f32_bits_s(gap) <= 0x3CA3D70A && stop != 0) {   // 0.02 as a float's bits
        speed = 0.0f;
        there = true;
    } else {
        way = host.call4D80EC(position, at, *angle);
    }
    float a, b;
    angle_table_pair(host.sinCos(), &a, &b, way);
    m34[1] = ySpeed;
    m38[0] = speed * a;
    m38[2] = speed * b;
    host.call2D5350(this, 0, 7, speed * 5.0f);
    return there;
}

void StageAction::scrollTarget() {
    StateMachineHost& host = machine->host;
    m70[0] = position[0];
    m70[1] = position[1];
    m70[2] = position[2];
    float a, b;
    angle_table_pair(host.sinCos(), &a, &b, machine->m88);
    m70[0] = albw_vfp_mla(m70[0], a, machine->m8C);
    m70[2] = albw_vfp_mla(m70[2], b, machine->m8C);
}

void StageAction::scrollPush() {
    float d[3];
    vec3_sub(d, m70, position);
    const float* p = player->m5F4->m3B4C;
    const float dot = albw_vfp_mla(albw_vfp_mla(p[0] * d[0], p[1], d[1]), p[2], d[2]);
    m8D = albw_fcmp_lo(dot, 0.0f) ? 1 : 0;
    *m40 = uint8_t(m8D);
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
        tellPlace(host, position);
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
    case 0x5F: {   // ZeldaScroll
        scrollTarget();
        m58 = machine->m88 + kHalfTurn;
        if (player->m5B0 != 0x3F800000u)
            scrollPush();
        if (change.fromKind == 8) {
            m89 = 1;
            const int32_t frames = uint16_t(change.from) == 0x42 ? 0x1E : 6;
            host.playAnim(&model->m3C, 0x63, 1, true, frames);
            host.playAnim(&model->m5C, 0x63, 1, true, frames);
            m34[0] = 0.0f;
            m34[2] = 0.0f;
        }
        if (uint16_t(change.from) == 2) {
            m8C = 1;
            host.playAnim(&model->m3C, 0x11, 1, true, 6);
            host.playAnim(&model->m5C, 0x11, 1, true, 6);
        }
        machineByte(machine, 0xBE) = 0;
        if (player->m620 != 0) {
            FoundActor* actor = host.actorById(player->m620);
            if (actor && !host.isRateActor(actor))
                actor = nullptr;
            if (actor && host.actor6C(actor) == 0) {
                const float none[3] = {0.0f, 0.0f, 0.0f};
                host.call1DC3C4(player, none, 1);
            }
        }
        host.call2DEFCC(host.object711F50());
        break;
    }
    case 0x60:   // LayerScroll
        m88 = change.params.bytes[0];
        if (uint16_t(change.from) == 5)
            host.call28C8EC(model, 1);
        machineByte(machine, 0xBE) = 0;
        m8A = 0;
        break;
    case 0x61: notPorted(0x003A68D8);
    case 0x62: notPorted(0x003A6D74);
    case 0x63:     // StairUpOut
    case 0x64: {   // StairDownOut
        machineByte(machine, 0xBE) = 0;
        mE1 = 1;
        mBC = change.params.get32(0x08);
        FoundActor* stairs = host.actorById(mBC);
        if (stairs && !host.isActorType725B44(stairs))
            stairs = nullptr;
        if (!stairs)
            break;
        float out = 2.0f;
        if (change.to == 0x63) {
            const Room& room = Object00709DF8::sInstance->room;
            if (room.kind == 0xE && room.number == 0)
                out = 5.0f;
        }
        mCC[0] = stairs->m3D0[0];
        mCC[1] = stairs->m3D0[1];
        mCC[2] = stairs->m3D0[2];
        m70[0] = mCC[0];
        m70[1] = mCC[1];
        m70[2] = mCC[2];
        float v[3];
        host.call4D80A4(v, stairs->m3E8 + kHalfTurn, out);
        v[1] = 0.0f;
        mC0[0] = mCC[0];
        mC0[1] = mCC[1];
        mC0[2] = mCC[2];
        vec3_add(mC0, mC0, v);
        mD8 = stairs->m3E8;
        m58 = stairs->m3E8;
        mDC = stairs->m3E8;
        mE0 = 0;
        mB9 = 0;
        stairView(host, host.object708998(), &mF0, change.to == 0x63 ? 1 : 0, 0);
        mF0.m0 = 0;
        break;
    }
    case 0x65:     // StairUpIn
    case 0x66: {   // StairDownIn
        const bool up = change.to == 0x65;
        FoundActor* stairs = stairsNearLink(*this, up ? 3 : 2);
        mE2 = stairs ? 1 : 0;
        if (!stairs)
            break;
        mCC[0] = stairs->m3D0[0];
        mCC[1] = stairs->m3D0[1];
        mCC[2] = stairs->m3D0[2];
        m70[0] = mCC[0];
        m70[1] = mCC[1];
        m70[2] = mCC[2];
        float v[3];
        host.call4D80A4(v, stairs->m3E8 + kHalfTurn, 1.0f);
        v[1] = 0.0f;
        vec3_add(mC0, stairs->m3D0, v);
        host.call4D80A4(v, stairs->m3E8 + 0xC0000000u, up ? -2.0f : 1.0f);
        v[1] = 0.0f;
        vec3_add(mCC, mC0, v);
        mD8 = uint32_t(float_bits_to_s64(up ? 0x4DF47644u : 0x4E747644u));   // 512673920.0 and 1025347840.0
        // the climb: 3 over the turn's length (2 pi times 2, times 2 or 1) times 8 or 5, along +0xD0
        if (up) {
            m58 = mD8 + stairs->m3E8 + 0xC0000000u;
            mC0[1] = 3.0f / ((kTwoPi * 2.0f) * 2.0f) * 8.0f;
            mCC[1] = mCC[1] - mC0[1];
        } else {
            m58 = stairs->m3E8 - mD8 + 0x40000000u;
            mC0[1] = 3.0f / ((kTwoPi * 1.0f) * 2.0f) * 5.0f;
            mCC[1] = mCC[1] + mC0[1];
        }
        break;
    }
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
    case 0x5F: {   // ZeldaScroll
        m50->m52C = 1;
        bool there = false;
        if (machine->frames == 1) {
            scrollTarget();
            m58 = machine->m88;
            if (player->m5B0 != 0x3F800000u)
                scrollPush();
        }
        if (machine->frames >= 0x190) {
            there = true;
        } else if (player->m5B0 == 0x3F800000u) {
            there = walkToward(0.11f, 1);
        } else {
            *m40 = uint8_t(m8D);
            m38[0] = m8D != 0 ? -0.07f : 0.07f;
            there = machine->frames >= 0x3C;
        }
        chase_integer(*angle, int32_t(m58), 0.125f);
        if (!there)
            return;
        if (host.call52E8A0(player) != 0) {
            void* busy = host.object70B728()->m44;
            if (busy && busy == machine->parts[2]) {
                requestState(*this, 0x98);
                return;
            }
        }
        if (!partLetsGo())
            return;
        if (m89 != 0) {
            host.call28D7A4(&model->m3C, 1.0f);
            host.call28D7A4(&model->m5C, 1.0f);
            requestState(*this, 0x3F);
        } else if (m8C != 0) {
            requestState(*this, 7);
        } else {
            requestState(*this, stickPushed(host) ? 1 : 0);
        }
        if (player->m5B0 == 0x3F800000u)
            host.call341A34(m50, position, 1, 1);
        host.call4EA118(host.object711F50());
        return;
    }
    case 0x60: return;   // LayerScroll: its case is the handler's return (0x003A7E80)
    case 0x61: notPorted(0x003A8538);
    case 0x62: notPorted(0x003A8880);
    case 0x63:     // StairUpOut
    case 0x64: {   // StairDownOut
        const bool up = state == 0x63;
        const float ySpeed = up ? 0.02f : -0.01f;
        host.call1DC928(player, 0);
        host.object70BB18()->mFA9 = 1;
        raise618(player);
        uint32_t steps = 10;
        if (up) {
            const Room& room = Object00709DF8::sInstance->room;
            if (room.kind == 0xE && room.number == 0)
                steps = 15;
        }
        const uint32_t f = machine->frames;
        if (f <= steps) {
            chase_integer(*angle, int32_t(m58), 0.1f);
            float t = up ? float(f) / float(int32_t(steps)) : float(f) * 0.1f;
            if (albw_f32_bits_s(t) > 0x3F800000)
                t = 1.0f;
            float a[3], b[3], at[3];
            vec3_scale(a, m70, t);
            vec3_scale(b, mC0, 1.0f - t);
            vec3_add(at, a, b);
            stairWalk(at, f >= steps ? 1 : 0, ySpeed);
            if (machine->frames == steps)
                mD8 = mDC;
        } else {
            mD8 = up ? mD8 - oneDegree() : oneDegree() + mD8;
            chase_integer(*angle, int32_t(mD8), 0.2f);
            float v[3];
            host.call4D80A4(v, mD8, 10.0f);
            v[1] = 0.0f;
            vec3_add(m70, mCC, v);
            stairWalk(m70, 1, ySpeed);
        }
        if (machine->frames < 0x50 || mB9 != 0 || !machine->parts[4] || host.call2FD11C(machine->parts[4], 1) == 0)
            return;
        mE0 = 1;
        mB9 = 1;
        return;
    }
    case 0x65:     // StairUpIn
    case 0x66: {   // StairDownIn
        const bool up = state == 0x65;
        const Object70C8E0* g = host.object70C8E0();
        const float spot[3] = {g->m10[0], g->m10[1], g->m10[2]};
        if (mE2 == 0 || machine->frames > 0x8C) {
            position[0] = spot[0];
            position[1] = spot[1];
            position[2] = spot[2];
            *angle = g->m28;
            requestState(*this, 0);
            return;
        }
        m34[0] = 0.0f;   // sead's Vector3f::zero (0x007A9260)
        m34[1] = 0.0f;
        m34[2] = 0.0f;
        host.call1DC928(player, 0);
        tellPlace(host, spot);
        if (machine->frames == 1) {
            float sine = tableSine(host, g->m28);
            if (!albw_fcmp_gt(sine, 0.0f))
                sine = -sine;
            if (albw_f32_bits_s(sine) < 0x3F000000)   // under 0.5 in size, as the float's bits compare
                mF0.m6 = stairView(host, host.object708998(), &mF0, up ? 1 : 0, 1);
        }
        if (machine->frames != 0)
            raise618(player);
        if (machine->frames == 0x21) {
            host.call2E1B70(&mF0);
            mF0.m0 = 0;
        }
        host.call2D5350(this, 0, 7, fromBits(0x3DCCCCCCu));   // 0.1 a bit under
        if (machine->frames <= 0x3C) {
            const int32_t step = int32_t(mD8) / 60;
            float v[3];
            if (up) {
                m58 -= uint32_t(step);
                *angle = m58 + 0xC0000000u;
                host.call4D80A4(v, m58, 2.0f);
            } else {
                m58 += uint32_t(step);
                *angle = m58 + 0x40000000u;
                host.call4D80A4(v, m58, 1.0f);
            }
            m70[0] = v[0];
            m70[1] = 0.0f;
            m70[2] = v[2];
            const float sixtieth = fromBits(0x3C888889u);
            mCC[1] = up ? albw_vfp_mla(mCC[1], mC0[1], sixtieth) : albw_vfp_mls(mCC[1], mC0[1], sixtieth);
            vec3_add(m70, m70, mCC);
            position[0] = m70[0];
            position[1] = m70[1];
            position[2] = m70[2];
            return;
        }
        constexpr int32_t kNear = 0x3B6BEDFA;   // a squared distance of about 0.0036, compared as the float's bits
        if (albw_f32_bits_s(distanceSquared(position, spot)) > kNear) {
            float d[3];
            vec3_sub(d, spot, position);
            float across[3] = {d[0], 0.0f, d[2]};
            const float sq = albw_vfp_mla(albw_vfp_mla(across[0] * across[0], 0.0f, 0.0f), across[2], across[2]);
            if (albw_f32_bits_s(sq) > kNear && albw_fcmp_gt(vec3_normalize(across), 0.0f)) {
                float step[3];
                vec3_scale(step, across, 0.06f);
                vec3_add(position, position, step);
                return;
            }
        }
        position[0] = spot[0];
        position[1] = spot[1];
        position[2] = spot[2];
        *angle = g->m28;
        host.call2E1B70(&mF0);
        host.call1DC928(player, 1);
        requestState(*this, 0);
        mB9 = 1;
        return;
    }
    default:
        return;
    }
}

}  // namespace player
}  // namespace albw
