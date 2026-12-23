// Link's own events made (player_events.h), decompiled by hand, and what is small of how they run; the rest stops.
#include "game/player/player_events.h"

#include <new>

#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_holder.h"
#include "game/sead/exp_heap.h"

namespace albw::player {

namespace {

// 0x002E3608 for the group 8. FIX (A): with no effects' holder the original writes through null.
void letGroup8GoOn(bool on) {
    if (!effect::EffectHolder::sInstance)
        originalFaults(0x002E3614, "no effects' holder to stop or start a group of");
    effect::EffectHolder::sInstance->uses[8].flag = on;
}

}  // namespace

// --- something got ---

ItemGotEvent::ItemGotEvent(uint32_t address3ds)
    : CameraEvent(address3ds, 0, 7, 1), heap(sead::ExpHeap::create(0x4000, "GetMdlHeap", nullptr, 1, false)) {
    m12 = 1;
}

void ItemGotEvent::start() {
    CameraEvent::start();
    ending = 0;
    letViewGo = 0;
    toLook = 0;   // the camera waits to be told where
    onStart = nullptr;
    letGroup8GoOn(false);
}

void ItemGotEvent::end() {
    CameraEvent::end();
    letGroup8GoOn(true);
}

// --- the bell ---

BellEvent::BellEvent(uint32_t address3ds) : CameraEvent(address3ds, 0, 1, 1), talk(address3ds + 0x108) {
    using Self = BellEvent;
    static constexpr struct {
        const char* name;
        void (Self::*enter)();
        void (Self::*execute)();
        void (Self::*exit)(int32_t);
    } kRows[kStates] = {{"cState_Wait", nullptr, &Self::executeWait, nullptr},
                        {"cState_UI", &Self::enterUi, &Self::executeUi, nullptr},
                        {"cState_SwingBell", &Self::enterSwingBell, &Self::executeSwingBell, nullptr},
                        {"cState_Warp", &Self::enterWarp, &Self::executeWarp, &Self::exitWarp},
                        {"cState_TakeOff", &Self::enterTakeOff, &Self::executeTakeOff, nullptr},
                        {"cState_End", &Self::enterEnd, &Self::executeEnd, nullptr},
                        {"cState_Miss", &Self::enterMiss, &Self::executeMiss, nullptr}};
    states.owner = this;
    states.allocTables(kStates, nullptr, nullptr, 0x00230234, 0x00230274);   // 0x0010BA78
    states.allocNames(kStates);
    for (int32_t i = 0; i < kStates; ++i) {
        states.setStateName(i, sead::SafeString(kRows[i].name), 0x0010BEE4);   // 0x0010BEC4
        states.enter[i] = kRows[i].enter;
        states.execute[i] = kRows[i].execute;
        states.exit[i] = kRows[i].exit;
    }
    states.changeState(kWait);   // 0x0065EB40
    talk.onCall = &onCalled;
}

bool BellEvent::checkActor(const Actor& actor) { return actor.m2CC == irene || CameraEvent::checkActor(actor); }

void BellEvent::start() { notPorted(0x0022FF2C); }
bool BellEvent::step() { notPorted(0x001661DC); }
void BellEvent::end() { notPorted(0x001660B4); }
void BellEvent::withdrawn() { notPorted(0x0022FFA0); }
void BellEvent::enterUi() { notPorted(0x0022FA14); }
void BellEvent::executeUi() { notPorted(0x0022FFE0); }
void BellEvent::enterSwingBell() { notPorted(0x0022FF04); }
void BellEvent::executeSwingBell() { notPorted(0x0022FE54); }
void BellEvent::enterWarp() { notPorted(0x0022FD8C); }
void BellEvent::executeWarp() { notPorted(0x00230050); }
void BellEvent::exitWarp(int32_t) { notPorted(0x0022FD5C); }
void BellEvent::enterTakeOff() { notPorted(0x0022FE74); }
void BellEvent::executeTakeOff() { notPorted(0x0022FAE8); }
void BellEvent::enterEnd() { notPorted(0x00165E20); }
int32_t BellEvent::called(uint32_t) { notPorted(0x0022FA4C); }

// --- a talk by its number ---

NumberedTalkEvent::NumberedTalkEvent(uint32_t address3ds) : OwnTalkEvent(address3ds, 0, 0xB, 1) {
    ownTalk.onBranch = &onBranched;
    ownTalk.onCall = &onCalled;
}

void NumberedTalkEvent::start() {
    m2D4 = 0;
    m2D5 = 0;
    OwnTalkEvent::start();
}

int32_t NumberedTalkEvent::branch(uint32_t, uint32_t) { notPorted(0x002FCF0C); }
int32_t NumberedTalkEvent::called(uint32_t) { notPorted(0x002FCDE0); }

// --- going down ---

GoingDownEvent::GoingDownEvent(uint32_t address3ds)
    : OwnTalkEvent(address3ds, 0, 0xB, 1), slot(address3ds + 0x2F8, this, &GoingDownEvent::eventChanged) {
    ownTalk.onBranch = &onBranched;
    ownTalk.onCall = &onCalled;
}

void GoingDownEvent::start() { notPorted(0x00502DEC); }
void GoingDownEvent::end() { notPorted(0x00502DB0); }
int32_t GoingDownEvent::branch(uint32_t, uint32_t) { notPorted(0x00502948); }
int32_t GoingDownEvent::called(uint32_t) { notPorted(0x005027FC); }
void GoingDownEvent::eventChanged(Object0070B728Part44*) { notPorted(0x00502B40); }

// --- the seven ---

namespace {

struct EventSize {
    uint32_t size3ds;
    size_t size;
};
constexpr EventSize kSizes[] = {
    {CameraEvent::k3dsSize, sizeof(CameraEvent)},   {WaitEvent::k3dsSize, sizeof(WaitEvent)},
    {GoingDownEvent::k3dsSize, sizeof(GoingDownEvent)}, {ItemGotEvent::k3dsSize, sizeof(ItemGotEvent)},
    {WayInEvent::k3dsSize, sizeof(WayInEvent)},     {BellEvent::k3dsSize, sizeof(BellEvent)},
    {NumberedTalkEvent::k3dsSize, sizeof(NumberedTalkEvent)}};

uint32_t at(const void* memory) { return sead::Heap::address3ds(memory); }

}  // namespace

void* LinkEventsMaker::allocate(uint32_t size) {
    for (const EventSize& e : kSizes)
        if (e.size3ds == size)
            return sead::allocFromCurrentHeap(size, e.size);
    return nullptr;
}

void* LinkEventsMaker::makeCameraEvent(void* memory, const sead::SafeString&) { return new (memory) CameraEvent(at(memory), 0, 0, 1); }
void* LinkEventsMaker::makePart2FCDA0(void* memory) { return new (memory) WaitEvent(at(memory), 0, 0); }
void* LinkEventsMaker::makePart502E5C(void* memory) { return new (memory) GoingDownEvent(at(memory)); }
void* LinkEventsMaker::makePart1B687C(void* memory) { return new (memory) ItemGotEvent(at(memory)); }
void* LinkEventsMaker::makePart2FDFE8(void* memory) { return new (memory) WayInEvent(at(memory)); }
void* LinkEventsMaker::makePart230174(void* memory) { return new (memory) BellEvent(at(memory)); }
void* LinkEventsMaker::makePart2FCFC8(void* memory) { return new (memory) NumberedTalkEvent(at(memory)); }

}  // namespace albw::player
