// The buttons the pages of the main game's menus are made from (docs/game-menus.md, "The touch button"): one that is pressed and
// let go of, and one that is turned on and off. The states' names are the binary's texts, the other names are ours.
#ifndef ALBW_GAME_COMMON_UI_TOUCH_BUTTON_H
#define ALBW_GAME_COMMON_UI_TOUCH_BUTTON_H

#include <cstdint>

#include "game/common/layout_holder.h"
#include "game/common/state_mgr.h"

namespace albw {

// The four states of both, each with its enter and frame handlers' addresses. None has an exit handler.
#define ALBW_TOUCH_BUTTON_STATES(X)     \
    X(Idle, 0x002BEE38, 0x002BF418)     \
    X(Push, 0x002BEE68, 0x002BF4BC)     \
    X(Pop, 0x002BED28, 0x002BF318)      \
    X(Invalid, 0x002BF2F0, 0x002BEDE4)
#define ALBW_TOGGLE_BUTTON_STATES(X)    \
    X(Idle, 0x002BFA1C, 0x002BFB44)     \
    X(Push, 0x002BFA60, 0x002BFB90)     \
    X(Pop, 0x002BF98C, 0x002BFAC8)      \
    X(Invalid, 0x002BFA98, 0x002BFA14)

#define ALBW_STATE_NAME(name, entryAt, frameAt) name,
#define ALBW_STATE_HANDLERS(name, entryAt, frameAt) \
    void enter##name();                             \
    void execute##name();

// (0x60 bytes; 0x002BF520, vtable 0x006DB9F0.) What it looks like is left to what is made from it: the slots from +0x40 on.
struct TouchButton : UiNode1B6E04 {
    static constexpr uint32_t k3dsSize = 0x60;
    enum State : int8_t { ALBW_TOUCH_BUTTON_STATES(ALBW_STATE_NAME) kStates };

    TouchButton();
    void startIn() override;    // 0x001B6BE4, which runs on into 0x001B6C04: its state begun again
    void shown() override;      // 0x002BEA20: its state's frame, `pushed` and `done` cleared first
    void startOut() override;   // 0x001B6D20, which runs on into 0x001B6D40: it can't be touched any more
    void hide() override;       // 0x002BF3EC
    // +0x3C (0x0054377C): returns `canPress`.
    virtual void showIdle() {}                    // +0x40 (0x002BF2EC)
    virtual void showPush() {}                    // +0x44 (0x002BEE7C)
    virtual void showDecide() {}                  // +0x48 (0x002BF2E8)
    virtual void showCancel() {}                  // +0x4C (0x002BF2E4)
    virtual void showInvalid() {}                 // +0x50 (0x002BF314)
    virtual bool animPlaying() { return false; }  // +0x54 (0x002BEE74): what the states wait for

    void enable();          // 0x002BEE80
    void disable();         // 0x002BEE00: nothing in Invalid
    void disableAlways();   // 0x002BF3B0
    void attachInput();     // 0x002C00C0, which runs on into 0x002C00D4: its input object over its layout

    ALBW_TOUCH_BUTTON_STATES(ALBW_STATE_HANDLERS)

    StateMgr<TouchButton> buttonState;   // +0x38
    uint8_t canPress = 1;                // +0x5C: it can be touched when it is idle
    uint8_t accepted = 0;                // +0x5D: let go of on it, so what comes after is its Decide
    uint8_t pushed = 0;                  // +0x5E: pressed, in this frame alone: the pages act on it
    uint8_t done = 0;                    // +0x5F: and its animation over, in this frame alone

protected:
    UiInput& inputAt(uint32_t reader) const;   // FIX (A): with none, the original goes through null at `reader`
    void playSound(const char* name);          // 0x00532F70 with neither a record nor the plain name
};

// One with a layout that is a part of its page's (0x70 bytes; 0x0028BE38, vtable 0x006DA3C4), its three animations TouchOnOff,
// TouchDecide and Disable.
struct TouchDecideButton : TouchButton {
    static constexpr uint32_t k3dsSize = 0x70;
    static constexpr int16_t kTouchOnOff = 0, kTouchDecide = 1, kDisable = 2, kAnims = 3;

    TouchDecideButton(LayoutHolder* parent, const sead::SafeString& part);
    void startIn() override;      // 0x0028BC54: its shortcut given to its input object
    void hide() override;         // 0x002BF3DC, which runs on into 0x002BF3EC: and taken away
    void showIdle() override;     // 0x0028BDB8
    void showPush() override;     // 0x0028BCB0
    void showDecide() override;   // 0x0028BD7C
    void showCancel() override;   // 0x0028BCE8
    void showInvalid() override;  // 0x0028BDFC
    bool animPlaying() override;  // 0x0028BC74

    LayoutPlay anim;             // +0x60
    uint32_t shortcut = 0;       // +0x6C: the console's buttons that press it from anywhere: its page writes them

private:
    void show(int16_t index, LayoutPlay::Mode mode);
};

// One that stays on or off (0x60 bytes; 0x002BFBF0, vtable 0x006DBA50): the field map's glass and the Maiamai map's switch are made
// from it. It answers a touch alone.
struct ToggleButton : UiNode1B6E04 {
    static constexpr uint32_t k3dsSize = 0x60;
    enum State : int8_t { ALBW_TOGGLE_BUTTON_STATES(ALBW_STATE_NAME) kStates };

    ToggleButton();
    void startIn() override;    // 0x002BF8B4
    void shown() override;      // 0x002BF834 (0x002BF830 runs on into it), `done` cleared first
    void startOut() override;   // 0x002BF934
    void hide() override;       // 0x002BFB18: off
    // +0x3C: null
    virtual void showOff() {}                     // +0x40 (0x002BFA18)
    virtual void showPushOff() {}                 // +0x44 (0x002BFAC0)
    virtual void showCancelOff() {}               // +0x48 (0x002BFA90)
    virtual void showTurnOn() {}                  // +0x4C (0x002BFA94)
    virtual void showOn() {}                      // +0x50 (0x002BF988)
    virtual void showPushOn() {}                  // +0x54 (0x002BFA8C)
    virtual void showCancelOn() {}                // +0x58 (0x002BFA88)
    virtual void showTurnOff() {}                 // +0x5C (0x002BFAC4)
    virtual void showInvalid() {}                 // +0x60 (0x002BFABC)
    virtual bool animPlaying() { return false; }  // +0x64 (0x002BFA80)

    void setOn(bool allow);    // 0x002BF8D4: on at once, its state begun again; `allow`: it can be touched from now on
    void setOff(bool allow);   // 0x002BF950
    void startOutForGood();    // 0x002BF908, which runs on into 0x002BF934: with its input object's pane taken away

    ALBW_TOGGLE_BUTTON_STATES(ALBW_STATE_HANDLERS)

    StateMgr<ToggleButton> buttonState;   // +0x38
    uint8_t canPress = 1;                 // +0x5C
    uint8_t on = 0;                       // +0x5D
    uint8_t pushed = 0;                   // +0x5E: let go of on it; until it is idle again
    uint8_t done = 0;                     // +0x5F: pressed, in this frame alone; `on` changes when the animation is over

private:
    UiInput& inputAt(uint32_t reader) const;
    void set(uint8_t on_, bool allow);
};

#undef ALBW_STATE_NAME
#undef ALBW_STATE_HANDLERS

}  // namespace albw

#endif
