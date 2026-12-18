// The sound system's three state machines (game/sound/music_machines.h). Each builder fills the defaults of its
// tables, then names each state and sets its handlers, state by state, then enters state 0.
#include "game/sound/music_machines.h"

#include "game/common/not_ported.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace sound {

namespace {

// One state's name and handlers, as a builder sets them.
template <class Owner>
struct StateRow {
    const char* name;
    void (Owner::*enter)();
    void (Owner::*execute)();
    void (Owner::*exit)(int32_t);
};

// The builders' shared steps: the tables (filled with nulls) and the names, then each state's name and handlers in
// turn, then the change to state 0. `faults` are the instructions where the original writes through a null table:
// the enter and execute table, the exit table, and the first state's name (the names are made all at once, so a null
// one faults at the first).
template <class Owner, std::size_t N>
void buildStates(StateMgr<Owner>& state, Owner* owner, const StateRow<Owner> (&rows)[N], uint32_t faultEnter,
                 uint32_t faultExit, uint32_t faultName) {
    state.owner = owner;
    state.allocTables(uint8_t(N), nullptr, nullptr, faultEnter, faultExit);
    state.allocNames(uint8_t(N));
    for (std::size_t i = 0; i < N; ++i) {
        state.setStateName(int32_t(i), sead::SafeString(rows[i].name), faultName);
        state.enter[i] = rows[i].enter;
        state.execute[i] = rows[i].execute;
        state.exit[i] = rows[i].exit;
    }
    state.changeState(0);
}

using M1 = MusicMachine1;
using M2 = MusicMachine2;
using M3 = MusicMachine3;

// 0x00106714's rows: the handler table at 0x006A43D4.
const StateRow<M1> kMachine1Rows[19] = {
    {"cState_Exit", nullptr, &M1::execute0025B618, nullptr},
    {"cState_Normal", nullptr, &M1::execute00259350, nullptr},
    {"cState_Demo", nullptr, &M1::execute0025B614, nullptr},
    {"cState_DungeonEast", nullptr, &M1::execute00259D28, nullptr},
    {"cState_DungeonWind", nullptr, &M1::execute0025A258, nullptr},
    {"cState_DungeonHera", nullptr, &M1::execute00259E44, nullptr},
    {"cState_DungeonCastle", nullptr, &M1::execute0025A668, nullptr},
    {"cState_CastleHyrule", nullptr, &M1::execute0025A4B0, nullptr},
    {"cState_WalkwayHyrule", nullptr, &M1::execute0025A878, nullptr},
    {"cState_WalkwayLowrule", nullptr, &M1::execute0025AC00, nullptr},
    {"cState_ForestSword", nullptr, &M1::execute0025A374, nullptr},
    {"cState_ForestSwordEpilogue", &M1::enter0025AEE8, &M1::execute0025AE88, &M1::exit0025AE8C},
    {"cState_HolyPlace", nullptr, &M1::execute00259800, nullptr},
    {"cState_ZoraSpring", nullptr, &M1::execute00259C6C, nullptr},
    {"cState_WaterFallPre", nullptr, &M1::execute0025A56C, nullptr},
    {"cState_WaterFall", nullptr, &M1::execute00259850, nullptr},
    {"cState_Mountain", nullptr, &M1::execute00259460, nullptr},
    {"cState_Volcano", nullptr, &M1::execute00259388, nullptr},
    {"cState_UnderBridge", nullptr, &M1::execute0025A460, nullptr},
};

// 0x00107018's rows: the handler table at 0x006A36D0.
const StateRow<M2> kMachine2Rows[3] = {
    {"cState_Normal", nullptr, &M2::execute00293F30, nullptr},
    {"cState_PlayerDown", nullptr, &M2::execute00295ABC, nullptr},
    {"cState_PlayerDownResurge", nullptr, &M2::execute00296434, nullptr},
};

// 0x00109E58's rows: the handler table at 0x006A3720.
const StateRow<M3> kMachine3Rows[11] = {
    {"cState_Normal", nullptr, &M3::execute00257A3C, nullptr},
    {"cState_BardSong", nullptr, &M3::execute00257A68, nullptr},
    {"cState_DemoFrameCheck", &M3::enter00258998, &M3::execute002587A8, nullptr},
    {"cState_StaffCredit", &M3::enter00258830, &M3::execute002583E4, nullptr},
    {"cState_Race", &M3::enter00257E5C, &M3::execute0025915C, nullptr},
    {"cState_KinSta", &M3::enter0025825C, &M3::execute00257A38, nullptr},
    {"cState_EventZora", &M3::enter00258778, &M3::execute0025808C, nullptr},
    {"cState_DungionCastle", nullptr, &M3::execute002585A0, nullptr},
    {"cState_EventTriforce", nullptr, &M3::execute0025862C, nullptr},
    {"cState_BossMediumGanon2nd", &M3::enter00258B2C, &M3::execute00258890, nullptr},
    {"cState_BossMediumGanon2ndEvent", &M3::enter00258C68, &M3::execute00258B6C, nullptr},
};

// Where a builder's first name read faults when the names had no room: in 0x0010BEC4, or in 0x00107018's inlined copy.
constexpr uint32_t kNameFault = 0x0010BEE4;
constexpr uint32_t kMachine2NameFault = 0x001075C4;

}  // namespace

// 0x00109E58
MusicMachine3::MusicMachine3(MusicMachine2* owner_) : owner(owner_) {
    buildStates(state, this, kMachine3Rows, 0x00109F40, 0x00109F84, kNameFault);
}

// 0x00109DE4
void MusicMachine3::reset() {
    m38 = 0;
    m3C = 0;
    m40 = -1;
    for (uint32_t& w : m44)
        w = 0;
    m60 = 1;
    m62 = 0x8000;
    for (uint8_t& b : m64)
        b = 0;
    state.changeState(0);
}

void MusicMachine3::enter00258998() { notPorted(0x00258998); }
void MusicMachine3::enter00258830() { notPorted(0x00258830); }
void MusicMachine3::enter00257E5C() { notPorted(0x00257E5C); }
void MusicMachine3::enter0025825C() { notPorted(0x0025825C); }
void MusicMachine3::enter00258778() { notPorted(0x00258778); }
void MusicMachine3::enter00258B2C() { notPorted(0x00258B2C); }
void MusicMachine3::enter00258C68() { notPorted(0x00258C68); }
void MusicMachine3::execute00257A3C() {}   // 0x00257A3C: does nothing
void MusicMachine3::execute00257A68() { notPorted(0x00257A68); }
void MusicMachine3::execute002587A8() { notPorted(0x002587A8); }
void MusicMachine3::execute002583E4() { notPorted(0x002583E4); }
void MusicMachine3::execute0025915C() { notPorted(0x0025915C); }
void MusicMachine3::execute00257A38() {}   // 0x00257A38: does nothing
void MusicMachine3::execute0025808C() { notPorted(0x0025808C); }
void MusicMachine3::execute002585A0() { notPorted(0x002585A0); }
void MusicMachine3::execute0025862C() { notPorted(0x0025862C); }
void MusicMachine3::execute00258890() { notPorted(0x00258890); }
void MusicMachine3::execute00258B6C() { notPorted(0x00258B6C); }

// 0x00107018
MusicMachine2::MusicMachine2() : root(1.0f, 0) {
    machines.allocBuffer(8);
    machines.constructAll(8, this);
    for (sead::OffsetList& l : lists)
        l.offset = 0;
    for (int32_t i = 0; i < machines.size(); ++i) {
        MusicMachine3* m = machines.at(i);
        m->reset();
        lists[4].pushBack(&m->node);
    }
    ramps.allocBuffer(4);
    ramps.constructAll(4, 1.0f);
    nodes.allocBuffer(3);
    nodes.constructAll(3, 1.0f, uint8_t(2));
    for (int32_t i = 0; i < nodes.size(); ++i)
        root.addChild(nodes.at(i));
    buildStates(state, this, kMachine2Rows, 0x001074D4, 0x00107514, kMachine2NameFault);
    delegates[0] = sead::Delegate<MusicMachine2>(this, &MusicMachine2::call002960B4);
    delegates[1] = sead::Delegate<MusicMachine2>(this, &MusicMachine2::call0029699C);
    delegates[2] = sead::Delegate<MusicMachine2>(this, &MusicMachine2::call002968E0);
    delegates[3] = sead::Delegate<MusicMachine2>(this, &MusicMachine2::call00296844);
}

void MusicMachine2::execute00293F30() {}   // 0x00293F30: does nothing
void MusicMachine2::execute00295ABC() { notPorted(0x00295ABC); }
void MusicMachine2::execute00296434() { notPorted(0x00296434); }
void MusicMachine2::call002960B4() { notPorted(0x002960B4); }
void MusicMachine2::call0029699C() { notPorted(0x0029699C); }
void MusicMachine2::call002968E0() { notPorted(0x002968E0); }
void MusicMachine2::call00296844() { notPorted(0x00296844); }

// 0x00106714
MusicMachine1::MusicMachine1(uint32_t address3ds) : part78(address3ds + 0x78) {
    reverb = game_new<EffectHolder>();
    reverbParams = game_new<ReverbParams>();
    delay = game_new<EffectHolder>();
    delayParams = game_new<DelayParams>();
    buildStates(state, this, kMachine1Rows, 0x00106854, 0x00106894, kNameFault);
    for (uint32_t& w : m58)
        w = 0;
}

// 0x0025B324
void MusicMachine1::setUpEffects() {
    if (mD8)
        return;
    fxHeap = sead::ExpHeap::create(0x34800, "SoundFxHeap", nullptr, 1, false);
    if (fxHeap)
        startEffects();
    mD8 = 1;
}

// 0x0025B1B4
void MusicMachine1::startEffects() {
    if (!fxHeap)
        return;
    fxHeap->freeAll();
    if (!reverbParams)
        originalFaults(0x0025B1E4, "no reverb parameters");
    DspReverbParameter& r = reverbParams->p;
    r.earlyMs = 5;
    r.fusedMs = 1200;
    r.preDelayMs = 15;
    r.coloration = 0.5f;
    r.damping = 0.75f;
    r.filterSizes = nullptr;
    r.earlyGain = 0.8f;
    r.fusedGain = 0.9f;
    r.highPass = 0;
    if (!reverb)
        originalFaults(0x00493BF4, "no reverb holder");
    if (makeEffect(*reverb, 5, reverbParams, fxHeap) && reverb->requiredMemSize() <= 0x34800)
        SoundSystem::sInstance->appendEffect(0, reverb, fxHeap);
    if (!delayParams)
        originalFaults(0x0025B28C, "no delay parameters");
    DspDelayParameter& d = delayParams->p;
    d.delayMs = 0x104;
    d.feedback = 0.6f;
    d.damping = 0.6f;
    d.surround = 1;
    if (!delay)
        originalFaults(0x00493CD4, "no delay holder");
    if (!makeEffect(*delay, 6, delayParams, fxHeap))
        return;
    const uint32_t need = delay->requiredMemSize();
    if (need > fxHeap->getFreeSize())
        return;
    SoundSystem::sInstance->appendEffect(1, delay, fxHeap);
}

void MusicMachine1::execute0025B618() {}   // 0x0025B618: does nothing
void MusicMachine1::execute00259350() {}   // 0x00259350: does nothing
void MusicMachine1::execute0025B614() {}   // 0x0025B614: does nothing
void MusicMachine1::execute00259D28() { notPorted(0x00259D28); }
void MusicMachine1::execute0025A258() { notPorted(0x0025A258); }
void MusicMachine1::execute00259E44() { notPorted(0x00259E44); }
void MusicMachine1::execute0025A668() { notPorted(0x0025A668); }
void MusicMachine1::execute0025A4B0() { notPorted(0x0025A4B0); }
void MusicMachine1::execute0025A878() { notPorted(0x0025A878); }
void MusicMachine1::execute0025AC00() { notPorted(0x0025AC00); }
void MusicMachine1::execute0025A374() { notPorted(0x0025A374); }
void MusicMachine1::enter0025AEE8() { notPorted(0x0025AEE8); }
void MusicMachine1::execute0025AE88() {}   // 0x0025AE88: does nothing
void MusicMachine1::exit0025AE8C(int32_t) { notPorted(0x0025AE8C); }
void MusicMachine1::execute00259800() { notPorted(0x00259800); }
void MusicMachine1::execute00259C6C() { notPorted(0x00259C6C); }
void MusicMachine1::execute0025A56C() { notPorted(0x0025A56C); }
void MusicMachine1::execute00259850() { notPorted(0x00259850); }
void MusicMachine1::execute00259460() { notPorted(0x00259460); }
void MusicMachine1::execute00259388() { notPorted(0x00259388); }
void MusicMachine1::execute0025A460() { notPorted(0x0025A460); }

}  // namespace sound
}  // namespace albw
