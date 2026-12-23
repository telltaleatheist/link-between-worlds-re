// The file select's screen on the touch screen, Mn_FileSelectB: the three files, every button and question, the headline
// over them (docs/file-select.md, "The list's screen"): how it is made, how it comes in, the three files to choose from, and a file
// opened: started, named or left, a new one's mode chosen, one deleted. Copy is not ported, and each of its functions stops the
// program by its address. The states' names are the binary's texts, the other names are ours.
#ifndef ALBW_GAME_COMMON_FILE_SELECT_LIST_H
#define ALBW_GAME_COMMON_FILE_SELECT_LIST_H

#include <cstdint>

#include "game/common/file_select_button.h"
#include "game/common/layout_holder.h"
#include "game/common/state_mgr.h"

namespace nw {
namespace lyt {
class GameTextBox;
}
}

namespace albw {

class GameInput;
struct MessageText;

// The screen's thirty states, each with its enter and frame handlers' addresses (the table at 0x006A5A34). Only Wait has an
// exit handler (0x0045737C).
#define ALBW_FILE_LIST_STATES(X)                          \
    X(Wait, 0x00457440, 0x0045B84C)                       \
    X(ButtonDecideToSelected, 0x0045B3D8, 0x0045B1DC)     \
    X(AnimToSelected, 0x0045AB40, 0x00459AF0)             \
    X(ModeSelect, 0x0045A1E4, 0x00458460)                 \
    X(ModeSelected, 0x0045A89C, 0x004596A0)               \
    X(NewSelected, 0x0045A3F4, 0x00458E18)                \
    X(CntSelected, 0x0045A264, 0x00458694)                \
    X(AnimToWait, 0x00459BCC, 0x0045792C)                 \
    X(End, 0x00457080, 0x0045B44C)                        \
    X(AnimToDelete, 0x0045A570, 0x0045943C)               \
    X(DeleteWait, 0x0045A054, 0x004580FC)                 \
    X(DeleteCommandDecide, 0x0045B384, 0x0045AEC8)        \
    X(DeleteDecide, 0x0045A7A4, 0x004594AC)               \
    X(Deleting, 0x0045969C, 0x00457350)                   \
    X(DeleteFinish, 0x0045A808, 0x00459504)               \
    X(DeleteFinishToWait, 0x0045B224, 0x0045AAC8)         \
    X(DeleteCancel, 0x0045A6E4, 0x00459474)               \
    X(StartCopyFull, 0x0045A918, 0x00459A4C)              \
    X(CopyFull, 0x00459634, 0x004570F0)                   \
    X(EndCopyFull, 0x0045A324, 0x00458A3C)                \
    X(StartCopyChoice, 0x0045AEF0, 0x0045A538)            \
    X(CopyChoice, 0x00459E48, 0x00457B90)                 \
    X(ButtonDecideToStartCopy, 0x0045B400, 0x0045B33C)    \
    X(StartCopy, 0x0045972C, 0x00457594)                  \
    X(CopyWait, 0x00459668, 0x004571B0)                   \
    X(CopyDecide, 0x00459ECC, 0x00457F88)                 \
    X(Copying, 0x00458AFC, 0x00456FD0)                    \
    X(CopyFinish, 0x00459F54, 0x00457FC0)                 \
    X(EndCopy, 0x00458B00, 0x00457008)                    \
    X(CopyCancel, 0x00459CD0, 0x00457974)

// The headline's three states (the same table).
#define ALBW_FILE_LIST_HEADLINE_STATES(X)     \
    X(HeadLineWait, 0x0045A898, 0x00459630)   \
    X(HeadLineOut, 0x0045A3E4, 0x00458AD4)    \
    X(HeadLineIn, 0x0045A090, 0x00458438)

// (0x238 bytes; 0x0045BB5C, vtable 0x006F205C, its disposer's 0x006F20B0.)
struct FileSelectList : UiNode4B9A10 {
    static constexpr uint32_t k3dsSize = 0x238;
    static constexpr int32_t kIcons = 11, kChoices = 6, kFiles = 3;
#define ALBW_STATE_NAME(name, entryAt, frameAt) name,
    enum State : int8_t { ALBW_FILE_LIST_STATES(ALBW_STATE_NAME) kStates };
    enum HeadLineState : int8_t { ALBW_FILE_LIST_HEADLINE_STATES(ALBW_STATE_NAME) kHeadLineStates };
#undef ALBW_STATE_NAME

    explicit FileSelectList(uint32_t address3ds);

    // 0x0045B450: nothing of it, nor of what is under it, unless the headline's window (W_HeadLine_00) is there; and nothing while
    // that window, when it can be seen at all, has no width or is larger than the screen.
    void draw(UiTextDrawer& drawer, Object70B800Matrices& info) override;
    // 0x00456D70: in place: Wait, the headline and the two other texts written, the frame put around the file used last, and the
    // eleven buttons put under it.
    void startShown() override;
    void shown() override;        // 0x00456C90: its state's frame, then its headline's
    void hide() override;         // 0x0045B640: its buttons gone at once and taken from under it, and itself from the open menus

#define ALBW_STATE_HANDLERS(name, entryAt, frameAt) \
    void enter##name();                           \
    void execute##name();
    ALBW_FILE_LIST_STATES(ALBW_STATE_HANDLERS)
    ALBW_FILE_LIST_HEADLINE_STATES(ALBW_STATE_HANDLERS)
#undef ALBW_STATE_HANDLERS
    void exitWait(int32_t next);   // 0x0045737C

    // 0x00459A84: file `i` under the cursor: the frame put around it, and the top screen told of it when it waits.
    void moveCursor(int32_t i);
    // 0x00459280: the other buttons' waiting animation stopped, where it plays, and their way out of it played.
    void stopWaiting();
    // 0x0045918C, each frame of a state that asks something: the first of start, back and the six choices that is pressed, or
    // lit up, put under the cursor; with none, the console's buttons heard again once the top screen's guide is gone.
    void watchButtons();
    void pressButton();     // 0x00459388: the button under the cursor (+0x210) lit up, as chosen with the console's buttons
    void leaveButtons();    // 0x00457510: back, start and the choices in place sent out
    int32_t taken() const;  // 0x00576160: the file the game is to start with, once start's animation is over; -1 before
    // 0x004576CC: `button` under the cursor: the frame put around it, its waiting animation begun, and that of the one before
    // stopped; with a sound or without. Nothing in the state Wait, where the cursor is on the files.
    void selectButton(int32_t button, bool sound);
    enum Button : int32_t { kStart = 6, kBack = 7 };   // below them the choices

    // A text box of the screen and what writes its message into it.
    struct Line {
        MessageText* text = nullptr;
        nw::lyt::GameTextBox* box = nullptr;
    };

    LayoutPlay icons[kIcons];                  // +0x74: the eight sages' and three emblems', IconState of each group
    LayoutPlay plays0F8[6];                    // +0xF8: set by the states that play them, as are the last three
    LayoutPlay headLineIn;                     // +0x140: HeadLine
    LayoutPlay headLineText;                   // +0x14C: HeadLineText
    LayoutPlay plays158[3];                    // +0x158
    StateMgr<FileSelectList> screenState;      // +0x17C
    StateMgr<FileSelectList> headLineState;    // +0x1A0
    FileSelectChoice* choices[kChoices] = {};  // +0x1C4: OK, Copy, Delete, NormalMode, HardMode, SetName
    FileSelectButton* start = nullptr;         // +0x1DC
    FileSelectButton* back = nullptr;          // +0x1E0
    FileButton* files[kFiles] = {};            // +0x1E4
    Line headLine;                             // +0x1F0: T_HeadLineText_00
    sead::SafeString m1F8{""};                 // +0x1F8
    Line fileFull;                             // +0x200: T_FileFull_00
    Line deleteText;                           // +0x208: T_Delete_00
    int32_t m210 = -1;                         // +0x210: what the cursor is on: a file, or a Button; -1 for nothing
    int32_t m214 = -1;                         // +0x214: the file chosen, -1 while there is none
    uint8_t m218 = 0;                          // +0x218: the keyboard is out: the console's buttons are not heard again by themselves
    const char16_t* m220 = u"";                // +0x21C: the new file's name, a 16-bit string (its vtable 0x006F599C, its text at +0x220)
    uint8_t m224 = 0;                          // +0x224: the console's buttons are heard, not only a finger
    uint32_t m228 = 0;                         // +0x228
    uint32_t m22C = 0;                         // +0x22C: how many empty files a copy could go to
    uint32_t m230 = 0;                         // +0x230: the last of them, or the one chosen
    uint8_t m234 = 0;                          // +0x234: set, the new file is made a hard mode one as it is started

private:
    FileButton& fileAt(int32_t i) const { return *files[uint32_t(i) < uint32_t(kFiles) ? i : 0]; }
    FileSelectChoice& choiceAt(int32_t i) const { return *choices[uint32_t(i) < uint32_t(kChoices) ? i : 0]; }
    void setHeadLine(const char* label);
};

// The functions of a new file's name that have no port. Each is called through a pointer that stops the program at the
// function's address; the tests put their own answers in their place.
struct FileNameParts {
    void (*showName)(FileStateNode* contents, const char16_t* name);   // 0x0047FD30: put on the file's button
    void (*showNewFile)(FileStateNode* contents);                      // 0x0047FE10: the empty file's text put there again
    void (*askName)(GameInput& input, const char16_t* name);           // 0x0019AC24: the keyboard asked for, `name` in it
};
extern FileNameParts gFileNameParts;

}  // namespace albw

#endif
