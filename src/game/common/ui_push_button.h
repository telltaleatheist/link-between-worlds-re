// A button of the game's menus that is lit, pressed and gone (docs/file-select.md, "The other buttons"): what the file
// select's start, back and choices are made from, and buttons of screens that are not ported. The states' names are the
// binary's texts, the other names are ours.
#ifndef ALBW_GAME_COMMON_UI_PUSH_BUTTON_H
#define ALBW_GAME_COMMON_UI_PUSH_BUTTON_H

#include <cstdint>

#include "game/common/layout_holder.h"
#include "game/common/state_mgr.h"

namespace albw {

// Its three states, each with its enter and frame handlers' addresses (the table at 0x0069C50C). None has an exit handler.
#define ALBW_PUSH_BUTTON_STATES(X)         \
    X(Stanby, 0x0012CC9C, 0x0012CB60)      \
    X(Select, 0x0012CC2C, 0x0012CAD8)      \
    X(Decide, 0x0012CBC4, 0x0012CA7C)

// (0x90 bytes; 0x0012CE90, vtable 0x006C632C.) Its layout and its plays' animations are given by what is made from it.
struct UiPushButton : UiNode1B6E04 {
    static constexpr uint32_t k3dsSize = 0x90;
#define ALBW_STATE_NAME(name, entryAt, frameAt) name,
    enum State : int8_t { ALBW_PUSH_BUTTON_STATES(ALBW_STATE_NAME) kStates };
#undef ALBW_STATE_NAME

    UiPushButton();
    void shown() override;   // 0x0012CA04: its state's frame
    void hide() override;    // 0x0012CE68

#define ALBW_STATE_HANDLERS(name, entryAt, frameAt) \
    void enter##name();                             \
    void execute##name();
    ALBW_PUSH_BUTTON_STATES(ALBW_STATE_HANDLERS)
#undef ALBW_STATE_HANDLERS

    LayoutPlay touchOff;                 // +0x38: as Stanby begins
    LayoutPlay touchOn;                  // +0x44: a finger just on it
    LayoutPlay selecting;                // +0x50: as Select begins
    LayoutPlay deciding;                 // +0x5C: as Decide begins
    StateMgr<UiPushButton> buttonState;  // +0x68
    uint8_t decided = 0;                 // +0x8C: pressed since it last was in Stanby

protected:
    void attachInput();                       // 0x0012CBA4: its input object over its layout, when it has one
    UiInput& inputAt(uint32_t reader) const;  // FIX (A): with none, the original goes through null at `reader`
    void playSound(const char* name);         // 0x00532F70 with neither a record nor the plain name
};

}  // namespace albw

#endif
