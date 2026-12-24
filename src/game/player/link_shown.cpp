// What is shown of Link at each step (player.h), decompiled by hand: the version of each part of him, his pose, each thing's own step,
// and which of his models, his painting and his things is drawn, with his shadow. docs/link.md, "What is shown of him".
#include <variant>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/actor/actor_shadow.h"
#include "game/app/engine_singleton.h"
#include "game/common/angle_leaves.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/engine/vec_math.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/holder_2c3034.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/shadow_shapes.h"
#include "game/player/effect_slots.h"
#include "game/player/flat_link.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "game/player/player_states.h"
#include "game/player/state_machine.h"
#include "game/sead/mathf.h"

namespace albw {

namespace {

// FIX (A), here and at each originalFaults below: a read or write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something of Link's that is to be drawn is not there: used through null");
    return *object;
}

// His items, by the places of their levels in PlayerItems::m28.
enum : int { kSword = 0x00, kBracelet = 0x17, kFlippers = 0x1C, kGloves = 0x1E, kClothes = 0x1F, kBoots = 0x20 };
// What a button of his has (ButtonSlot::m05), and what he uses (StateMachine::m84).
enum : int8_t { kLamp = 0x0C, kGlasses = 0x0E };
constexpr uint32_t kBraceletAwake = 0xFA;   // the save's flag: he can go into walls
constexpr uint32_t kTurnsAtOnce = 0x0E38E38E;   // 20 degrees
constexpr uint32_t kQuarterTurn = 0x40000000;

// A version animation put at `frame`, then stepped (0x00169A80).
void wear(display::ModelAnimator& part, float frame) {
    display::AnimatorPlay& play = *part.plays0.ptr;
    if (!albw_fcmp_eq(play.m08, frame)) {
        play.m08 = frame;
        play.m26 = 1;
    }
    part.step();
}

// Whether the place he is in, or how the game was started, leaves his sheath and his bracelet out.
bool withoutGear() {
    const Room& room = there(Object00709DF8::sInstance, 0x001DC9E4).room;
    const bool here = room.kind == 0 && (room.number == 0x28 || room.number == 0x2A || room.number == 0x2B);
    return there(EngineSingleton::sInstance, 0x001DCA34).m25 == 3 || here;
}

}  // namespace

uint32_t slopeOf(const float up[3]) {
    if (albw_fcmp_eq(up[0], 0.0f) && albw_fcmp_eq(up[2], 0.0f))
        return 0;
    return kQuarterTurn - sead::angleIdx(__builtin_sqrtf(albw_vfp_mla(up[0] * up[0], up[2], up[2])), up[1]);
}

// --- his model ---

// 0x0028C4CC
void LinkModel::wearClothes(int32_t level) { wear(*parts[kBody], level == 3 ? 1.0f : level == 4 ? 2.0f : 0.0f); }

// 0x0028C45C
void LinkModel::wearSheath(int32_t level, bool gear) {
    wear(*parts[kSheath], uint32_t(level) >= 3 ? 1.0f : 0.0f);
    instance->showMesh(level != 0 && gear, sheathMesh);
}

// 0x004CE9C4, which runs on into 0x004CEA18
void LinkModel::wearBracelet(bool shown, bool awake) {
    wear(*parts[kBracelets], float(awake));
    instance->showMesh(shown, braceletMesh);
}

// 0x0028C40C
void LinkModel::wearGloves(int32_t level) { wear(*parts[kGloves], level == 2 ? 1.0f : level == 3 ? 2.0f : 0.0f); }

// 0x00169A40, which runs on into 0x00169A80
void LinkModel::wearBoots(int32_t level) { wear(*parts[kBoots], level != 0 ? 1.0f : 0.0f); }

// 0x0028C010
void LinkModel::placeJoints() {
    there(instance, 0x004CEAF0).placeJoints();
    mC8 = 0;
}

// 0x0028C02C
void LinkModel::setShown(int32_t shown) {
    there(instance, 0x004CF484).setShown(shown);
    there(second, 0x004CF484).setShown(shown != 0 && mC9 != 0);
}

// 0x0028C318
void LinkModel::showSecond(int32_t shown) {
    mC9 = uint8_t(shown);
    there(second, 0x004CF484).setShown(shown);
}

// 0x0028C3E8
void LinkModel::lightBy(int32_t kind, int32_t light) {
    there(instance, 0x004D01C0).askFirstColor(kind);
    instance->askSecondColor(light);
}

// --- his shadow ---

// 0x00151148
void ActorShadow::setShown(int32_t shown) { there(shadow, 0x002C34AC).setShown(shown); }

// 0x00521380
int32_t ActorShadow::isShown() const { return int8_t(there(shadow, 0x00521384).shown); }

// 0x00151150
void ActorShadow::giveSize(const float size[3]) {
    there(shadow, 0x00151158).moved = 1;
    vec3_mul(shadow->scale, size, scale);
}

// 0x001512B4
void ActorShadow::moveTo(const float place[3]) {
    vec3_add(there(shadow, 0x001512D4).position, place, offset);
    shadow->moved = 1;
}

namespace player {

// 0x002D4188
void EffectSlot::show(EffectSlotHost& host, int32_t shown) { host.setShown(&there(set, 0x004CF484), shown, 0); }

// 0x002D41B0
void EffectSlot::lightBy(int32_t kind, int32_t light) {
    there(set, 0x004D01C0).askFirstColor(kind);
    set->askSecondColor(light);
}

// 0x001DE0E8
void Player::lightBy(int32_t kind, int32_t light) {
    there(model, 0x0028C3F0).lightBy(kind, light);
    for (EffectSlot* const slot : m630)
        there(slot, 0x002D41B8).lightBy(kind, light);
}

// 0x002D16D0, which runs on into 0x002D16D8
void PlayerPart604::showPainting(int32_t shown) { there(m28, 0x002D16E0).setShown(shown); }

// --- what his machine is asked ---

// 0x0053F5E0. State -1's row is the 16 bytes before the table (player_states.h). FIX (A): past the table the original reads on.
uint8_t StateMachine::stateKind() const {
    if (current == -1)
        return uint8_t(kStatics711198[0]);
    if (current < 0 || current >= kStateCount)
        originalFaults(0x0053F5E8, "a state outside the state table");
    return kStates[current].kind;
}

// 0x0053F418
bool StateMachine::blinksOut() const {
    return m7F != 0 && !there(Object0070B728::sInstance, 0x0053F42C).m44 && m7F % 18 < 10 && m80 == 0;
}

// 0x0053F768, with its action's own 0x0055B76C
bool StateMachine::boomerangInHand() const {
    if (stateKind() != 10 || !slot)
        return false;
    return current != 0x4B || frames < 5;   // BoomerangShot
}

// 0x0053F9C8, with 0x0052EE94
bool StateMachine::flippersOn() const {
    if (there(player, 0x0052EE94).part40C.m28[kFlippers] == 0)
        return false;
    return (current >= 0x3F && current <= 0x42) || uint16_t(there(model, 0x0053FA00).upper.number) == 0x63;   // SwimWait to SwimDive
}

// 0x00540230
bool StateMachine::bellInHand() const {
    if (current == 0xA3)   // BellWait
        return true;
    if (current != 0xA9 || !slot)   // WaitBottleMessage
        return false;
    const auto* const action = std::get_if<StandInAction<23>>(slot);   // the state's kind: no other is there in it
    return action && action->m168 == 11;
}

// 0x0028FE4C. Of the 25 kinds one alone has something to do here: the others' slot +0x1C is the base's (0x002D57F8), nothing.
void StateMachine::poseAction() {
    if (slot)
        if (auto* const hurt = std::get_if<StandInAction<1>>(slot))
            hurt->pose();
}

// 0x0028F968
void StateMachine::shadowPlace(EffectSlotHost& host, float out[3]) const {
    const Player& him = there(player, 0x0028F980);
    const float* const middle = host.jointMatrix80(model)->m;
    const float body[3] = {middle[3], middle[7], middle[11]};
    float feet[3], rest[3];
    vec3_scale(feet, him.m3D0, mB4);
    vec3_scale(rest, body, 1.0f - mB4);
    vec3_add(out, feet, rest);
    if (!albw_fcmp_eq(mB4, 0.0f))
        out[1] = him.m3D0[1];
}

// --- he himself ---

// 0x001DC928
void Player::showSecond(int32_t shown) {
    const Object00709DF8* const place = Object00709DF8::sInstance;
    if (!place)
        return;
    const int8_t kind = place->room.kind;
    if (kind == 0x16 || kind == 0x17 || (kind == 2 && place->room.number == 0xB))
        ;
    else if (uint32_t(int32_t(kind)) <= 5 || uint32_t(kind - 0x16) <= 4 || object00709DF8Is8Or26())
        shown = 0;
    else
        shown = shown != 0;
    there(model, 0x0028C318).showSecond(shown);
}

// 0x001DD530
void Player::show(EffectSlotHost& host) {
    StateMachine& machine = there(m614, 0x0053F5E0);
    const bool glasses = machine.mBC[4] != 0;   // +0xC0
    if (machine.stateKind() != 14) {
        if (glasses)
            there(display::PostEffectHolder::sInstance, 0x002708E8).fadeIn(false);
        else
            there(display::PostEffectHolder::sInstance, 0x00270954).fadeOut();
    }
    if (m6BC == 0 || machine.blinksOut())
        return;
    LinkModel& body = there(model, 0x001DD59C);
    if (m5AC.flat()) {
        there(m604, 0x002D16D0).showPainting(1);
        display::Holder2C3034::add(display::Holder2C3034::sInstance, body.view);   // 0x002FF5BC
        return;
    }
    display::Holder2C3034::remove(display::Holder2C3034::sInstance, body.view);   // 0x00300218
    body.setShown(1);

    const auto show = [&](uint32_t at, int32_t shown = 1) { there(slotAt(at), 0x002D4188).show(host, shown); };
    if (machine.shieldInHand())
        show(0x658);
    if (machine.item24InHand())
        show(0x680);
    if (machine.mBC[9] != 0)   // +0xC5, +0xC6
        show(machine.mBC[10] != 0 ? 0x684 : 0x688);
    if (machine.bellInHand())
        show(0x68C);
    if (slotWith(kLamp) >= 0 && uint16_t(machine.current) != 0x9C) {   // Ignite: he swings it
        EffectSlot* const slot = slotAt(0x65C);
        auto* const lamp = slot && slot->isType(EffectSlotLamp::type()) ? static_cast<EffectSlotLamp*>(slot) : nullptr;
        there(lamp, 0x001DD730).joint94 = 0;
        display::ModelInstance::rest(lamp->set, lamp->anim);
        lamp->show(host, 1);
    }
    if (glasses)
        show(0x66C);
    if (machine.flippersOn()) {
        show(0x678);
        show(0x67C);
    }
    if (uint16_t(body.upper.number) == 0x8A)
        show(0x68C);

    // The fruits: not once he has eaten one.
    const auto showFruit = [&](uint32_t at, EffectSlotJoint::Kind kind, uint32_t fault) {
        EffectSlot* const slot = slotAt(at);
        const bool is = slot && slot->isType(EffectSlotJoint::type(kind));
        show(at, int8_t(there(is ? static_cast<EffectSlotJoint*>(slot) : nullptr, fault).eaten) ^ 1);
    };
    switch (int8_t(machine.m84)) {
    case 0x00:
        if (machine.mBC[9] == 0)
            show(0x630);
        break;
    case 0x03: show(0x654, machine.boomerangInHand()); break;
    case 0x04:
        show(0x640);
        if (uint16_t(machine.current) == 0x35)   // BowWait
            show(0x644);
        break;
    case 0x06: show(0x648); break;
    case 0x07: show(0x638); break;
    case 0x08: show(0x634); break;
    case 0x09: show(0x63C); break;
    case 0x0A: show(0x64C); break;
    case 0x0B: show(0x650); break;
    case kLamp: show(0x65C); break;
    case 0x0D: show(0x660); break;
    case 0x0F: show(0x668); break;
    case 0x10: showFruit(0x670, EffectSlotJoint::Kind::Slot670, 0x001DD974); break;
    case 0x11: showFruit(0x674, EffectSlotJoint::Kind::Slot674, 0x001DD9E8); break;
    case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: show(0x664); break;   // the bottles
    case 0x17: show(0x690); break;
    default: break;
    }
}

// 0x001DC9C8
void Player::ready(EffectSlotHost& host) {
    const bool bare = withoutGear();
    LinkModel& body = there(model, 0x0028C4CC);
    const int32_t* const levels = part40C.m28;
    body.wearClothes(levels[kClothes]);
    body.wearSheath(levels[kSword], !bare);
    const bool awake = there(Object0070B728::sInstance, 0x00584BB0).flag(kBraceletAwake);   // 0x00537C3C
    body.wearBracelet(levels[kBracelet] != 0 && !bare, awake);
    body.wearGloves(levels[kGloves]);
    body.wearBoots(levels[kBoots]);

    const PlayerPart604& stands = there(m604, 0x001DCAE0);
    for (int i = 0; i < 3; ++i)
        body.mBC[i] = stands.ground.normal[i];
    body.m128 = int32_t(slopeOf(stands.ground.normal));
    body.mCD = angle_size(m71C - m3E8) > kTurnsAtOnce;
    body.m124 = m3E8;

    StateMachine& machine = there(m614, 0x001DCB54);
    const float size[3] = {1.0f, 1.0f, 1.0f}, up[3] = {0.0f, machine.mAC + m724, 0.0f};
    float place[3];
    vec3_add(place, m3D0, up);
    body.step(size, m3E8, place, m5AC.m04);
    machine.poseAction();
    body.placeJoints();
    for (EffectSlot* const slot : m630)
        if (slot)
            slot->update(host, *this);

    body.setShown(0);
    m604->showPainting(0);
    for (EffectSlot* const slot : m630)
        if (slot)
            slot->show(host, 0);
    show(host);

    const int16_t state = machine.current;
    const bool swims = state == 0x3F || state == 0x40 || state == 0x42;   // SwimWait, SwimAccel, SwimDive
    ActorShadow& shadow = there(m60C, 0x00151148);
    shadow.setShown(!m5AC.flat() && state != 0x67 && !swims && m6BC != 0);   // 0x67: PreWallIn
    if (shadow.isShown()) {
        float under[3];
        machine.shadowPlace(host, under);
        shadow.moveTo(under);
        const float big[3] = {m6D0, m6D0, m6D0};
        shadow.giveSize(big);
    }
    if (machine.mBC[4] != 0 && slotWith(kGlasses) < 0)
        machine.mBC[4] = 0;
}

}  // namespace player
}  // namespace albw
