// The file select's screen on the top screen, Mn_FileSelectT: what the file under the finger holds (docs/file-select.md, "What
// the top screen shows of a file"). The states' names are the binary's texts, the other names are ours.
#ifndef ALBW_GAME_COMMON_FILE_SELECT_INFO_H
#define ALBW_GAME_COMMON_FILE_SELECT_INFO_H

#include <cstdint>

#include "game/common/layout_holder.h"
#include "game/common/state_mgr.h"

namespace nw {
namespace lyt {
class GameTextBox;
class Pane;
}
}

namespace albw {

class FileSelectScreens;
struct MessageText;

// The screen's three machines, each state with its enter and frame handlers' addresses (the table at 0x006A5E3C). None has an
// exit handler. The first goes from one file to another, the second brings the file's plate in and out, the third runs the
// notice about the hard mode.
#define ALBW_FILE_INFO_STATES(X)              \
    X(Wait, 0x0045E288, 0x0045E640)           \
    X(ChangeStart, 0x0045E49C, 0x0045E308)    \
    X(ChangeEnd, 0x0045E3D8, 0x0045E28C)
#define ALBW_FILE_INFO_IN_OUT_STATES(X)       \
    X(OutWait, 0x0045E328, 0x0045E284)        \
    X(In, 0x0045DBFC, 0x0045E5F0)             \
    X(InWait, 0x0045E2DC, 0x0045DBF8)         \
    X(Out, 0x0045E248, 0x0045E618)
#define ALBW_FILE_INFO_TELOP_STATES(X)        \
    X(ScrollWait, 0x0045E438, 0x0045E2E8)     \
    X(Scroll, 0x0045E2E0, 0x0045DC34)         \
    X(ScrollOut, 0x0045E408, 0x0045E2B4)      \
    X(ScrollNone, 0x0045E424, 0x0045E2E4)

// (0x16C bytes; 0x0045E644, vtable 0x006F20C0, its disposer's 0x006F2114.)
struct FileSelectInfo : UiNode4B9A10 {
    static constexpr uint32_t k3dsSize = 0x16C;
    static constexpr int16_t kIn = 0, kChangeFile = 1, kOut = 2, kSword = 3, kClothes = 4, kShield = 5, kSavePoint = 6,
                             kAttentionBase = 7, kAttentionText = 8, kAnims = 9;
#define ALBW_STATE_NAME(name, entryAt, frameAt) name,
    enum State : int8_t { ALBW_FILE_INFO_STATES(ALBW_STATE_NAME) kStates };
    enum InOutState : int8_t { ALBW_FILE_INFO_IN_OUT_STATES(ALBW_STATE_NAME) kInOutStates };
    enum TelopState : int8_t { ALBW_FILE_INFO_TELOP_STATES(ALBW_STATE_NAME) kTelopStates };
#undef ALBW_STATE_NAME

    explicit FileSelectInfo(uint32_t address3ds);

    void startShown() override;   // 0x0045DBB0
    void shown() override;        // 0x0045D9A8

    // 0x0045E4AC, which runs on into 0x0045E4B4: the screen told which file is under the finger.
    static void showFile(FileSelectScreens* screens, uint8_t file);
    // 0x0045E5C4, which runs on into 0x0045E5CC: and that it is gone.
    static void fileGone(FileSelectScreens* screens);
    void fill();   // 0x0045DCB0: what it shows read from its file

#define ALBW_STATE_HANDLERS(name, entryAt, frameAt) \
    void enter##name();                             \
    void execute##name();
    ALBW_FILE_INFO_STATES(ALBW_STATE_HANDLERS)
    ALBW_FILE_INFO_IN_OUT_STATES(ALBW_STATE_HANDLERS)
    ALBW_FILE_INFO_TELOP_STATES(ALBW_STATE_HANDLERS)
#undef ALBW_STATE_HANDLERS

    StateMgr<FileSelectInfo> fileState;    // +0x74
    StateMgr<FileSelectInfo> inOutState;   // +0x98
    StateMgr<FileSelectInfo> telopState;   // +0xBC
    LayoutPlay inOut;                      // +0xE0: In or Out, as they are played
    LayoutPlay sword;                      // +0xEC: SetEquipmentIcon of G_Sword_00, as are the next two of theirs
    LayoutPlay clothes;                    // +0xF8
    LayoutPlay shield;                     // +0x104
    LayoutPlay changeFile;                 // +0x110
    LayoutPlay savePoint;                  // +0x11C: SetSavePointIcon
    LayoutPlay attentionBase;              // +0x128: the notice's plate
    LayoutPlay attentionText;              // +0x134: and its text
    MessageText* text = nullptr;           // +0x140: what writes the number's and the rupees' messages
    nw::lyt::GameTextBox* number = nullptr;      // +0x144: T_FileNumber_00
    nw::lyt::GameTextBox* rupees = nullptr;      // +0x148: T_Rupy_00
    nw::lyt::GameTextBox* placeName = nullptr;   // +0x14C: T_SavePlace_00
    nw::lyt::Pane* scrolled = nullptr;           // +0x150: N_AttentionText_00
    nw::lyt::GameTextBox* attention = nullptr;   // +0x154: T_HardModeAttention_00, the notice's first copy
    nw::lyt::Pane* secondText = nullptr;         // +0x158: T_HardModeAttention_01, its second
    nw::lyt::Pane* secondMark = nullptr;         // +0x15C: P_HardModeAttention_01, the picture before that
    float scroll = 0.0f;                         // +0x160: how far the notice has moved to the left
    float textWidth = 0.0f;                      // +0x164: how wide its text is, and 24
    uint8_t file = 0;                            // +0x168

private:
    void placeCopy();    // 0x0045E340: the notice's second copy put after the first
    void changeOver();   // the file's change begun at its fourth frame, and what it shows read again
    void playInOut(int16_t index);
    void placeScrolled(uint32_t reader);
    bool showEquipment(LayoutPlay& icon, uint8_t level, uint8_t best, const char* pane);
};

}  // namespace albw

#endif
