// The events with a talk (talk_event.h) made, decompiled by hand; the rest stops.
#include "game/common/talk_event.h"

#include "game/common/not_ported.h"
#include "game/common/play_camera.h"

namespace albw {

// The states' names and handlers are the table at 0x0069C458; none is told as it starts or ends.
TalkEvent::TalkEvent(uint32_t address3ds, uint32_t actor_, int8_t rank, uint8_t leaves)
    : CameraEvent(address3ds, actor_, rank, leaves) {
    static constexpr struct {
        const char* name;
        void (TalkEvent::*execute)();
    } kRows[kStates] = {{"cState_Normal", &TalkEvent::executeNormal},
                        {"cState_CameraMove", &TalkEvent::executeCameraMove},
                        {"cState_Wait", &TalkEvent::executeWait},
                        {"cState_Pop", &TalkEvent::executePop}};
    states.owner = this;
    states.allocTables(kStates, nullptr, nullptr, 0x00230E9C, 0x00230F04);   // 0x0010BA78
    states.allocNames(kStates);
    for (int32_t i = 0; i < kStates; ++i) {
        states.setStateName(i, sead::SafeString(kRows[i].name), 0x00230F88);
        states.execute[i] = kRows[i].execute;
    }
    states.changeState(kNormal);   // 0x0065EC84
}

void TalkEvent::start() { notPorted(0x00230A08); }
void TalkEvent::interrupted() { notPorted(0x002309C4); }
void TalkEvent::resumed() { notPorted(0x00230D18); }
bool TalkEvent::step() { notPorted(0x00230ADC); }
void TalkEvent::end() { notPorted(0x00230958); }
void TalkEvent::withdrawn() { notPorted(0x00230AAC); }
void TalkEvent::forgotten() { notPorted(0x00230D94); }
void TalkEvent::executeCameraMove() { notPorted(0x002307E0); }

void TalkEvent::executeWait() {
    if (wait != 0)
        --wait;
    else
        m130 = 1;
}

// FIX (A): with no play camera, or none of its views, the original reads through null.
void TalkEvent::executePop() {
    if (!PlayCamera::sInstance)
        originalFaults(0x00230D48, "no play camera to wait for");
    if (!PlayCamera::sInstance->view)
        originalFaults(0x00230D4C, "none of the play camera's views to wait for");
    if (PlayCamera::sInstance->view->m10C >= 0)
        return;
    m130 = 1;
    states.changeState(kNormal);
}

void OwnTalkEvent::forgotten() { notPorted(0x002BE97C); }

}  // namespace albw
