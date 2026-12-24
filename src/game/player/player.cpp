// Link himself (player.h), decompiled by hand: how he is made with all his parts, and how he is taken out.
#include "game/common/way_math.h"
#include "game/player/player.h"

#include <new>

#include "game/actor/actor_shadow.h"
#include "game/collision/collision_mgr.h"
#include "game/graphics/model_instance.h"
#include "game/common/not_ported.h"
#include "game/player/effect_slots.h"
#include "game/player/hit_receiver.h"
#include "game/player/link_models.h"
#include "game/player/player_model.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"
#include "game/sead/heap.h"
#include "game/sound/sound_system.h"

namespace albw {

namespace {

constexpr uint32_t kPlayer = 32;   // [0x006930E0]: his kind

template <class T>
T& there(T* object, uint32_t at) {   // FIX (A): docs/fixes.md
    if (!object)
        originalFaults(at, "something Link is made of or with is not there: used through null");
    return *object;
}

// `new T(args, its place on the 3DS)` in the current heap; null without room.
template <class T, class... Args>
T* newAt(Args&&... args) {
    void* const block = sead::allocFromCurrentHeap(T::k3dsSize, sizeof(T));   // 0x0010BAB4
    return block ? new (block) T(static_cast<Args&&>(args)..., sead::Heap::address3ds(block)) : nullptr;
}

// The same of a class with no size of its own on the 3DS.
template <class T, class... Args>
T* newOf(uint32_t size, Args&&... args) {
    void* const block = sead::allocFromCurrentHeap(size, sizeof(T));
    return block ? new (block) T(static_cast<Args&&>(args)...) : nullptr;
}

}  // namespace

// 0x003614CC
void Object0070FB60::createInstance(sead::Heap* heap) {
    if (sInstance)
        return;
    void* const block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Object0070FB60));   // 0x0010CEE0
    if (!block) {
        sSingletonDisposer_ = nullptr;
        return;
    }
    auto* const made = new (block) Object0070FB60(heap, sead::Heap::address3ds(block));
    sSingletonDisposer_ = &made->singletonDisposer;
    sInstance = made;
}

void Object0070FB60::deleteSingleton_() { sInstance = nullptr; }

// 0x003613F0
void Object0070FB60::setUp(Object0070FB60* self, player::Player* player, player::StateMachine* machine) {
    Object0070FB60& link = there(self, 0x003613FC);
    link.m10 = player;
    link.m14 = machine;
    link.m18 = there(player, 0x00361404).m604;
    link.m1C = player->m3D0;
    link.m20 = player->m3DC;
    link.m24 = &player->m3E8;
    link.m28 = &player->m5AC;
    link.m2C = &player->m620;
}

// 0x005182D0. An empty entry of his kind; what is made is kept if it is of the class of actors with a place (0x006F5D5C, which
// every one the maker gives is).
void Object00711010::makeLink(Object00711010* self) {
    Placement record;
    record.profile = actorProfile(kPlayer);
    Actor* const made = Object00706E20::spawnActor(Object00706E20::sInstance, record, 0);
    there(self, 0x00518384).m14 = dynamic_cast<player::Player*>(made);
}

// 0x00518488
void Object00711010::leaveLink(Object00711010* self) { player::Player::stand(there(self, 0x00518488).m14); }

// 0x0028BF6C
void LinkModel::giveEffects(LinkModel* self, ActorEffects* effects, EffectLinkArg& arg) {
    LinkModel& model = there(self, 0x0028BF80);
    model.upper.effects = effects;
    model.lower.effects = effects;
    effects->model = model.instance;
    display::ModelInstance& instance = there(model.instance, 0x0028BFA8);
    arg.matrix = instance.matrixB0;
    instance.flags |= 0x40000000;
    arg.scale = instance.scale;
}

namespace player {

PlayerParts gPlayerParts = {
    [](StateMachine& machine, HitReceiver* hits, uint32_t busy) { machine.update(hits, busy); },
    [](StateMachine& machine) { machine.updateCE(); },
    [](StateMachine& machine) -> int32_t { return machine.stateKind(); },
    [](StateMachine& machine, float* place) -> uint8_t { return machine.lookedAt(place); },
    [](PlayerPart604& moves, bool state2, bool) { moves.step(state2); },
    [](Player& player) { player.ready(); },
    [](float out[3], const float way[3], const float to[3], float a, float b, int32_t) { way_held(out, way, to, nullptr, a, b); },
    [](Player& player, const float* place, float reach, int32_t more) -> bool { return player.nothingUnder(place, reach, more != 0); },
    [](const LineQuery& query, int32_t layers) -> int32_t { return CollisionMgr::line(CollisionMgr::sInstance, query, uint32_t(layers)); },
};

// --- his small parts ---

// 0x00255D48
void PlayerItems::setUp(Player* owner) {
    *this = PlayerItems();
    m00 = owner;
    m21 = 1;
    for (int32_t& item : m28)
        item = 2;
    m28[0x1D] = 0;
    m28[0x26] = 0;
    m28[0x1E] = 3;
    m28[0] = 3;
    static constexpr uint32_t kFirst[5] = {8, 9, 10, 3, 4};
    for (int i = 0; i < 5; ++i)
        mDC[i] = kFirst[i];
    mF0 = 999;
}

// 0x001E45E0
void WallWay::reset() {
    for (uint8_t& b : m00)
        b = 0;
    m04 = 1.0f;
    m08[0] = m08[1] = 0.0f;
    m08[2] = 1.0f;
    m14 = 0;
}

// 0x002D4404
void ButtonSlot::setUp(Player* owner, int8_t i) {
    player = owner;
    number = i;
    switch (i) {
    case 0: m05 = 0; break;
    case 1: m05 = -1; break;
    case 2: m05 = 8; break;
    default: break;
    }
}

// --- him ---

// 0x0060456C
Actor* Player::make(const Placement& record) { return newOf<Player>(k3dsSize, record); }

// 0x001DEA54
Player::Player(const Placement& record_) : Actor006F64F4(record_) {
    part40C.setUp(this);
    m598 = m599 = 0x34;   // 0x00149D2C: thirteen hearts
    m59C[3] = 1.0f;
    m5AC.reset();

    m5F4 = newOf<PlayerContacts>(PlayerContacts::k3dsSize);
    m5F8 = newAt<PlayerPart5F8>();
    m5FC = newAt<PlayerPart5FC>(gameSlotHost(), this);
    model = newAt<LinkModel>();
    m604 = newAt<PlayerPart604>(this);
    m608 = newAt<HitReceiver>(this);
    m610 = newOf<PlayerPart610>(PlayerPart610::k3dsSize, this);
    m614 = newAt<StateMachine>(gameHost(), this);
    m618 = newAt<PlayerPart618>(m614);
    if (void* const block = sead::allocFromCurrentHeap(SlitImage::k3dsSize, sizeof(SlitImage)))
        m61C = new (block) SlitImage(gameSlotHost(), there(there(Object00711010::sInstance, 0x001DEBEC).models, 0x002D4C78));

    m71C = m3E8;
    m2E0 |= 2;
    Object0070B728::listen(Object0070B728::sInstance, told2E4);   // 0x004ECF6C
    for (int8_t i = 0; i < 3; ++i)
        m694[i].setUp(this, i);

    Object0070FB60::createInstance(nullptr);
    Object0070FB60::setUp(Object0070FB60::sInstance, this, m614);

    m60C = ActorShadow::make(there(profile, 0x0054D8D0), this, 0);

    makeSlots();
    sound::SoundSystem::setPlayer(sound::SoundSystem::sInstance, this);
}

// The end of 0x001DEA54: his effect slots, in its order.
void Player::makeSlots() {
    using Joint = EffectSlotJoint;
    using Kind = EffectSlotJoint::Kind;
    PlayerItems* const items = &part40C;
    const auto joint = [&](uint32_t at, uint32_t size, Kind kind) { slotAt(at) = newOf<Joint>(size, items, kind); };

    slotAt(0x630) = newOf<EffectSlot6E6CF0>(0x2C, items);
    joint(0x634, 0x1C, Kind::Slot634);
    joint(0x638, 0x1C, Kind::Slot638);
    joint(0x63C, 0x1C, Kind::Slot63C);
    joint(0x640, 0x1C, Kind::Bow);
    if (auto* const arrow = newOf<EffectSlot6E6CA0>(0x30, items)) {
        EffectSlot* const bow = slotAt(0x640);
        arrow->bow = bow && bow->isType(Joint::type(Kind::Bow)) ? bow : nullptr;
        slotAt(0x644) = arrow;
    }
    joint(0x648, 0x1C, Kind::Hammer);
    slotAt(0x64C) = newOf<EffectSlot6E893C>(0x20, items);
    slotAt(0x650) = newOf<EffectSlot6E8F7C>(0x20, items);
    slotAt(0x654) = newOf<EffectSlot6E9904>(0x20, items);
    slotAt(0x658) = newOf<EffectSlot6E7FE8>(0x2C, items);
    slotAt(0x65C) = newOf<EffectSlotLamp>(0x60, items);
    joint(0x660, 0x1C, Kind::Slot660);
    slotAt(0x664) = newOf<EffectSlotBottle>(0x20, items);
    joint(0x668, 0x1C, Kind::Slot668);
    joint(0x66C, 0x1C, Kind::Slot66C);
    joint(0x670, 0x20, Kind::Slot670);
    joint(0x674, 0x20, Kind::Slot674);
    slotAt(0x67C) = newOf<EffectSlotPair>(0x20, items, uint8_t(0));
    slotAt(0x678) = newOf<EffectSlotPair>(0x20, items, uint8_t(1));
    joint(0x680, 0x1C, Kind::Slot680);
    joint(0x680, 0x1C, Kind::Slot680);   // made again: the first is left to the heap
    slotAt(0x684) = newOf<EffectSlotFade>(0x2C, items, uint8_t(1));
    slotAt(0x688) = newOf<EffectSlotFade>(0x2C, items, uint8_t(0));
    joint(0x68C, 0x1C, Kind::Slot68C);
    joint(0x690, 0x1C, Kind::Slot690);
}

// 0x001DF43C
Player::~Player() { sound::SoundSystem::setPlayer(sound::SoundSystem::sInstance, nullptr); }

// 0x001DBEE4
void Player::startEffects() {
    effects.m34 = 0x160;
    effects.m36 = 0xB2;
    EffectLinkArg arg("PlayerObject", this);
    LinkModel::giveEffects(model, &effects, arg);
    arg.lists = 3;
    effects.start(arg, m408);
}

void Player::goAway(int32_t, uint32_t) { notPorted(0x001DB544); }
void Player::told(Object0070B728Part44*) { notPorted(0x001DD334); }
void Player::slot44(int32_t, int32_t) { notPorted(0x001DC804); }

// 0x00292770, which runs on into 0x002927A0
void Player::stand(Player* self) {
    Player& player = there(self, 0x0029277C);
    StateMachine& machine = there(player.m614, 0x0028F7B0);
    there(machine.slot, 0x002D55D8);
    requestState(machine.action(), 0);   // 0x0028F7B0
    gPlayerParts.stepMachine(machine, player.m608, 1);
}

}  // namespace player
}  // namespace albw
