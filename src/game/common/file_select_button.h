// The buttons of the file select's list, those for the three files and the others, and the frame that marks what is chosen
// (docs/file-select.md, "The file buttons and the frame" and "The other buttons"). The states' names are the binary's texts, the
// other names are ours.
#ifndef ALBW_GAME_COMMON_FILE_SELECT_BUTTON_H
#define ALBW_GAME_COMMON_FILE_SELECT_BUTTON_H

#include <cstdint>

#include "game/common/layout_holder.h"
#include "game/common/state_mgr.h"
#include "game/common/ui_push_button.h"
#include "game/sead/ptr_array.h"

namespace nw {
namespace lyt {
class Pane;
}
}

namespace albw {

class FileSelectScreens;

// What the file select's buttons are made from (0xC8 bytes; 0x0014D0F4, vtable 0x006C7D1C): a node with others that come
// and go with it, put under the node it is under itself.
struct UiButtonNode : UiNode1B6E04 {
    UiButtonNode() { others.setBuffer(kOthers, otherPtrs); }   // 0x0014D0F4
    // 0x0014CFF0: `node` kept while there is room, and at once put under the node this one is under once it is in.
    void addOther(UiNode* node);
    void startIn() override;   // 0x0014CFA0: the others put under that node
    void hide() override;      // 0x001B6D8C: and taken out again

    static constexpr int32_t kOthers = 0x20;
    sead::PtrArrayImpl others{0, 0, nullptr};   // +0x38
    void* otherPtrs[kOthers];                   // +0x44: left as the heap's memory was
    uint8_t othersIn = 0;                       // +0xC4: they are under that node
};

// What a file's button shows of its file: the number, the hearts, the hard mode's mark (0x15C bytes; 0x0047FE9C, vtable
// 0x006F379C). Its layout is a part of the button's.
struct FileStateNode : UiNode232540 {
    static constexpr uint32_t k3dsSize = 0x15C;
    static constexpr int32_t kHearts = 20;
    static constexpr int16_t kChangeState = 0, kSetState = 1, kInWait = 2, kWait = 3, kOutWait = 4, kNumber = 5, kHeart = 6,
                             kHardMode = 0x1A, kAnims = 0x1B;
    FileStateNode(LayoutHolder* button, const sead::SafeString& part);

    void startWaiting();   // inlined in the states: Wait, and what comes in with it
    void leaveWaiting();   // the same: the change shown, Wait stopped, and what goes out with it

    // The mode of the two plays that only hold a frame somebody sets: play() does nothing with it.
    static constexpr LayoutPlay::Mode kHeld = LayoutPlay::Mode(5);
    LayoutPlay hardMode;          // +0x20
    LayoutPlay changeState;       // +0x2C
    LayoutPlay setState;          // +0x38
    LayoutPlay number;            // +0x44
    LayoutPlay wait;              // +0x50
    LayoutPlay inOut;             // +0x5C: InWait or OutWait, as they are played
    LayoutPlay hearts[kHearts];   // +0x68
    uint8_t hardModeShown = 0;    // +0x158
};

// A button's seventeen states, each with its enter and frame handlers' addresses (the table at 0x006A5A34). None has an exit
// handler.
#define ALBW_FILE_BUTTON_STATES(X)             \
    X(Wait, 0x004748EC, 0x00474EB0)            \
    X(KeyOn, 0x0047490C, 0x00474818)           \
    X(Decide, 0x00474AA0, 0x004748C0)          \
    X(Selected, 0x00474B58, 0x00474908)        \
    X(Cancel, 0x00474A7C, 0x00474898)          \
    X(DeleteDecide, 0x00474D7C, 0x00474AEC)    \
    X(DeleteFinish, 0x00474DF0, 0x00474AF0)    \
    X(DeleteToWait, 0x00474E8C, 0x00474B0C)    \
    X(CopyMaster, 0x00474CE0, 0x00474A50)      \
    X(CopyCancel, 0x00474B80, 0x00474934)      \
    X(CopyChoice, 0x00474BA4, 0x0047495C)      \
    X(KeyOnCopy, 0x00474B5C, 0x00474930)       \
    X(CopyChoiced, 0x00474D58, 0x00474AC4)     \
    X(CopyDest, 0x00474B34, 0x004748E8)        \
    X(CopyDecide, 0x00474BC0, 0x00474A20)      \
    X(CopyFinish, 0x00474C0C, 0x00474A24)      \
    X(CopyToWait, 0x00474D04, 0x00474A54)

// The button for a file, Mn_FileSelectBtn (0x104 bytes; 0x00474FCC, vtable 0x006F327C).
struct FileButton : UiButtonNode {
    static constexpr uint32_t k3dsSize = 0x104;
    static constexpr int16_t kOut = 0, kIn = 1, kTouchOn = 2, kKeyOn = 3, kDecide = 4, kCopyMaster = 5, kCopyCancel = 6,
                             kCancel = 7, kDeleteDecide = 8, kTouchOn1 = 9, kKeyOn1 = 0xA, kDecide1 = 0xB, kCopyFinish = 0xC,
                             kSetBtn = 0xD, kAnims = 0xE;
#define ALBW_STATE_NAME(name, entryAt, frameAt) name,
    enum FileState : int8_t { ALBW_FILE_BUTTON_STATES(ALBW_STATE_NAME) kStates };
#undef ALBW_STATE_NAME

    explicit FileButton(uint8_t file_);

    void startIn() override;      // 0x0047F9B0: what it shows read from its file
    void startShown() override;   // 0x00474894
    void shown() override;        // 0x0047481C: its state's frame

#define ALBW_STATE_HANDLERS(name, entryAt, frameAt) \
    void enter##name();                             \
    void execute##name();
    ALBW_FILE_BUTTON_STATES(ALBW_STATE_HANDLERS)
#undef ALBW_STATE_HANDLERS

    StateMgr<FileButton> fileState;    // +0xC8
    LayoutPlay anim;                   // +0xEC: what its state plays
    uint8_t file;                      // +0xF8
    FileStateNode* contents = nullptr; // +0xFC
    uint8_t copied = 0;                // +0x100: a file was just copied here, and what it shows is still to be read again

private:
    void set(int16_t index, LayoutPlay::Mode mode = LayoutPlay::Forward);
    void play(int16_t index, LayoutPlay::Mode mode = LayoutPlay::Forward);
    void readContents();
    void whenEnded(FileState next);
    void touched(int16_t index);
    UiInput& inputAt(uint32_t reader) const;
};

// One of the list's other buttons, a part of its layout (0xAC bytes). Start's (0x00482800, vtable 0x006F3B98) and back's
// (0x00481F98, vtable 0x006F3B10) are the same code twice.
struct FileSelectButton : UiPushButton {
    static constexpr uint32_t k3dsSize = 0xAC;
    static constexpr int16_t kIn = 0, kTouchOn = 1, kKeyOn = 2, kDecide = 3, kOut = 4, kInWait = 5, kWait = 6, kOutWait = 7, kAnims = 8;
    FileSelectButton(LayoutHolder* list, const sead::SafeString& part) : FileSelectButton(list, part, "Decide") {}

    void startIn() override;   // 0x004827A0
    void shown() override;     // 0x004826A0
    void hide() override;      // 0x0012CE34, which runs on into 0x0012CE68

    LayoutPlay waiting;     // +0x90: Wait
    LayoutPlay m9C;         // +0x9C: what comes in or goes out with it; not set by the constructor
    uint8_t byKeys = 0;     // +0xA8: chosen with the console's buttons: pressed by itself once it has lit up

protected:
    FileSelectButton(LayoutHolder* list, const sead::SafeString& part, const char* decideAnim);
    void tick();            // 0x004826A0 and 0x00482218 inline: the sound of a finger just on it
    bool pressedOut();      // the same: pressed, and its animation over
    bool frame();           // the same: its state's frame, then what a press does; whether it was pressed just now
};

// One of the six choices: OK, copy, delete, normal mode, hard mode, set a name (0x00482360, vtable 0x006F3B54). It stays when
// it has been pressed, and says so for a frame.
struct FileSelectChoice : FileSelectButton {
    FileSelectChoice(LayoutHolder* list, const sead::SafeString& part);
    void shown() override;   // 0x00482218

    uint8_t pressed = 0;    // +0xA9: pressed in this frame
    uint8_t over = 0;       // +0xAA: its animation over in this frame
};

// The frame around what is chosen, Cm_SelectFrame (0x80 bytes; 0x0045020C, vtable 0x006F1CE0, its disposer's 0x006F1D34).
struct SelectFrameNode : UiNode4B9A10 {
    static constexpr uint32_t k3dsSize = 0x80;
    explicit SelectFrameNode(uint32_t address3ds);
    void startShown() override;   // 0x00450158

    // 0x00450178, which runs on into 0x00450180: the frame of `screens` put where `pane` is on the screen, as large as it.
    static void moveTo(const FileSelectScreens* screens, const nw::lyt::Pane* pane);

    LayoutPlay waiting;   // +0x74: Wait
};

// The functions the buttons call that have no port. Each is called through a pointer that stops the program at the function's
// address; the tests put their own answers in their place.
struct FileButtonParts {
    void (*showFile)(FileSelectScreens* screens, uint8_t file);   // 0x0045E4AC: the top screen told the file under the cursor
    void (*fileGone)(FileSelectScreens* screens);                 // 0x0045E5C4: and that it was deleted
    void (*readFile)(FileStateNode* contents, uint8_t file);      // 0x0047F9CC: what a button shows read from its file
};
extern FileButtonParts gFileButtonParts;

}  // namespace albw

#endif
