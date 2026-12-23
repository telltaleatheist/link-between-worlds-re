// The menus' button that is lit, pressed and gone (ui_push_button.h), decompiled by hand.
#include "game/common/ui_push_button.h"

#include "game/common/not_ported.h"
#include "game/sead/heap.h"
#include "game/sound/sound_system.h"

namespace albw {

namespace {

struct Row {
    const char* name;
    StateMgr<UiPushButton>::Func enter, execute;
};
#define ALBW_STATE_ROW(name, entryAt, frameAt) {"cState_" #name, &UiPushButton::enter##name, &UiPushButton::execute##name},
constexpr Row kRows[UiPushButton::kStates] = {ALBW_PUSH_BUTTON_STATES(ALBW_STATE_ROW)};
#undef ALBW_STATE_ROW

}  // namespace

// 0x0012CE90
UiPushButton::UiPushButton() {
    buttonState.owner = this;
    buttonState.allocTables(kStates, nullptr, nullptr, 0x0012CF5C, 0x0012CF98);   // 0x0010BA78
    buttonState.allocNames(kStates);                                              // 0x0010CEE0, 0x00100118
    for (int32_t i = 0; i < kStates; ++i) {
        buttonState.setStateName(i, sead::SafeString(kRows[i].name), 0x0010BEE4);   // 0x0010BEC4
        buttonState.enter[i] = kRows[i].enter;
        buttonState.execute[i] = kRows[i].execute;
    }
    buttonState.changeState(Stanby);   // 0x00656CA4
    input = game_new<UiInput>();       // 0x002C0294
}

UiInput& UiPushButton::inputAt(uint32_t reader) const {
    if (!input)
        originalFaults(reader, "a menu's button with no input object");
    return *input;
}

void UiPushButton::attachInput() {
    if (m1C)
        inputAt(0x002C00D8).setUp(this, m1C);   // 0x002C00D4
}

void UiPushButton::playSound(const char* name) {
    sound::SoundSystem::startOwn(sound::SoundSystem::sInstance, sead::SafeString(name), m1C, nullptr, false);
}

void UiPushButton::shown() { buttonState.executeState(0x0012CA44); }

// Its layout is left as it is: the base's own (0x001B6DE0) is not called.
void UiPushButton::hide() {
    decided = 0;
    inputAt(0x002C00AC).reset();
    buttonState.changeState(Stanby);
}

// 0x0012CC9C
void UiPushButton::enterStanby() {
    decided = 0;
    touchOff.play(1.0f);
}

// 0x0012CB60
void UiPushButton::executeStanby() {
    const uint16_t flags = inputAt(0x0012CB6C).flags;
    if (flags & UiInput::kTouched)
        touchOn.play(1.0f);
    else if (!(flags & UiInput::kSelected))
        return;
    buttonState.changeState(Select);
}

// 0x0012CC2C
void UiPushButton::enterSelect() {
    inputAt(0x0012CC3C).flags |= UiInput::kSelected;
    touchOff.stop();
    selecting.play(1.0f);
    playSound("SE_S_SELECT");
}

// 0x0012CAD8
void UiPushButton::executeSelect() {
    UiInput& in = inputAt(0x0012CAE4);
    if (in.flags & (UiInput::kActive | UiInput::kLetGo)) {
        buttonState.changeState(Decide);
        return;
    }
    if ((in.flags & UiInput::kTouched) && in.m08 == 0) {
        touchOn.play(1.0f);
        return;
    }
    if (!(in.flags & UiInput::kSlidOff) && (in.flags & UiInput::kSelected))
        return;
    in.flags &= uint16_t(~UiInput::kSelected);
    selecting.stop();
    buttonState.changeState(Stanby);
}

// 0x0012CBC4
void UiPushButton::enterDecide() {
    selecting.stop();
    touchOn.stop();
    deciding.play(1.0f);
    playSound("SE_S_DECIDE");
}

// 0x0012CA7C: once its animation is over, gone (UiNode::next).
void UiPushButton::executeDecide() {
    if (deciding.index >= 0) {
        if (!m1C)   // FIX (A)
            originalFaults(0x0012CA94, "a menu's button with no layout pressed");
        if (m1C->at(deciding.index, 0x0012CAAC).playing)
            return;
    }
    deciding.stop();
    buttonState.changeState(Stanby);
    next = kHidden;
}

}  // namespace albw
