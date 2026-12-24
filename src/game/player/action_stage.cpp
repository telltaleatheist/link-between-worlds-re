// Kind 14 of Link's state actions (action_stage.h; docs/link.md, "Entering and leaving areas").
#include "game/player/action_stage.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_mathf.h"
#include "game/common/float_leaves.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/crt/float_to_s64.h"
#include "game/crt/runtime_leaves.h"
#include "game/engine/camera_math.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/model_instance2.h"
#include "game/sdk/h3d_model.h"
#include "game/sead/controller_mgr.h"
#include "game/sead/task.h"
#include "platform/ctr/le_bytes.h"
#include "game/player/flat_link.h"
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
void tellEntries(StateMachineHost& host, FaderSet* object, uint32_t flag) {
    if (!object)   // FIX (A): docs/fixes.md
        originalFaults(0x0014A218, "no fader set: its tasks read through null");
    for (uint32_t i = 0; i < 15; ++i)
        if (auto* const fader = static_cast<sead::Task*>(object->tasks[i]); fader->m1E9 != 0)
            host.entryCall10(fader, flag);
}

// 0x003057B4: StageIn's actor at frame 16 (one of the type at 0x00726954).
void actorAt16(StateMachineHost& host, Actor00726954* actor) {
    host.call1E4090(actor, 1);
    host.call3249B4(actor);
    host.call4A8304(host.object709D28(), actor->m484);
}

// 0x0030598C: StageIn's actor at frame 45: its +0x4A8 set to 2, the door's closing played (the small Hyrule door's
// for the actor kind at 0x00693350, a house's for any other), its +0x4AA set.
void actorAt45(StateMachineHost& host, Actor00726954* actor) {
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
Actor00726954* doorOfRoom(StateMachineHost& host) {
    if (Object00709DF8::sInstance->room.m08 < 0)
        return nullptr;
    return asSwingDoor(host, host.actorByNumber(host.object70C8E0()->m2E[2], 0));
}

// The stick at rest: its squared length (the object at [0x0070B728]'s +0xC8) at most 0.01, compared as words.
bool stickPushed(StateMachineHost& host) {
    const float* s = host.object70B728()->mC8->leftStick;
    const float sq = albw_vfp_mla(s[0] * s[0], s[1], s[1]);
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

bool p604Busy(const PlayerPart604* g) { return (g->ground.flags & 1) != 0 || (g->ground.flags & 8) != 0 || g->m168 != 0; }

// The kind of actor the stairs and the fissure look for among the game's actors (the word at 0x006935FC).
constexpr uint32_t kFoundKind = 0x167;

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
Actor0072665C* nearestStairs(StateMachineHost& host, const float* from, int32_t which) {
    const Object00706E20* actors = host.actors();
    Actor0072665C* best = nullptr;
    float bestDistance = fromBits(0x461C3F9Au);   // 9999.9 as the original loads it; the first found replaces it
    Actor** at = host.call5841A8(kFoundKind, actors->begin);
    Actor** const end = actors->end;
    while (at != end) {
        Actor0072665C* actor = asStairs(host, *at);
        if (actor && int16_t(actor->record.arg1) == which) {
            const float d = distanceSquared(from, actor->m3D0);
            if (!best || albw_fcmp_gt(bestDistance, d)) {
                best = actor;
                bestDistance = d;
            }
        }
        at = host.call5841A8(kFoundKind, at + 1);
    }
    return best;
}

// 0x003A5CFC: the stair actor `which` nearest Link.
Actor0072665C* stairsNearLink(StageAction& a, int32_t which) { return nearestStairs(a.machine->host, a.position, which); }

// The sine of `way` from the table, as the stairs' cases inline it (the first of the pair).
float tableSine(StateMachineHost& host, uint32_t way) {
    float a, b;
    angle_table_pair(host.sinCos(), &a, &b, way);
    return a;
}

// The Player's +0x618's +0x30 raised to 1.
void raise618(Player* player) {
    PlayerPart618* p = player->m618;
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
uint16_t stairView(StateMachineHost& host, PlayCamera* view, ViewHandle* out, uint32_t a, uint32_t b) {
    CameraView* object = view->view;
    const float* from = host.object70FB60()->m1C;
    const float y = from[1];
    const int16_t which = (b != 0) == (a != 0) ? 3 : 2;
    const Actor0072665C* best = nearestStairs(host, from, which);
    // FIX (A): with no stair actor the original reads its +0x40C through null (docs/fixes.md).
    if (!best)
        originalFaults(0x00121FE8, "no stair actor: the original reads its +0x40C through a null pointer");
    const float* const low = best->collider->shape->boxMin;
    const float* const high = best->collider->shape->boxMax;
    float at[3] = {(low[0] + high[0]) * 0.5f, (low[1] + high[1]) * 0.5f, (low[2] + high[2]) * 0.5f};
    const float middleX = at[0];
    const float depth = high[2] - at[2];
    const uint32_t way = best->m3E8 + kHalfTurn;
    float sa, sb;
    angle_table_pair(host.sinCos(), &sa, &sb, way);
    const float push[3] = {sa * depth, 0.0f, sb * depth};
    vec3_add(at, at, push);
    PlacedLook row = host.cameraRow(a != 0 ? 0x23 : 0x24);
    at[1] = y;
    if (way == 0)
        row.offset[0] = row.offset[0] + (object->poseTarget[0] - middleX);
    row.yaw += way;
    const float v[3] = {-1.0f, 0.0f, -1.0f};
    host.call120FBC(object, out, at, &row, b == 0 ? row.m28 : 0, 0, v);
    return row.m2A;
}

// The actor of the search kind and the type at 0x0072665C nearest `from`, when nearer than 9999.9 (the distance's
// square root; a NaN distance is never nearer).
Actor0072665C* nearestFissure(StateMachineHost& host, const float* from) {
    const Object00706E20* actors = host.actors();
    Actor0072665C* best = nullptr;
    float bestDistance = fromBits(0x461C3F9Au);   // 9999.9
    Actor** at = host.call5841A8(kFoundKind, actors->begin);
    while (at != actors->end) {
        Actor0072665C* actor = asStairs(host, *at);
        if (actor) {
            const float dx = actor->m3D0[0] - from[0], dy = actor->m3D0[1] - from[1], dz = actor->m3D0[2] - from[2];
            const float d = std::sqrt(albw_vfp_mla(albw_vfp_mla(dx * dx, dy, dy), dz, dz));
            if (albw_fcmp_gt(bestDistance, d)) {
                bestDistance = d;
                best = actor;
            }
        }
        at = host.call5841A8(kFoundKind, at + 1);
    }
    return best;
}

// The vector at 0x007965E4, which the static initializer 0x005F77F0 sets to (0, 0, -5).
constexpr float kSlitOffset[3] = {0.0f, 0.0f, -5.0f};

// The +0x5F4's axes as the slit image's matrix takes them: its z (+0x3B64) for x and its x (+0x3B4C) negated for z,
// both turned round when `flip`.
void slitAxes(const PlayerContacts* p, bool flip, float x[3], float z[3]) {
    for (int i = 0; i < 3; ++i) {
        x[i] = p->m3B64[i];
        z[i] = -p->m3B4C[i];
    }
    if (flip) {
        for (int i = 0; i < 3; ++i) {
            x[i] = -x[i];
            z[i] = -z[i];
        }
    }
}

// The offset 0x007965E4 along the axes x, y and z.
void slitOffset(float v[3], const float x[3], const float y[3], const float z[3]) {
    vec3_scale(v, x, kSlitOffset[0]);
    vec3_scale_add(v, y, kSlitOffset[1], v);
    vec3_scale_add(v, z, kSlitOffset[2], v);
}

// The matrix with the axes x, y and z as its columns and `at` its place.
void axesMatrix(float out[12], const float x[3], const float y[3], const float z[3], const float at[3]) {
    for (int r = 0; r < 3; ++r) {
        out[4 * r + 0] = x[r];
        out[4 * r + 1] = y[r];
        out[4 * r + 2] = z[r];
        out[4 * r + 3] = at[r];
    }
}

// 0x00432E58: each of the three points of each entry taken through `mtx` (0x00115CA8). (The inlined bounds check of the
// entries cannot fail: the loop runs while the count, read again each time, is above the index.)
void turnPoints(PointTriples* t, const float* mtx) {
    for (int32_t i = 0; i < t->count; ++i)
        for (int32_t j = 0; j < 3; ++j) {
            float* point = &t->list[i][3 * j];
            mtx34_transform_point_copy(point, mtx, point);
        }
}

// 0x001E97D8: the points 0x002C1658 answers for `painting` turned half round about the +0x5F4's +0x54 through its +0x30.
void turnHalfRound(StateMachineHost& host, const PlayerContacts* p, display::ModelInstance2* painting) {
    float m[12] = {1.0f, 0.0f, 0.0f, -p->m30[0], 0.0f, 1.0f, 0.0f, -p->m30[1], 0.0f, 0.0f, 1.0f, -p->m30[2]};
    float q[4], r[12];
    quat_from_axis_angle(host.sinCos(), q, p->m54, kHalfTurn);
    quat_to_mtx34(r, q);
    mtx34_multiply(m, r, m);
    m[3] = m[3] + p->m30[0];
    m[7] = m[7] + p->m30[1];
    m[11] = m[11] + p->m30[2];
    PointTriples* t = host.call2C1658(painting);
    if (t->count != 0)
        turnPoints(t, m);
}

// 0x0016CEA0: number `n` handed to 0x001696F8 as a list of one, when the object has a +0x0C whose +0x04 is above it.
// The entry's loop byte (+0x14) is -1: the animation loops as it says (docs/link.md, "The blend's leftover").
void blendTo(StateMachineHost& host, display::PostEffectFilter* o, int32_t n) {
    display::ModelAnimator* c = o->animator;
    if (!c || c->tableSize <= n)
        return;
    display::AnimatorRequest list;
    list.count = 1;
    list.plays[0].number = n;
    list.frames = 10;
    host.call1696F8(c, list);
}

// 0x0013346C: the animation sampled at `frame` (0x00568068): a looping one (bit 0 of +0x04) at the frame taken into
// 0..length (a frame below 0 raised by whole lengths first), any other at the frame held to 0..length.
void sampleAnim(StateMachineHost& host, display::BchBonePose* out, const display::BchAnimation& d, float frame) {
    const uint8_t* const record = display::bchBytes(*d.h3d, d.record, 0xC, 0x00133484);
    const float length = albw_f32_from_bits(albw_ctr::le32(record + 8));
    if ((record[4] & 1) != 0) {
        if (albw_fcmp_lo(frame, 0.0f)) {
            const float whole = game_floorf(-frame / length) + 1.0f;
            frame = albw_vfp_mla(frame, whole, length);
        }
        frame = albw_crt::fmodf(frame, length);
    } else if (albw_fcmp_lo(length, frame)) {
        frame = length;
    } else if (albw_fcmp_lo(frame, 0.0f)) {
        frame = 0.0f;
    }
    host.call568068(d, out, 0, frame);
}

// 0x004EAA8C on [0x00711F50] (it reads nothing of it): 0x004102BC with 4 and `on` with bit 0 turned over.
void soundSide(StateMachineHost& host, int32_t on) { host.call4102BC(4, on ^ 1); }

}  // namespace

// 0x003A9BC8
StageAction::StageAction(Player* player_, StateMachine* machine_)
    : StateAction(player_, machine_), m90(player_->m61C) {
    mF0.id = 0;   // 0x002E1BB4 (the handle, 0)
    mF0.frames = 0;
}

// 0x003A9CAC
StageAction::~StageAction() {
    StateMachineHost& host = machine->host;
    void* part = machine->parts[4];
    if (part && host.part70Byte7C(part) != 2)
        host.call2FD11C(part, 1);
    if (machineByte(machine, 0xC8) == 0) {
        if (machine->current == 0x61) {
            // The slit image put to sleep unless it is (0x00663BDC's change, inlined).
            if (m90->state.current != SlitImage::Sleep)
                m90->state.changeState(SlitImage::Sleep);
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

void StageAction::slitMatrix(float out[12]) {
    const PlayerContacts* p = player->m5F4;
    float x[3], z[3], at[3];
    slitAxes(p, player->m5AC.m00[0] != 0, x, z);
    slitOffset(at, x, p->m3B58, z);
    vec3_add(at, at, p->m3B40);
    axesMatrix(out, x, p->m3B58, z, at);
}

void StageAction::scrollPush() {
    float d[3];
    vec3_sub(d, m70, position);
    const float* p = player->m5F4->m3B4C;
    const float dot = albw_vfp_mla(albw_vfp_mla(p[0] * d[0], p[1], d[1]), p[2], d[2]);
    m8D = albw_fcmp_lo(dot, 0.0f) ? 1 : 0;
    m40->m00[0] = uint8_t(m8D);
}

// 0x003A7730
void StageAction::slot18() {
    StateMachineHost& host = machine->host;
    if (mB8 != 0 && mB9 == 0 && m98 != nullptr && host.call5416A0(m98) != 0) {
        mB9 = 1;
        PlayerContacts* p = player->m5F4;
        for (float& f : p->m3B4C)
            f = -f;
        for (float& f : p->m3B64)
            f = -f;
    }
    if (mE0 != 0) {
        Actor0072665C* actor = asStairs(host, host.actorById(mBC));
        if (actor && host.call5416A0(actor) != 0)
            mE0 = 0;
    }
    if (mE1 != 0 && machine->parts[4] && host.call2FDB08(machine->parts[4], 0) != 0)
        mE1 = 0;
}

// 0x003A5EA4
void StageAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    host.call4CDB2C(host.object70B728(), static_cast<Object0070B728Part44*>(machine->parts[5]));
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
            host.playAnim(&model->upper, anim, 1, true, 6);
            host.playAnim(&model->lower, anim, 1, true, 6);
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
        host.call28D7A4(&model->upper, 1.0f);
        host.call28D7A4(&model->lower, 1.0f);
        break;
    case 0x5B: {   // StageInTornadeJump
        host.call28C76C(model);
        const Object0070C8E0* g = host.object70C8E0();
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
            host.playAnim(&model->upper, 0x63, 1, true, frames);
            host.playAnim(&model->lower, 0x63, 1, true, frames);
        }
        machineByte(machine, 0xBE) = 0;
        const float none[3] = {0.0f, 0.0f, 0.0f};
        host.call1DC3C4(player, none, 1);
        mE4 = 1;
        mEC = 0;
        Actor0072665C* actor = asStairs(host, host.actorById(change.params.get32(0x08)));
        Room q;
        host.call52138C(actor, &q);
        if (q.kind == 4 && q.number == 0x11 && q.m08 == 0) {
            mEC = 1;
            mEE = 0;
        } else if (q.kind == 0x17 && q.number == 1 && q.m08 == 0) {
            mEC = 1;
            mEE = 1;
        }
        if (mEC != 0)
            raise(*this, gameTables().stageOutRows[mEE].scale);
        break;
    }
    case 0x5D:   // StageOutFalling
        if (uint16_t(change.from) == 2) {
            host.playAnim(&model->upper, 0x11, 0, true, 6);
            host.playAnim(&model->lower, 0x11, 0, true, 6);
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
        if (player->m5AC.flat())
            scrollPush();
        if (change.fromKind == 8) {
            m89 = 1;
            const int32_t frames = uint16_t(change.from) == 0x42 ? 0x1E : 6;
            host.playAnim(&model->upper, 0x63, 1, true, frames);
            host.playAnim(&model->lower, 0x63, 1, true, frames);
            m34[0] = 0.0f;
            m34[2] = 0.0f;
        }
        if (uint16_t(change.from) == 2) {
            m8C = 1;
            host.playAnim(&model->upper, 0x11, 1, true, 6);
            host.playAnim(&model->lower, 0x11, 1, true, 6);
        }
        machineByte(machine, 0xBE) = 0;
        if (player->m620 != 0) {
            Actor* actor = host.actorById(player->m620);
            if (actor && host.isRateActor(actor) && host.actor6C(static_cast<Actor007260D0*>(actor)) == 0) {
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
    case 0x61: {   // UraOmoteIn
        mBB = 0;
        Actor0072665C* fissure = nearestFissure(host, position);
        // FIX (A): with none the original reads its place through null (docs/fixes.md).
        if (!fissure)
            originalFaults(0x003A6A10, "no fissure actor: the original reads its place through a null pointer");
        const float place[3] = {fissure->m3D0[0], fissure->m3D0[1], fissure->m3D0[2]};
        float at[3] = {place[0], place[1], place[2]};
        m50->m52A = 1;
        PlayerContacts* p = player->m5F4;
        turnHalfRound(host, p, player->m604->m28->painting);
        float v[3];
        vec3_scale(v, p->m3B4C, m40->m00[0] != 0 ? 5.0f : -5.0f);
        vec3_add(at, at, v);
        vec3_scale(v, p->m3B64, 0.125f);
        vec3_sub(at, at, v);
        at[1] = at[1] + 0.05f;
        host.call1DE378(player, at, 0);
        p->m3B40[0] = at[0];
        p->m3B40[1] = at[1];
        p->m3B40[2] = at[2];
        // the fissure's place moved onto its line along the +0x3B64
        float d[3], along[3];
        vec3_sub(d, p->m3B40, place);
        const float dot = albw_vfp_mla(albw_vfp_mla(p->m3B64[0] * d[0], p->m3B64[1], d[1]), p->m3B64[2], d[2]);
        vec3_scale(along, p->m3B64, dot);
        float x[3], z[3], t[3];
        slitAxes(p, player->m5AC.m00[0] == 0, x, z);
        slitOffset(t, x, p->m3B58, z);
        vec3_add(t, t, place);
        vec3_add(t, t, along);
        float mtx[12];
        axesMatrix(mtx, x, p->m3B58, z, t);
        host.call2D3110(player->m604->m28, 1);
        m90->start(0, 0x28, mtx);
        m90->m38 = 1;
        host.call27033C(host.object70BB80(), sead::SafeString("Environment/PESlitFilter.bch"), nullptr, 1);
        blendTo(host, host.object70BB80()->m1C, m40->m00[0] != 0 ? 1 : 0);
        break;
    }
    case 0x62: {   // UraOmoteOut
        // (never null: its only request, 0x00291264, is made with the machine's +0xD4 set)
        m98 = change.params.actor;
        mB8 = 0;
        mB9 = 0;
        m94 = player->m5AC.m14;
        m9C = nullptr;
        if (host.call584B94(host.object70B728(), 0x161) == 0 && (m98->record.arg1 & 0xFF) == 5 && m98->record.arg3 == 10) {
            display::RenderMgr::LoadArg arg;
            arg.arg.path = sead::SafeString("");
            arg.arg.archiveName = sead::SafeString("World");
            arg.arg.b34 = 7;
            arg.arg.b35 = 0xFF;
            arg.arg.b36 = 0;
            arg.arg.b37 = 0;
            arg.arg.b38 = 1;
            arg.name = sead::SafeString("Environment/SlitChangeFirst.bch");
            arg.m4C = 0;
            display::BchResource* anims = host.call504D48(arg);
            // FIX (A): with no resource, or none of its animations, the original reads through null (docs/fixes.md).
            if (!anims)
                originalFaults(0x003A7048, "no SlitChangeFirst resource: the original reads its +0xD4 through null");
            m9C = anims->animations.ptrNum > 0 ? static_cast<display::BchAnimation*>(anims->animations.ptrs[0]) : nullptr;
            mB4 = 0;
            if (!m9C)
                originalFaults(0x003A706C, "no SlitChangeFirst animation: the original reads through null");
            mAC = albw_f32_from_bits(albw_ctr::le32(display::bchBytes(*m9C->h3d, m9C->record, 0xC, 0x003A7074) + 8));
            mA4 = 0.0f;
            mA0 = 0.0f;
            mA8 = 1.0f;
            mB0 = 0;
        }
        mBB = 1;
        float mtx[12];
        slitMatrix(mtx);
        m90->start(1, 0x32, mtx);
        m90->m38 = 1;
        *host.byte7128A8() = int8_t(m40->m00[0]);
        soundSide(host, int8_t(m40->m00[0]));
        machineByte(machine, 0xBE) = 0;
        break;
    }
    case 0x63:     // StairUpOut
    case 0x64: {   // StairDownOut
        machineByte(machine, 0xBE) = 0;
        mE1 = 1;
        mBC = change.params.get32(0x08);
        Actor* found = host.actorById(mBC);
        Actor006F64F4* stairs = found && host.isActorType725B44(found) ? static_cast<Actor006F64F4*>(found) : nullptr;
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
        mF0.id = 0;
        break;
    }
    case 0x65:     // StairUpIn
    case 0x66: {   // StairDownIn
        const bool up = change.to == 0x65;
        Actor0072665C* stairs = stairsNearLink(*this, up ? 3 : 2);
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
            if (Actor00726954* actor = doorOfRoom(host))
                actorAt16(host, actor);
        }
        FaderSet* o = host.object712450();
        if (host.call520A8C(o) != 0 && mE4 != 0)
            return;
        ++mE8;
        host.call1DC928(player, 0);
        tellEntries(host, host.object712450(), mE8 == 0 ? 1 : 0);
        if (mE8 <= 0xF)
            return;
        if (mE8 == 0x2D) {
            if (Actor00726954* actor = doorOfRoom(host))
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
        host.call28D700(&model->upper, 4.0f, 1.0f);
        host.call28D700(&model->lower, 4.0f, 1.0f);
        if (p604Busy(m50) && m8B == 0) {
            if (player->effects.m20)
                host.call4A1B9C(player->effects.m20, "Land");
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
            if (player->m5AC.flat())
                scrollPush();
        }
        if (machine->frames >= 0x190) {
            there = true;
        } else if (!player->m5AC.flat()) {
            there = walkToward(0.11f, 1);
        } else {
            m40->m00[0] = uint8_t(m8D);
            m38[0] = m8D != 0 ? -0.07f : 0.07f;
            there = machine->frames >= 0x3C;
        }
        chase_integer(*angle, int32_t(m58), 0.125f);
        if (!there)
            return;
        if (host.call52E8A0(player) != 0) {
            Object0070B728Part44* busy = host.object70B728()->m44;
            if (busy && busy == machine->parts[2]) {
                requestState(*this, 0x98);
                return;
            }
        }
        if (!partLetsGo())
            return;
        if (m89 != 0) {
            host.call28D7A4(&model->upper, 1.0f);
            host.call28D7A4(&model->lower, 1.0f);
            requestState(*this, 0x3F);
        } else if (m8C != 0) {
            requestState(*this, 7);
        } else {
            requestState(*this, stickPushed(host) ? 1 : 0);
        }
        if (!player->m5AC.flat())
            host.call341A34(m50, position, 1, 1);
        host.call4EA118(host.object711F50());
        return;
    }
    case 0x60: return;   // LayerScroll: its case is the handler's return (0x003A7E80)
    case 0x61: {   // UraOmoteIn
        m38[0] = m40->m00[0] != 0 ? -0.05f : 0.05f;
        m90->step(-0.05f);
        const uint32_t f = machine->frames;
        m50->m52A = int32_t(f) <= 0x5F ? 1 : 0;
        host.object7142C8()->m33E |= 4;
        switch (f) {
        case 0x1E:
            mBB = 1;
            break;
        case 0x46:
            m90->m38 = 0;
            host.object70B960()->m2C18[6] &= uint8_t(~1u);
            break;
        case 0x5B:
            host.call2D3110(player->m604->m28, 0);
            break;
        case 0x58:
            host.call4CDF40(host.object70B728(), 0x3C4, 0);
            break;
        case 0x5F: {   // the other world's way round: the +0x5F4 and the Player's +0x5AC record made again
            const uint8_t side = player->m5AC.m00[0];
            host.call1FE4C0(player->m5F4);
            host.call1E45E0(&player->m5AC);
            player->m5AC.m00[0] = side;
            player->m59C[3] = 0.0f;   // +0x5A8
            player->m5AC.m04 = 0.0f;
            player->m5AC.m08[0] = -1.0f;
            player->m5AC.m08[1] = 0.0f;
            player->m5AC.m08[2] = 0.0f;
            PlayerContacts* p = player->m5F4;
            for (float& v : p->m3B4C)
                v = -v;
            for (float& v : p->m3B64)
                v = -v;
            break;
        }
        case 0x4B: {   // the other world's music
            host.call270784(host.object70BB80(), 0x14);
            host.call271D94();
            if (int8_t(machineByte(machine, 0xC0)) != 0)
                host.call270878(host.object70BB80(), 0);
            if (host.call540304(host.object711F50()) != 0)
                break;
            if (host.call58843C(host.object711F50(), &Object00709DF8::sInstance->room) != 0) {
                sound::SoundSystem* const sound = &soundThere(host, 0x003A8784);
                sound->m78[5] = 1;
                host.call4EC4FC(sound, 0x3C, 1);
            } else {
                host.call4EC4FC(host.object711F50(), 0xA, 1);
            }
            break;
        }
        default:
            break;
        }
        if (m90->state.current == SlitImage::Sleep && machine->frames > 0x7D && machine->parts[4] &&
            host.call2FD11C(machine->parts[4], 0) != 0)
            requestState(*this, stickPushed(host) ? 1 : 0);
        host.call587B50(host.object711F50(), sead::SafeString("SE_S_URAOMOTE_AFTER"), 0);
        return;
    }
    case 0x62: {   // UraOmoteOut
        m38[0] = m40->m00[0] != 0 ? -0.05f : 0.05f;
        m90->step(0.05f);
        host.object7142C8()->m33E |= 4;
        const uint32_t f = machine->frames;
        if (f == 1000)
            mBB = 0;
        // the slit image follows the fissure for 45 frames, or 10 from an actor of kind 5 into a room of kind 5 to 8
        const uint32_t to = m98->record.arg2 & 0xFFu;
        const bool soon = (m98->record.arg1 & 0xFF) == 5 && (to == 5 || to == 6 || to == 7 || to == 8);
        if (int32_t(f) > (soon ? 10 : 0x2D)) {
            m50->m52A = 1;
        } else {
            float mtx[12];
            slitMatrix(mtx);
            m90->place(mtx);
        }
        if (f == 0x14)
            host.call4CDF40(host.object70B728(), 0x3C4, 1);
        else if (f == 5)
            m90->m38 = 0;
        else if (f == 0x15)
            host.call2D3110(player->m604->m28, 1);
        if (m90->state.current == SlitImage::Active)
            host.object70B960()->m2C18[6] |= 1;
        if (f == 0x14) {
            display::PostEffectHolder* o = host.object70BB80();
            host.call270954(o);
            host.call27033C(o, sead::SafeString("Environment/PESlitFilter.bch"), nullptr, 0x14);
            blendTo(host, o->m1C, m40->m00[0] != 0 ? 1 : 0);
            host.call2706E0(o, -1);
        }
        bool ending = false;   // the fissure's end: Link's part asked whether he may go on
        if (m9C) {
            // the animation, from frame 0x78
            if (int32_t(f) >= 0x78) {
                if (mB8 != 0)
                    return;
                if (mB9 == 0) {
                    const float was = mA0;
                    float now = was + mA8;
                    mA0 = now;
                    mA4 = was;
                    const float length = mAC;
                    if (mB4 != 0) {
                        if (albw_fcmp_gt(now, length)) {
                            mA0 = now - length;
                            ++mB0;
                        } else if (albw_fcmp_lo(now, 0.0f)) {
                            mA0 = now + length;
                            ++mB0;
                        }
                    } else if (albw_fcmp_gt(now, length)) {
                        mA0 = length;
                    } else {
                        mA0 = albw_fcmp_le(now, 0.0f) ? 0.0f : now;
                    }
                    display::BchBonePose sample{};
                    sampleAnim(host, &sample, *m9C, mA0);
                    // the sample's matrix, its columns scaled, taken into the fissure's frame (+0x3B40 and its axes)
                    float m[12];
                    mtx34_copy(m, sample.matrix);
                    for (int c = 0; c < 3; ++c)
                        for (int r = 0; r < 3; ++r)
                            m[4 * r + c] = m[4 * r + c] * sample.scale[c];
                    const PlayerContacts* p = player->m5F4;
                    const float w[12] = {p->m3B4C[0], p->m3B58[0], p->m3B64[0], p->m3B40[0],
                                         p->m3B4C[1], p->m3B58[1], p->m3B64[1], p->m3B40[1],
                                         p->m3B4C[2], p->m3B58[2], p->m3B64[2], p->m3B40[2]};
                    float inverse[12];
                    mtx34_inverse(inverse, w);
                    mtx34_multiply(m, m, inverse);
                    mtx34_multiply(m, w, m);
                    float(&turned)[12] = player->m604->m28->painting->matrix1F0;
                    std::memcpy(turned, m, sizeof m);   // 0x001151EC
                    bool done = false;   // a played-out animation that does not loop
                    if (mB4 == 0)
                        done = albw_fcmp_lt(mA8, 0.0f) ? !albw_fcmp_hi(mA0, 0.0f) : albw_fcmp_eq(mA0, mAC) != 0;
                    if (done) {
                        mtx34_identity(turned);
                        ending = true;
                    } else {
                        std::memcpy(turned, m, sizeof m);
                    }
                }
            }
        } else if (m90->state.current == SlitImage::Active && int32_t(f) > 0xB4) {
            if (mB8 != 0)
                return;
            if (mB9 == 0)
                ending = true;
        }
        if (ending && machine->parts[4] && host.call2FD11C(machine->parts[4], 0) != 0) {
            if (m9C)
                host.call4CDF40(host.object70B728(), 0x161, 1);
            mB8 = 1;
            const int8_t kind = Object00709DF8::sInstance->room.kind;
            const bool toLorule = kind == 0xA || kind == 0 || kind == 2 || kind == 4 || kind == 9 || kind == 0xB ||
                                  kind == 0xC || kind == 0x12 || kind == 0x16;
            host.call587F74(host.object711F50(), sead::SafeString(toLorule ? "SE_S_URAOMOTE_TO_URA" : "SE_S_URAOMOTE_TO_OMOTE"), 0);
            host.call296098(soundThere(host, 0x00296090).machine2);   // 0x00296090
        }
        if (mB8 != 0)
            return;
        host.call587B50(host.object711F50(), sead::SafeString("SE_S_URAOMOTE_START"), 0);
        const sound::SoundSystem& sound = soundThere(host, 0x002964A4);
        sound.ring40->m84 = 0;
        host.call2964B8(sound.machine2, f);
        return;
    }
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
        const Object0070C8E0* g = host.object70C8E0();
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
                mF0.frames = stairView(host, host.object708998(), &mF0, up ? 1 : 0, 1);
        }
        if (machine->frames != 0)
            raise618(player);
        if (machine->frames == 0x21) {
            host.call2E1B70(&mF0);
            mF0.id = 0;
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
