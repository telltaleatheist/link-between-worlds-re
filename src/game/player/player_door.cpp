// Link put where he comes into a stage (player.h), decompiled by hand: everything of his set back, the state he arrives in, and his
// hearts given and taken. With them the invincible Link's light and sound. docs/link.md, "Put at his door".
#include <algorithm>
#include <cfloat>
#include <initializer_list>
#include <variant>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/app/engine_singleton.h"
#include "game/app/resource_root.h"
#include "game/app/streetpass.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/model_instance.h"
#include "game/player/link_walk.h"
#include "game/player/effect_slots.h"
#include "game/player/hit_receiver.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"
#include "game/sead/heap.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"

namespace albw {

namespace {

// FIX (A), here and at each originalFaults below: a read or write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something Link needs as he comes in is not there: used through null");
    return *object;
}

constexpr float kUp[3] = {0.0f, 1.0f, 0.0f};    // sead's Vector3f::ey (0x007A923C)
constexpr uint32_t kFlag09 = 0x09, kFlagFB = 0xFB;   // the save's
constexpr int32_t kStaminaScroll = 0x26;        // his item that makes the gauge longer
constexpr int32_t kMostHearts = 0x50;           // twenty, in quarters

void copy(float to[3], const float from[3]) {
    for (int i = 0; i < 3; ++i)
        to[i] = from[i];
}

// The two kinds where what he loses is counted for StreetPass; his hearts are full as he comes in.
bool inBattle(const Room& room) { return room.kind == 7 || room.kind == 0x25; }

const Room& roomNow(uint32_t at) { return there(Object00709DF8::sInstance, at).room; }

// 0x004B083C, or the engine's +0x25 set: behind the title and the file select, and in the demos.
bool gameNotPlayed(uint32_t at) { return object00709DF8Is8Or26() || there(EngineSingleton::sInstance, at).m25 != 0; }

// `value` brought nearer to `goal` by 0.15 of the way, 0.05 at least. (Of these compares le alone holds for what is not a number.)
void approach(float& value, float goal) {
    float step = (goal - value) * 0.15f;
    if (albw_fcmp_le(step, 0.0f))
        step = -step;
    if (albw_fcmp_gt(0.05f, step))
        step = 0.05f;
    else if (albw_fcmp_gt(step, FLT_MAX))
        step = FLT_MAX;
    if (albw_fcmp_gt(goal, value)) {
        const float next = value + step;
        value = !albw_fcmp_ge(next, goal) && albw_fcmp_le(value, next) ? next : goal;
    } else if (albw_fcmp_gt(value, goal)) {
        const float next = value - step;
        value = !albw_fcmp_ge(goal, next) && albw_fcmp_le(next, value) ? next : goal;
    }
}

}  // namespace

// 0x001DB8D8, which runs on into 0x001DB8E0
void Object00711010::putLink(Object00711010* self, const float place[3], uint32_t way) {
    there(there(self, 0x001DB8D8).m14, 0x001DB8F8).putAtDoor(place, way);
}

// 0x004C69DC
void StreetPassPlay::heartsLost(StreetPassPlay* self, uint16_t quarters) {
    StreetPassPlay5B0* const battle = there(self, 0x004C69DC).m5B0;
    if (!battle)
        return;
    battle->m34 += quarters;
    if (quarters)
        battle->mark(0x2D);
}

// 0x002E2074
void StreetPassPlay5B0::mark(uint32_t number) {
    if (number < 0x32)
        there(m7C, 0x002E208C).m24[number >> 5] |= 1u << (number & 31);
}

// 0x004E9BEC, which runs on into 0x001507D8
void sound::SoundSystem::startOnPlayer(SoundSystem* self, const sead::SafeString& name, Part10A464* record) {
    if (player::Player* const link = there(self, 0x004E9BEC).player)
        startActorSound(link, name, record);
}

// 0x0028BFC0
void LinkModel::place(const float matrix[12], const float scale[3]) {
    display::ModelInstance& body = there(instance, 0x0028BFD0);
    body.flags |= 0x40000000;
    for (int i = 0; i < 12; ++i)
        body.matrix80[i] = matrix[i];
    copy(body.scale, scale);
}

namespace player {

// --- his small parts ---

// 0x00537C14
uint32_t PlayerItems::inBottle(int32_t item) const {
    if (uint32_t(item - 0x12) > 4 || m28[item] == 0)
        return 14;
    return mDC[item - 0x12];
}

// 0x00537B18: how good his item `item` is; 6 for none, and for a number that has no level. FIX (A): past those the original reads on.
int32_t PlayerItems::levelOf(int8_t item) const {
    if (item < 0 || item == kItems)
        return 6;
    if (item > kItems)
        originalFaults(0x00537B28, "an item past those Link can have");
    return m28[item];
}

// 0x002D4434
void ButtonSlot::check() {
    if (m05 >= 0 && there(player, 0x00537B28).part40C.levelOf(m05) == 0)
        m05 = -1;
}

// 0x001FE4C0
void PlayerContacts::forget() {
    m3BA4 = 0;
    m3BA8 = -1;
}

// 0x002D3C74
void PlayerPart5F8::reset() {
    m10 = (m38 ? 15.0f : 10.0f) * 60.0f;
    m14 = 1.0f;
    m18 = m1C = m20 = 0;
    m24 = 0.0f;
    m30[0] = m30[1] = 0.0f;
    m39 = 0;
}

// 0x002D3B28
void PlayerPart5F8::setLong(bool on) {
    m38 = on;
    m10 = (on ? 15.0f : 10.0f) * 60.0f;
}

// 0x0031E2D0
void PlayerPart5FC::reset() {
    m18 = m1C = m20 = m2C = 0;
    m24 = m28 = m30 = m34 = 0.0f;
}

// 0x002D12B4
void PlayerPart618::enter() {
    m30 = 0;
    copy(m20, place);
    m2D = m2C;
    m2C = there(part, 0x0053F758).lookedAt(place);
}

// --- his hearts ---

// 0x00149BD4 on +0x598
void Player::addHearts(int32_t quarters) {
    if (quarters == 0)
        return;
    const int32_t sum = quarters + m598;
    m598 = uint8_t(sum < 0 ? 0 : sum > m599 ? m599 : sum);
}

// 0x001DD48C. The last thing it is given is handed on and never read.
bool Player::giveHearts(int32_t quarters) {
    if (m598 == 0 || m6C1 != 0)
        return false;
    if (quarters < 0 && inBattle(roomNow(0x001DD4D0))) {
        const int32_t asked = int32_t(0u - uint32_t(quarters));   // the least there is stays below 0
        const int32_t lost = asked > m598 ? m598 : asked;
        if (lost > 0 && StreetPassMgr::sPlay)
            StreetPassPlay::heartsLost(static_cast<StreetPassPlay*>(StreetPassMgr::sPlay), uint16_t(lost));
    }
    addHearts(quarters);
    return true;
}

// --- the state he arrives in ---

// 0x0052EE58
bool Player::inRsPlace() {
    const Room& room = roomNow(0x0052EE60);
    return (room.kind == 0x2F && room.number == 3) || (room.kind == 1 && room.number == 0x25);
}

// 0x0052E454
bool Player::nothingUnder(const float at[3], float reach, bool more) const {
    static constexpr float kAbove[3] = {0.0f, 0.05f, 0.0f};
    float from[3], down[3], to[3];
    vec3_add(from, at, kAbove);
    vec3_scale(down, kUp, reach);
    vec3_sub(to, at, down);
    LineQuery query;
    query.number = m2CC;
    query.mask = more ? 0x5BF : 7;
    query.to = to;
    query.from = from;
    return (gPlayerParts.line(query, 0xF) ^ 1) != 0;
}

// 0x0053F758, which runs on into the action's slot +0x24
uint8_t StateMachine::lookedAt(float out[3]) {
    const int32_t kind = int32_t(there(slot, 0x0053F75C).index()) - 1;
    const StateAction& now = action();
    // The kinds that aren't ported, but for those with nothing of their own to look at: 1, 7, 9, 16 and 23.
    static constexpr uint32_t kLooks[25] = {0, 0x00556FA4, 0, 0, 0, 0, 0, 0x005573B8, 0, 0x00546730, 0, 0, 0,
                                            0, 0,          0, 0x00546F18, 0, 0, 0, 0, 0, 0, 0x0055B848, 0};
    if (const auto* const stage = std::get_if<StageAction>(slot)) {   // 0x0055E648
        if (current == 0x58 && stage->mE4 != 0) {   // StageIn, walking
            copy(out, stage->m70);
            return 3;
        }
        copy(out, now.position);
        return current >= 0x5C && current <= 0x5E ? 2 : 0;   // StageOut to StageOutTornade
    }
    if (const auto* const demo = std::get_if<SceneAction>(slot)) {   // 0x00546CC0
        copy(out, current >= 0x89 && current <= 0x8D ? demo->m100 : now.position);   // BroomRide to BroomLandA
        return 0;
    }
    if (auto* const wait = std::get_if<WaitAction>(slot))
        return waitLooks(*wait, out);
    if (kLooks[kind] != 0)
        notPorted(kLooks[kind]);
    copy(out, now.position);
    switch (kind) {
    case 2:   // 0x0054D130: SwordWalk from its 45th frame on, SwordRolling and SwordSpecialRolling
        return (current == 0x2C && frames >= 45) || current == 0x2E || current == 0x2F ? 8 : 0;
    case 3: {   // 0x005538D4: his shield up, but in two kinds of room
        const int8_t room = roomNow(0x005538DC).kind;
        return room == 7 || room == 0x25 ? 0 : 5;
    }
    case 4:    // 0x00557208: FireShot
        return 5;
    case 5:    // 0x0053EEEC: the bow
    case 11:   // 0x00559304: the hookshot
    case 12:   // 0x005572E0: the Sand Rod
    case 24:   // 0x00537C98: the baseball game
        return 4;
    default:   // 0x005467C0, and 0x005534AC, 0x00547020, 0x0055B768 and 0x00553584, which do as it does
        return 0;
    }
}

// 0x003647C4
template <>
void StandInAction<1>::pose() {
    static constexpr float kOnes[3] = {1.0f, 1.0f, 1.0f};
    const int16_t state = machine->current;
    if ((state == 0x22 && mD6 != 0) || ((state == 0x23 || state == 0x26) && mD7 != 0))
        there(there(player, 0x0036480C).model, 0x0028BFC8).place(mA4, kOnes);
}

// 0x0028F370
void StateMachine::arrive() {
    const auto byte = [this](uint32_t at) -> uint8_t& { return mBC[at - 0xBC]; };
    if (gameNotPlayed(0x0028F394))
        byte(0xBC) = 0;
    const bool demo = object00709DF8Is8Or26();
    there(display::PostEffectHolder::sInstance, 0x0028F3B0).m5C = demo;
    if (byte(0xBF) != 0)
        byte(0xBE) = 1;

    const Room& room = roomNow(0x0028F3CC);
    bool dungeon = room.kind == 2 || room.kind == 3;
    if ((room.kind == 2 && room.number == 6) || (room.kind == 3 && room.number == 4) ||
        (room.kind == 2 && room.number == 0xB && there(Object0070B728::sInstance, 0x00584BB0).flag(kFlagFB)))
        dungeon = false;
    byte(0xC9) = dungeon;

    mD4 = nullptr;
    resetM20();
    const int16_t was = current;
    byte(0xC1) = byte(0xC2) = byte(0xCC) = byte(0xCE) = byte(0xCF) = 0;
    byte(0xC4) = byte(0xC7) = byte(0xCD) = byte(0xD0) = 1;
    m161 = 0;
    if (was != 0x58) {
        there(slot, 0x002D55D8);
        requestState(action(), arrival(room));
        changeState();
        clearRequest(action());
    }

    if (room.kind == 0 && room.number == 0x2A)
        there(player, 0x001DD494).giveHearts(kMostHearts);
    const auto isOneOf = [&room](std::initializer_list<int32_t> numbers) {
        return std::find(numbers.begin(), numbers.end(), room.number) != numbers.end();
    };
    byte(0xD0) = !(room.kind == 0 ? isOneOf({2, 0xF, 0x11, 0x24}) : room.kind == 1 && isOneOf({8, 0x11, 0x1A}));

    LinkModel& body = there(model, 0x0028D7B4);
    body.upper.endFade();
    body.lower.endFade();
    m9C = 1.0f;
    mA0 = mAC = 0.0f;
    mA4 = mA8 = 0;
    mB0 = 0;
    mB4 = mB8 = 0.5f;
    m5C = 0;   // 0x003772FC
}

// 0x0028F4A4 to 0x0028F684: the state the one he was in, and then the place, ask for.
uint32_t StateMachine::arrival(const Room& room) {
    uint32_t to = 0x58;   // StageIn
    switch (current) {
    case 0x5D: to = 0x59; break;   // StageOutFalling: StageInFalling
    case 0x5E: to = 0x5B; break;   // StageOutTornade: StageInTornadeJump
    case 0x62: to = 0x61; break;   // UraOmoteOut: UraOmoteIn
    case 0x63: to = 0x65; break;   // StairUpOut: StairUpIn
    case 0x64: to = 0x66; break;   // StairDownOut: StairDownIn
    case 0x83: to = 0x84; break;   // WarpHoleOut: WarpHoleIn
    case 0x85: to = 0x86; break;   // WarpFloorOut: WarpFloorIn
    case 0x87: to = 0x88; break;   // WarpSagesOut: WarpSagesIn
    case 0x8B: to = 0x8C; break;   // BroomTransferOut: BroomTransferIn
    default: break;
    }
    if (m164 == 5 && m168 == 9 && current != 0x5D && current != 0x62 && current != 0x8B)
        to = 0x84;
    if (current == 0x89) {   // BroomRide
        to = 0x8C;
        there(player, 0x0028F548).m6BC = 0;
    }
    if (current == 0x5C) {   // StageOut
        const auto* const out = slot ? std::get_if<StageAction>(slot) : nullptr;
        if (there(out, 0x0028F5BC).m89 != 0)   // he swam out
            to = 0x5A;
    }
    if (current == 0x22) {   // DamageGrab
        const Player& him = there(player, 0x0028F5E0);
        if (him.nothingUnder(him.m3D0, 1.0f, true))
            to = 0x59;
    }
    if (room.kind == 4 && room.number == 0x11 && room.m08 == 7)
        to = 0x66;
    if (room.kind == 2 && room.number == 0xA && room.m08 == 0)
        to = 0x58;
    if (Player::inRsPlace()) {
        const int8_t item = there(player, 0x0028F664).m694[2].m05;
        m160 = item >= 7 && item <= 10 ? uint8_t(item) : 0x17;
        to = 0xAD;   // RSStart
    }
    return to;
}

// 0x00377308
void StateMachine::countHeartsGone(uint32_t busy) {
    if (busy != 0)
        return;
    if (!there(m58, 0x0052E8A0).noHearts()) {
        m5C = 0;
        return;
    }
    if (int32_t(++m5C) >= 150)
        m58->backToSafeGround(0);
}

// 0x0028FE68
void StateMachine::stepShine() {
    spring_step(reinterpret_cast<uint8_t*>(&m9C), 1.0f, 0.08f, 0.7f);
    ++mA4;
    ++mA8;
    const PlayerPart604::Ground& ground = there(m1C, 0x0028FEB4).ground;
    const float deep = (ground.m04 & 2) != 0 && ground.kind == 0xC ? -0.25f : 0.0f;
    mAC = albw_vfp_mla(mAC, deep - mAC, 0.1f);

    Player& him = there(player, 0x0028FEF8);
    if (mB0 != 0) {
        if (albw_fcmp_eq(there(him.m5F8, 0x0028FEFC).m10, 0.0f))
            mB0 = 0;
        else
            sound::SoundSystem::startOnPlayer(sound::SoundSystem::sInstance, sead::SafeString("SE_PL_INVINCIBILITY"), nullptr);
    }
    there(him.model, 0x0028C504).glow(mB0 != 0);
    there(him.m5F8, 0x0028FF5C).m39 = mB0;
    if (him.m6C1 != 0)
        mB0 = 0;

    mB8 = 0.5f;
    switch (him.model->upper.number) {
    case 0x9E: case 0x9F: case 0xA0: case 0xA1: case 0xA2: case 0xAB: case 0xAC: mB8 = 0.0f; break;
    default: break;
    }
    const Room& room = roomNow(0x0028FFC0);
    if (room.kind == 2 && room.number == 0 && !there(Object0070B728::sInstance, 0x00584BB0).flag(kFlag09))
        mB8 = 0.0f;
    approach(mB4, mB8);
}

// --- he himself ---

// 0x001DB8E0
void Player::putAtDoor(const float place[3], uint32_t way) {
    if (m6BE != 0) {   // his items' models were read again
        const sead::ScopedCurrentHeapSetter current(there(ResourceRoot::sInstance, 0x001E1ED4).m1950.heap);
        display::ModelInstance::sShadowMode = 1;
        for (EffectSlot* const slot : m630)
            there(slot, 0x001DB948).create(gameSlotHost());
        display::ModelInstance::sShadowMode = -1;
    }

    if (inBattle(roomNow(0x001DB990))) {
        addHearts(m599 - m598);
    } else if (m598 == 0 && m6C8 != 0 && there(m614, 0x001DB9E4).current != 0x28) {   // DamageSceneChange
        const int32_t half = m599 >> 3;
        addHearts((half < 3 ? 3 : half) * 4);
    }
    m6C8 = 0;
    for (ButtonSlot& button : m694)
        button.check();

    StateMachine& machine = there(m614, 0x001DBA48);
    if (machine.current != 0x28) {
        copy(m368, place);
        copy(m3D0, place);
        m3E8 = way;
    } else {
        const float* const good = there(m604, 0x001DBA90).good.at;
        copy(m368, good);
        copy(m3D0, good);
        m3E8 = 0;
    }
    m3DC[0] = m3DC[1] = m3DC[2] = 0.0f;

    if (machine.current != 0x61 && machine.current != 0x62) {   // 0x005401C8: not through a fissure
        m59C[3] = 1.0f;
        m5AC.reset();
        there(m5F4, 0x001FE4D4).forget();
    }
    m620 = 0;
    m6BB = 0;
    m6BC = 1;
    there(m5F8, 0x002D3C74).reset();
    there(m5FC, 0x0031E2D4).reset();
    there(m604, 0x00340718).enter();
    there(m608, 0x00361C48).step();
    machine.arrive();
    there(m618, 0x002D12BC).enter();

    LinkModel& body = there(model, 0x0028C038);
    body.setShown(0);
    m604->showPainting(0);
    for (EffectSlot* const slot : m630)
        if (slot)
            slot->show(gameSlotHost(), 0);
    body.mAC = 0;
    body.lookAt(false, m3D0, 0.1f, 0.5f);
    ready();
    m6B9 = m6BA = 1;
    body.setShown(1);
    m6BD = m6C1 = 0;
    m6D0 = 1.0f;
    m720 = -9999.0f;
    m724 = 0.0f;
    m6C3 = m6C4 = m6C5 = m6C6 = m6C7 = 0;
    m71C = m3E8;
    m5F8->setLong(part40C.m28[kStaminaScroll] != 0);

    if (gameNotPlayed(0x001DBC28)) {
        there(machine.slot, 0x002D55D8);
        requestState(machine.action(), 0x90);   // DemoNoMainGame
        gPlayerParts.stepMachine(machine, m608, 1);
    } else {
        showSecond(1);
    }
}

}  // namespace player

// 0x0028C920
void LinkModel::lookAt(bool on, const float at[3], float pull, float keep) {
    mCA = on;
    copy(mD0, at);
    m11C[0] = pull;
    m11C[1] = keep;
    if (on)
        mCB = 1;
}

}  // namespace albw
