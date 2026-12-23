// The A button's prompt (action_prompt.h), decompiled by hand.
#include "game/common/action_prompt.h"

#include <cstring>

#include "game/common/not_ported.h"
#include "game/common/world_objects.h"
#include "game/layout/animation.h"
#include "game/layout/layout.h"
#include "game/layout/pane.h"
#include "game/layout/text_box.h"
#include "game/message/msg_mgr.h"
#include "game/player/player.h"
#include "game/player/state_machine.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

constexpr uint32_t kTextBox = 0x00714C9C;   // the text box's type information

struct Row {
    const char* name;
    StateMgr<ActionPrompt>::Func enter, execute;
};
#define ALBW_STATE_ROW(name) {"cState_" #name, &ActionPrompt::enter##name, &ActionPrompt::execute##name},
constexpr Row kRows[ActionPrompt::kStates] = {ALBW_PROMPT_STATES(ALBW_STATE_ROW)};
#undef ALBW_STATE_ROW

void setPlay(LayoutPlay& p, LayoutHolder* layout, int16_t index, LayoutPlay::Mode mode = LayoutPlay::Forward) {
    p.layout = layout;
    p.index = index;
    p.mode = mode;
}

}  // namespace

// 0x00556A74: what Link can do where he stands (his state machine's +0x20). FIX (A): with no object or no machine the original
// reads through null.
uint8_t Object0070FB60::actionKind(const Object0070FB60* link) {
    if (!link)
        originalFaults(0x00556A74, "what Link can do asked for with no Link");
    if (!link->m14)
        originalFaults(0x00556A78, "what Link can do asked for with no state machine");
    return link->m14->m20;
}

const char* ActionPrompt::label(uint32_t kind) {
    static const char* const kLabels[kKinds] = {
        "",
        "cmn_action_open",      "cmn_action_open",      "cmn_action_open",    "cmn_action_hold",      "cmn_action_hold",
        "cmn_action_hold",      "cmn_action_throw",     "cmn_action_enter",   "cmn_action_leave",     "cmn_action_swim",
        "cmn_action_talk",      "cmn_action_read",      "cmn_action_look",    "cmn_action_check",     "cmn_action_grasp",
        "cmn_action_touch",     "cmn_action_touch",     "cmn_action_pullup",  "cmn_action_pullgrasp", "cmn_action_hold",
        "cmn_action_takealong", "cmn_action_takealong", "cmn_action_keepwait", "cmn_action_get",      "cmn_action_swing",
        "cmn_action_getpouch",  "cmn_action_check"};
    // FIX (A): the original reads on past its table.
    if (kind >= uint32_t(kKinds))
        originalFaults(0x005826B4, "a word asked for a kind past the table");
    return kLabels[kind];
}

// 0x00199554
ActionPrompt::ActionPrompt(LayoutHolder* screen, const sead::SafeString& name) {
    LayoutHolder* const holder = game_new<LayoutHolder>();   // 0x00168434
    if (!holder)
        originalFaults(0x00168110, "the prompt given no layout holder");
    holder->attach(screen, name);   // 0x00168100
    m1C = holder;
    m18 |= 0x10;
    holder->allocAnims(kAnims);
    static const char* const kNames[kAnims] = {"Wait", "Invalid", "ChangeAction", "PositionIn", "PositionDecide"};
    for (int32_t i = 0; i < kAnims; ++i)
        holder->bindAnim(i, sead::SafeString(kNames[i]), nullptr);   // 0x00166C20
    setPlay(invalid, holder, kInvalidAnim);
    invalid.holdAtStart();   // 0x002313DC

    machine.owner = this;
    machine.allocTables(kStates, nullptr, nullptr, 0x0019972C, 0x00199794);   // 0x0010BA78
    machine.allocNames(kStates);                                              // 0x0010CEE0, 0x00100118
    for (int32_t i = 0; i < kStates; ++i) {
        machine.setStateName(i, sead::SafeString(kRows[i].name), i ? 0x0010BEE4 : 0x00199810);   // 0x0010BEC4, inline for the first
        machine.enter[i] = kRows[i].enter;
        machine.execute[i] = kRows[i].execute;
    }
    machine.changeState(kInvalid);   // 0x00659E20
    setPlay(waits, holder, kWaitAnim);
    setPlay(change, holder, kChangeAction);

    nw::lyt::Pane* const found = m1C->findPane(sead::SafeString("T_Action_00"));   // 0x005229AC
    if (found && nw::lyt::isDerivedFrom(found->typeInfo3ds(), kTextBox))
        text = static_cast<nw::lyt::TextBox*>(found);
    if (text) {
        static const uint16_t kNone[1] = {0};
        text->setText(kNone, 0, kNone + 1);   // slot +0x5C
    }
}

// 0x001991F0
void ActionPrompt::startIn() {
    UiNode232540::startIn();
    machine.changeState(Object0070FB60::actionKind(Object0070FB60::sInstance) != 0 ? kValidate : kInvalidate);
    invalid.finish();   // 0x00231340
    flags = 0;
    setPlay(position, m1C, kPositionIn);
    position.holdAtStart();
}

// 0x00199178
void ActionPrompt::shown() { machine.executeState(0x001991B8); }

// 0x0019929C
void ActionPrompt::showWord() {
    FoundMessage found;
    MsgMgr::findIn(MsgMgr::sInstance, &found, sead::SafeString("Action"), sead::SafeString(label(kind)));   // 0x005826A4
    uint16_t word[0x20];
    word[0] = 0;
    word[0x1F] = 0;
    if (found.copyPlain(word, 0x20) <= 0)   // 0x00583794
        return;
    uint16_t length = 0;
    while (word[length])
        ++length;
    if (!text)   // FIX (A)
        originalFaults(0x00199380, "a word put in no text box");
    text->setString(word, 0, length, word + 0x20);   // slot +0x60
}

// 0x00199434
void ActionPrompt::enterInvalid() {}

// 0x00199260
void ActionPrompt::executeInvalid() {
    if (Object0070FB60::actionKind(Object0070FB60::sInstance) != 0 && !(flags & kScreenUp))
        machine.changeState(kValidate);
}

// 0x00199438
void ActionPrompt::enterValidate() {
    kind = Object0070FB60::actionKind(Object0070FB60::sInstance);
    showWord();
    setPlay(invalid, m1C, kInvalidAnim, LayoutPlay::Backward);
    invalid.play(1.0f);
}

// 0x001993BC
void ActionPrompt::executeValidate() {
    if (!invalid.playing())
        machine.changeState(kValid);
}

// 0x001993E4
void ActionPrompt::enterValid() {
    waits.play(1.0f);
    flags &= uint8_t(~kChanging);
}

// 0x00199088. The new word is put in at the sixth frame of the change, compared as a word.
void ActionPrompt::executeValid() {
    if (!(flags & kChanging)) {
        const uint8_t can = Object0070FB60::actionKind(Object0070FB60::sInstance);
        if (can == 0 || (flags & kScreenUp)) {
            machine.changeState(kInvalidate);
        } else if (kind != can) {
            kind = can;
            change.play(1.0f);
            flags |= kChanging;
        }
        return;
    }
    if (change.index >= 0) {
        const LayoutAnim& a = m1C->at(change.index, 0x001990C4);
        if (a.playing) {
            uint32_t at;
            std::memcpy(&at, &a.frame, 4);
            if (at == 0x40C00000u)   // 6.0
                showWord();
            return;
        }
    }
    change.stop();
    flags &= uint8_t(~kChanging);
}

// 0x00199488
void ActionPrompt::enterInvalidate() {
    setPlay(invalid, m1C, kInvalidAnim);
    invalid.play(1.0f);
}

// 0x0019940C
void ActionPrompt::executeInvalidate() {
    if (!invalid.playing())
        machine.changeState(kInvalid);
}

// 0x00199500
void ActionPrompt::aside() {
    if (flags & kAside)
        return;
    position.stop();
    setPlay(position, m1C, kPositionIn);
    position.play(1.0f);
    flags |= kAside;
}

// 0x001994AC
void ActionPrompt::back() {
    if (!(flags & kAside))
        return;
    position.stop();
    setPlay(position, m1C, kPositionDecide);
    position.play(1.0f);
    flags &= uint8_t(~kAside);
}

}  // namespace albw
