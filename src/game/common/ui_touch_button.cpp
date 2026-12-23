// The buttons of the main game's menus (ui_touch_button.h), decompiled by hand.
#include "game/common/ui_touch_button.h"

#include "game/common/not_ported.h"
#include "game/sead/heap.h"
#include "game/sound/sound_system.h"

namespace albw {

namespace {

template <class B>
struct Row {
    const char* name;
    typename StateMgr<B>::Func enter, execute;
};
#define ALBW_STATE_ROW(name, entryAt, frameAt) {"cState_" #name, &B::enter##name, &B::execute##name},
template <class B>
constexpr Row<B> kRows[B::kStates] = {};
template <>
constexpr Row<TouchButton> kRows<TouchButton>[TouchButton::kStates] = {
#define B TouchButton
    ALBW_TOUCH_BUTTON_STATES(ALBW_STATE_ROW)
#undef B
};
template <>
constexpr Row<ToggleButton> kRows<ToggleButton>[ToggleButton::kStates] = {
#define B ToggleButton
    ALBW_TOGGLE_BUTTON_STATES(ALBW_STATE_ROW)
#undef B
};
#undef ALBW_STATE_ROW

// What both constructors do after their fields.
template <class B>
void makeStates(B& b, uint32_t faultEnter, uint32_t faultExit) {
    b.buttonState.owner = &b;
    b.input = game_new<UiInput>();   // 0x002C0294
    b.buttonState.allocTables(B::kStates, nullptr, nullptr, faultEnter, faultExit);   // 0x0010BA78
    b.buttonState.allocNames(B::kStates);                                             // 0x0010CEE0, 0x00100118
    for (int32_t i = 0; i < B::kStates; ++i) {
        b.buttonState.setStateName(i, sead::SafeString(kRows<B>[i].name), 0x0010BEE4);   // 0x0010BEC4
        b.buttonState.enter[i] = kRows<B>[i].enter;
        b.buttonState.execute[i] = kRows<B>[i].execute;
    }
    b.buttonState.changeState(B::Idle);   // 0x00662B58, 0x00662C9C
}

UiInput& inputOf(const UiNode& node, uint32_t reader) {
    if (!node.input)
        originalFaults(reader, "a menu's button with no input object");
    return *node.input;
}

void setFlag(UiInput& in, uint16_t flag, bool set) { in.flags = uint16_t(set ? in.flags | flag : in.flags & ~flag); }

constexpr uint32_t kReset = 0x002C00AC;   // where UiInput::reset (0x002C00A8) goes through a null one

}  // namespace

// 0x002BF520
TouchButton::TouchButton() { makeStates(*this, 0x002BF5C4, 0x002BF628); }

UiInput& TouchButton::inputAt(uint32_t reader) const { return inputOf(*this, reader); }

void TouchButton::playSound(const char* name) {
    sound::SoundSystem::startOwn(sound::SoundSystem::sInstance, sead::SafeString(name), m1C, nullptr, false);
}

void TouchButton::startIn() {
    buttonState.changeState(buttonState.current);
    UiNode1B6E04::startIn();
}

void TouchButton::shown() {
    pushed = 0;
    done = 0;
    buttonState.executeState(0x002BEA6C);
}

void TouchButton::startOut() {
    setFlag(inputAt(0x001B6D24), UiInput::kHasPane, false);
    pushed = 0;
    done = 0;
    UiNode1B6E04::startOut();
}

void TouchButton::hide() {
    inputAt(kReset).reset();
    accepted = 0;
    pushed = 0;
    done = 0;
    UiNode1B6E04::hide();
}

void TouchButton::enable() {
    canPress = 1;
    if (buttonState.current != Invalid)
        setFlag(inputAt(0x002BEE98), UiInput::kHasPane, true);
}

void TouchButton::disable() {
    if (buttonState.current == Invalid)
        return;
    inputAt(kReset).reset();
    setFlag(*input, UiInput::kHasPane, false);
    canPress = 0;
}

void TouchButton::disableAlways() {
    canPress = 0;
    inputAt(kReset).reset();
    setFlag(*input, UiInput::kHasPane, false);
}

void TouchButton::attachInput() { inputAt(0x002C00D8).setUp(this, m1C); }

// 0x002BEE38
void TouchButton::enterIdle() {
    if (canPress)
        setFlag(inputAt(0x002BEE48), UiInput::kHasPane, true);
    accepted = 0;
    showIdle();
}

// 0x002BF418. One used by its shortcut stays idle: nothing is shown of it. A touch in the same frame is still followed.
void TouchButton::executeIdle() {
    if (animPlaying())
        return;
    const UiInput& in = inputAt(0x002BF440);
    if ((in.flags & UiInput::kTouched) && in.m08 == 0)
        buttonState.changeState(Push);
    if (in.flags & UiInput::kActive) {
        pushed = 1;
        done = 1;
        playSound("SE_S_DECIDE");
    }
}

// 0x002BEE68
void TouchButton::enterPush() { showPush(); }

// 0x002BF4BC
void TouchButton::executePush() {
    const UiInput& in = inputAt(0x002BF4C8);
    if (in.flags & (UiInput::kLetGo | UiInput::kActive))
        accepted = 1;
    if (animPlaying())
        return;
    if (accepted || !(in.flags & UiInput::kTouched))
        buttonState.changeState(Pop);
}

// 0x002BED28
void TouchButton::enterPop() {
    setFlag(inputAt(0x002BED3C), UiInput::kHasPane, false);
    if (accepted) {
        showDecide();
        playSound("SE_S_DECIDE");
        pushed = 1;
    } else {
        showCancel();
        playSound("SE_S_CANCEL");
    }
}

// 0x002BF318
void TouchButton::executePop() {
    if (animPlaying())
        return;
    if (accepted)
        done = 1;
    buttonState.changeState(Idle);
}

// 0x002BF2F0
void TouchButton::enterInvalid() {
    setFlag(inputAt(0x002BF2F4), UiInput::kHasPane, false);
    accepted = 0;
    showInvalid();
}

void TouchButton::executeInvalid() {}   // 0x002BEDE4

// 0x0028BE38
TouchDecideButton::TouchDecideButton(LayoutHolder* parent, const sead::SafeString& part) {
    LayoutHolder* const holder = game_new<LayoutHolder>();
    if (!holder)   // FIX (A)
        originalFaults(0x00168110, "no room for a button's layout holder");
    holder->attach(parent, part);   // 0x00168100
    m1C = holder;
    m18 |= 0x10;
    holder->allocAnims(kAnims);     // 0x0016773C
    holder->bindAnim(kTouchOnOff, sead::SafeString("TouchOnOff"), nullptr);   // 0x00166C20
    holder->bindAnim(kTouchDecide, sead::SafeString("TouchDecide"), nullptr);
    holder->bindAnim(kDisable, sead::SafeString("Disable"), nullptr);
    attachInput();
}

void TouchDecideButton::startIn() {
    TouchButton::startIn();
    if (shortcut)
        inputAt(0x0028BC6C).m10 = shortcut;
}

void TouchDecideButton::hide() {
    inputAt(0x002BF3E4).m10 = 0;
    TouchButton::hide();
}

void TouchDecideButton::show(int16_t index, LayoutPlay::Mode mode) {
    anim.stop();   // 0x00231448
    anim.layout = m1C;
    anim.index = index;
    anim.mode = mode;
    anim.play(1.0f);   // 0x002317C0
}

void TouchDecideButton::showIdle() {
    show(kTouchOnOff, LayoutPlay::Backward);
    anim.finish();   // 0x00231340
}
void TouchDecideButton::showPush() { show(kTouchOnOff, LayoutPlay::Forward); }
void TouchDecideButton::showDecide() { show(kTouchDecide, LayoutPlay::Forward); }
void TouchDecideButton::showInvalid() { show(kDisable, LayoutPlay::Forward); }

// The press played back from where it is, when it is still going on; else from its end.
void TouchDecideButton::showCancel() {
    if (anim.index == kTouchOnOff) {
        if (animPlaying() && uint8_t(anim.mode) != LayoutPlay::Backward)
            anim.setSpeed(-anim.speed());   // 0x00532B54, 0x00231488
        return;
    }
    if (anim.index != kTouchDecide)
        show(kTouchOnOff, LayoutPlay::Backward);
}

bool TouchDecideButton::animPlaying() {
    if (anim.index < 0)
        return false;
    if (!m1C)   // FIX (A)
        originalFaults(0x0028BC84, "a menu's button with no layout");
    return m1C->at(anim.index, 0x0028BC98).playing != 0;
}

// 0x002BFBF0
ToggleButton::ToggleButton() { makeStates(*this, 0x002BFC94, 0x002BFCF8); }

UiInput& ToggleButton::inputAt(uint32_t reader) const { return inputOf(*this, reader); }

void ToggleButton::startIn() {
    buttonState.changeState(buttonState.current);
    UiNode1B6E04::startIn();
}

void ToggleButton::shown() {
    done = 0;
    buttonState.executeState(0x002BF87C);
}

void ToggleButton::startOut() {
    setFlag(inputAt(0x002BF938), UiInput::kHasPane, false);
    done = 0;
    UiNode1B6E04::startOut();
}

void ToggleButton::startOutForGood() {
    inputAt(0x002BF914).pane = nullptr;
    ToggleButton::startOut();
}

void ToggleButton::hide() {
    inputAt(kReset).reset();
    on = 0;
    pushed = 0;
    done = 0;
    UiNode1B6E04::hide();
}

void ToggleButton::set(uint8_t on_, bool allow) {
    inputAt(kReset).reset();
    if (allow)
        canPress = 1;
    on = on_;
    buttonState.changeState(Idle);
}
void ToggleButton::setOn(bool allow) { set(1, allow); }
void ToggleButton::setOff(bool allow) { set(0, allow); }

// 0x002BFA1C
void ToggleButton::enterIdle() {
    if (canPress)
        setFlag(inputAt(0x002BFA2C), UiInput::kHasPane, true);
    pushed = 0;
    on ? showOn() : showOff();
}

// 0x002BFB44
void ToggleButton::executeIdle() {
    if (animPlaying())
        return;
    const UiInput& in = inputAt(0x002BFB68);
    if ((in.flags & UiInput::kTouched) && in.m08 == 0)
        buttonState.changeState(Push);
}

// 0x002BFA60
void ToggleButton::enterPush() { on ? showPushOn() : showPushOff(); }

// 0x002BFB90
void ToggleButton::executePush() {
    const UiInput& in = inputAt(0x002BFB9C);
    if (in.flags & UiInput::kLetGo)
        pushed = 1;
    if (animPlaying())
        return;
    if (pushed || !(in.flags & UiInput::kTouched))
        buttonState.changeState(Pop);
}

// 0x002BF98C
void ToggleButton::enterPop() {
    setFlag(inputAt(0x002BF998), UiInput::kHasPane, false);
    if (pushed) {
        on ? showTurnOff() : showTurnOn();
        done = 1;
    } else {
        on ? showCancelOn() : showCancelOff();
    }
}

// 0x002BFAC8
void ToggleButton::executePop() {
    if (animPlaying())
        return;
    if (pushed)
        on = on ? 0 : 1;
    buttonState.changeState(Idle);
}

// 0x002BFA98
void ToggleButton::enterInvalid() {
    setFlag(inputAt(0x002BFA9C), UiInput::kHasPane, false);
    pushed = 0;
    showInvalid();
}

void ToggleButton::executeInvalid() {}   // 0x002BFA14

}  // namespace albw
