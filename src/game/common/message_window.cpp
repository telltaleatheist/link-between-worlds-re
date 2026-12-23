// The game's message window (message_window.h; docs/first-scene.md).
#include "game/common/message_window.h"

#include <new>

#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/layout/animation.h"
#include "game/sead/heap.h"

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
        text = buffer;
    }
    if (inner != 0)
        return;
    for (int32_t i = 0; i < kInner; ++i)
        texts.pushBack(game_new<MessageText>(uint16_t(0x80), heap, uint8_t(1)));
}

// 0x001788DC
void MessageText::begin(const FoundMessage& message) {
    found = message;
    sWrite(*this);
}
void (*MessageText::sWrite)(MessageText& text) = [](MessageText&) { notPorted(0x001788EC); };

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

void MessageNextIcon::startIn() { notPorted(0x002313C4); }
void MessageNextIcon::startShown() { notPorted(0x00254E90); }
void MessageNextIcon::shown() { notPorted(0x00254E18); }
void MessageNextIcon::hide() { notPorted(0x00254ED8); }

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
void MessageButton::hide() { notPorted(0x00425CC8); }
void MessageButton::enterToIdle() { notPorted(0x00425B24); }
void MessageButton::executeToIdle() { notPorted(0x0042599C); }
void MessageButton::enterToSelected() { notPorted(0x00425BCC); }
void MessageButton::executeToSelected() { notPorted(0x00425B48); }
void MessageButton::enterSelected() { notPorted(0x00425BAC); }
void MessageButton::executeSelected() { notPorted(0x00425A04); }
void MessageButton::exitSelected(int32_t) { notPorted(0x00425B94); }
void MessageButton::enterDecide() { notPorted(0x00425A34); }
void MessageButton::executeDecide() { notPorted(0x00425954); }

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

void MessageWindowBase::startIn() { notPorted(0x00440CE4); }
void MessageWindowBase::startShown() { notPorted(0x00440CC0); }
void MessageWindowBase::shown() { notPorted(0x00440C48); }
void MessageWindowBase::startOut() { notPorted(0x00440E38); }
void MessageWindowBase::hide() { notPorted(0x004412DC); }
void MessageWindowBase::enterRunMsg() { notPorted(0x00440F34); }
void MessageWindowBase::executeRunMsg() { notPorted(0x00440D04); }
void MessageWindowBase::exitRunMsg(int32_t) { notPorted(0x00440F14); }
void MessageWindowBase::enterWaitNext() { notPorted(0x004411D0); }
void MessageWindowBase::executeWaitNext() { notPorted(0x00440E6C); }
void MessageWindowBase::enterWaitChoice() { notPorted(0x004411F4); }
void MessageWindowBase::executeWaitChoice() { notPorted(0x00440FD0); }
void MessageWindowBase::enterEndMsg() { notPorted(0x00440F20); }
void MessageWindowBase::enterReset() { notPorted(0x00440EE8); }
void MessageWindowBase::executeReset() { notPorted(0x00440C18); }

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

void MessageWindow::startIn() { notPorted(0x00487930); }
void MessageWindow::startShown() { notPorted(0x004878F8); }
void MessageWindow::shown() { notPorted(0x00487828); }
void MessageWindow::startOut() { notPorted(0x00487A88); }
bool MessageWindow::outEnded() { notPorted(0x00487A0C); }
void MessageWindow::hide() { notPorted(0x00441298); }
void MessageWindow::enterWriteMsg() { notPorted(0x00487EE0); }
void MessageWindow::enterBtnIn() { notPorted(0x00487C78); }
void MessageWindow::executeBtnIn() { notPorted(0x004877DC); }
void MessageWindow::executeBtnWait() { notPorted(0x00487C00); }
void MessageWindow::enterBranch() { notPorted(0x00487E74); }
void MessageWindow::enterBtnOut() { notPorted(0x00487EB0); }
void MessageWindow::executeBtnOut() { notPorted(0x0048798C); }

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

void SystemMessageWindow::startIn() { notPorted(0x00473468); }
void SystemMessageWindow::shown() { notPorted(0x00473148); }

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

}  // namespace albw
