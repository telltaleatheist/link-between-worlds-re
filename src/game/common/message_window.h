// The game's message window, as the first scene makes it (docs/first-scene.md; docs/render-task.md, "The first scene"):
// a layout with a text box, an icon that says there is more, up to four buttons, and the object that writes the text out.
// The states' names are the binary's texts; the classes' names are ours. What the window does once it is shown is not
// ported: each of those functions stops the program by its address.
#ifndef ALBW_GAME_COMMON_MESSAGE_WINDOW_H
#define ALBW_GAME_COMMON_MESSAGE_WINDOW_H

#include <cstdint>

#include "game/common/layout_holder.h"
#include "game/common/object_0070b800.h"
#include "game/common/state_mgr.h"
#include "game/layout/text_box.h"
#include "game/message/msg_mgr.h"
#include "game/sead/ptr_array.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace albw {

// What writes a message into a text box letter by letter (0x78 bytes; 0x0017A520). The outer one makes four more, each
// with a 0x80-byte text of its own.
struct MessageText : nw::lyt::TagOwner {
    static constexpr uint32_t k3dsSize = 0x78;
    static constexpr int32_t kInner = 4;
    // `textBytes` of text from `heap` (the current heap when null); `inner_`: this is one of the four.
    MessageText(uint16_t textBytes, sead::Heap* heap, uint8_t inner_);
    // 0x001788DC: the message kept, then written out (0x001788EC, which it runs on into).
    void begin(const FoundMessage& message);
    // 0x001788EC, not ported: the message's text and what its tags stand for written into the buffer, its lines counted. It
    // stops the program; the tests answer it.
    static void (*sWrite)(MessageText& text);

    nw::lyt::GameTagProcessor* tags = nullptr;   // +0x00: its text box's
    uint16_t bytes;                              // +0x04: the room for its text
    uint16_t m06 = 0;                            // +0x06
    uint16_t* buffer = nullptr;                  // +0x0C: the start of the room; TagOwner's `text` is +0x08
    FoundMessage found;                          // +0x10: the message it writes
    uint16_t m20 = 0;                            // +0x20: the bytes of its text
    uint16_t m24 = 4, m26 = 0;                   // +0x24
    uint8_t m28[3] = {};                         // +0x28
    uint8_t m2D = 0;                             // +0x2D
    uint8_t inner;                               // +0x2E
    uint8_t m2F = 0;                             // +0x2F
    uint16_t m30 = 0;                            // +0x30
    uint16_t m36 = 0, m38 = 0;                   // +0x36
    uint8_t m3E = 0, m3F = 0, m40 = 0, m41 = 0;  // +0x3E: +0x41 set when the window has a name plate
    sead::PtrArrayImpl texts = {0, 0, nullptr};  // +0x44: the four
    void* textPtrs[kInner];                      // +0x50: left as the heap's memory was
    uint16_t m60[4] = {};                        // +0x60
    uint32_t m68 = 0, m6C = 0, m70 = 0;          // +0x68
    int32_t m74 = -1;                            // +0x74
};

// The icon that says there is more to read (0x44 bytes; 0x00254EFC, vtable 0x006D682C): a part of the window's layout,
// its animations In, Out and Loop.
struct MessageNextIcon : UiNode1B6E04 {
    static constexpr uint32_t k3dsSize = 0x44;
    MessageNextIcon(LayoutHolder* window, const sead::SafeString& part);
    void setButtons(uint32_t buttons);   // 0x00254ECC
    void startIn() override;      // 0x002313C4, not ported, as are the next three
    void startShown() override;   // 0x00254E90
    void shown() override;        // 0x00254E18
    void hide() override;         // 0x00254ED8

    LayoutPlay loop;                             // +0x38
};

// One of the window's buttons (0x7C bytes; 0x00425D24, vtable 0x006F0D18): a part of the window's layout, its text
// T_Btn_00 and its animations OnOff, Loop and Decide.
struct MessageButton : UiNode1B6E04 {
    static constexpr uint32_t k3dsSize = 0x7C;
    enum State : int8_t { ToIdle, Idle, ToSelected, Selected, Decide, Decided, kStates };
    MessageButton(LayoutHolder* window, const sead::SafeString& part);
    void shown() override;        // 0x004258DC
    void startOut() override {}   // 0x004259E4
    void hide() override;         // 0x00425CC8, not ported

    // The states' handlers (the table at 0x006A6BB0). Those not ported stop the program.
    void enterToIdle();           // 0x00425B24
    void executeToIdle();         // 0x0042599C
    void enterIdle();             // 0x004259EC: OnOff held at its start
    void executeIdle() {}         // 0x00425D20
    void enterToSelected();       // 0x00425BCC
    void executeToSelected();     // 0x00425B48
    void enterSelected();         // 0x00425BAC
    void executeSelected();       // 0x00425A04
    void exitSelected(int32_t);   // 0x00425B94
    void enterDecide();           // 0x00425A34
    void executeDecide();         // 0x00425954
    void enterDecided() {}        // 0x00425B90
    void executeDecided() {}      // 0x004259E8

    StateMgr<MessageButton> state;               // +0x38
    LayoutPlay onOff;                            // +0x5C: set by each state that plays it
    LayoutPlay loop;                             // +0x68
    nw::lyt::GameTextBox* text = nullptr;        // +0x74: null when the pane named is no text box
    uint8_t m78 = 1, m79 = 0;                    // +0x78
};

// The window without its buttons (0xE4 bytes; 0x00441330, vtable 0x006F1758, its disposer's 0x006F1804).
struct MessageWindowBase : UiNode4B9A10 {
    enum BaseState : int8_t { Invalid, RunMsg, WaitNext, WaitChoice, EndMsg, Reset, kBaseStates };
    // `layout_` the layout's name, `textPane` its text box, `iconPart` its icon's part (none for an empty name).
    MessageWindowBase(const sead::SafeString& layout_, const sead::SafeString& textPane,
                      const sead::SafeString& iconPart, uint32_t address3ds);

    void startIn() override;      // 0x00440CE4, not ported, as are the next four
    void startShown() override;   // 0x00440CC0
    void shown() override;        // 0x00440C48
    void startOut() override;     // 0x00440E38
    void hide() override;         // 0x004412DC

    // The states' handlers (the table at 0x006A69BC). Those not ported stop the program.
    void enterInvalid() {}        // 0x004411CC
    void executeInvalid() {}      // 0x00440E64
    void enterRunMsg();           // 0x00440F34
    void executeRunMsg();         // 0x00440D04
    void exitRunMsg(int32_t);     // 0x00440F14
    void enterWaitNext();         // 0x004411D0
    void executeWaitNext();       // 0x00440E6C
    void enterWaitChoice();       // 0x004411F4
    void executeWaitChoice();     // 0x00440FD0
    void enterEndMsg();           // 0x00440F20
    void executeEndMsg() {}       // 0x00440D00
    void enterReset();            // 0x00440EE8
    void executeReset();          // 0x00440C18

    MessageText* text = nullptr;                 // +0x74
    nw::lyt::GameTextBox* textBox = nullptr;     // +0x78
    float lineSpace = 0.0f;                      // +0x7C: the text box's, as the file has it
    float penY = 0.0f;                           // +0x80: the same
    uint8_t m84 = 0;                             // +0x84
    uint8_t textPlace = 0;                       // +0x88: where placeText last put the text
    uint8_t m89 = 0, m8A = 0xFF;                 // +0x89
    StateMgr<MessageWindowBase> baseState;       // +0x8C
    sead::FixedSafeString<0x20> layoutName;      // +0xB0 (vtable 0x006F5BF8)
    MessageNextIcon* icon = nullptr;             // +0xDC
    uint16_t mE0 = 0x1E;                         // +0xE0
    uint8_t mE2 = 0, mE3 = 0;                    // +0xE2
};

// The window with its buttons (0x154 bytes; 0x00488234, vtable 0x006F4138, its disposer's 0x006F41E4), one layout for
// each of ten kinds: the plain one, eight for who speaks or where, and the system's.
struct MessageWindow : MessageWindowBase {
    static constexpr int32_t kButtons = 4;
    enum Kind : uint32_t { kKenja = 4, kSystem = 9, kKinds };
    enum State : int8_t { WindowInvalid, WriteMsg, BtnIn, BtnWait, Branch, BtnOut, kStates };
    MessageWindow(uint32_t kind, uint32_t address3ds);

    // 0x00487AFC: the text's pane (N_Window_00) put under N_PosB_00, N_PosC_00 or N_PosT_00 for 0, 1 and 2; nothing for
    // any other place, or with either pane missing.
    void placeText(uint8_t where);

    void startIn() override;      // 0x00487930, not ported, as are the next five
    void startShown() override;   // 0x004878F8
    void shown() override;        // 0x00487828
    void startOut() override;     // 0x00487A88
    bool outEnded() override;     // 0x00487A0C
    void hide() override;         // 0x00441298

    // The states' handlers (the table at 0x006A64A8). Those not ported stop the program.
    void enterInvalidWindow() {}     // 0x00487EDC
    void executeInvalidWindow() {}   // 0x00487C20
    void enterWriteMsg();            // 0x00487EE0
    void executeWriteMsg() {}        // 0x00487C24
    void enterBtnIn();               // 0x00487C78
    void executeBtnIn();             // 0x004877DC
    void enterBtnWait() {}           // 0x00487ED8
    void executeBtnWait();           // 0x00487C00
    void enterBranch();              // 0x00487E74
    void executeBranch() {}          // 0x00487988
    void enterBtnOut();              // 0x00487EB0
    void executeBtnOut();            // 0x0048798C

    StateMgr<MessageWindow> state;               // +0xE4
    LayoutPlay buttonsIn[kButtons];              // +0x108: InOutBtn2 to InOutBtn4 from the second; none for one button
    uint32_t m138 = 0;                           // +0x138
    MessageButton* buttons[kButtons] = {};       // +0x13C
    nw::lyt::Pane* namePlate = nullptr;          // +0x14C: W_Name_00; the system's window has none
    float namePlateWidth = 0.0f;                 // +0x150
};

// The window for the game's own messages (0x164 bytes; 0x0047353C, vtable 0x006F3090, its disposer's 0x006F313C): the
// ninth kind, with an icon for the save, one of two by the kind of room.
struct SystemMessageWindow : MessageWindow {
    static constexpr uint32_t k3dsSize = 0x164;
    explicit SystemMessageWindow(uint32_t address3ds);
    void startIn() override;   // 0x00473468, not ported, as is the next
    void shown() override;     // 0x00473148

    LayoutPlay saveIcon;                         // +0x154
    uint8_t m160 = 0, m161 = 0;                  // +0x160
};

// The holder of the game's own messages' window (0x18 bytes, vtable 0x006DD8F8, its disposer's 0x006EF760).
class SystemMessage {
public:
    static constexpr uint32_t k3dsSize = 0x18;
    static SystemMessage* sInstance;                                     // 0x00714248
    static sead::SingletonDisposer<SystemMessage>* sSingletonDisposer_;   // 0x0071424C
    // 0x002DF790: made once in `heap` (the current heap when null).
    static SystemMessage* createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // 0x002DF8FC, the disposer's destructor past its check: the instance let go

    SystemMessage(sead::Heap* heap, uint32_t address3ds) : singletonDisposer(heap, address3ds + 4) {}
    // 0x004B9930: the window made and put in the interface's list of nodes with order 2.
    void makeWindow();

    sead::SingletonDisposer<SystemMessage> singletonDisposer;   // +0x04
    SystemMessageWindow* window = nullptr;       // +0x14
};

}  // namespace albw

#endif
