// Kind 2 of Link's state actions, the sword (action_sword.h; docs/link.md, "The sword"), decompiled by hand.
#include "game/player/action_sword.h"

#include <cfloat>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/common/angle_leaves.h"
#include "game/common/float_leaves.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/stage_file.h"
#include "game/effect/effect_holder.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"
#include "game/graphics/model_instance.h"
#include "game/player/blast.h"
#include "game/player/state_machine.h"
#include "game/sead/controller_mgr.h"
#include "game/sead/heap.h"
#include "game/sound/link_sounds.h"

namespace albw {
namespace player {

namespace {

// The states of this kind.
enum : int16_t { kSwing = 0x2A, kBrace, kWalk, kCompete, kSpin, kSpecialSpin, kPotion };

// A row of the table of swings (0x006A3680, 0x20 bytes each), which has one; its first word (1.0) nothing here reads.
struct Swing {
    float size;       // +0x04: how big what it cuts with is
    float from, to;   // +0x08, +0x0C: the part of the motion it cuts in
    uint8_t steps;    // +0x10: how long it then goes on cutting
    float again;      // +0x1C: the frame another swing may follow from
};
constexpr Swing kSwings[1] = {{0.6f, 0.0f, 0.65f, 12, 0.0f}};

constexpr uint32_t kSwordButton = 2;
constexpr int32_t kHeldLong = 0x2D;
constexpr uint32_t kSwingGroup = 4;   // of the effects
constexpr float kSlope = 0.05f;
constexpr float kSlowly = 0.8f * 0.8f;   // 0x3F23D70B: how much of his way he turns his speed by

template <class T>
T& there(T* object, uint32_t at) {   // FIX (A): docs/fixes.md
    if (!object)
        originalFaults(at, "something Link's sword needs is not there: used through null");
    return *object;
}

display::ModelInstance& modelOf(EffectSlot* sword, uint32_t at) { return there(there(sword, at).set, at); }

// 0x002D439C
void scaleModel(EffectSlot* sword, const float scale[3]) {
    display::ModelInstance& set = modelOf(sword, 0x002D43A4);
    set.flags |= 0x40000000;
    for (int i = 0; i < 3; ++i)
        set.scale[i] = scale[i];
}

const sead::ControllerBase& pad(const PlayerPart5FC* buttons) { return there(static_cast<const sead::ControllerBase*>(buttons->input), 0x0031F250); }

void copy(float out[3], const float from[3]) {
    for (int i = 0; i < 3; ++i)
        out[i] = from[i];
}

// Where a joint is, by its matrix.
void placeOf(float out[3], const float m[12]) {
    out[0] = m[3];
    out[1] = m[7];
    out[2] = m[11];
}

// The matrix of a joint of his: 0x0053ECB4 for his head's, 0x0053ECD0 for the root's, 0x0053ED3C for his left hand's, 0x0053ED90 for that shoulder's.
const float* jointOf(const LinkModel* model, uint32_t LinkModel::Joints::*joint, uint32_t code) {
    const LinkModel& of = there(model, code);
    return there(there(of.instance, code + 8).skeleton, code + 0x10).inverses[of.joints.*joint];
}
const float* handOf(const LinkModel* model) { return jointOf(model, &LinkModel::Joints::leftHand, 0x0053ED3C); }

// The point of the sword.
const float* pointOf(EffectSlot* sword, int32_t joint) { return there(modelOf(sword, 0x0031F6D0).skeleton, 0x0031F6D8).inverses[joint]; }

// `matrix`, its axes made as much longer as the sword is than it was.
void stretch(float matrix[12], float by) {
    const float scale[12] = {by, 0.0f, 0.0f, 0.0f, 0.0f, by, 0.0f, 0.0f, 0.0f, 0.0f, by, 0.0f};
    float out[12];
    mtx34_multiply(out, matrix, scale);
    std::memcpy(matrix, out, sizeof out);
}

// How much his swing carries him, by how much of it is over: up to 1 in its first half, down to 0 in the second.
float carried(float over) {
    if (albw_f32_bits_s(over) < albw_f32_bits_s(0.5f)) {
        if (albw_fcmp_ls(over, 0.0f))
            return 0.0f;
        return albw_fcmp_ge(over, 0.5f) ? 1.0f : over / 0.5f;
    }
    if (albw_fcmp_ls(over, 0.5f))
        return 1.0f;
    return albw_fcmp_ge(over, 1.0f) ? 0.0f : -(over - 0.5f) / 0.5f + 1.0f;
}

// The effects of swings go on, or stand still.
void letSwingsGoOn(bool on) { effect::EffectHolder::letGoOn(effect::EffectHolder::sInstance, kSwingGroup, on); }

// What is asked of a wall before him (0x004377EC): two kinds of ground don't count, nor what has bit 7 of +0x24.
class HardWall final : public LineListener {
public:
    bool met(const LineAnswer& answer) override { return answer.surface() != 0x11 && answer.surface() != 0x13 && (answer.m24 & 0x80) == 0; }
};

// Within a twentieth of standing still. False of what is no number.
bool still(float speed) { return albw_fcmp_ls(-kSlope, speed) && albw_fcmp_ls(speed, kSlope); }

}  // namespace

// 0x0032079C
SwordAction::SwordAction(Player* player_, StateMachine* machine_)
    : StateAction(player_, machine_), sword(player_->slotAt(0x630)), target(sead::Heap::address3dsOf(this) + kTargetAt), told(this, &SwordAction::touches) {
    display::ModelInstance& model3d = modelOf(sword, 0x00546488);
    copy(m164, model3d.scale);
    copy(m170, model3d.scale);
    m1C8 = position[1];
    shape.m2C |= 8;
    target.shape = &shape;
    target.room = 0xFFFF;
    target.listener = &told;
    target.setActor(player->m2CC);
    target.hit.m1 = 5;
    target.hit.kind = 0;
    target.hit.m10 = 0;
    m150 = int32_t(model3d.joint(sead::SafeString("Hit")));
}

// 0x003209BC
SwordAction::~SwordAction() {
    scaleModel(sword, m164);
    m50->m158[2] = 0.0f;
    charge.drop();
    swing.fadeOut();
    spin.drop();
    charged.drop();
    player->m6CC = FLT_MAX;
}

int32_t SwordAction::level() const { return gameSlotHost().stateLevel(&player->part40C); }
bool SwordAction::held() const { return (pad(m48).padHold & kSwordButton) != 0; }
bool SwordAction::pressed() const { return (pad(m48).padTrig & kSwordButton) != 0; }
void SwordAction::setLevel(int32_t to) { player->effects.setOption(to); }
void SwordAction::standOrMove() { requestState(*this, albw_fcmp_gt(m48->m24, 0.0f) ? 1 : 0); }
bool SwordAction::onGround() const { return (m50->ground.flags & 9) != 0 || m50->m168 != 0; }
bool SwordAction::nothingUnder() const { return machine->host.call52E454(player, player->m3D0, 1.0f, 1) != 0; }

// Whether he is as high as when he began: within a tenth, as a word.
bool SwordAction::asHigh() const {
    float fallen = m1C8 - position[1];
    if (albw_fcmp_le(fallen, 0.0f))
        fallen = -fallen;
    return albw_f32_bits_s(fallen) < albw_f32_bits_s(0.1f);
}

// 0x005467E4, with 0x005464DC
bool SwordAction::atWall(float length) {
    float from[3], to[3];
    placeOf(from, jointOf(player->model, &LinkModel::Joints::head, 0x0053ECB4));
    way_along(to, *angle, length);
    to[1] = 0.0f;
    vec3_add(to, to, from);
    HardWall wall;
    LineQuery query;
    query.listener = &wall;
    query.mask = 0x19;
    query.to = to;
    query.from = from;
    StateMachineHost& host = machine->host;
    return host.call4A8030(host.object709D28(), &query, 0xF) != 0;
}

// 0x0031E87C
void SwordAction::cut(bool on) {
    if (on && m154 == 0) {
        m154 = 1;
        there(machine->host.object709D28(), 0x004A9948).addTarget(target, 9);
    } else if (!on && m154 != 0) {
        m154 = 0;
        CollisionMgr::removeTarget(target);
    }
}

// 0x0031E9A8
void SwordAction::placeSwing() {
    if (!swing.goes())
        return;
    float sine, cosine;
    angle_table_pair(gameTables().sinCos, &sine, &cosine, player->m3E8);
    const float* const shoulder = jointOf(model, &LinkModel::Joints::leftShoulder, 0x0053ED90);
    // The way he faces, its up the way his arm's joints are turned toward.
    float x[3] = {cosine, 0.0f, -sine}, y[3] = {model->mBC[0], model->mBC[1], model->mBC[2]}, z[3];
    vec3_normalize(y);
    vec3_cross(z, x, y);
    vec3_normalize(z);
    vec3_cross(x, y, z);
    float matrix[12] = {x[0], y[0], z[0], shoulder[3], x[1], y[1], z[1], shoulder[7], x[2], y[2], z[2], shoulder[11]};
    stretch(matrix, m170[0] / m164[0]);
    swing.place(matrix);
    setLevel(level());
}

// 0x0031E8D8
void SwordAction::placeCharge() {
    if (!charge.goes())
        return;
    float matrix[12];
    std::memcpy(matrix, handOf(model), sizeof matrix);
    stretch(matrix, m170[0] / m164[0]);
    charge.place(matrix);
    setLevel(level());
}

void SwordAction::putShape(float size) {
    float hand[3], point[3], way[3];
    placeOf(hand, handOf(model));
    placeOf(point, pointOf(sword, m150));
    vec3_sub(way, point, hand);
    vec3_normalize(way);
    const int32_t good = level();
    vec3_scale(way, way, good >= 1 && good <= 3 ? 0.4f : 0.275f);
    vec3_add(shape.position, way, hand);
    shape.position[1] += -0.25f;
    shape.size[0] = shape.size[1] = shape.size[2] = size;
    shape.update();
}

// 0x0031E54C
void SwordAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    m74 = -1;
    m148 = m14C = 0.0f;
    m15C = 0;
    if (change.fromKind != change.toKind) {
        m58 = change.params.get32(0);
        *angle = m58;
    } else {
        m58 = host.call54C998(m48, *angle);
    }
    const auto play = [&](const char* sound) { host.call4EA104(host.object711F50(), sead::SafeString(sound), 0); };
    const auto speak = [&](const char* sound) { host.call4EAF8C(host.object711F50(), sead::SafeString(sound), 0); };
    uint32_t kind = 0;
    switch (change.to) {
    case kSwing:
        m74 = 0;
        m156 = 0;
        if (!player->m5AC.flat())
            way_along(m38, m58, 0.0f);
        setLevel(level());
        swing.startIn(player->effects.m20, "SwordCut");
        placeSwing();
        sound::swordSwung(soundThere(host, 0x004EBAA0));
        m1BC = 0;
        m17C = 0;
        player->m6CC = FLT_MAX;
        break;
    case kBrace:
        kind = 0x10000000;
        m17C = 0;
        break;
    case kWalk:
    case kCompete:
        kind = 0x10000000;
        break;
    case kSpin:
        m17C = 0;
        play("SE_PL_Sword_SWING_360");
        speak("SE_PV_SW_SWING_360");
        spin.startIn(player->effects.m20, "RollCut");
        kind = 0x20000000;
        break;
    case kSpecialSpin:
        m17C = 0;
        play("SE_PL_Sword_SWING_360_Lv2");
        speak("SE_PV_SW_SWING_360_Lv2");
        kind = 0x40000000;
        m1C0[0] = 0.1f;
        m1C0[1] = 0.0f;
        break;
    case kPotion:
        host.call28C8EC(model, 3);
        break;
    }
    target.m38 = albw_f32_from_bits(kind | uint32_t(level()) << 26);
    uint32_t strength = uint32_t(level() + 1) << 2;
    const int8_t place = int8_t(there(Object00709DF8::sInstance, 0x0031E7BC).room.kind);
    if (place == 7 || place == 0x25)   // half of it where the battles against others are
        strength >>= 1;
    if (change.to == kSpin)
        strength <<= 1;
    else if (change.to == kSpecialSpin)
        strength <<= 2;
    target.hit.m10 = uint16_t(strength);
}

void SwordAction::endSwing(uint32_t state) {
    requestState(*this, state);
    letSwingsGoOn(true);
    swing.fadeOut();
}

void SwordAction::frameSwing(uint32_t flag) {
    StateMachineHost& host = machine->host;
    if (host.call2D55E8(this) != 0)
        return;
    if (m1BC == 0 && flag == 0 && m160 == 0 && machine->current == kSwing) {
        const float now = host.call53EE30(&model->upper);
        // FIX (A): with no row (+0x74 is -1) the original reads what is before the table; every way in here gives it one.
        if (albw_fcmp_ls(kSwings[0].again, now) && pressed() && (onGround() || player->m5AC.flat())) {
            host.call28D700(&model->upper, 0.0f, host.call53EE20(&model->upper));
            host.call28D700(&model->lower, 0.0f, host.call53EE20(&model->upper));
            letSwingsGoOn(true);
            swing.fadeOut();
            requestState(*this, kSwing);
            return;
        }
    }
    if (player->m598 == player->m599 && albw_f32_to_s32(host.call53EE30(&model->upper)) == 0)
        sendBeam(host, *player);
    if (m1BC == 0 && albw_fcmp_gt(m48->m24, 0.0f)) {
        const float last = host.call53EDAC(&model->lower);
        if (albw_f32_bits_s(last - host.call53EE30(&model->lower)) <= albw_f32_bits_s(2.0f)) {
            endSwing(held() && m156 == 0 ? kBrace : 1);
            return;
        }
    }
    if (m160 == 0 && host.call53EDBC(&model->upper) != 0) {
        if (m155 != 0 && !onGround() && nothingUnder() && asHigh())
            requestState(*this, 8);
        else if (held() && m156 == 0)
            requestState(*this, kBrace);
        else
            standOrMove();
        letSwingsGoOn(true);
        swing.fadeOut();
        return;
    }

    step_angle(*angle, m58, INT32_MIN);
    m50->m158[2] = carried(m148) * 0.05f;
    m50->m4D0 = kSlowly;
    if (flag == 0) {
        const float now = host.call53EE30(&model->upper);
        m148 = now / host.call53EDAC(&model->upper);
        const Swing& row = kSwings[0];
        if (albw_fcmp_ls(row.from, m148) && albw_fcmp_lo(m148, row.to))
            m15C = row.steps;
        else if (albw_fcmp_gt(m148, row.to))
            m148 = row.to;
        const bool cuts = m74 != -1 && m15C > 0;
        if (cuts)
            putShape(row.size * m170[0] * 2.0f);
        cut(cuts);
    }
    placeSwing();
    const bool stands = m1BC > 0;
    host.call28D7A4(&model->lower, stands ? 0.0f : 1.0f);
    host.call28D7A4(&model->upper, stands ? 0.0f : 1.0f);
    if (stands && --m1BC == 0)
        m1BC = -1;
    letSwingsGoOn(!stands);
}

void SwordAction::frameBrace() {
    if (machine->host.call2D55E8(this) != 0 || m160 != 0)
        return;
    putShape(m170[0] * 1.2f);
    cut(true);
    if (machine->host.call53EDBC(&model->upper) != 0)
        requestState(*this, kWalk);
}

// He turns to the nearest eighth of a turn.
void SwordAction::squareUp() { chase_integer(*angle, int32_t((*angle + 0x10000000u) >> 29 << 29), 0.2f); }

void SwordAction::frameWalk() {
    StateMachineHost& host = machine->host;
    placeCharge();
    if (m160 != 0 || host.call2D55E8(this) != 0)
        return;
    if (host.call2D5A38(this) != 0) {
        charged.fadeOut();
        return;
    }
    squareUp();
    host.call2D56A8(this, 1.2f);
    putShape(m170[0] * 1.2f);
    cut(true);
    const bool special = player->part40C.m28[0x2C] == 3;   // +0x4E4
    if (held()) {
        if (m17C == kHeldLong) {
            host.call4EA104(host.object711F50(), sead::SafeString(special ? "SE_PL_Sword_POWER_CHARGE_FIN_Lv2" : "SE_PL_Sword_POWER_CHARGE_FIN"), 0);
            setLevel(level());
            charged.startIn(player->effects.m20, special ? "ChargreTerritoryEX" : "ChargreTerritory");
        }
    } else {
        scaleModel(sword, m164);
        if (m17C >= kHeldLong)
            requestState(*this, special ? kSpecialSpin : kSpin);
        else
            standOrMove();
        charged.fadeOut();
        charge.fadeOut();
    }
    if (m17C == 0) {
        setLevel(level());
        charge.startIn(player->effects.m20, "Chargre");
    }
    ++m17C;
}

void SwordAction::frameCompete() {
    StateMachineHost& host = machine->host;
    placeCharge();
    if (m160 != 0 || host.call2D55E8(this) != 0)
        return;
    squareUp();
    cut(false);
    if (host.call53EDBC(&model->upper) != 0) {
        if (m156 != 0)
            standOrMove();
        else
            requestState(*this, kWalk);
    } else if (pressed()) {
        charge.drop();
        requestState(*this, kSwing);
    }
}

// He falls with his legs hanging.
void SwordAction::hang() {
    m34[1] = 0.0f;
    machine->host.call28D7A4(&model->lower, 6.0f);
    machine->host.playAnim(&model->lower, 0xA, 1, true, 6);
}

bool SwordAction::endSpin() {
    if (m160 != 0 || machine->host.call53EDBC(&model->upper) == 0)
        return false;
    model->m100 = 1.0f;
    if (held())
        requestState(*this, kBrace);
    else
        standOrMove();
    return true;
}

bool SwordAction::leaveSpin(float left) {
    StateMachineHost& host = machine->host;
    if (m155 != 0 && nothingUnder())
        hang();
    const float* const root = jointOf(model, &LinkModel::Joints::root, 0x0053ECD0);
    const float out[3] = {root[2], root[6], root[10]};
    model->m100 = there(host.object70B960(), 0x0051E8AC).leanShare(out, 1.0f, 0.5f);
    if (m160 == 0) {
        const float last = host.call53EDAC(&model->upper);
        if (albw_f32_bits_s(last - host.call53EE30(&model->upper)) <= albw_f32_bits_s(left) && albw_fcmp_gt(m48->m24, 0.0f)) {
            model->m100 = 1.0f;
            requestState(*this, 1);
            return true;
        }
    }
    m50->m4D0 = kSlowly;
    return false;
}

void SwordAction::timeSpin() {
    const float now = machine->host.call53EE30(&model->upper);
    m148 = now / machine->host.call53EDAC(&model->upper);
    if (albw_f32_bits(m148) - albw_f32_bits(0.1f) < 0x01666666u)   // from 0.1 to 0.7, as words
        m15C = 6;
    else if (albw_f32_bits_s(m148) > albw_f32_bits_s(0.1f))
        m148 = 0.1f;
}

void SwordAction::frameSpin(uint32_t flag) {
    StateMachineHost& host = machine->host;
    if (host.call2D55E8(this) != 0)
        return;
    if (m160 != 0) {
        if (m158 != 0)
            *angle += 0x0CC3B2A0u;
        if (m160 == 4)
            spin.fadeOut();
    } else {
        const float last = host.call53EDAC(&model->upper);
        if (albw_f32_to_s32(last - host.call53EE30(&model->upper)) == 0x19)
            spin.fadeOut();
    }
    if (endSpin() || leaveSpin(24.0f)) {
        spin.fadeOut();
        return;
    }
    if (flag != 0)
        return;
    timeSpin();
    const bool cuts = m15C > 0 && machine->frames < 0x1E;
    if (cuts) {
        placeOf(shape.position, pointOf(sword, m150));
        shape.position[1] += -0.25f;
        shape.size[0] = shape.size[2] = 3.0f;
        shape.size[1] = 1.0f;
        shape.update();
    }
    cut(cuts);
}

void SwordAction::frameSpecialSpin(uint32_t flag) {
    if (machine->host.call2D55E8(this) != 0 || endSpin() || leaveSpin(34.0f) || flag != 0)
        return;
    timeSpin();
    const bool cuts = m15C > 0;
    if (cuts) {
        copy(shape.position, position);
        shape.position[1] += 0.5f;
        shape.size[0] = shape.size[2] = m1C0[0] * 3.0f;
        shape.size[1] = 1.0f;
        shape.update();
    }
    spring_step(reinterpret_cast<uint8_t*>(m1C0), 3.25f, 0.03f, 0.8f);
    cut(cuts);
}

void SwordAction::framePotion() {
    StateMachineHost& host = machine->host;
    const auto play = [&](const char* sound) { host.call4EA104(host.object711F50(), sead::SafeString(sound), 0); };
    m34[0] = m34[1] = m34[2] = 0.0f;
    if (machine->frames == 1) {
        EffectPlayed().startIn(player->effects.m20, "DrinkP");
        play("SE_PL_MEDICINE_PURPRE_START");
    }
    if (machine->frames == 0x2B)
        EffectPlayed().startIn(player->effects.m20, "Drink");
    if (machine->frames == 0x2D) {
        blast(host, nullptr, -1);
        play("SE_PL_MEDICINE_PURPRE_EXPLOSION");
        host.call4EAF8C(host.object711F50(), sead::SafeString("SE_PV_MEDICINE_PURPRE"), 0);
    }
    if (host.call53EDBC(&model->upper) != 0)
        standOrMove();
}

// 0x0031F000
void SwordAction::frame(int16_t state, uint32_t flag) {
    if (m15C > 0)
        --m15C;
    m157 = 0;
    if (!onGround() && !player->m5AC.flat()) {
        constexpr float kSlower = 0.866025388f;   // 0x00711D50, set as the game starts (0x005E3350)
        m34[0] *= kSlower;
        m34[2] *= kSlower;
    }
    if (m160 != 0)
        --m160;
    float goal[3], step[3];
    copy(goal, m164);
    if (atWall(1.0f))
        vec3_scale(goal, m164, 0.3f);
    vec3_sub(step, goal, m170);
    vec3_scale(step, step, 0.3f);
    vec3_add(m170, m170, step);
    scaleModel(sword, m170);
    if (machine->host.call52E5E4(player, 0) == 0) {
        standOrMove();
    } else {
        switch (state) {
        case kSwing: frameSwing(flag); break;
        case kBrace: frameBrace(); break;
        case kWalk: frameWalk(); break;
        case kCompete: frameCompete(); break;
        case kSpin: frameSpin(flag); break;
        case kSpecialSpin: frameSpecialSpin(flag); break;
        case kPotion: framePotion(); break;
        }
        m14C = m148;
    }
    if (m155 != 0 && asHigh() && nothingUnder()) {
        if (state != kSwing && still(m34[0]) && still(m34[2])) {
            requestState(*this, 8);
            return;
        }
        hang();
    }
    if (m160 != 0) {
        vec3_add(m34, m34, m180);
        m180[0] = m180[1] = m180[2] = 0.0f;
        m50->m4D0 = 0.1f;
    }
}

// 0x001DB784
bool sendBeam(StateMachineHost& host, Player& player) {
    StateMachine& machine = there(player.m614, 0x001DB794);
    if (int32_t(machine.mA4) <= 0x1E)
        return false;
    const int32_t level = gameSlotHost().stateLevel(&player.part40C);
    if (level == 0)
        return false;
    Placement spawn;
    spawn.profile = host.actorProfile(0x34);   // the word at 0x00693130
    copy(spawn.position, player.m3D0);
    spawn.angles[1] = player.m3E8;
    spawn.arg0 = uint16_t(level);
    if (!host.spawnActor(&spawn, 0))
        return false;
    machine.mA4 = 0;
    return true;
}

}  // namespace player
}  // namespace albw
