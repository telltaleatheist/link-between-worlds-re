// The game's message window, as the first scene makes it (docs/first-scene.md; docs/render-task.md, "The first scene"):
// a layout with a text box, an icon that says there is more, up to four buttons, and the object that writes the text out.
// The states' names are the binary's texts; the classes' names are ours. docs/first-scene.md has how a message is
// written and what its tags put in it.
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
    // 0x001788DC: the message kept and made ready to write (0x001788EC, which it runs on into); whether its first page has
    // letters larger than usual.
    bool begin(const FoundMessage& message);
    bool start();                        // 0x001788EC
    void write();                        // 0x0017A190: one frame of writing, a letter every `m24` + 1 frames
    // 0x00429FCC: the page written dropped and the next made ready; whether its lines written have letters larger than usual.
    // Nothing, and false, for a message never begun.
    bool nextPage();
    void dropPage();                     // 0x00179664: the page cut off the front of the text, the next piece read after it
    bool hurry();                        // 0x00178B5C: the page written whole at once
    uint16_t shown() const;              // 0x00524708: the characters to show, newlines at their end left out
    bool pageFull() const;               // 0x005246D8: a page is written and more waits
    // The choices' text `i`, or null.
    MessageText* choice(uint32_t i) const {
        return i < uint32_t(texts.ptrNum) ? static_cast<MessageText*>(texts.ptrs[i]) : nullptr;
    }
    bool ended() const { return m28[0] && m36 == 0; }   // inlined: written to its end, and stayed as long as it says
    void nextPiece(uint32_t offset);     // 0x001787B4: the next part of the message put in the buffer `offset` bytes in
    void readTags();                     // 0x00178F40: what the message says of itself: its choices, how long it stays
    void applyTags();                    // 0x00178DB0: those tags cut out, and what others stand for put in
    uint16_t* putFor(uint16_t number, uint16_t* tag, uint16_t* next);   // 0x00179BC4
    uint16_t* cut(uint16_t* from, uint16_t* to);                        // 0x00179104
    uint16_t* put(uint16_t* at, const uint16_t* words, uint32_t size);  // 0x00178AE8
    // 0x001794DC: `value`, or with one below 0 the caller's number `which`, put in with `digits` digits at the least (2 to 5).
    uint16_t* putNumber(uint16_t* at, uint8_t digits, int32_t value, uint8_t which);
    // 0x00179190: the word that goes with the caller's number `which`: of kind `word` 1 (rupees), 2 (seconds) or 3
    // (minutes), one or many; nothing for any other.
    uint16_t* putUnit(uint16_t* at, uint8_t word, uint8_t which);
    // 0x0017988C: the word a tag of group 2, at `tag` and ending at `next`, stands for: a character's, a place's or an
    // item's name from its message file.
    uint16_t* putName(uint16_t* tag, uint16_t* next);
    uint16_t* putMessage(uint16_t* at, const char* label);   // 0x00178CD8: the text `label` of the file "System"

    nw::lyt::GameTagProcessor* tags = nullptr;   // +0x00: its text box's
    uint16_t bytes;                              // +0x04: the room for its text
    uint16_t m06 = 0;                            // +0x06: the bytes of the message read so far
    uint16_t* buffer = nullptr;                  // +0x0C: the start of the room; TagOwner's `text` is +0x08
    FoundMessage found;                          // +0x10: the message it writes
    uint16_t m20 = 0;                            // +0x20: the bytes of its text
    uint16_t m24 = 4, m26 = 0;                   // +0x24: the frames between two letters, and those gone
    uint8_t m28[3] = {};                         // +0x28: written to the end; its last page's, with tag 14; begun
    uint8_t m2D = 0;                             // +0x2D: a letter that is no space written
    uint8_t inner;                               // +0x2E
    uint8_t m2F = 0;                             // +0x2F: how many choices
    uint16_t m30 = 0;                            // +0x30: the bytes of its first page
    uint16_t m36 = 0, m38 = 0;                   // +0x36: the frames left to stay, and all of them (tag 7)
    // +0x3E: tag 15; tag 14 in the page; cancelling doesn't give this choice (or tag 16); the window has a name plate
    uint8_t m3E = 0, m3F = 0, m40 = 0, m41 = 0;
    sead::PtrArrayImpl texts = {0, 0, nullptr};  // +0x44: the four
    void* textPtrs[kInner];                      // +0x50: left as the heap's memory was
    uint16_t m60[4] = {};                        // +0x60: the numbers the caller gives, for tag 5
    const uint16_t* m68 = nullptr;               // +0x68: the text the caller gives, for tag 4
    uint32_t m6C = 0;                            // +0x6C
    int32_t m70 = 0;                             // +0x70: its bytes
    int32_t m74 = -1;                            // +0x74
};

// The icon that says there is more to read (0x44 bytes; 0x00254EFC, vtable 0x006D682C): a part of the window's layout,
// its animations In, Out and Loop.
struct MessageNextIcon : UiNode1B6E04 {
    static constexpr uint32_t k3dsSize = 0x44;
    MessageNextIcon(LayoutHolder* window, const sead::SafeString& part);
    void setButtons(uint32_t buttons);   // 0x00254ECC
    void startIn() override;      // 0x002313C4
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
    void hide() override;         // 0x00425CC8
    void reset();                 // 0x00425BEC: idle at once, neither chosen nor choosable
    void select();                // 0x00231320: the one the choice is on, at once
    void setText(MessageText* from);   // 0x00425C38: its words; B gives the one that cancels too
    bool deciding() const { return state.current >= Decide; }   // 0x00570138
    bool decided() const { return state.current == Decided; }   // 0x0057014C

    // The states' handlers (the table at 0x006A6BB0).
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
    uint8_t m78 = 1, m79 = 0;                    // +0x78: not the choice cancelling gives; it can be chosen
};

// The window without its buttons (0xE4 bytes; 0x00441330, vtable 0x006F1758, its disposer's 0x006F1804).
struct MessageWindowBase : UiNode4B9A10 {
    enum BaseState : int8_t { Invalid, RunMsg, WaitNext, WaitChoice, EndMsg, Reset, kBaseStates };
    // `layout_` the layout's name, `textPane` its text box, `iconPart` its icon's part (none for an empty name).
    MessageWindowBase(const sead::SafeString& layout_, const sead::SafeString& textPane,
                      const sead::SafeString& iconPart, uint32_t address3ds);

    void startIn() override;      // 0x00440CE4
    void startShown() override;   // 0x00440CC0
    void shown() override;        // 0x00440C48
    void startOut() override;     // 0x00440E38
    void hide() override;         // 0x004412DC

    // 0x00441278 and 0x0044121C: the message to write, for a window not shown yet, and for one that is, when its last message has
    // ended.
    void setMessage(const FoundMessage& message);
    void changeMessage(const FoundMessage& message);
    // 0x00440F00: no answer yet, but while one is being chosen.
    void clearAnswer();
    bool ended() const { return baseState.current == EndMsg; }   // 0x005473E0
    int8_t answer() const { return int8_t(m8A); }                // 0x005473F8

    // What a kind of window does its own way.
    virtual void showSaveIcon(uint8_t) {}          // slot +0x60 (0x00440E5C)
    virtual void endSaveIcon() {}                  // slot +0x64 (0x00440E68)
    virtual bool saveIconOn() const { return false; }   // slot +0x68 (0x00573C14)
    virtual void startWriting() {}                 // slot +0x6C (0x00441294)
    virtual bool hurried() const { return false; }      // slot +0x70 (0x00573BFC)
    virtual void endWriting() {}                   // slot +0x74 (0x00441214)
    virtual void startChoice() {}                  // slot +0x78 (0x00440EE4)
    virtual bool choiceReady() const { return true; }   // slot +0x7C (0x00573C54)
    virtual bool downPressed() const;              // slot +0x80 (0x00573C24)
    virtual bool upPressed() const;                // slot +0x84 (0x00573C5C)
    virtual void choiceMoved(int32_t) {}           // slot +0x88 (0x00440EF4): from that one
    virtual bool choosing() const { return true; }      // slot +0x8C (0x00573C0C)
    virtual bool chosen() const { return true; }        // slot +0x90 (0x00573C1C)
    virtual bool hasButtons() const { return false; }   // slot +0x94 (0x00573C04)
    virtual void startReset() {}                   // slot +0x98 (0x00440E34)
    virtual bool resetEnded() const { return true; }    // slot +0x9C (0x00573BF4)
    virtual void playAction() {}                   // slot +0xA0 (0x00440EE0)

    // The states' handlers (the table at 0x006A69BC).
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
    uint8_t m84 = 0;                             // +0x84: the page has letters larger than usual
    uint8_t textPlace = 0;                       // +0x88: where placeText last put the text
    uint8_t m89 = 0, m8A = 0xFF;                 // +0x89: how many choices, and the one it is on (0xFF none)
    StateMgr<MessageWindowBase> baseState;       // +0x8C
    sead::FixedSafeString<0x20> layoutName;      // +0xB0 (vtable 0x006F5BF8)
    MessageNextIcon* icon = nullptr;             // +0xDC
    uint16_t mE0 = 0x1E;                         // +0xE0: the frames a page is shown at the least
    uint8_t mE2 = 0, mE3 = 0;                    // +0xE2: a page written whole at once; gone at its message's end

protected:
    void showText();   // inlined twice: what is written so far given to the text box, then one more frame of writing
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

    void startIn() override;      // 0x00487930
    void startShown() override;   // 0x004878F8
    void shown() override;        // 0x00487828
    void startOut() override;     // 0x00487A88
    bool outEnded() override;     // 0x00487A0C
    void hide() override;         // 0x00441298

    void startWriting() override;           // 0x0048817C
    bool hurried() const override;          // 0x0057CB54
    void endWriting() override;             // 0x00487F04
    void startChoice() override;            // 0x00487C64
    bool choiceReady() const override { return state.current == BtnWait || state.current == Branch; }   // 0x0057CBF0
    void choiceMoved(int32_t from) override;   // 0x00487DD4
    bool choosing() const override;         // 0x0057CBA0
    bool chosen() const override;           // 0x0057CBC8
    bool hasButtons() const override { return buttonsShown != nullptr; }   // 0x0057CB90
    void startReset() override;             // 0x00487A74
    bool resetEnded() const override { return state.current == WriteMsg; }   // 0x0057CB44
    void playAction() override;             // 0x00487C28

    // The states' handlers (the table at 0x006A64A8).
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
    LayoutPlay buttonsIn[kButtons];              // +0x108: Loop or Action; then InOutBtn2 to InOutBtn4
    LayoutPlay* buttonsShown = nullptr;          // +0x138: the one of those its buttons came in with
    MessageButton* buttons[kButtons] = {};       // +0x13C
    nw::lyt::Pane* namePlate = nullptr;          // +0x14C: W_Name_00; the system's window has none
    float namePlateWidth = 0.0f;                 // +0x150

protected:
    void playLoop();                     // the window's Loop played: inlined in its show and its step
    MessageButton& buttonOn(int32_t i) const { return *buttons[uint32_t(i) < kButtons ? i : 0]; }
};

// The window for the game's own messages (0x164 bytes; 0x0047353C, vtable 0x006F3090, its disposer's 0x006F313C): the
// ninth kind, with an icon for the save, one of two by the kind of room.
struct SystemMessageWindow : MessageWindow {
    static constexpr uint32_t k3dsSize = 0x164;
    explicit SystemMessageWindow(uint32_t address3ds);
    void startIn() override;   // 0x00473468
    void shown() override;     // 0x00473148
    void showSaveIcon(uint8_t turns) override;   // 0x004734C4: in, then round `turns` times (0: until told), then out
    void endSaveIcon() override;                 // 0x00473518: out, unless it goes by itself
    bool saveIconOn() const override { return m160 != 0; }   // 0x00579328

    LayoutPlay saveIcon;                         // +0x154
    enum SaveIcon : uint8_t { kOff, kComing, kTurning, kEnding, kGoing };
    uint8_t m160 = kOff, m161 = 0;               // +0x160: a SaveIcon, and the times it goes round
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

    // The game's own messages by their labels (0x00714260 to 0x007142A8), of the file "Common".
    enum Message : uint8_t { kPreparing, kPrepared, kAsk, kConfirm, kFormatting, kFormatted };
    // 0x002DF710 (Ask) and 0x002DFA3C (Preparing): the window brought in with it.
    void open(Message message);
    // 0x002DF80C (Confirm), 0x002DF884 (Formatted), 0x002DF94C (Ask), 0x002DF9C4 (Formatting) and 0x002DFABC (Prepared): written in the
    // window already there.
    void change(Message message);
    void showSaveIcon();   // 0x002DF63C: until it is told to go
    void endSaveIcon();    // 0x002DF6D8
    void close();          // 0x002DF678: the icon told to go, and the window sent out

    sead::SingletonDisposer<SystemMessage> singletonDisposer;   // +0x04
    SystemMessageWindow* window = nullptr;       // +0x14
};

}  // namespace albw

#endif
