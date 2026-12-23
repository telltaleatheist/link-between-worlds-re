// The prompt on the play screen that says what the A button does (docs/game-menus.md, "The A button's prompt"). The animations',
// pane's, states' and messages' names are the binary's texts, the other names are ours.
#ifndef ALBW_GAME_COMMON_ACTION_PROMPT_H
#define ALBW_GAME_COMMON_ACTION_PROMPT_H

#include <cstdint>

#include "game/common/layout_holder.h"
#include "game/common/state_mgr.h"

namespace nw {
namespace lyt {
class TextBox;
}
}

namespace albw {

// The four states, each with its enter and frame handlers (the table at 0x006A6A90). None has an exit handler.
#define ALBW_PROMPT_STATES(X) \
    X(Invalid)                \
    X(Validate)               \
    X(Valid)                  \
    X(Invalidate)

// 0x7C bytes; 0x00199554, vtable 0x006CE02C. A part of the screen's layout.
struct ActionPrompt : UiNode232540 {
    static constexpr uint32_t k3dsSize = 0x7C;
    enum Anim : int16_t { kWaitAnim = 0, kInvalidAnim, kChangeAction, kPositionIn, kPositionDecide, kAnims };
#define ALBW_STATE_NAME(name) k##name,
    enum PromptState : int8_t { ALBW_PROMPT_STATES(ALBW_STATE_NAME) kStates };
#undef ALBW_STATE_NAME
    enum Flag : uint8_t { kChanging = 1, kAside = 2, kScreenUp = 4 };
    // The kinds of thing Link can do, and the label of each one's word in the file "Action" (the rows of 12 bytes at 0x00710E10,
    // their labels set by the static initializer 0x005EE8B4). Kind 0, nothing, has no label.
    static constexpr int32_t kKinds = 28;
    static const char* label(uint32_t kind);

    ActionPrompt(LayoutHolder* screen, const sead::SafeString& name);

    void startIn() override;   // 0x001991F0
    void shown() override;     // 0x00199178: its state's frame

    void aside();              // 0x00199500: moved aside
    void back();               // 0x001994AC: and back
    void showWord();           // 0x0019929C: the word for `kind` put in its text box

#define ALBW_STATE_HANDLERS(name) \
    void enter##name();           \
    void execute##name();
    ALBW_PROMPT_STATES(ALBW_STATE_HANDLERS)
#undef ALBW_STATE_HANDLERS

    StateMgr<ActionPrompt> machine;   // +0x20
    LayoutPlay invalid;               // +0x44: Invalid, forward as the prompt goes, backward as it comes
    LayoutPlay waits;                 // +0x50: Wait
    LayoutPlay change;                // +0x5C: ChangeAction
    LayoutPlay position;              // +0x68: PositionIn or PositionDecide
    nw::lyt::TextBox* text = nullptr; // +0x74: T_Action_00; null when it is no text box
    uint8_t kind = 0;                 // +0x78: what the word says
    uint8_t flags = 0;                // +0x79
};

}  // namespace albw

#endif
