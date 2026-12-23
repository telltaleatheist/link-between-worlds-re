// An event with a talk, as an actor's own events are (docs/world-frame.md, "The events that others are made of"): its camera goes
// to whoever talks, the talk runs, and the event ends with it. Made and destroyed here; most of how it runs is not ported. The binary
// names its states; the class names are ours.
#ifndef ALBW_GAME_COMMON_TALK_EVENT_H
#define ALBW_GAME_COMMON_TALK_EVENT_H

#include <cstdint>

#include "game/common/camera_event.h"
#include "game/common/state_mgr.h"
#include "game/message/talk.h"
#include "game/sead/safe_string.h"

namespace albw {

// 0x184 bytes on the 3DS (vtable 0x006D3AD0). Whose talk it is, the class over it knows.
class TalkEvent : public CameraEvent {
public:
    enum State : int8_t { kNormal, kCameraMove, kWait, kPop, kStates };

    TalkEvent(uint32_t address3ds, uint32_t actor_, int8_t rank, uint8_t leaves);   // 0x00230DD0

    void start() override;         // 0x00230A08
    void interrupted() override;   // 0x002309C4
    void resumed() override;       // 0x00230D18
    bool step() override;          // 0x00230ADC
    void end() override;           // 0x00230958
    void withdrawn() override;     // 0x00230AAC
    void forgotten() override;     // 0x00230D94
    // +0x34, +0x38 and +0x3C (0x00165E78, 0x00165F38, 0x00165D84) run on into the camera event's.
    virtual Talk* talk() = 0;      // +0x40
    virtual void talkOver() {}     // +0x44 (0x002307D8)

    StateMgr<TalkEvent> states;   // +0x108
    uint32_t wait = 0;            // +0x12C: frames left in kWait. FIX (A): the original leaves it unset
    uint8_t m130 = 0;             // +0x130: a wait, or the camera's way back, is over
    uint8_t m131 = 1;             // +0x131
    uint32_t number = 0;          // +0x134: the number of the actor who talks
    sead::FixedSafeString<64> name;   // +0x138: the script's name

    void executeNormal() {}       // 0x002307DC
    void executeCameraMove();     // 0x002307E0
    void executeWait();           // 0x00230D78
    void executePop();            // 0x00230D40
};

// The one that has its talk itself (0x2CC bytes on the 3DS, vtable 0x006DB998).
class OwnTalkEvent : public TalkEvent {
public:
    OwnTalkEvent(uint32_t address3ds, uint32_t actor_, int8_t rank, uint8_t leaves)   // 0x002BE9D4
        : TalkEvent(address3ds, actor_, rank, leaves), ownTalk(address3ds + 0x184) {}
    // Its destructor (0x002BEA00; 0x002BE9FC runs on into it): the talk, then the rest.

    void forgotten() override;                 // 0x002BE97C
    Talk* talk() override { return &ownTalk; }   // 0x002BE8DC

    Talk ownTalk;   // +0x184
};

}  // namespace albw

#endif
