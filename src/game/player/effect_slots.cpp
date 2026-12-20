// Link's effect slots (effect_slots.h; docs/link.md, "The effect slots"), decompiled by hand.
#include "game/player/effect_slots.h"

#include <cstddef>

#include "game/common/not_ported.h"
#include "game/engine/mtx_math.h"

namespace albw {
namespace player {

namespace {

// Each class's runtime type object (sead's, each made on its first check): only their addresses matter.
struct TypeObject {
    const TypeObject* parent;
};
const TypeObject kRoot{nullptr};   // 0x0072680C

// The first steps of every create: the effect's arguments filled (0x002C2C9C), bit 0 of +0x18 and the byte +0x1C set,
// and the set made (0x002C2D00).
EmitterSet* makeSet(EffectSlotHost& host, uint32_t effect, const char* name = nullptr) {
    EffectCreateArg arg;
    host.initCreateArg(&arg, effect);
    arg.m1C = 1;
    arg.m18 |= 1;
    if (name)
        arg.m0C = name;
    return host.createEmitterSet(&arg);
}

// The last steps of most updates: the set told its matrix is given, the joint's matrix copied into it (0x001151EC),
// and the set updated.
void placeOnJoint(EffectSlotHost& host, EmitterSet* set, const Mtx34* joint) {
    set->mtx = *joint;
    host.updateEmitterSet(set);
}

EmitterSet* setOf(EffectSlot* slot, uint32_t at) {
    if (!slot->set)
        originalFaults(at, "a slot with no set");
    return slot->set;
}

}  // namespace

// 0x002D43C8
EffectSlot::EffectSlot(PlayerState* owner) : owner(owner) {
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
    const int32_t n = setOf(this, 0x002D42B4)->data->emitters;
    for (int32_t i = 0; i < n; ++i)
        host.setEmitterValue(set, i, a, b);
}

// 0x002D433C
void EffectSlot::restoreWord(EffectSlotHost& host, int32_t k) {
    const int32_t n = setOf(this, 0x002D4350)->data->emitters;
    for (int32_t i = 0; i < n; ++i)
        host.setEmitterValue(set, i, k, &words[k]);
}

// 0x002D42E8
void EffectSlot::keepWords(EffectSlotHost& host) {
    for (int32_t j = 0; j < 3; ++j)
        words[j] = *host.emitterWord(set, 0, j);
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
    const EffectTable* table = host.effectTable();
    sets[0] = makeSet(host, table->m1C);
    sets[1] = makeSet(host, table->m20);
    sets[2] = makeSet(host, table->m24);
    sets[3] = makeSet(host, table->m28);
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
            host.fadeEmitterSet(sets[i], 0, 0);
    if (host.stateLevel(owner) == 4)
        return;
    set = sets[host.stateLevel(owner)];
    set->flags |= 0x40000000u;
    placeOnJoint(host, set, host.jointMatrix90(player.model));
}

// ---- the slots with one set on a joint ----

namespace {

struct JointSlot {
    EffectSlotJoint::Kind kind;
    uint32_t EffectTable::*effect;
    bool joint94;
    const char* name;
};
// 0x003A5990, 0x003A5AB8, 0x0039FA78, 0x00363978, 0x0039F9D4 and their updates.
constexpr JointSlot kJointSlots[] = {
    {EffectSlotJoint::Kind::Slot634, &EffectTable::m2C, false, nullptr},
    {EffectSlotJoint::Kind::Slot638, &EffectTable::m30, false, nullptr},
    {EffectSlotJoint::Kind::Slot63C, &EffectTable::m34, false, nullptr},
    {EffectSlotJoint::Kind::Bow, &EffectTable::m38, true, nullptr},
    {EffectSlotJoint::Kind::Hammer, &EffectTable::m40, false, "HammerA"},   // 0x0039FA34
};

// The table is in the enum's order, so every kind has its row.
const JointSlot& jointSlot(EffectSlotJoint::Kind kind) { return kJointSlots[static_cast<std::size_t>(kind)]; }

}  // namespace

EffectSlotJoint::EffectSlotJoint(PlayerState* owner, Kind kind) : EffectSlot(owner), kind(kind) {}

// 0x00726CE4 and the others' (0x0055E378, 0x0055E4E0, 0x0055D3B0, 0x00556ED8, 0x0055D2FC).
const void* EffectSlotJoint::type(Kind kind) {
    static const TypeObject t[5] = {{&kRoot}, {&kRoot}, {&kRoot}, {&kRoot}, {&kRoot}};
    return &t[static_cast<std::size_t>(kind)];
}

bool EffectSlotJoint::isType(const void* t) const { return t == type(kind) || t == &kRoot; }

void EffectSlotJoint::create(EffectSlotHost& host) {
    const JointSlot& j = jointSlot(kind);
    set = makeSet(host, host.effectTable()->*j.effect, j.name);
    keepWords(host);
}

void EffectSlotJoint::update(EffectSlotHost& host, Player& player) {
    set->flags |= 0x40000000u;
    placeOnJoint(host, set, jointSlot(kind).joint94 ? host.jointMatrix94(player.model) : host.jointMatrix90(player.model));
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
    set = makeSet(host, host.effectTable()->m3C);
    if (!bow)
        originalFaults(0x0038B12C, "no bow slot");
    emitter = host.emitterIndex(bow->set, SafeName{"Arrow_pos"});   // 0x0038B14C
    keepWords(host);
}

// 0x0038B15C: the arrow's emitter's place in the bow's set, at the height of the Player's +0x3D4 and a half, turned by
// the Player's angle +0x3E8; the set put there, and where it is kept.
void EffectSlot6E6CA0::update(EffectSlotHost& host, Player& player) {
    if (!bow || !bow->set)
        originalFaults(0x0038B170, "no bow set");
    const Mtx34& m = bow->set->res->matrices[emitter];
    float at[3] = {m.m[3], m.m[7], m.m[11]};
    at[1] = player.m3D4 + 0.5f;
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
ModelAnim* makeAnim(EffectSlotHost& host) {
    host.actorProfile(host.playerProfileId());
    void* memory = host.allocate(0xA8);
    return memory ? host.makeModelAnim(memory, 1, 1) : nullptr;
}

// The animation's rate: 10 (0x002C11E8 on the stack, then 0x0016898C).
void setRate(EffectSlotHost& host, ModelAnim* anim) { host.setAnimRate(anim, host.makeAnimRate(0, 10, 0)); }

// The update's first step: while the set is alive and the slot not stopped, the animation steps and is applied to the
// set.
void stepAnim(EffectSlotHost& host, EffectSlot& slot, ModelAnim* anim) {
    if (slot.set->alive && slot.m18 == 0) {
        host.stepAnim(anim);
        host.applyAnim(anim, slot.set, 0);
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
    const EffectTable* table = host.effectTable();
    anim = makeAnim(host);
    host.bindAnim(anim, 0, SafeName{"Tornado_Attack"}, table->m424);   // 0x003A5C3C
    host.setAnimRange(anim, -1, -1, 0);
    setRate(host, anim);
    set = makeSet(host, table->m4C);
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
    const EffectTable* table = host.effectTable();
    const uint32_t res = table->m408;
    anim = makeAnim(host);
    host.bindAnim(anim, 0, SafeName{"Boomerang_Wait"}, res);   // 0x003B566C
    host.setAnimRange(anim, -1, -1, 0);
    set = makeSet(host, table->m54);
    setRate(host, anim);
    if (!anim)
        originalFaults(0x003B55CC, "no animation");
    const float start = 0.0f, end = 1.0f;
    for (int32_t i = 0; i < anim->frames; ++i) {
        // sead's Buffer::operator[]: an index past the count is the first frame
        AnimFrame& f = anim->frame[uint32_t(anim->frames) > uint32_t(i) ? i : 0];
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
    const EffectTable* table = host.effectTable();
    host.actorProfile(host.playerProfileId());
    set = makeSet(host, table->m50);
    hook = host.emitterByName(set, SafeName{"hook"});   // 0x003AE618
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
    const EffectTable* table = host.effectTable();
    sets[0] = makeSet(host, table->m44);
    sets[1] = makeSet(host, table->m48);
    set = sets[0];
    keepWords(host);
}

// 0x0039FB94: the sets of the other kinds (2 to 5) faded; the owner's kind's set (the first when the kind is not 2 to
// 5) put on the joint and given the +0x614 object's +0x9C three times.
void EffectSlot6E7FE8::update(EffectSlotHost& host, Player& player) {
    const int32_t kind = owner->m2C;
    for (int32_t k = 2; k <= 5; ++k)
        if (kind != k && sets[k - 2])
            host.fadeEmitterSet(sets[k - 2], 0, 0);
    set = sets[uint32_t(kind - 2) <= 3 ? kind - 2 : 0];
    set->flags |= 0x40000000u;
    set->mtx = *host.jointMatrix94(player.model);
    if (!player.m614)
        originalFaults(0x0039FC28, "no +0x614 object");
    const uint32_t v = player.m614->m9C;
    set->m74 = v;
    set->flags |= 0x40000000u;
    set->m78 = v;
    set->m7C = v;
    host.updateEmitterSet(set);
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
