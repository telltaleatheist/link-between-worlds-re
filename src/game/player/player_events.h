// The events Link's state machine keeps, which can take him over (docs/link.md, "The seven events that can take Link over"): four
// of his own, and how the seven are made. The binary has no names for the classes; ours.
#ifndef ALBW_GAME_PLAYER_PLAYER_EVENTS_H
#define ALBW_GAME_PLAYER_PLAYER_EVENTS_H

#include <cstdint>

#include "game/common/camera_event.h"
#include "game/common/talk_event.h"
#include "game/common/way_in_event.h"
#include "game/player/player_events_order.h"

namespace albw::player {

// He gets something and holds it up (0x10C bytes on the 3DS, vtable 0x006CEE60): the camera comes near, and the effects of group
// 8 stand still while it runs.
class ItemGotEvent final : public CameraEvent {
public:
    static constexpr uint32_t k3dsSize = 0x10C;

    explicit ItemGotEvent(uint32_t address3ds);   // 0x001B687C

    void start() override;   // 0x001B6840
    void end() override;     // 0x001B681C

    // +0x108: "GetMdlHeap", 0x4000 bytes of the current heap, for the thing's model; null when there was no room.
    sead::Heap* heap;
};

// He swings Irene's bell, picks a place and is flown there (0x28C bytes on the 3DS, vtable 0x006D3A4C).
class BellEvent final : public CameraEvent {
public:
    static constexpr uint32_t k3dsSize = 0x28C;
    enum State : int8_t { kWait, kUi, kSwingBell, kWarp, kTakeOff, kEnd, kMiss, kStates };

    explicit BellEvent(uint32_t address3ds);   // 0x00230174
    // Its destructor (0x002305D8): the talk, then the rest.

    void start() override;                          // 0x0022FF2C
    bool step() override;                           // 0x001661DC
    void end() override;                            // 0x001660B4
    void withdrawn() override;                      // 0x0022FFA0
    bool checkActor(const Actor& actor) override;   // 0x0053283C

    Talk talk;                    // +0x108
    StateMgr<BellEvent> states;   // +0x250
    uint8_t m274 = 1;             // +0x274
    uint8_t m275 = 0;             // +0x275
    uint8_t m276 = 0;             // +0x276
    uint32_t irene = 0;           // +0x278: the number of the actor who comes for him, 0 for none

    // The states' handlers (the table at 0x0069B388).
    void executeWait() {}              // 0x0023004C
    void enterUi();                    // 0x0022FA14
    void executeUi();                  // 0x0022FFE0
    void enterSwingBell();             // 0x0022FF04
    void executeSwingBell();           // 0x0022FE54
    void enterWarp();                  // 0x0022FD8C
    void executeWarp();                // 0x00230050
    void exitWarp(int32_t next);       // 0x0022FD5C
    void enterTakeOff();               // 0x0022FE74
    void executeTakeOff();             // 0x0022FAE8
    void enterEnd();                   // 0x00165E20
    void executeEnd() {}               // 0x00230044
    void enterMiss() {}                // 0x0022FD88
    void executeMiss() {}              // 0x00230048
    int32_t called(uint32_t what);     // 0x0022FA4C: what the talk's script asks for

    sead::DelegateR1<BellEvent, int32_t, uint32_t> onCalled{this, &BellEvent::called};   // +0x27C
};

// A talk of Link's own, by its number (0x2F8 bytes on the 3DS, vtable 0x006DE740). Which talks they are is not traced.
class NumberedTalkEvent final : public OwnTalkEvent {
public:
    static constexpr uint32_t k3dsSize = 0x2F8;

    explicit NumberedTalkEvent(uint32_t address3ds);   // 0x002FCFC8

    void start() override;   // 0x002309F8

    uint32_t which = 0;   // +0x2CC: 5 to 10, as far as its answers tell them apart
    uint32_t m2D0 = 0;    // +0x2D0
    uint8_t m2D4 = 0;     // +0x2D4
    uint8_t m2D5 = 0;     // +0x2D5

    int32_t branch(uint32_t kind, uint32_t number);   // 0x002FCF0C
    int32_t called(uint32_t what);                    // 0x002FCDE0

    sead::DelegateR2<NumberedTalkEvent, int32_t, uint32_t, uint32_t> onBranched{this, &NumberedTalkEvent::branch};   // +0x2D8
    sead::DelegateR1<NumberedTalkEvent, int32_t, uint32_t> onCalled{this, &NumberedTalkEvent::called};               // +0x2E8
};

// He goes down (0x334 bytes on the 3DS, vtable 0x006EE364).
class GoingDownEvent final : public OwnTalkEvent {
public:
    static constexpr uint32_t k3dsSize = 0x334;

    explicit GoingDownEvent(uint32_t address3ds);   // 0x00502E5C
    // Its destructor (0x00502F8C): the slot, then the rest.

    void start() override;   // 0x00502DEC
    void end() override;     // 0x00502DB0

    uint8_t m2CC = 0, m2CD = 0, m2CE = 0, m2CF = 0;   // +0x2CC
    uint32_t m2D0 = 0;                                // +0x2D0
    uint8_t m2D4 = 0;                                 // +0x2D4

    int32_t branch(uint32_t kind, uint32_t number);        // 0x00502948, running on into 0x00502960
    int32_t called(uint32_t what);                         // 0x005027FC
    void eventChanged(Object0070B728Part44* event);        // 0x00502B40

    sead::DelegateR2<GoingDownEvent, int32_t, uint32_t, uint32_t> onBranched{this, &GoingDownEvent::branch};   // +0x2D8
    sead::DelegateR1<GoingDownEvent, int32_t, uint32_t> onCalled{this, &GoingDownEvent::called};               // +0x2E8
    EventSlot<GoingDownEvent> slot;   // +0x2F8: it listens to nothing yet
};

// The seven as the game makes them, for makeLinkEvents (player_events_order.h) and the state machine's host.
struct LinkEventsMaker {
    // The block of the event that is `size` bytes on the 3DS, from the current heap; null when it is full.
    static void* allocate(uint32_t size);
    static void* makeCameraEvent(void* memory, const sead::SafeString& name);
    static void* makePart2FCDA0(void* memory);
    static void* makePart502E5C(void* memory);
    static void* makePart1B687C(void* memory);
    static void* makePart2FDFE8(void* memory);
    static void* makePart230174(void* memory);
    static void* makePart2FCFC8(void* memory);
};

}  // namespace albw::player

#endif
