// The game's message window (message_window.h; docs/first-scene.md).
#include "game/common/message_window.h"

#include <new>

#include "game/app/game_input.h"
#include "game/common/fader_set.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070b850.h"
#include "game/layout/animation.h"
#include "game/sead/heap.h"
#include "game/sound/sound_system.h"

namespace albw {

namespace {

constexpr uint32_t kSetName = 0x0010BEE4;   // where the game's one name setter (0x0010BEC4) writes through null

// The layouts' names by kind (the table at 0x00713DB8).
const char* const kLayouts[MessageWindow::kKinds] = {
    "Cm_MessageWindowNomalT",      "Gm_MessageWindowZeldaT", "Gm_MessageWindowHildaT",  "Gm_MessageWindowMediumT",
    "Gm_MessageWindowKenjaT",      "Gm_MessageWindowShadowLinkT", "Gm_MessageWindowObakeT", "Gm_MessageWindowYouseiT",
    "Gm_MessageWindowNenwaT",      "Cm_MessageWindowSystemT",
};

template <class Owner>
struct Row {
    const char* name;
    typename StateMgr<Owner>::Func enter, execute;
    typename StateMgr<Owner>::ExitFunc exit;
};

// A machine's tables and names made and filled, as each constructor here does it inline.
template <class Owner, int N>
void setUpStates(StateMgr<Owner>& m, Owner* owner, const Row<Owner> (&rows)[N], uint32_t faultEnter, uint32_t faultExit) {
    m.owner = owner;
    m.allocTables(N, nullptr, nullptr, faultEnter, faultExit);   // 0x0010BA78
    m.allocNames(N);                                             // 0x0010CEE0, 0x00100118
    for (int32_t i = 0; i < N; ++i) {
        m.setStateName(i, sead::SafeString(rows[i].name), kSetName);   // 0x0010BEC4
        m.enter[i] = rows[i].enter;
        m.execute[i] = rows[i].execute;
        m.exit[i] = rows[i].exit;
    }
}

const Row<MessageButton> kButtonRows[MessageButton::kStates] = {
    {"cState_ToIdle", &MessageButton::enterToIdle, &MessageButton::executeToIdle, nullptr},
    {"cState_Idle", &MessageButton::enterIdle, &MessageButton::executeIdle, nullptr},
    {"cState_ToSelected", &MessageButton::enterToSelected, &MessageButton::executeToSelected, nullptr},
    {"cState_Selected", &MessageButton::enterSelected, &MessageButton::executeSelected, &MessageButton::exitSelected},
    {"cState_Decide", &MessageButton::enterDecide, &MessageButton::executeDecide, nullptr},
    {"cState_Decided", &MessageButton::enterDecided, &MessageButton::executeDecided, nullptr},
};

const Row<MessageWindowBase> kBaseRows[MessageWindowBase::kBaseStates] = {
    {"cBaseState_Invalid", &MessageWindowBase::enterInvalid, &MessageWindowBase::executeInvalid, nullptr},
    {"cBaseState_RunMsg", &MessageWindowBase::enterRunMsg, &MessageWindowBase::executeRunMsg,
     &MessageWindowBase::exitRunMsg},
    {"cBaseState_WaitNext", &MessageWindowBase::enterWaitNext, &MessageWindowBase::executeWaitNext, nullptr},
    {"cBaseState_WaitChoice", &MessageWindowBase::enterWaitChoice, &MessageWindowBase::executeWaitChoice, nullptr},
    {"cBaseState_EndMsg", &MessageWindowBase::enterEndMsg, &MessageWindowBase::executeEndMsg, nullptr},
    {"cBaseState_Reset", &MessageWindowBase::enterReset, &MessageWindowBase::executeReset, nullptr},
};

const Row<MessageWindow> kWindowRows[MessageWindow::kStates] = {
    {"cState_Invalid", &MessageWindow::enterInvalidWindow, &MessageWindow::executeInvalidWindow, nullptr},
    {"cState_WriteMsg", &MessageWindow::enterWriteMsg, &MessageWindow::executeWriteMsg, nullptr},
    {"cState_BtnIn", &MessageWindow::enterBtnIn, &MessageWindow::executeBtnIn, nullptr},
    {"cState_BtnWait", &MessageWindow::enterBtnWait, &MessageWindow::executeBtnWait, nullptr},
    {"cState_Branch", &MessageWindow::enterBranch, &MessageWindow::executeBranch, nullptr},
    {"cState_BtnOut", &MessageWindow::enterBtnOut, &MessageWindow::executeBtnOut, nullptr},
};

LayoutPlay playOf(LayoutHolder* layout, int16_t index) {
    LayoutPlay p;
    p.layout = layout;
    p.index = index;
    return p;
}

// `p` made animation `index` of `layout`, forward or back, and played at the usual speed.
void playNow(LayoutPlay& p, LayoutHolder* layout, int16_t index, LayoutPlay::Mode mode) {
    p.layout = layout;
    p.index = index;
    p.mode = mode;
    p.play(1.0f);   // 0x002317C0
}

// Whether the node's own layout is playing the animation `p` names. FIX (A): with none, the original reads through null at
// `reader`.
bool playsStill(const UiNode232540& node, const LayoutPlay& p, uint32_t reader) {
    return p.index >= 0 && node.m1C->at(p.index, reader).playing;
}

// 0x00533078: the sound `name`, heard where the node is.
void soundAt(const UiNode232540& node, const char* name) {
    sound::SoundSystem::startOn(sound::SoundSystem::sInstance, sead::SafeString(name), node.m1C, nullptr);
}

// The buttons the player just pressed on the wrapper the window listens to. FIX (A): with no input singleton the original reads
// them through null.
uint32_t pressedOn(const UiNode4B9A10& node, uint32_t reader) {
    if (!GameInput::sInstance)
        originalFaults(reader, "no input singleton: a wrapper read through null");
    if (node.m70 >= GameInput::kWrappers)
        originalFaults(reader, "a window of a wrapper past the four");
    return GameInput::sInstance->wrapper(node.m70)->base.padTrig;
}

Object70B850& openMenus(uint32_t reader) {
    if (!Object70B850::sInstance)   // FIX (A)
        originalFaults(reader, "no stack of open menus");
    return *Object70B850::sInstance;
}

// Whether the world has talking make its sounds: there is one, and it is not a room of kind 8 or 0x26.
bool talkSounds() { return Object00709DF8::sInstance && !object00709DF8Is8Or26(); }   // 0x004B083C

// A new holder over the layout of `window`'s part `part`, as the icon and each button make theirs.
LayoutHolder* attachPart(LayoutHolder* window, const sead::SafeString& part) {
    LayoutHolder* const holder = game_new<LayoutHolder>();   // 0x00168434
    if (!holder)   // FIX (A)
        originalFaults(0x00168110, "a part's layout given to no holder");
    holder->attach(window, part);   // 0x00168100
    return holder;
}

// The node's input object, over the first bounding box of its layout.
UiInput* makeInput(UiNode& node, LayoutHolder* layout) {
    UiInput* const input = game_new<UiInput>();   // 0x002C0294
    node.input = input;
    if (!input)   // FIX (A)
        originalFaults(0x002C00D8, "no room for a node's input object: it is set up through null");
    input->setUp(&node, layout);   // 0x002C00D4
    return input;
}

}  // namespace

// 0x0017A520
MessageText::MessageText(uint16_t textBytes, sead::Heap* heap, uint8_t inner_) : bytes(textBytes), inner(inner_) {
    maxLines = 3;
    texts.setBuffer(kInner, textPtrs);   // 0x0010B3EC
    if (bytes != 0) {
        buffer = static_cast<uint16_t*>(sead::allocFromHeap(bytes, heap, 4, bytes));   // 0x0010CEE0
        if (buffer)
            std::memset(buffer, 0, bytes);   // FIX (A): the original leaves it as the heap had it, and reads on past an answer's end to a 0
        text = buffer;
    }
    if (inner != 0)
        return;
    for (int32_t i = 0; i < kInner; ++i)
        texts.pushBack(game_new<MessageText>(uint16_t(0x80), heap, uint8_t(1)));
}

// 0x00254EFC
MessageNextIcon::MessageNextIcon(LayoutHolder* window, const sead::SafeString& part) {
    LayoutHolder* const holder = attachPart(window, part);
    m1C = holder;
    m18 |= 0x10;
    holder->allocAnims(3);
    holder->bindAnim(0, sead::SafeString("In"), nullptr);
    holder->bindAnim(1, sead::SafeString("Out"), nullptr);
    holder->bindAnim(2, sead::SafeString("Loop"), nullptr);
    in = playOf(holder, 0);
    out = playOf(holder, 1);
    loop = playOf(holder, 2);
    in.holdAtStart();   // 0x002313DC
    makeInput(*this, holder);
}

// 0x00254ECC
void MessageNextIcon::setButtons(uint32_t buttons) { input->buttons = buttons; }

// 0x002313C4, which runs on into 0x002313DC
void MessageNextIcon::startIn() {
    UiNode1B6E04::startIn();
    loop.holdAtStart();
}

// 0x00254E90
void MessageNextIcon::startShown() {
    UiNode1B6E04::startShown();   // 0x00232468
    input->flags |= UiInput::kHasPane;
    input->flags |= UiInput::kSelected;
    loop.play(1.0f);
}

// 0x00254E18
void MessageNextIcon::shown() {
    if (!input->selectable() || !(input->flags & UiInput::kActive))
        return;
    loop.stop();
    leave();   // 0x0012C718
    soundAt(*this, "SE_S_TALK_NEXT");
}

// 0x00254ED8: its layout's animations left as they are, as no other node's are.
void MessageNextIcon::hide() {
    input->reset();
    input->flags &= uint16_t(~UiInput::kSelected);
}

// 0x00425D24
MessageButton::MessageButton(LayoutHolder* window, const sead::SafeString& part) {
    LayoutHolder* const holder = attachPart(window, part);
    m1C = holder;
    m18 |= 0x10;
    holder->allocAnims(3);
    holder->bindAnim(0, sead::SafeString("OnOff"), nullptr);
    holder->bindAnim(1, sead::SafeString("Loop"), nullptr);
    holder->bindAnim(2, sead::SafeString("Decide"), nullptr);
    loop = playOf(holder, 1);
    makeInput(*this, holder);
    input->buttons = 1;
    input->flags = uint16_t(input->flags & ~0x40);
    nw::lyt::Pane* const pane = m1C->findPane(sead::SafeString("T_Btn_00"));
    if (pane && nw::lyt::isDerivedFrom(pane->typeInfo3ds(), 0x0070B880))   // the game's text box's
        text = static_cast<nw::lyt::GameTextBox*>(pane);
    setUpStates(state, this, kButtonRows, 0x00425F30, 0x00425F94);
    state.changeState(Idle);   // 0x0066C19C
}

// 0x004259EC
void MessageButton::enterIdle() {
    onOff.layout = m1C;
    onOff.index = 0;
    onOff.mode = LayoutPlay::Forward;
    onOff.holdAtStart();   // 0x002313DC
}

// 0x004258DC
void MessageButton::shown() { state.executeState(0x0042591C); }

// 0x00425BEC
void MessageButton::reset() {
    input->reset();
    input->flags &= uint16_t(~UiInput::kSelected);
    m79 = 0;
    state.changeState(ToIdle);
    onOff.finish();   // 0x00231340
    state.changeState(Idle);
}

// 0x00425CC8: 0x00425BEC's own code again, then the base's.
void MessageButton::hide() {
    reset();
    UiNode1B6E04::hide();
}

// 0x00231320, which runs on into 0x00231340
void MessageButton::select() {
    state.changeState(ToSelected);
    onOff.finish();
}

// 0x00425C38
void MessageButton::setText(MessageText* from) {
    if (!text || !from)
        return;
    text->tags.owner = from;
    from->tags = &text->tags;
    from->lines = 0;
    from->idCount = 0;
    text->setString(from->text, 0, uint16_t(from->m20 / 2), from->buffer + from->bytes / 2);   // slot +0x60
    m78 = !(from->inner != 0 && from->m40 == 0);
    input->buttons = m78 ? 1 : 3;   // A, or B too
}

// 0x00425B24
void MessageButton::enterToIdle() { playNow(onOff, m1C, 0, LayoutPlay::Backward); }
// 0x0042599C
void MessageButton::executeToIdle() {
    if (!playsStill(*this, onOff, 0x004259AC))
        state.changeState(Idle);
}
// 0x00425BCC
void MessageButton::enterToSelected() { playNow(onOff, m1C, 0, LayoutPlay::Forward); }
// 0x00425B48
void MessageButton::executeToSelected() {
    if (!playsStill(*this, onOff, 0x00425B58))
        state.changeState(Selected);
}
// 0x00425BAC
void MessageButton::enterSelected() {
    input->flags |= UiInput::kSelected;
    loop.play(1.0f);
}
// 0x00425A04
void MessageButton::executeSelected() {
    if (m79 && (input->flags & UiInput::kActive))
        state.changeState(Decide);
}
// 0x00425B94
void MessageButton::exitSelected(int32_t) {
    input->flags &= uint16_t(~UiInput::kSelected);
    loop.stop();
}
// 0x00425A34
void MessageButton::enterDecide() {
    playNow(onOff, m1C, 2, LayoutPlay::Forward);
    sound::SoundSystem::stopPoolNamed(sound::SoundSystem::sInstance, sead::SafeString("SE_S_TALK_SELECT_START"), 0);   // 0x002DF0B0
    soundAt(*this, m78 ? "SE_S_TALK_DECIDE_YES" : "SE_S_TALK_DECIDE_NO");
}
// 0x00425954
void MessageButton::executeDecide() {
    if (!playsStill(*this, onOff, 0x00425964))
        state.changeState(Decided);
}

// 0x00441330. The text boxes made with the layout keep no commands (0x0070B878) until the window is whole.
MessageWindowBase::MessageWindowBase(const sead::SafeString& layout_, const sead::SafeString& textPane,
                                     const sead::SafeString& iconPart, uint32_t address3ds)
    : UiNode4B9A10(1, address3ds) {
    text = game_new<MessageText>(uint16_t(0x400), nullptr, uint8_t(0));   // 0x0017A520
    layoutName.copy(layout_);
    nw::lyt::gTextBoxesDeferred = 1;
    loadNodeLayout(*this, sead::SafeString(layoutName.cstr()), nullptr);   // slot +0x38
    LayoutHolder* const holder = m1C;
    nw::lyt::Pane* const pane = holder->findPane(textPane);
    if (pane && nw::lyt::isDerivedFrom(pane->typeInfo3ds(), 0x00714C9C))   // the text box's
        textBox = static_cast<nw::lyt::GameTextBox*>(pane);
    if (!textBox)   // FIX (A)
        originalFaults(0x004414F8, "a message window whose layout has no such text box");
    lineSpace = textBox->lineSpace;
    penY = textBox->penStart[1];
    textBox->tags.owner = text;
    if (!text)   // FIX (A)
        originalFaults(0x00441518, "no room for a message window's text");
    text->tags = &textBox->tags;
    if (iconPart.cstr()[0] != '\0') {
        icon = game_new<MessageNextIcon>(holder, iconPart);
        if (!icon)   // FIX (A)
            originalFaults(0x00254ECC, "no room for a message window's icon");
        icon->setButtons(3);
        addChild(icon);   // 0x004B948C
    }
    setUpStates(baseState, this, kBaseRows, 0x004415B0, 0x00441614);
    baseState.changeState(Invalid);   // 0x0066C748
    nw::lyt::gTextBoxesDeferred = 0;
}

// 0x00440CE4
void MessageWindowBase::startIn() {
    UiNode1B6E04::startIn();
    baseState.changeState(RunMsg);
}

// 0x00440CC0
void MessageWindowBase::startShown() {
    UiNode1B6E04::startShown();   // 0x00232468
    openMenus(0x00166570).push(this);
}

// 0x00440C48
void MessageWindowBase::shown() { baseState.executeState(0x00440C88); }

// 0x00440E38
void MessageWindowBase::startOut() {
    UiNode1B6E04::startOut();
    if (icon)
        icon->dismiss();   // 0x0012C790
}

// 0x004412DC
void MessageWindowBase::hide() {
    if (icon) {
        icon->dismiss();
        icon->finish();   // 0x001B6B38
    }
    textPlace = 0;
    baseState.changeState(Invalid);
    openMenus(0x00166628).remove(this);
    UiNode1B6E04::hide();
}

// 0x00441278
void MessageWindowBase::setMessage(const FoundMessage& message) { m84 = text->begin(message); }

// 0x0044121C
void MessageWindowBase::changeMessage(const FoundMessage& message) {
    if (baseState.current != EndMsg)
        return;
    m84 = text->begin(message);
    baseState.changeState(hasButtons() ? Reset : RunMsg);
}

// 0x00440F00, which 0x00440EF8 runs on into
void MessageWindowBase::clearAnswer() {
    if (baseState.current != WaitChoice)
        m8A = 0xFF;
}

// 0x00573C24
bool MessageWindowBase::downPressed() const { return (pressedOn(*this, 0x00573C40) & UiCursor::kDown) != 0; }
// 0x00573C5C
bool MessageWindowBase::upPressed() const { return (pressedOn(*this, 0x00573C78) & UiCursor::kUp) != 0; }

void MessageWindowBase::showText() {
    const uint16_t n = text->shown();   // 0x00524708
    text->lines = 0;
    text->idCount = 0;
    textBox->setString(text->text, 0, n, text->buffer + text->bytes / 2);   // slot +0x60
    text->write();   // 0x0017A190
}

// 0x00440F34
void MessageWindowBase::enterRunMsg() {
    startWriting();
    if (mE2) {
        text->hurry();   // 0x00178B5C
        if (textBox)
            showText();
    }
    if (text->m3E)
        playAction();
}

// 0x00440D04
void MessageWindowBase::executeRunMsg() {
    if (int32_t(int16_t(mE0)) <= int32_t(baseState.count) && !FaderSet::busy(FaderSet::sInstance) &&   // 0x00520B48
        (text->pageFull() || text->ended() || !textBox || !text->m28[2]))
        baseState.changeState(text->ended() && uint16_t(int8_t(text->m2F)) >= 2 ? WaitChoice : WaitNext);
    if (hurried())
        text->hurry();
    if (textBox)
        showText();
}

// 0x00440F14
void MessageWindowBase::exitRunMsg(int32_t) { endWriting(); }

// 0x004411D0
void MessageWindowBase::enterWaitNext() {
    if (icon && text->m38 == 0)
        icon->next = kIn;
}

// 0x00440E6C
void MessageWindowBase::executeWaitNext() {
    if (icon && (icon->state != kHidden || icon->next != kHidden))
        return;
    if (!text->ended()) {
        m84 = text->nextPage();
        baseState.changeState(RunMsg);
    } else {
        baseState.changeState(EndMsg);
    }
}

// 0x004411F4
void MessageWindowBase::enterWaitChoice() {
    m89 = text->m2F;
    m8A = 0xFF;
    startChoice();
}

// 0x00440FD0
void MessageWindowBase::executeWaitChoice() {
    if (!choiceReady())
        return;
    if (answer() >= 0 && chosen()) {
        baseState.changeState(EndMsg);
        return;
    }
    if (choosing() || !openMenus(0x005228A4).isTop(this))
        return;
    constexpr uint32_t kA = 1, kB = 2;
    const int8_t before = answer();
    if (before < 0) {
        if (downPressed() || upPressed() || (pressedOn(*this, 0x00441190) & (kA | kB)))
            m8A = 0;
    } else {
        const uint32_t pressed = pressedOn(*this, 0x00441084);
        if (pressed & kA) {
        } else if (pressed & kB) {   // to the last choice, when cancelling gives it
            const MessageText* const last = text->choice(uint32_t(m89) - 1);
            if (!last)   // FIX (A)
                originalFaults(0x004410B8, "a choice with no text");
            if (last->inner != 0 && last->m40 == 0)
                m8A = uint8_t(m89 - 1);
        } else if (upPressed()) {
            m8A = uint8_t((before > 0 ? before : m89) - 1);
        } else if (downPressed()) {
            m8A = uint8_t(m8A + 1);
            if (answer() >= int32_t(m89))
                m8A = 0;
        }
    }
    if (answer() != before)
        choiceMoved(before);
}

// 0x00440F20
void MessageWindowBase::enterEndMsg() {
    if (mE3)
        leave();   // 0x0012C718
}

// 0x00440EE8
void MessageWindowBase::enterReset() { startReset(); }

// 0x00440C18
void MessageWindowBase::executeReset() {
    if (resetEnded())
        baseState.changeState(RunMsg);
}

// 0x00488234. A kind past the ten takes the first's layout.
MessageWindow::MessageWindow(uint32_t kind, uint32_t address3ds)
    : MessageWindowBase(sead::SafeString(kLayouts[kind < kKinds ? kind : 0]), sead::SafeString("T_3lines_00"),
                        sead::SafeString("L_ArrowIcon_00"), address3ds) {
    LayoutHolder* const holder = m1C;
    holder->allocAnims(kind == kSystem ? 9 : kind == kKenja ? 8 : 7);
    static const char* const kAnims[7] = {"In", "Out", "Action", "InOutBtn2", "InOutBtn3", "InOutBtn4", "Loop"};
    for (int32_t i = 0; i < 7; ++i)
        holder->bindAnim(i, sead::SafeString(kAnims[i]), nullptr);
    if (kind == kSystem) {
        holder->bindAnim(7, sead::SafeString("InSaveIcon"), nullptr);
        holder->bindAnim(8, sead::SafeString("LoopSaveIcon"), nullptr);
    } else if (kind == kKenja) {
        holder->bindAnim(7, sead::SafeString("Color"), nullptr);
    }
    in = playOf(holder, 0);
    out = playOf(holder, 1);
    for (int16_t i = 1; i < kButtons; ++i)
        buttonsIn[i] = playOf(holder, int16_t(2 + i));
    makeInput(*this, holder);
    input->buttons = 0x1B;
    input->flags |= 1;
    for (int32_t i = 0; i < kButtons; ++i) {
        const sead::FormatFixedSafeString<16> part("L_Btn_%02d", i);   // 0x004994B0
        buttons[i] = game_new<MessageButton>(m1C, sead::SafeString(part.cstr()));
        addChild(buttons[i]);   // 0x004B948C
        buttons[i]->next = kIn;
    }
    mE0 = 0;
    if (kind != kSystem) {
        namePlate = m1C->findPane(sead::SafeString("W_Name_00"));
        if (namePlate)
            namePlateWidth = namePlate->size[0];
    }
    text->m41 = namePlate ? 1 : 0;   // 0x00428AB4
    setUpStates(state, this, kWindowRows, 0x00488764, 0x004887C8);
    if (nw::lyt::Pane* const pane = m1C->findPane(sead::SafeString("N_Window_00"))) {
        pane->translate[1] = 0.0f;
        pane->flags |= 0x10;
    }
    placeText(textPlace);
}

// 0x00487AFC
void MessageWindow::placeText(uint8_t where) {
    static const char* const kPlaces[3] = {"N_PosB_00", "N_PosC_00", "N_PosT_00"};
    nw::lyt::Pane* const pane = m1C->findPane(sead::SafeString("N_Window_00"));
    if (!pane || where > 2)
        return;
    nw::lyt::Pane* const under = m1C->findPane(sead::SafeString(kPlaces[where]));
    if (!under)
        return;
    if (pane->parent)
        pane->parent->removeChild(pane);   // 0x003FF904
    under->appendChild(pane);              // 0x003FF898
    m1C->flags |= 2;
    textPlace = where;
}

// 0x00487930
void MessageWindow::startIn() {
    MessageWindowBase::startIn();
    state.changeState(WriteMsg);   // 0x0066F3FC
    if (talkSounds())
        sound::SoundSystem::talkStarted(sound::SoundSystem::sInstance, 0, 0);   // 0x004EC690
}

void MessageWindow::playLoop() { playNow(buttonsIn[0], m1C, 6, LayoutPlay::Forward); }

// 0x004878F8
void MessageWindow::startShown() {
    MessageWindowBase::startShown();
    playLoop();
}

// 0x00487828
void MessageWindow::shown() {
    MessageWindowBase::shown();
    state.executeState(0x00487870);
    if (buttonsIn[0].index == 2 && !buttonsIn[0].playing())   // Action over
        playLoop();
}

// 0x00487A88
void MessageWindow::startOut() {
    if (buttonsShown) {
        buttonsShown->mode = LayoutPlay::Backward;
        buttonsShown->play(1.0f);
    }
    if (talkSounds())
        sound::SoundSystem::talkEnded(sound::SoundSystem::sInstance);   // 0x004EC8E8
    buttonsIn[0].stop();
    MessageWindowBase::startOut();
}

// 0x00487A0C
bool MessageWindow::outEnded() {
    return MessageWindowBase::outEnded() &&
           !(buttonsShown && buttonsShown->layout && playsStill(*this, *buttonsShown, 0x00487A44));
}

// 0x00441298, which runs on into 0x004412DC. It looks at each of its buttons and does nothing with them.
void MessageWindow::hide() {
    state.changeState(WindowInvalid);
    MessageWindowBase::hide();
}

// 0x0048817C
void MessageWindow::startWriting() {
    input->flags &= uint16_t(~UiInput::kDisabled);
    input->flags |= UiInput::kSelected;
    addInput(input);    // 0x004B9660
    text->m24 = 2;      // 0x00428968
    if (!textBox)       // 0x0042892C, 0x00428948, 0x004288B0, 0x004288EC
        return;
    // letters larger than usual start at the box's top, their lines with no room between them
    textBox->penStart[1] = m84 ? 0.0f : penY;   // 0x0012F080
    const float space = m84 ? 0.0f : lineSpace;
    if (textBox->lineSpace != space) {
        textBox->bits |= 4;
        textBox->lineSpace = space;
    }
}

// 0x0057CB54: touched anywhere, or A or B
bool MessageWindow::hurried() const {
    return openMenus(0x00522828).touched(this) || (input->flags & UiInput::kActive);
}

// 0x00487F04
void MessageWindow::endWriting() {
    removeInput(input);   // 0x004B96A0
    input->flags |= UiInput::kDisabled;
    input->flags &= uint16_t(~UiInput::kSelected);
}

// 0x00487C64
void MessageWindow::startChoice() { state.changeState(BtnIn); }

// 0x00487DD4
void MessageWindow::choiceMoved(int32_t from) {
    if (from >= 0)
        buttonOn(from).state.changeState(MessageButton::ToIdle);
    buttonOn(answer()).state.changeState(MessageButton::ToSelected);
    soundAt(buttonOn(answer()), "SE_S_TALK_SELECT");
}

bool MessageWindow::choosing() const { return answer() >= 0 && buttonOn(answer()).deciding(); }   // 0x0057CBA0
bool MessageWindow::chosen() const { return answer() >= 0 && buttonOn(answer()).decided(); }      // 0x0057CBC8

// 0x00487A74
void MessageWindow::startReset() { state.changeState(BtnOut); }

// 0x00487C28
void MessageWindow::playAction() {
    buttonsIn[0].stop();
    playNow(buttonsIn[0], m1C, 2, LayoutPlay::Forward);
}

// 0x00487EE0
void MessageWindow::enterWriteMsg() {
    if (buttonsShown) {
        buttonsShown->stop();
        buttonsShown = nullptr;
    }
}

// 0x00487C78. A count that is not 2 to 4 is taken as two buttons, the other layouts' left as they play.
void MessageWindow::enterBtnIn() {
    if (m89 >= 2 && m89 <= 4) {
        buttonsShown = &buttonsIn[m89 - 1];
        for (int32_t i = 1; i < kButtons; ++i)
            if (&buttonsIn[i] != buttonsShown)
                buttonsIn[i].stop();
    } else {
        buttonsShown = &buttonsIn[1];
        m89 = 2;
    }
    buttonsShown->mode = LayoutPlay::Forward;
    buttonsShown->play(1.0f);
    for (uint32_t i = 0; i < m89; ++i) {
        buttons[i]->setText(text->choice(i));   // 0x005702A0
        buttons[i]->reset();
    }
    buttons[0]->select();
    m8A = 0;
    sound::SoundSystem::startChecked(sound::SoundSystem::sInstance, sead::SafeString("SE_S_TALK_SELECT_START"), nullptr);   // 0x00587F74
}

// 0x004877DC
void MessageWindow::executeBtnIn() {
    if (!buttonsShown)   // FIX (A)
        originalFaults(0x004877E4, "a message window's buttons coming in with none chosen");
    if (!playsStill(*this, *buttonsShown, 0x004877F0))
        state.changeState(BtnWait);
}

// 0x00487C00
void MessageWindow::executeBtnWait() {
    if (int32_t(state.count) >= 20)
        state.changeState(Branch);
}

// 0x00487E74
void MessageWindow::enterBranch() {
    for (int32_t i = 0; i < m89 && i < kButtons; ++i)
        buttons[i]->m79 = 1;
}

// 0x00487EB0
void MessageWindow::enterBtnOut() {
    if (buttonsShown) {
        buttonsShown->mode = LayoutPlay::Backward;
        buttonsShown->play(1.0f);
    }
}

// 0x0048798C. It looks at each of its buttons and does nothing with them.
void MessageWindow::executeBtnOut() {
    if (buttonsShown && buttonsShown->layout && playsStill(*this, *buttonsShown, 0x004879B8))
        return;
    state.changeState(WriteMsg);
}

// 0x0047353C. With no object at 0x00709DF8, both icons stay as the layout has them.
SystemMessageWindow::SystemMessageWindow(uint32_t address3ds) : MessageWindow(kSystem, address3ds) {
    // The kinds of room (its table at 0x004735E0) that show the second icon.
    constexpr uint32_t kSecond = 1u << 1 | 1u << 3 | 1u << 5 | 0x1Fu << 13 | 7u << 19 | 0xFu << 23;
    const Object00709DF8* const world = Object00709DF8::sInstance;
    if (!world)
        return;
    nw::lyt::Pane* const first = m1C->findPane(sead::SafeString("P_SaveIconO_00"));
    nw::lyt::Pane* const second = m1C->findPane(sead::SafeString("P_SaveIconU_00"));
    const uint32_t kind = uint32_t(int32_t(world->room.kind));
    const bool useSecond = kind < 27 && (kSecond >> kind & 1);
    m1C->setVisible(first, !useSecond);
    m1C->setVisible(second, useSecond);
}

// 0x00473468
void SystemMessageWindow::startIn() {
    MessageWindow::startIn();   // its own code again
    m160 = kOff;
}

namespace {

// Whether the animation passed its frame 0 in its last step, going round either way. A frame that is no number is taken as the
// original's compares take it.
bool passedStart(const LayoutAnim& a) {
    const float now = a.frame, last = a.lastFrame, end = a.frames;
    if (last <= now)
        return last < 0.0f && now >= 0.0f;
    if (end <= last || !(last < 0.0f) || !(0.0f <= end))
        return 0.0f <= now;
    return true;
}

}  // namespace

// 0x00473148: MessageWindow's own code again, then the save's icon.
void SystemMessageWindow::shown() {
    MessageWindowBase::shown();
    state.executeState(0x00473194);
    if (buttonsIn[0].index == 2 && !buttonsIn[0].playing())
        playLoop();
    switch (m160) {
    case kComing: {
        const LayoutAnim& a = m1C->at(saveIcon.index, 0x00473288);
        if (a.loop || !(a.speed >= 0.0f ? a.frame == a.frames : a.frame <= 0.0f))
            return;
        playNow(saveIcon, m1C, 8, LayoutPlay::Forward);
        m160 = kTurning;
        return;
    }
    case kTurning: {
        if (m161 == 0)
            return;
        const int32_t turns = playsStill(*this, saveIcon, 0x00473314) ? int32_t(m1C->at(saveIcon.index, 0x0047334C).turns) : 0;
        if (turns < int32_t(m161))
            return;
        break;
    }
    case kEnding:
        if (saveIcon.playing() && !passedStart(m1C->at(saveIcon.index, 0x004733C0)))
            return;
        break;
    case kGoing:
        if (!saveIcon.playing()) {
            saveIcon.stop();
            m160 = kOff;
        }
        return;
    default:
        return;
    }
    playNow(saveIcon, m1C, 7, LayoutPlay::Backward);
    m160 = kGoing;
}

// 0x004734C4
void SystemMessageWindow::showSaveIcon(uint8_t turns) {
    if (m160 == kComing || m160 == kTurning)
        return;
    playNow(saveIcon, m1C, 7, LayoutPlay::Forward);
    m161 = turns;
    m160 = kComing;
}

// 0x00473518
void SystemMessageWindow::endSaveIcon() {
    if (m161 == 0 && (m160 == kComing || m160 == kTurning))
        m160 = kEnding;
}

SystemMessage* SystemMessage::sInstance = nullptr;
sead::SingletonDisposer<SystemMessage>* SystemMessage::sSingletonDisposer_ = nullptr;

// 0x002DF790
SystemMessage* SystemMessage::createInstance(sead::Heap* heap) {
    if (sInstance)
        return sInstance;
    void* const block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(SystemMessage));   // 0x0010CEE0
    if (!block)   // FIX (A)
        originalFaults(0x0010DA88, "no room for the messages' holder: its disposer made through null");
    SystemMessage* const made = new (block) SystemMessage(heap, sead::Heap::address3ds(block));
    sSingletonDisposer_ = &made->singletonDisposer;
    sInstance = made;
    return made;
}

// 0x002DF8FC: the instance's own destructor (0x002DFB34) does nothing. Its window goes as the heap's own disposers do.
void SystemMessage::deleteSingleton_() { sInstance = nullptr; }

// 0x004B9930, falling into 0x004B9958
void SystemMessage::makeWindow() {
    void* const block = sead::allocFromCurrentHeap(SystemMessageWindow::k3dsSize, sizeof(SystemMessageWindow));
    window = block ? new (block) SystemMessageWindow(sead::Heap::address3ds(block)) : nullptr;
    registerNode(window, 2);
}

namespace {

// The message in the player's own file "Common"; false when it has none by that label.
bool findSystemMessage(FoundMessage* out, SystemMessage::Message message) {
    static const char* const kLabels[] = {"cmn_fileselect_preparing", "cmn_fileselect_initialized", "cmn_fileformat_ask",
                                          "cmn_fileformat_confirm", "cmn_fileformat_formatting", "cmn_fileformat_formatted"};
    if (!MsgMgr::sInstance)   // FIX (A)
        originalFaults(0x005826DC, "no message manager: its files looked for through null");
    return MsgMgr::sInstance->findMessage(out, sead::SafeString("Common"), sead::SafeString(kLabels[message]));   // 0x005826A4
}

}  // namespace

void SystemMessage::open(Message message) {
    FoundMessage found;
    if (findSystemMessage(&found, message))
        window->setMessage(found);
    window->bringBack();   // 0x001B6C2C
}

void SystemMessage::change(Message message) {
    FoundMessage found;
    if (findSystemMessage(&found, message))
        window->changeMessage(found);
}

// 0x002DF63C
void SystemMessage::showSaveIcon() {
    if (!window->saveIconOn())
        window->showSaveIcon(0);
}

// 0x002DF6D8
void SystemMessage::endSaveIcon() {
    if (window->saveIconOn())
        window->endSaveIcon();
}

// 0x002DF678
void SystemMessage::close() {
    endSaveIcon();
    UiNode& node = *window;
    if (node.state == UiNode::kIn || (node.state == UiNode::kShown && node.next == UiNode::kShown))
        node.leave();   // 0x0012C718
}

}  // namespace albw
