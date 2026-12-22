// The file select's screen on the touch screen (file_select_list.h), decompiled by hand.
#include "game/common/file_select_list.h"

#include <cstddef>
#include <iterator>

#include "game/common/file_select.h"
#include "game/common/message_window.h"
#include "game/common/not_ported.h"
#include "game/layout/pane.h"
#include "game/layout/text_box.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

// The bytes of the host's block for a button: a menu node's.
constexpr size_t kChoiceHost = sizeof(UiNode4B9A10), kFileHost = sizeof(UiNode4B9A10);

struct Row {
    const char* name;
    StateMgr<FileSelectList>::Func enter, execute;
    StateMgr<FileSelectList>::ExitFunc exit;
};
#define ALBW_STATE_ROW(name, entryAt, frameAt) \
    {"cState_" #name, &FileSelectList::enter##name, &FileSelectList::execute##name, nullptr},
#define ALBW_HEADLINE_ROW(name, entryAt, frameAt) \
    {"cHeadLineState_" #name, &FileSelectList::enter##name, &FileSelectList::execute##name, nullptr},
constexpr Row kRows[FileSelectList::kStates] = {ALBW_FILE_LIST_STATES(ALBW_STATE_ROW)};
constexpr Row kHeadLineRows[FileSelectList::kHeadLineStates] = {ALBW_FILE_LIST_HEADLINE_STATES(ALBW_HEADLINE_ROW)};
#undef ALBW_STATE_ROW
#undef ALBW_HEADLINE_ROW

// 0x0066D614: a machine's tables and names made. The tables are filled by the constructor, here with each state's row.
template <int N>
void setUp(StateMgr<FileSelectList>& m, FileSelectList* owner, const Row (&rows)[N], uint32_t faultExit) {
    constexpr uint32_t kFaultEnter = 0x0066D690, kSetName = 0x0010BEE4;
    m.owner = owner;
    m.allocTables(N, nullptr, nullptr, kFaultEnter, faultExit);   // 0x0010BA78
    m.allocNames(N);                                              // 0x0010CEE0, 0x00100118
    for (int32_t i = 0; i < N; ++i) {
        m.setStateName(i, sead::SafeString(rows[i].name), kSetName);   // 0x0010BEC4
        m.enter[i] = rows[i].enter;
        m.execute[i] = rows[i].execute;
        m.exit[i] = rows[i].exit;
    }
}

// The screen's animations in the order of their numbers, each bound to a group or to the groups its own tag names.
struct Anim {
    const char* name;
    const char* group;
};
const Anim kAnims[] = {
    {"IconState", "G_SageIconZld_00"},      {"IconState", "G_SageIconMpl_00"},      {"IconState", "G_SageIconInp_00"},
    {"IconState", "G_SageIconZor_00"},      {"IconState", "G_SageIconKjy_00"},      {"IconState", "G_SageIconSis_00"},
    {"IconState", "G_SageIconRcy_00"},      {"IconState", "G_SageIconGrn_00"},      {"IconState", "G_EmblemIconWis_00"},
    {"IconState", "G_EmblemIconPow_00"},    {"IconState", "G_EmblemIconCou_00"},    {"HeadLine", nullptr},
    {"HeadLineText", nullptr},              {"Decide", nullptr},                    {"Cancel", nullptr},
    {"Cancel", "G_FileInfo_00"},            {"Cancel", "G_BtnOne_00"},              {"Cancel", "G_BtnTwo_00"},
    {"Cancel", "G_BtnThree_00"},            {"InDelete", nullptr},                  {"CheckOnCommand", "G_DeleteCommandX_00"},
    {"CheckOnCommand", "G_DeleteCommandL_00"},                                     {"CheckOnCommand", "G_DeleteCommandR_00"},
    {"CheckOffCommand", "G_DeleteCommandX_00"},                                    {"CheckOffCommand", "G_DeleteCommandL_00"},
    {"CheckOffCommand", "G_DeleteCommandR_00"},                                    {"CancelDelete", nullptr},
    {"DecideCommand", nullptr},             {"InFileFull", nullptr},                {"OutFileFull", nullptr},
    {"CopyFinish", nullptr},                {"CopyBtn2to1", nullptr},
};
constexpr int16_t kHeadLineAnim = 0xB, kHeadLineTextAnim = 0xC;

// The SafeStrings at 0x0079C414 and 0x0079C3E4: the parts of the six choices and the panes the files hang under.
const char* const kChoiceParts[FileSelectList::kChoices] = {"L_OK_00",         "L_Copy_00",     "L_Delete_00",
                                                            "L_NormalMode_00", "L_HardMode_00", "L_SetName_00"};
const char* const kFilePanes[FileSelectList::kFiles] = {"N_FileOne_00", "N_FileTwo_00", "N_FileThree_00"};

// The pane of the screen named `name` when it is a text box of the game's.
nw::lyt::GameTextBox* textBox(const LayoutHolder& holder, const char* name) {
    nw::lyt::Pane* const pane = holder.findPane(sead::SafeString(name));   // 0x005229AC
    if (pane && nw::lyt::isDerivedFrom(pane->typeInfo3ds(), 0x0070B880))
        return static_cast<nw::lyt::GameTextBox*>(pane);
    return nullptr;
}

// The box given its writer. FIX (A): with either missing, the original writes through null, at the address given.
void write(const FileSelectList::Line& line, uint32_t noText, uint32_t noBox) {
    if (!line.text)
        originalFaults(noText, "no room for a text of the file select's list");
    if (!line.box)
        originalFaults(noBox, "the file select's list has no such text box");
    line.text->tags = &line.box->tags;
    line.box->tags.owner = line.text;
}

}  // namespace

// 0x0045BB5C
FileSelectList::FileSelectList(uint32_t address3ds) : UiNode4B9A10(1, address3ds) {
    headLine.text = game_new<MessageText>(uint16_t(0x400), nullptr, uint8_t(0));     // 0x0017A520
    fileFull.text = game_new<MessageText>(uint16_t(0x400), nullptr, uint8_t(0));
    deleteText.text = game_new<MessageText>(uint16_t(0x400), nullptr, uint8_t(0));
    loadNodeLayout(*this, sead::SafeString("Mn_FileSelectB"), nullptr);   // slot +0x38; the name at 0x00713968
    LayoutHolder* const holder = m1C;
    holder->allocAnims(int32_t(std::size(kAnims)));
    for (int32_t i = 0; i < int32_t(std::size(kAnims)); ++i) {
        nw::lyt::Group* group = nullptr;
        if (kAnims[i].group) {
            if (!holder->layout)   // FIX (A)
                originalFaults(0x0045BDAC, "a group of the file select's list with no room for its layout");
            group = nw::lyt::findGroupByName(holder->layout->groups, kAnims[i].group);   // 0x003FDF90
        }
        holder->bindAnim(i, sead::SafeString(kAnims[i].name), group);   // 0x00166C20
    }
    headLineIn.mode = LayoutPlay::Forward;
    headLineIn.index = kHeadLineAnim;
    headLineIn.layout = holder;
    headLineText.mode = LayoutPlay::Forward;
    headLineText.index = kHeadLineTextAnim;
    headLineText.layout = holder;

    const FileSelectParts& p = gFileSelectParts;
    for (int32_t i = 0; i < kChoices; ++i) {
        void* const block = sead::allocFromCurrentHeap(0xAC, kChoiceHost);   // 0x0010BAB4
        choices[i] = block ? p.makeChoice(block, holder, sead::SafeString(kChoiceParts[i])) : nullptr;
    }
    void* const startBlock = sead::allocFromCurrentHeap(0xAC, kChoiceHost);
    start = startBlock ? p.makeStart(startBlock, holder, sead::SafeString("L_Start_00")) : nullptr;
    void* const backBlock = sead::allocFromCurrentHeap(0xAC, kChoiceHost);
    back = backBlock ? p.makeBack(backBlock, holder, sead::SafeString("L_Back_00")) : nullptr;

    for (int32_t i = 0; i < kFiles; ++i) {
        void* const block = sead::allocFromCurrentHeap(0x104, kFileHost);
        files[i] = block ? p.makeFileButton(block, uint8_t(i)) : nullptr;
        // FIX (A): the original reads the button, its holder and its layout through null.
        if (!files[i])
            originalFaults(0x0045C830, "no room for a file's button");
        const LayoutHolder* const button = files[i]->m1C;
        if (!button)
            originalFaults(0x0045C834, "a file's button with no layout holder");
        nw::lyt::GameLayout* const layout = button->layout;
        nw::lyt::Pane* const under = holder->findPane(sead::SafeString(kFilePanes[i]));
        if (!layout)
            originalFaults(0x0045C840, "a file's button with no layout");
        // FIX (A): 0x003FF898 faults in the list's insert (0x00112364) with no pane to hang under, or none to hang.
        if (!under)
            originalFaults(0x00112364, "the file select's list has no pane for a file");
        if (!layout->rootPane)
            originalFaults(0x00112368, "a file's button with no root pane");
        under->appendChild(layout->rootPane);   // 0x003FF898
    }

    headLine.box = textBox(*holder, "T_HeadLineText_00");   // the names at 0x00713988, 0x007139E8 and 0x007139F0
    fileFull.box = textBox(*holder, "T_FileFull_00");
    deleteText.box = textBox(*holder, "T_Delete_00");
    write(headLine, 0x0045C9F0, 0x0045C9F4);
    write(fileFull, 0x0045CA04, 0x0045CA08);
    write(deleteText, 0x0045CA18, 0x0045CA1C);

    for (int32_t i = 0; i < kIcons; ++i) {
        icons[i].mode = LayoutPlay::Forward;
        icons[i].layout = holder;
        icons[i].index = int16_t(i);
        icons[i].holdAtStart();   // 0x002313DC
    }
    setUp(screenState, this, kRows, 0x0066D704);
    screenState.exit[Wait] = &FileSelectList::exitWait;
    setUp(headLineState, this, kHeadLineRows, 0x0066D6DC);
}

void FileSelectList::draw(UiTextDrawer&, Object70B800Matrices&) { notPorted(0x0045B450); }
void FileSelectList::startShown() { notPorted(0x00456D70); }
void FileSelectList::shown() { notPorted(0x00456C90); }
void FileSelectList::hide() { notPorted(0x0045B640); }

#define ALBW_STATE_STOPS(name, entryAt, frameAt)                        \
    void FileSelectList::enter##name() { notPorted(entryAt); }          \
    void FileSelectList::execute##name() { notPorted(frameAt); }
ALBW_FILE_LIST_STATES(ALBW_STATE_STOPS)
ALBW_FILE_LIST_HEADLINE_STATES(ALBW_STATE_STOPS)
#undef ALBW_STATE_STOPS
void FileSelectList::exitWait(int32_t) { notPorted(0x0045737C); }

}  // namespace albw
