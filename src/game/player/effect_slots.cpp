// Link's effect slots (effect_slots.h; docs/link.md, "The effect slots"), decompiled by hand.
#include "game/player/effect_slots.h"

#include <cmath>
#include <cstddef>
#include <cstring>

#include "../../crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/engine/camera_math.h"
#include "game/engine/euler_angles.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"
#include "game/actor/actor_profile.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_mgr.h"
#include "game/player/link_models.h"
#include "game/player/player.h"
#include "game/player/state_machine.h"
#include "game/sead/mathf.h"

namespace albw {
namespace player {

using display::AnimatorPlay;
using display::AnimatorRequest;
using display::BchModel;
using display::BchResource;
using display::ModelAnimator;
using display::ModelInstance;
using display::ModelInstanceArg;

namespace {

// Each class's runtime type object (sead's, each made on its first check): only their addresses matter.
struct TypeObject {
    const TypeObject* parent;
};
const TypeObject kRoot{nullptr};   // 0x0072680C

// The first steps of every create: the instance's arguments filled (0x002C2C9C), bit 0 of +0x18 and the byte +0x1C set,
// and the instance made (0x002C2D00).
ModelInstance* makeSet(EffectSlotHost& host, BchModel* model, const char* name = nullptr) {
    ModelInstanceArg arg;
    host.initCreateArg(&arg, model);
    arg.type = 1;
    arg.flags |= 1;
    if (name)
        arg.modelName = sead::SafeString(name);
    return host.createInstance(&arg);
}

// The matrix that places it given (its +0x80, 0x001151EC).
void giveMatrix(ModelInstance* set, const Mtx34& at) { std::memcpy(set->matrix80, at.m, sizeof set->matrix80); }

// Its +0x74, +0x78 and +0x7C: how big it is drawn.
void giveScale(ModelInstance* set, float size) { set->scale[0] = set->scale[1] = set->scale[2] = size; }

// The last steps of most updates: the set told its matrix is given, the joint's matrix copied into it (0x001151EC),
// and the set updated.
void placeOnJoint(EffectSlotHost& host, ModelInstance* set, const Mtx34* joint) {
    giveMatrix(set, *joint);
    host.placeJoints(set);
}

ModelInstance* setOf(EffectSlot* slot, uint32_t at) {
    if (!slot->set)
        originalFaults(at, "a slot with no set");
    return slot->set;
}

}  // namespace

// 0x002D43C8
EffectSlot::EffectSlot(PlayerItems* owner) : owner(owner) {
    for (uint32_t& w : words)
        w = 0xFFFFFFFFu;   // 0x003E6760
}

const void* EffectSlot::rootType() { return &kRoot; }

// 0x0054642C
bool EffectSlot::isType(const void* type) const { return type == &kRoot; }

// 0x002D4388
void EffectSlot::create(EffectSlotHost&) {}

// 0x002D4390
void EffectSlot::clear() { set = nullptr; }

// 0x002D438C
void EffectSlot::update(EffectSlotHost&, Player&) {}

// 0x002D429C
void EffectSlot::setValue(EffectSlotHost& host, int32_t a, const void* b) {
    const int32_t n = int32_t(setOf(this, 0x002D42B4)->states->count);
    for (int32_t i = 0; i < n; ++i)
        host.setStateWord(set, i, a, b);
}

// 0x002D433C
void EffectSlot::restoreWord(EffectSlotHost& host, int32_t k) {
    const int32_t n = int32_t(setOf(this, 0x002D4350)->states->count);
    for (int32_t i = 0; i < n; ++i)
        host.setStateWord(set, i, k, &words[k]);
}

// 0x002D42E8
void EffectSlot::keepWords(EffectSlotHost& host) {
    for (int32_t j = 0; j < 3; ++j)
        words[j] = *host.stateWord(set, 0, j);
}

// ---- 0x006E6CF0 ----

const void* EffectSlot6E6CF0::type() {
    static const TypeObject t{&kRoot};   // 0x00726E9C
    return &t;
}

// 0x0055B6B4
bool EffectSlot6E6CF0::isType(const void* t) const { return t == type() || t == &kRoot; }

// 0x0038B298
void EffectSlot6E6CF0::create(EffectSlotHost& host) {
    const LinkModels* models = host.linkModels();
    sets[0] = makeSet(host, models->models[3]);
    sets[1] = makeSet(host, models->models[4]);
    sets[2] = makeSet(host, models->models[5]);
    sets[3] = makeSet(host, models->models[6]);
    int32_t level = host.stateLevel(owner);
    if (level == 4)
        level = 0;
    set = sets[level];
    keepWords(host);
}

// 0x0038B384. The level is asked again for each step, as the original asks it.
void EffectSlot6E6CF0::update(EffectSlotHost& host, Player& player) {
    for (int32_t i = 0; i < 4; ++i)
        if (host.stateLevel(owner) != i)
            host.setShown(sets[i], 0, 0);
    if (host.stateLevel(owner) == 4)
        return;
    set = sets[host.stateLevel(owner)];
    set->flags |= 0x40000000u;
    placeOnJoint(host, set, host.jointMatrix90(player.model));
}

// ---- the slots with one set on a joint ----

namespace {

// Which getter gives the joint's matrix (each reads the joint's index at that offset in the model).
enum class Joint : uint8_t { J88, J90, J94 };

struct JointSlot {
    EffectSlotJoint::Kind kind;
    int32_t model;         // its number among Link's models
    Joint joint;
    const char* name;      // +0x0C of the create info
    uint32_t setFlags;     // or'd into the new set's +0x164
};
// The creates and updates listed with the class (effect_slots.h).
constexpr JointSlot kJointSlots[] = {
    {EffectSlotJoint::Kind::Slot634, 7, Joint::J90, nullptr, 0},
    {EffectSlotJoint::Kind::Slot638, 8, Joint::J90, nullptr, 0},
    {EffectSlotJoint::Kind::Slot63C, 9, Joint::J90, nullptr, 0},
    {EffectSlotJoint::Kind::Bow, 10, Joint::J94, nullptr, 0},
    {EffectSlotJoint::Kind::Hammer, 12, Joint::J90, "HammerA", 0},   // 0x0039FA34
    {EffectSlotJoint::Kind::Slot660, 19, Joint::J90, nullptr, 0},
    {EffectSlotJoint::Kind::Slot668, 21, Joint::J90, nullptr, 0},
    {EffectSlotJoint::Kind::Slot66C, 22, Joint::J88, nullptr, 0},
    {EffectSlotJoint::Kind::Slot670, 23, Joint::J90, nullptr, 0x80000},   // 0x003BB714
    {EffectSlotJoint::Kind::Slot674, 24, Joint::J90, nullptr, 0x80000},   // 0x003C1F34
    {EffectSlotJoint::Kind::Slot680, 27, Joint::J94, nullptr, 0},
    {EffectSlotJoint::Kind::Slot68C, 30, Joint::J90, nullptr, 0},
    {EffectSlotJoint::Kind::Slot690, 31, Joint::J90, nullptr, 0},
};

// The table is in the enum's order, so every kind has its row.
const JointSlot& jointSlot(EffectSlotJoint::Kind kind) { return kJointSlots[static_cast<std::size_t>(kind)]; }

}  // namespace

EffectSlotJoint::EffectSlotJoint(PlayerItems* owner, Kind kind) : EffectSlot(owner), kind(kind) {}

// Each kind's own (the type checks listed with the class; the bow's is 0x00726CE4).
const void* EffectSlotJoint::type(Kind kind) {
    static const TypeObject t[13] = {{&kRoot}, {&kRoot}, {&kRoot}, {&kRoot}, {&kRoot}, {&kRoot}, {&kRoot},
                                     {&kRoot}, {&kRoot}, {&kRoot}, {&kRoot}, {&kRoot}, {&kRoot}};
    return &t[static_cast<std::size_t>(kind)];
}

bool EffectSlotJoint::isType(const void* t) const { return t == type(kind) || t == &kRoot; }

void EffectSlotJoint::create(EffectSlotHost& host) {
    const JointSlot& j = jointSlot(kind);
    set = makeSet(host, host.linkModels()->models[j.model], j.name);
    if (j.setFlags)
        set->flags |= j.setFlags;
    keepWords(host);
}

void EffectSlotJoint::update(EffectSlotHost& host, Player& player) {
    set->flags |= 0x40000000u;
    const Joint joint = jointSlot(kind).joint;
    placeOnJoint(host, set, joint == Joint::J94 ? host.jointMatrix94(player.model)
                            : joint == Joint::J88 ? host.jointMatrix88(player.model)
                                                  : host.jointMatrix90(player.model));
}

// ---- 0x006E6CA0 ----

const void* EffectSlot6E6CA0::type() {
    static const TypeObject t{&kRoot};
    return &t;
}

// 0x0055B54C
bool EffectSlot6E6CA0::isType(const void* t) const { return t == type() || t == &kRoot; }

// 0x0038B0D0
void EffectSlot6E6CA0::create(EffectSlotHost& host) {
    set = makeSet(host, host.linkModels()->models[11]);
    if (!bow)
        originalFaults(0x0038B12C, "no bow slot");
    joint = host.joint(bow->set, SafeName{"Arrow_pos"});   // 0x0038B14C
    keepWords(host);
}

// 0x0038B15C: the arrow's joint's place in the bow's set, at the height of the Player's +0x3D4 and a half, turned by
// the Player's angle +0x3E8; the set put there, and where it is kept.
void EffectSlot6E6CA0::update(EffectSlotHost& host, Player& player) {
    if (!bow || !bow->set)
        originalFaults(0x0038B170, "no bow set");
    const float* const m = bow->set->skeleton->inverses[joint];
    float at[3] = {m[3], m[7], m[11]};
    at[1] = player.m3D0[1] + 0.5f;
    Mtx34 placed;
    mtx34_rotate_y_at(host.sinCos(), &placed, player.m3E8, at);
    set->flags |= 0x40000000u;
    placeOnJoint(host, set, &placed);
    where[0] = placed.m[3];
    where[1] = placed.m[7];
    where[2] = placed.m[11];
}

// ---- the two with a model animation ----

namespace {

// 0x003A5B68 to 0x003A5B94 and 0x003B54F8 to 0x003B552C: the Player's profile looked up (its answer unused), and the
// animation made in 0xA8 bytes from the current heap (null when there is none).
ModelAnimator* makeAnim(EffectSlotHost& host) {
    host.actorProfile(host.playerProfileId());
    void* memory = host.allocate(0xA8);
    return memory ? host.makeAnimator(memory, 1, SafeName{""}, 1) : nullptr;
}

// Its one animation played, what played before fading over 10 frames (0x002C11E8 on the stack, then 0x0016898C).
void playFirst(EffectSlotHost& host, ModelAnimator* anim) { host.playAgain(anim, host.makeRequest(0, 10, 0)); }

// The update's first step: while the set is alive and the slot not stopped, the animation steps and is applied to the
// set.
void stepAnim(EffectSlotHost& host, EffectSlot& slot, ModelAnimator* anim) {
    if (slot.set->bits.filled && slot.m18 == 0) {
        host.stepAnimator(anim);
        host.applyAnimator(anim, slot.set, 0);
    }
}

}  // namespace

const void* EffectSlot6E893C::type() {
    static const TypeObject t{&kRoot};
    return &t;
}

// 0x0055E594
bool EffectSlot6E893C::isType(const void* t) const { return t == type() || t == &kRoot; }

// 0x003A5B4C
void EffectSlot6E893C::create(EffectSlotHost& host) {
    const LinkModels* models = host.linkModels();
    anim = makeAnim(host);
    host.setJoints(anim, 0, SafeName{"Tornado_Attack"}, models->itemFiles[8]);   // 0x003A5C3C
    host.setUpAnimator(anim, -1, -1, nullptr);
    playFirst(host, anim);
    set = makeSet(host, models->models[15]);
    keepWords(host);
}

// 0x003A5C50
void EffectSlot6E893C::update(EffectSlotHost& host, Player& player) {
    if (!set)
        originalFaults(0x003A5C60, "a slot with no set");
    stepAnim(host, *this, anim);
    set->flags |= 0x40000000u;
    placeOnJoint(host, set, host.jointMatrix90(player.model));
}

const void* EffectSlot6E9904::type() {
    static const TypeObject t{&kRoot};
    return &t;
}

// 0x0055F6D8
bool EffectSlot6E9904::isType(const void* t) const { return t == type() || t == &kRoot; }

// 0x003B54E0. Each of the animation's frames is put back to its start: the original's setter, inlined, clamps 0 to
// the range from 0 to 1, so the first branch is always taken.
void EffectSlot6E9904::create(EffectSlotHost& host) {
    const LinkModels* models = host.linkModels();
    const BchResource* const res = models->itemFiles[1];
    anim = makeAnim(host);
    host.setJoints(anim, 0, SafeName{"Boomerang_Wait"}, res);   // 0x003B566C
    host.setUpAnimator(anim, -1, -1, nullptr);
    set = makeSet(host, models->models[17]);
    playFirst(host, anim);
    if (!anim)
        originalFaults(0x003B55CC, "no animation");
    const float start = 0.0f, end = 1.0f;
    for (int32_t i = 0; i < anim->plays0.num; ++i) {
        // sead's Buffer::operator[]: an index past the count is the first frame
        AnimatorPlay& f = anim->plays0.ptr[uint32_t(anim->plays0.num) > uint32_t(i) ? i : 0];
        if (!(end < start) || !(start == 0.0f)) {
            f.m0C = 0.0f;
            f.m08 = 0.0f;
        } else {
            f.m0C = f.m14;
            f.m08 = f.m14;
        }
        f.m10 = end;
        f.m18 = 0;
        f.m26 = 1;
        f.m25 = 1;
    }
    keepWords(host);
}

// 0x003B5688
void EffectSlot6E9904::update(EffectSlotHost& host, Player& player) {
    if (!set)
        originalFaults(0x003B5698, "a slot with no set");
    stepAnim(host, *this, anim);
    set->flags |= 0x40000000u;
    placeOnJoint(host, set, host.jointMatrix90(player.model));
}

// ---- 0x006E8F7C ----

const void* EffectSlot6E8F7C::type() {
    static const TypeObject t{&kRoot};
    return &t;
}

// 0x0055F040
bool EffectSlot6E8F7C::isType(const void* t) const { return t == type() || t == &kRoot; }

// 0x003AE590
void EffectSlot6E8F7C::create(EffectSlotHost& host) {
    const LinkModels* models = host.linkModels();
    host.actorProfile(host.playerProfileId());
    set = makeSet(host, models->models[16]);
    hook = host.meshNamed(set, SafeName{"hook"});   // 0x003AE618
    keepWords(host);
}

// 0x003AE634
void EffectSlot6E8F7C::update(EffectSlotHost& host, Player& player) {
    set->flags |= 0x40000000u;
    placeOnJoint(host, set, host.jointMatrix90(player.model));
}

// ---- 0x006E7FE8 ----

const void* EffectSlot6E7FE8::type() {
    static const TypeObject t{&kRoot};
    return &t;
}

// 0x0055D464
bool EffectSlot6E7FE8::isType(const void* t) const { return t == type() || t == &kRoot; }

// 0x0039FB0C
void EffectSlot6E7FE8::create(EffectSlotHost& host) {
    const LinkModels* models = host.linkModels();
    sets[0] = makeSet(host, models->models[13]);
    sets[1] = makeSet(host, models->models[14]);
    set = sets[0];
    keepWords(host);
}

// 0x0039FB94: the sets of the other kinds (2 to 5) faded; the owner's kind's set (the first when the kind is not 2 to
// 5) put on the joint and given the +0x614 object's +0x9C three times.
void EffectSlot6E7FE8::update(EffectSlotHost& host, Player& player) {
    const int32_t kind = owner->m28[1];
    for (int32_t k = 2; k <= 5; ++k)
        if (kind != k && sets[k - 2])
            host.setShown(sets[k - 2], 0, 0);
    set = sets[uint32_t(kind - 2) <= 3 ? kind - 2 : 0];
    set->flags |= 0x40000000u;
    giveMatrix(set, *host.jointMatrix94(player.model));
    if (!player.m614)
        originalFaults(0x0039FC28, "no +0x614 object");
    giveScale(set, player.m614->m9C);
    set->flags |= 0x40000000u;
    host.placeJoints(set);
}

// ---- 0x006E9954, the lamp ----

const void* EffectSlotLamp::type() {
    static const TypeObject t{&kRoot};
    return &t;
}

// 0x0055F840
bool EffectSlotLamp::isType(const void* t) const { return t == type() || t == &kRoot; }

// 0x003B5840
void EffectSlotLamp::create(EffectSlotHost& host) {
    const LinkModels* models = host.linkModels();
    anim = makeAnim(host);
    host.setJoints(anim, 0, SafeName{"Kandelaar_Attack"}, models->itemFiles[9]);   // 0x003B59A8
    host.setUpAnimator(anim, -1, -1, nullptr);
    set = makeSet(host, models->models[18]);
    display::BchSkeleton* const skeleton = set->skeleton;
    const int32_t rot = host.joint(set, SafeName{"Rot_jnt"});   // 0x003B59C0
    skeleton->poses[rot].flags |= 0x10;
    set->m16C = &callback;
    callback.host = &host;
    joint = callback.joint = host.joint(set, SafeName{"Rot_jnt"});
    AnimatorRequest request = host.makeRequest(-1, 10, 0);
    request.frames = 0;
    host.ask(anim, request);
    if (!set->model)
        originalFaults(0x003B5980, "no +0x50 part in the set");
    host.restJoints(set->model, set->skeleton);
    keepWords(host);
}

namespace {

// The VFP's compares as the lamp's code branches on them: a NaN takes the "less" and "higher" ways.
bool lessOrNaN(float a, float b) { return !(a >= b); }
bool greaterOrNaN(float a, float b) { return !(a <= b); }

// A vector's length as the VFP takes it: each square rounded, then added.
float length3(const float v[3]) {
    float s = v[0] * v[0];
    s = s + v[1] * v[1];
    s = s + v[2] * v[2];
    return std::sqrt(s);
}

}  // namespace

// 0x003B5A18: the animation stepped while the set is alive and the slot not stopped (else the angle and its speed
// stopped); the "Rot_jnt" joint marked to be asked about and the callback given again; the set placed on its joint and updated, which
// moves that joint (the callback). While the set is alive, the angle then chases the way it moved, seen from
// Link's facing and lifted by 0.2, with the up part five times as strong when the +0x614 object's +0x42 is 1 and Link's
// speed (the length of +0x3DC) changed by 0.01 at most. Last, the Player's +0x3DC kept for the next frame.
void EffectSlotLamp::update(EffectSlotHost& host, Player& player) {
    if (!set)
        originalFaults(0x003B5A2C, "a slot with no set");
    if (set->bits.filled && m18 == 0) {
        host.stepAnimator(anim);
        host.applyAnimator(anim, set, 0);
    } else {
        angle[0] = 0;
        angle[1] = 0;
    }
    set->skeleton->poses[joint].flags |= 0x10;
    set->m16C = &callback;
    last[0] = pos[0];
    last[1] = pos[1];
    last[2] = pos[2];
    const Mtx34* const at = joint94 ? host.jointMatrix94(player.model) : host.jointMatrix80(player.model);
    set->flags |= 0x40000000u;
    placeOnJoint(host, set, at);
    if (set->bits.filled) {
        float v[3];
        vec3_sub(v, pos, last);
        vec3_rotate_y(host.sinCos(), v, 0u - player.m3E8);
        if (!player.m614)
            originalFaults(0x003B5B4C, "no +0x614 object");
        if (player.m614->current == 1) {
            const float change = length3(prev) - length3(player.m3DC);
            if (!greaterOrNaN(-0.01f, change) && !lessOrNaN(0.01f, change))
                v[1] = v[1] * 5.0f;
        }
        const int32_t target = int32_t(sead::angleIdx(v[1] + 0.2f, v[2]));   // inlined at 0x003B5BC4 to 0x003B5CE0
        angle_chase(angle, &target, 0.1f, 0.85f);
    }
    prev[0] = player.m3DC[0];
    prev[1] = player.m3DC[1];
    prev[2] = player.m3DC[2];
}

// 0x003B5790
int32_t LampJointCall::placed(display::BchSkeleton&, int32_t number) {
    if (joint != number)
        return 0;
    float* const at = owner->set->skeleton->inverses[joint];
    Mtx34 m, turn;
    mtx34_copy(m.m, at);
    mtx34_from_euler_pitch_y(host->sinCos(), turn.m, uint32_t(owner->angle[0]), 0, 0);
    mtx34_multiply(m.m, m.m, turn.m);
    std::memcpy(at, m.m, sizeof m.m);
    owner->pos[0] = m.m[3];
    owner->pos[1] = m.m[7];
    owner->pos[2] = m.m[11];
    return 0;
}

// ---- 0x006E7F48, the bottle ----

const void* EffectSlotBottle::type() {
    static const TypeObject t{&kRoot};
    return &t;
}

// 0x0055D194
bool EffectSlotBottle::isType(const void* t) const { return t == type() || t == &kRoot; }

// 0x0039F260: the animation bound to the Player's profile's resource, its first frame put back to the start (the
// original's inlined setter), and stepped once.
void EffectSlotBottle::create(EffectSlotHost& host) {
    const LinkModels* models = host.linkModels();
    const ActorProfile* profile = host.actorProfile(host.playerProfileId());
    void* memory = host.allocate(0xA8);
    anim = memory ? host.makeAnimator(memory, 1, SafeName{""}, 1) : nullptr;
    if (!profile)
        originalFaults(0x0039F2B4, "no profile");
    host.setMaterials(anim, 0, SafeName{"Bottle"}, static_cast<const BchResource*>(profile->models[9]));   // 0x0039F3A0
    host.setUpAnimator(anim, -1, -1, nullptr);
    set = makeSet(host, models->models[20]);
    host.call4CEA18(set, 1, 1);
    playFirst(host, anim);
    if (!anim)
        originalFaults(0x0039F34C, "no animation");
    if (!anim->plays0.ptr)
        originalFaults(0x0039F354, "no animation frames");
    AnimatorPlay& f = anim->plays0.ptr[0];
    f.m10 = 0.0f;
    if (!(f.m08 == 0.0f)) {
        f.m08 = 0.0f;
        f.m26 = 1;
    }
    host.stepAnimator(anim);
    keepWords(host);
}

// 0x0039F548: stepped and applied while the set is alive (the stop byte is not read).
void EffectSlotBottle::update(EffectSlotHost& host, Player& player) {
    if (!set)
        originalFaults(0x0039F558, "a slot with no set");
    if (set->bits.filled) {
        host.stepAnimator(anim);
        host.applyAnimator(anim, set, 0);
    }
    set->flags |= 0x40000000u;
    placeOnJoint(host, set, host.jointMatrix90(player.model));
}

// ---- 0x006EA700, a pair ----

const void* EffectSlotPair::type() {
    static const TypeObject t{&kRoot};
    return &t;
}

// 0x00560390
bool EffectSlotPair::isType(const void* t) const { return t == type() || t == &kRoot; }

// 0x003C01BC
void EffectSlotPair::create(EffectSlotHost& host) {
    const LinkModels* models = host.linkModels();
    set = makeSet(host, side ? models->models[25] : models->models[26]);
    keepWords(host);
}

// 0x003C0228
void EffectSlotPair::update(EffectSlotHost& host, Player& player) {
    const Mtx34* joint = side ? host.jointMatrixA0(player.model) : host.jointMatrix9C(player.model);
    set->flags |= 0x40000000u;
    placeOnJoint(host, set, joint);
}

// ---- 0x006E6C78, a pair that fades ----

const void* EffectSlotFade::type() {
    static const TypeObject t{&kRoot};
    return &t;
}

// 0x0055B498
bool EffectSlotFade::isType(const void* t) const { return t == type() || t == &kRoot; }

// 0x0038AF80
void EffectSlotFade::create(EffectSlotHost& host) {
    const LinkModels* models = host.linkModels();
    set = makeSet(host, side ? models->models[28] : models->models[29]);
    keepWords(host);
}

// 0x0038AFEC: while the set is alive, the size springs toward 0.8, then 0.56 from the 20th frame and 0 from the 50th,
// held at 0.01 or more (by its bits as a signed word, so a negative size also gives 0.01); otherwise it starts again at
// 0.8. The size goes to the set's +0x74, +0x78 and +0x7C.
void EffectSlotFade::update(EffectSlotHost& host, Player& player) {
    float size;
    if (!set)
        originalFaults(0x0038B004, "a slot with no set");
    if (set->bits.filled) {
        const int32_t n = frames;
        const float target = n >= 50 ? 0.0f : n >= 20 ? 0.56f : 0.8f;
        frames = int32_t(uint32_t(n) + 1u);   // wraps, as the original's add does
        spring_step(static_cast<uint8_t*>(static_cast<void*>(spring)), target, 0.1f, 0.8f);
        size = spring[0];
        if (int32_t(albw_f32_bits(size)) < int32_t(0x3C23D70A))
            size = 0.01f;
    } else {
        frames = 0;
        spring[0] = 0.8f;
        spring[1] = 0.0f;
        size = 0.8f;
    }
    set->flags |= 0x40000000u;
    giveScale(set, size);
    const Mtx34* joint = host.jointMatrix90(player.model);
    set->flags |= 0x40000000u;
    placeOnJoint(host, set, joint);
}

// 0x004D7F70
void vec3_rotate_y(const SinCosTable& table, float v[3], uint32_t angle) {
    float a, b;
    angle_table_pair(table, &a, &b, angle);
    const float x = v[0], z = v[2];
    float nx = x * b;
    float nz = z * b;
    nx = nx + z * a;
    nz = nz - x * a;
    v[0] = nx;
    v[2] = nz;
}

// 0x00324610
void angle_chase(int32_t s[2], const int32_t* target, float rate, float drag) {
    // The adds and the subtract wrap, as the original's do.
    const int32_t pos = s[0];
    const int32_t gap = int32_t(uint32_t(*target) - uint32_t(pos));
    const int32_t vel = int32_t(uint32_t(s[1]) + uint32_t(albw_f32_to_s32(float(gap) * rate)));
    s[1] = vel;
    s[0] = int32_t(uint32_t(vel) + uint32_t(pos));
    s[1] = albw_f32_to_s32(float(s[1]) * drag);
}

// 0x004D8AEC
void mtx34_rotate_y_at(const SinCosTable& table, Mtx34* out, uint32_t angle, const float at[3]) {
    float a, b;
    angle_table_pair(table, &a, &b, angle);
    out->m[3] = at[0];
    out->m[7] = at[1];
    out->m[11] = at[2];
    out->m[1] = 0.0f;
    out->m[5] = 1.0f;
    out->m[9] = 0.0f;
    out->m[0] = b;
    out->m[4] = 0.0f;
    out->m[8] = -a;
    out->m[2] = a;
    out->m[6] = 0.0f;
    out->m[10] = b;
}

}  // namespace player
}  // namespace albw
