// The file select's screen on the touch screen (file_select_list.h), decompiled by hand.
#include "game/common/file_select_list.h"

#include <iterator>

#include "game/app/game_input.h"
#include "game/app/save_data.h"
#include "game/common/file_select.h"
#include "game/common/file_select_info.h"
#include "game/common/message_window.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b850.h"
#include "game/common/world_objects.h"
#include "game/layout/pane.h"
#include "game/layout/text_box.h"
#include "game/message/msg_mgr.h"
#include "game/sead/heap.h"
#include "game/sound/sound_system.h"
#include "platform/ctr/le_bytes.h"

namespace albw {

namespace {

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
constexpr int32_t kHeadLineGone = 8;   // the frame of HeadLineText at which there is nothing of the text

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

    for (int32_t i = 0; i < kChoices; ++i)
        choices[i] = game_new<FileSelectChoice>(holder, sead::SafeString(kChoiceParts[i]));   // 0x00482360
    start = game_new<FileSelectButton>(holder, sead::SafeString("L_Start_00"));   // 0x00482800
    back = game_new<FileSelectButton>(holder, sead::SafeString("L_Back_00"));     // 0x00481F98

    for (int32_t i = 0; i < kFiles; ++i) {
        files[i] = game_new<FileButton>(uint8_t(i));   // 0x00474FCC
        if (!files[i])   // FIX (A)
            originalFaults(0x0045C830, "no room for a file's button");
        nw::lyt::Pane* const under = holder->findPane(sead::SafeString(kFilePanes[i]));
        if (!under)   // FIX (A): 0x003FF898 faults in the list's insert (0x00112364)
            originalFaults(0x00112364, "the file select's list has no pane for a file");
        under->appendChild(files[i]->m1C->layout->rootPane);   // 0x003FF898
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

FileNameParts gFileNameParts = {
    [](FileStateNode*, const char16_t*) { notPorted(0x0047FD30); },
    [](FileStateNode*) { notPorted(0x0047FE10); },
    [](GameInput&, const char16_t*) { notPorted(0x0019AC24); },
};

namespace {

const char kLayout[] = "Mn_FileSelectB";   // 0x00713968
constexpr const char* kSelectSound = "SE_S_FILE_SELECT";   // 0x0045BB34
constexpr const char* kDecideSound = "SE_S_FILE_DECIDE";   // 0x0045BB48
constexpr uint32_t kA = 1, kB = 2;   // the console's buttons
constexpr int32_t kOk = 0;           // the choice

// What a function reads through a pointer. FIX (A): null where the original goes through null, `at`.
template <class T>
T& there(T* p, uint32_t at) {
    if (!p)
        originalFaults(at, "something the file select's list needs is not made: it is reached through null");
    return *p;
}

bool settled(const UiNode& n) { return n.state == UiNode::kShown && n.next == UiNode::kShown; }

bool gone(const UiNode& n) { return n.state == UiNode::kHidden && n.next == UiNode::kHidden; }

void comeIn(UiNode& n) {
    if (gone(n))
        n.next = UiNode::kIn;
}

// `line`'s message written, and put into its box. The box gets the writer's text whole at once, not letter by letter.
void put(const FileSelectList::Line& line, const FoundMessage& found) {
    line.text->begin(found);   // 0x001788DC
    line.text->lines = 0;
    line.text->idCount = 0;
    line.box->setString(line.text->text, 0, uint16_t(line.text->m20 >> 1), line.text->buffer + line.text->bytes / 2);   // slot +0x60
}

// The message of the list's own file named `label` written into `line`; nothing with no box or no such message.
void putLabel(const FileSelectList::Line& line, const char* label) {
    FoundMessage found;
    if (line.box && MsgMgr::findIn(MsgMgr::sInstance, &found, sead::SafeString(kLayout), sead::SafeString(label)))   // 0x005826A4
        put(line, found);
}

// A sound of a button's, where the button is.
void playOn(const FileSelectButton& button, const char* name) {
    sound::SoundSystem::startOn(sound::SoundSystem::sInstance, sead::SafeString(name), button.m1C, nullptr);   // 0x00533078
}

void playSound(const char* name) {
    sound::SoundSystem::startChecked(sound::SoundSystem::sInstance, sead::SafeString(name), nullptr);   // 0x00587F74
}

// The chosen file's slot. FIX (A): with a number past the third the original reads what lies there as one.
const SaveSlot& slotOf(int32_t file) {
    const SaveData& save = there(SaveData::sInstance, 0x0054D224);
    if (uint32_t(file) >= 3)
        originalFaults(0x0054D224, "a file past the third opened");
    return save.files.slots[file];
}

bool isEmpty(const SaveSlot& slot) { return slot.isNew() && !slot.hasName(); }   // 0x0054D224, 0x0054D240

// The buttons just pressed on the controller the list listens to.
uint32_t pressedOn(const FileSelectList& list, uint32_t at) { return there(GameInput::sInstance, at).wrapper(list.m70)->base.padTrig; }

}  // namespace

// 0x0045B450
void FileSelectList::draw(UiTextDrawer& drawer, Object70B800Matrices& info) {
    if (!m1C || !m1C->layout)
        return;
    const nw::lyt::Pane* const window = m1C->findPane(sead::SafeString("W_HeadLine_00"));   // 0x005229AC
    if (!window || !nw::lyt::isDerivedFrom(window->typeInfo3ds(), 0x00714CA0))
        return;
    if (window->globalAlpha != 0) {
        float corner[2];
        window->cornerFromOrigin(corner);   // 0x00568B68
        // The bits compared, not the numbers: below -160 is out, as is above 120 and not a number.
        if (albw_f32_bits(corner[0]) > 0xC3200000u || corner[0] >= 0.0f || int32_t(albw_f32_bits(corner[1])) > 0x42F00000)
            return;
    }
    if (info.mC0 != &drawer || !m1C->layout->rootPane)
        return;
    UiNode4B9A10::draw(drawer, info);   // 0x0023248C and the nodes under it
}

// 0x00456D70
void FileSelectList::startShown() {
    UiNode1B6E04::startShown();   // 0x00232468
    screenState.changeState(Wait);
    setHeadLine("HeadLineText_00");   // 0x00713990
    headLineState.changeState(HeadLineIn);
    for (int32_t i = 0; i < kFiles; ++i)
        comeIn(*files[i]);
    moveCursor(int32_t(albw_ctr::le32(there(SaveData::sInstance, 0x00456E2C).files.common + 4)));
    for (int32_t i = 0; i < kChoices; ++i)
        addChild(choices[i]);   // 0x004B948C
    addChild(start);
    addChild(back);
    for (int32_t i = 0; i < kFiles; ++i)
        addChild(files[i]);
    Object70B850& menus = there(Object70B850::sInstance, 0x00166570);
    menus.push(this);
    menus.takeInput(true);
    putLabel(fileFull, "T_FileFull_00");   // 0x007139E8
    putLabel(deleteText, "T_Delete_00");   // 0x007139F0
    m214 = -1;
}

// 0x00456C90
void FileSelectList::shown() {
    screenState.executeState(0x00456CD4);
    headLineState.executeState(0x00456D3C);
}

// 0x0045B640. Each part is hidden only when it isn't hidden for good already, and then said to be; the files a second time once
// the other buttons are out, as the original does.
void FileSelectList::hide() {
    UiNode1B6E04::hide();   // 0x001B6DE0
    const auto goneNow = [](UiNode& n) {
        if (gone(n))
            return;
        n.hide();   // slot +0x34
        n.next = kHidden;
        n.state = kHidden;
    };
    const auto takeOut = [&](UiNode* n, uint32_t at) {
        goneNow(there(n, at));
        removeChild(n);   // 0x004B9528
    };
    for (FileButton* const f : files)
        goneNow(there(f, 0x0045B664));
    for (FileSelectChoice* const c : choices)
        takeOut(c, 0x0045B6C0);
    takeOut(start, 0x0045B724);
    takeOut(back, 0x0045B760);
    for (FileButton* const f : files)
        takeOut(f, 0x0045B7AC);
    Object70B850& menus = there(Object70B850::sInstance, 0x00166C00);
    menus.takeInput(true);
    if (menus.isTop(this))
        menus.remove(this);   // 0x00166620
}

// The headline changed to the message `label`: sent out first when it stands still, written at once when it is coming in. On its
// way out it goes on, and comes back with the new one. Inlined where it is used.
void FileSelectList::setHeadLine(const char* label) {
    m1F8 = sead::SafeString(label);
    if (headLineState.current == HeadLineWait)
        headLineState.changeState(HeadLineOut);
    else if (headLineState.current == HeadLineIn)
        enterHeadLineIn();
}

// 0x00459A84
void FileSelectList::moveCursor(int32_t i) {
    stopWaiting();
    const FileButton& file = fileAt(i);
    FileSelectScreens* const screens = FileSelectScreens::sInstance;
    SelectFrameNode::moveTo(screens, file.m1C->findPane(sead::SafeString("N_SelectFrame_00")));   // 0x005229AC; 0x00713A08
    if (file.fileState.current == FileButton::Wait)
        FileSelectInfo::showFile(screens, file.file);   // 0x0045E4AC
    m210 = i;
    there(screens, 0x002DFB78).showFrame();
}

namespace {

void stopWaitingOf(FileSelectButton* button) {
    FileSelectButton& b = there(button, 0x00532C78);
    if (!b.waiting.playing())
        return;
    b.m9C.layout = b.m1C;
    b.m9C.index = FileSelectButton::kOutWait;
    b.m9C.mode = LayoutPlay::Forward;
    b.m9C.play(1.0f);
    b.waiting.stop();   // 0x00231448
}

}  // namespace

// 0x00459280
void FileSelectList::stopWaiting() {
    stopWaitingOf(back);
    stopWaitingOf(start);
    for (FileSelectChoice* const c : choices)
        stopWaitingOf(c);
}

// 0x004576CC
void FileSelectList::selectButton(int32_t button, bool sound) {
    if (screenState.current == Wait)
        return;
    if (m210 != button)
        stopWaiting();
    if (uint32_t(button) <= uint32_t(kBack)) {
        FileSelectButton& b = button == kBack    ? there(back, 0x00457874)
                              : button == kStart ? there(start, 0x004577E8)
                                                 : there(choices[button], 0x00457750);
        SelectFrameNode::moveTo(FileSelectScreens::sInstance, b.m1C->findPane(sead::SafeString("N_SelectFrame_00")));   // 0x005229AC; 0x00713A20
        b.m9C.layout = b.m1C;
        b.m9C.index = FileSelectButton::kInWait;
        b.m9C.mode = LayoutPlay::Forward;
        b.m9C.play(1.0f);
        b.waiting.play(1.0f);
        b.waiting.setFrame(0);   // 0x0023194C
        if (sound)
            playOn(b, "SE_S_SELECT");
    }
    m210 = button;
    there(FileSelectScreens::sInstance, 0x002DFB78).showFrame();
}

// 0x0045918C
void FileSelectList::watchButtons() {
    const auto press = [this](const FileSelectButton& b, int32_t button) {
        if (b.buttonState.current == UiPushButton::Stanby && !b.byKeys)
            return false;
        selectButton(button, false);
        m224 = 0;
        return true;
    };
    if (press(*start, kStart) || press(*back, kBack))
        return;
    for (int32_t i = 0; i < kChoices; ++i)
        if (press(choiceAt(i), i))
            return;
    if (!m218 && there(FileSelectScreens::sInstance, 0x00547454).guideGone())
        m224 = 1;
}

// 0x00459388
void FileSelectList::pressButton() {
    if (screenState.current != Wait) {
        m224 = 0;
        there(Object70B850::sInstance, 0x00166C00).takeInput(false);
        if (uint32_t(m210) <= uint32_t(kBack)) {
            FileSelectButton& b = m210 == kBack ? *back : m210 == kStart ? *start : choiceAt(m210);
            b.selecting.play(1.0f);
            b.byKeys = 1;
        }
    }
}

// 0x00457510
void FileSelectList::leaveButtons() {
    if (settled(*back))
        back->leave();   // 0x0012C718
    if (settled(*start))
        start->leave();
    for (FileSelectChoice* const c : choices)
        if (settled(*c))
            c->leave();
}

// 0x00576160
int32_t FileSelectList::taken() const { return screenState.current == End && !start->deciding.playing() ? m214 : -1; }

// 0x00457440
void FileSelectList::enterWait() {
    for (FileButton* const f : files) {
        f->input->reset();   // 0x002C00A8
        f->input->flags |= UiInput::kHasPane;
    }
    if (m214 != -1) {
        for (FileButton* const f : files)
            comeIn(*f);
        moveCursor(m214);
    }
    m214 = -1;
    m224 = 1;
    there(Object70B850::sInstance, 0x00166C00).takeInput(true);
    m234 = 0;
}

// 0x0045B84C
void FileSelectList::executeWait() {
    for (int32_t i = 0; i < kFiles; ++i) {
        if (files[i]->input->flags & UiInput::kTouched) {
            m210 = i;
            m224 = 0;
        }
        if (files[i]->input->flags & UiInput::kLetGo) {
            m214 = i;
            screenState.changeState(AnimToSelected);
            playSound(kDecideSound);
            return;
        }
        if (files[i]->input->flags & UiInput::kSlidOff)
            m224 = 1;
    }
    if (!m224)
        return;
    const sead::ControllerBase& pad = there(GameInput::sInstance, 0x0045B934).wrapper(m70)->base;
    if (pad.padTrig & UiCursor::kDown) {
        moveCursor(m210 + 1 >= kFiles ? 0 : m210 + 1);
        playSound(kSelectSound);
    }
    if (pad.padTrig & UiCursor::kUp) {
        moveCursor(m210 - 1 < 0 ? kFiles - 1 : m210 - 1);
        playSound(kSelectSound);
    }
    if (pad.padTrig & kA) {
        m214 = m210;
        screenState.changeState(ButtonDecideToSelected);
        playSound(kDecideSound);
    }
}

// 0x0045737C
void FileSelectList::exitWait(int32_t) {
    for (FileButton* const f : files) {
        f->input->reset();
        f->input->flags &= uint16_t(~UiInput::kHasPane);
    }
    for (int32_t i = 0; i < kFiles; ++i)
        if (i != m214 && (files[i]->state == kIn || settled(*files[i])))
            files[i]->leave();
    stopWaiting();
    m210 = -1;
    there(FileSelectScreens::sInstance, 0x002DFB38).leaveFrame();
}

void FileSelectList::enterButtonDecideToSelected() { fileAt(m214).fileState.changeState(FileButton::KeyOn); }   // 0x0045B3D8
// 0x0045B1DC: on once the button's light is on
void FileSelectList::executeButtonDecideToSelected() {
    const FileButton& file = fileAt(m214);
    if (file.fileState.current == FileButton::KeyOn && !file.anim.playing())
        screenState.changeState(AnimToSelected);
}

// 0x0045AB40: the chosen file opens. What it shows of a file played: the sages found, or before the first of them the emblems.
void FileSelectList::enterAnimToSelected() {
    // The sages' event flags (0x006A5D94) and the emblems' bytes among the items (0x006A5DA4), in the icons' order.
    static constexpr uint16_t kSages[] = {0x2DA, 0x27D, 0x291, 0x22D, 0x219, 0x241, 0x255, 0x269};
    static constexpr uint32_t kEmblems[] = {0x18, 0x19, 0x1A};
    constexpr int32_t kSageCount = int32_t(std::size(kSages));

    const bool open = there(SaveData::sInstance, 0x0045AB58).files.hardModeOpen();
    const bool fresh = open && isEmpty(slotOf(m214));
    setHeadLine(fresh ? "HeadLineText_10" : "HeadLineText_01");   // 0x007139E0, 0x00713998
    plays0F8[0].layout = m1C;
    plays0F8[0].index = 0xD;   // Decide
    plays0F8[0].mode = LayoutPlay::Forward;
    plays0F8[0].play(1.0f);
    fileAt(m214).fileState.changeState(FileButton::Decide);

    const auto show = [this](bool sages, bool emblems) {
        m1C->setVisible(m1C->findPane(sead::SafeString("N_SageIcon_00")), sages);       // 0x00167E04; 0x00713A28
        m1C->setVisible(m1C->findPane(sead::SafeString("N_EmblemIcon_00")), emblems);   // 0x00713A30
    };
    const SaveSlot& slot = slotOf(m214);
    if (isEmpty(slot)) {
        show(false, false);
        return;
    }
    bool any = false;
    for (int32_t i = 0; i < kSageCount; ++i) {
        const bool found = slot.eventFlag(flagBit(kSages[i]));   // 0x00120B44
        any |= found;
        found ? icons[i].holdAtEnd() : icons[i].holdAtStart();   // 0x00231524, 0x002313DC
    }
    show(any, !any);
    if (any)
        return;
    for (int32_t i = kSageCount; i < kIcons; ++i)
        slot.bytes()[0xC8 + kEmblems[i - kSageCount]] ? icons[i].holdAtEnd() : icons[i].holdAtStart();
}

// 0x00459AF0: open, and its button's animation over: on to what there is to do with it.
void FileSelectList::executeAnimToSelected() {
    if (plays0F8[0].playing() || fileAt(m214).fileState.current != FileButton::Selected)
        return;
    if (!isEmpty(slotOf(m214)))
        screenState.changeState(CntSelected);
    else
        screenState.changeState(SaveData::sInstance->files.hardModeOpen() ? ModeSelect : NewSelected);
}

// 0x004596A0: on once the hard mode's mark has come or gone and both modes' buttons are away.
void FileSelectList::executeModeSelected() {
    const LayoutPlay& mark = there(fileAt(m214).contents, 0x00532C78).hardMode;
    if (mark.playing() && mark.speed() != 0.0f)
        return;
    if (gone(there(choices[3], 0x004596EC)) && gone(there(choices[4], 0x00459704)))
        screenState.changeState(NewSelected);
}

// 0x0045A3F4: an empty file: its name, start and back. The name it starts with is the game's own.
void FileSelectList::enterNewSelected() {
    comeIn(*choices[5]);
    selectButton(5, false);
    comeIn(*start);
    comeIn(*back);
    m220 = u"?";   // 0x006FC39A
    FoundMessage found;
    if (MsgMgr::sInstance && MsgMgr::findIn(MsgMgr::sInstance, &found, sead::SafeString("Common"), sead::SafeString("cmn_initial_playername")))   // 0x005826A4
        m220 = reinterpret_cast<const char16_t*>(found.text);
    gFileNameParts.showName(fileAt(m214).contents, m220);
    m218 = 0;
    m224 = 1;
    there(Object70B850::sInstance, 0x00166C00).takeInput(true);
}

// 0x00458E18
void FileSelectList::executeNewSelected() {
    watchButtons();
    if (m224) {
        const uint32_t pressed = pressedOn(*this, 0x00458E54);
        if (pressed & (kA | kB)) {
            if (!(pressed & kA))
                selectButton(kBack, false);
            pressButton();
            return;
        }
    }
    FileSelectScreens* const screens = FileSelectScreens::sInstance;
    if (choices[5]->pressed) {
        there(Object70B850::sInstance, 0x00166C00).takeInput(false);
        playSound("SE_S_CHANGE_NAME_DECIDE");
        there(screens, 0x002DFCD8).showGuide();
    }
    // The guide is there: the keyboard comes.
    if (!m218 && screens->guideShown()) {
        gFileNameParts.askName(there(GameInput::sInstance, 0x0019AC38), m220);
        m218 = 1;
    }
    if (m218) {
        const GameInput& input = there(GameInput::sInstance, 0x00458F50);
        const uint32_t typed = input.settings.m138[3];
        if (input.m672 && typed != 0xFFFFFFFFu) {
            m220 = reinterpret_cast<const char16_t*>(static_cast<const uint8_t*>(input.buffer) + typed);
            gFileNameParts.showName(fileAt(m214).contents, m220);
        }
        if (choices[5]->buttonState.current == UiPushButton::Stanby && !input.m671) {
            m224 = 1;
            there(Object70B850::sInstance, 0x00166C00).takeInput(true);
            m218 = 0;
            there(screens, 0x002DFCEC).dismissGuide();
        }
    }
    if (start->decided) {
        SaveFiles& saves = there(SaveData::sInstance, m234 ? 0x00320D60 : 0x00320DA8).files;
        if (m234)
            saves.markHardMode(uint32_t(m214));
        saves.setName(uint32_t(m214), m220);
        screenState.changeState(End);
        return;
    }
    if (back->decided) {
        leaveButtons();
        gFileNameParts.showNewFile(fileAt(m214).contents);
        screenState.changeState(AnimToWait);
        playOn(*back, "SE_S_BACK");
        return;
    }
    if (!m224)
        return;
    // The name, start and back, around at both ends.
    constexpr int32_t kFirst = 5, kLast = kBack;
    if (pressedOn(*this, 0x004590DC) & UiCursor::kDown)
        selectButton(m210 >= kLast ? kFirst : m210 + 1, true);
    if (pressedOn(*this, 0x0045911C) & UiCursor::kUp)
        selectButton(m210 <= kFirst ? kLast : m210 - 1, true);
}

// 0x0045A264: a file with a name: start, back, copy and delete.
void FileSelectList::enterCntSelected() {
    comeIn(*start);
    selectButton(kStart, false);
    comeIn(*back);
    comeIn(*choices[1]);
    comeIn(*choices[2]);
    plays0F8[5].layout = m1C;
    plays0F8[5].index = 0x1F;   // CopyBtn2to1
    plays0F8[5].mode = LayoutPlay::AtStart;
    plays0F8[5].play(1.0f);
    m224 = 1;
    there(Object70B850::sInstance, 0x00166C00).takeInput(true);
}

// 0x00458694
void FileSelectList::executeCntSelected() {
    watchButtons();
    const bool heard = m224 != 0;
    if (heard) {
        const uint32_t pressed = pressedOn(*this, 0x004586D0);
        if (pressed & (kA | kB)) {
            if (!(pressed & kA))
                selectButton(kBack, false);
            pressButton();
            return;
        }
    }
    if (start->decided) {
        screenState.changeState(End);
        return;
    }
    if (back->decided) {
        leaveButtons();
        screenState.changeState(AnimToWait);
        playOn(*back, "SE_S_BACK");
        return;
    }
    if (choices[1]->decided) {
        playSound("SE_S_FILE_COPY_DECIDE");
        m22C = 0;
        for (int32_t i = 0; i < kFiles; ++i)
            if (i != m214 && isEmpty(slotOf(i))) {
                ++m22C;
                m230 = uint32_t(i);
            }
        screenState.changeState(m22C == 2 ? StartCopyChoice : m22C == 1 ? StartCopy : StartCopyFull);
        return;
    }
    if (choices[2]->decided) {
        screenState.changeState(AnimToDelete);
        playSound("SE_S_FILE_DELETE_DECIDE");
        return;
    }
    if (!heard)
        return;
    // Where each direction goes from each button (0x006A5DB0); of the choices only copy and delete are there.
    struct Ways {
        int8_t up, down, left, right;
    };
    static constexpr Ways kWays[] = {{}, {6, 6, 7, 2}, {6, 6, 1, 7}, {}, {}, {}, {1, 1, 6, 6}, {6, 6, 2, 1}};
    const auto go = [this](uint32_t mask, int8_t Ways::*way, uint32_t at) {
        if (!(pressedOn(*this, at) & mask))
            return;
        if (uint32_t(m210) >= uint32_t(std::size(kWays)))   // FIX (A): what lies around the table read as a way
            originalFaults(at, "the file select's cursor on no button of an opened file");
        const int32_t to = kWays[m210].*way;
        if (m210 != to)
            selectButton(to, true);
    };
    go(UiCursor::kDown, &Ways::down, 0x00458900);
    go(UiCursor::kUp, &Ways::up, 0x00458940);
    go(UiCursor::kRight, &Ways::right, 0x00458984);
    go(UiCursor::kLeft, &Ways::left, 0x004589C8);
}

// 0x00459BCC: back to the three files; a new file made a hard mode one is an ordinary one again.
void FileSelectList::enterAnimToWait() {
    setHeadLine("HeadLineText_00");   // 0x00713990
    plays0F8[0].layout = m1C;
    plays0F8[0].index = 0xE;   // Cancel
    plays0F8[0].mode = LayoutPlay::Forward;
    plays0F8[0].play(1.0f);
    fileAt(m214).fileState.changeState(FileButton::Cancel);
    stopWaiting();
    m210 = -1;
    there(FileSelectScreens::sInstance, 0x002DFB38).leaveFrame();
    if (!m234)
        return;
    m234 = 0;
    FileStateNode& contents = there(fileAt(m214).contents, 0x00459CA8);
    contents.hardModeShown = 0;
    contents.hardMode.mode = LayoutPlay::Backward;
    contents.hardMode.play(1.0f);
}

// 0x0045792C
void FileSelectList::executeAnimToWait() {
    if (!plays0F8[0].playing() && fileAt(m214).fileState.current == FileButton::Wait)
        screenState.changeState(Wait);
}

// 0x00457080: the file is taken: the music goes, and the list from the open menus.
void FileSelectList::enterEnd() {
    playSound("SE_S_GAME_START");
    there(sound::SoundSystem::sInstance, 0x00297298).stopMusic(15);
    there(Object70B850::sInstance, 0x00166628).remove(this);
}

void FileSelectList::executeEnd() {}   // 0x0045B44C

void FileSelectList::enterHeadLineWait() {}      // 0x0045A898
void FileSelectList::executeHeadLineWait() {}    // 0x00459630
void FileSelectList::enterHeadLineOut() { headLineText.play(1.0f); }   // 0x0045A3E4
// 0x00458AD4: its text has faded away
void FileSelectList::executeHeadLineOut() {
    if (headLineText.frame() >= kHeadLineGone)   // 0x00532C2C
        headLineState.changeState(HeadLineIn);
}
// 0x0045A090: the text fades in, from the middle of the animation it fades out and in with, its message written now. Of all the
// headlines only the one about copying is given numbers: the file copied and where to.
void FileSelectList::enterHeadLineIn() {
    headLineText.play(1.0f);
    headLineText.setFrame(kHeadLineGone);   // 0x0023194C
    FoundMessage found;
    if (!headLine.box || !MsgMgr::findIn(MsgMgr::sInstance, &found, sead::SafeString(kLayout), m1F8))   // 0x005826A4
        return;
    if (m1F8.isEqual(sead::SafeString("HeadLineText_04"))) {   // 0x007139B0
        headLine.text->m60[0] = uint16_t(m214 + 1);
        headLine.text->m60[1] = uint16_t(m230 + 1);
    }
    put(headLine, found);
}
// 0x00458438
void FileSelectList::executeHeadLineIn() {
    if (!headLineText.playing())
        headLineState.changeState(HeadLineWait);
}

// The choice of normal or hard mode, and delete.

namespace {

// An animation of the list's begun.
void playAnim(LayoutPlay& play, LayoutHolder* layout, int16_t index, LayoutPlay::Mode mode = LayoutPlay::Forward) {
    play.layout = layout;
    play.index = index;
    play.mode = mode;
    play.play(1.0f);
}

// What delete asks to be held, X, L and R (their bits of the pad at 0x006A5E30), and each one's animations of a check put on
// and taken off (0x006A5D7C and 0x006A5D88).
constexpr int32_t kCommands = 3;
constexpr uint32_t kCommandButtons[kCommands] = {0x8, 0x2000, 0x4000};
constexpr int16_t kCheckOn[kCommands] = {0x14, 0x15, 0x16}, kCheckOff[kCommands] = {0x17, 0x18, 0x19};
constexpr uint32_t kHeldFor = 0xB4;   // the steps all three are held for: three seconds
constexpr int32_t kNormalMode = 3, kHardMode = 4;

}  // namespace

// 0x0045A1E4: a new file's mode: normal, hard and back, the cursor on normal.
void FileSelectList::enterModeSelect() {
    comeIn(there(choices[kNormalMode], 0x0045A1F8));
    selectButton(kNormalMode, false);
    comeIn(there(choices[kHardMode], 0x0045A21C));
    comeIn(there(back, 0x0045A234));
    m224 = 1;
    there(Object70B850::sInstance, 0x00166C00).takeInput(true);
}

// 0x00458460
void FileSelectList::executeModeSelect() {
    watchButtons();
    if (m224) {
        const uint32_t pressed = pressedOn(*this, 0x0045849C);
        if (pressed & (kA | kB)) {
            if (!(pressed & kA))
                selectButton(kBack, false);
            pressButton();
            return;
        }
    }
    const auto chosen = [this] {
        playSound("SE_S_DECIDE_S");
        screenState.changeState(ModeSelected);
    };
    if (there(choices[kNormalMode], 0x004584F0).decided) {
        chosen();
        return;
    }
    if (there(choices[kHardMode], 0x00458530).decided) {
        m234 = 1;
        FileStateNode& contents = there(fileAt(m214).contents, 0x00458560);
        contents.hardModeShown = 1;
        contents.hardMode.mode = LayoutPlay::Forward;
        contents.hardMode.play(1.0f);
        chosen();
        return;
    }
    if (there(back, 0x0045857C).decided) {
        leaveButtons();
        screenState.changeState(AnimToWait);
        playOn(*back, "SE_S_BACK");
        return;
    }
    if (!m224)
        return;
    // Normal, hard and back, around at both ends.
    if (pressedOn(*this, 0x004585E0) & UiCursor::kDown) {
        const int32_t to = m210 + 1;
        selectButton(to > kBack ? kNormalMode : to == kHardMode + 1 ? int32_t(kBack) : to, true);
    }
    if (pressedOn(*this, 0x0045862C) & UiCursor::kUp) {
        const int32_t to = m210 - 1;
        selectButton(to < kNormalMode ? int32_t(kBack) : to == kStart ? kHardMode : to, true);
    }
}

// 0x0045A89C: the two modes sent away. Back stays for the name that comes next.
void FileSelectList::enterModeSelected() {
    setHeadLine("HeadLineText_01");   // 0x00713998
    there(choices[kNormalMode], 0x0012C790).dismiss();
    there(choices[kHardMode], 0x0012C790).dismiss();
    stopWaiting();
    m210 = -1;
    there(FileSelectScreens::sInstance, 0x002DFB38).leaveFrame();
}

// 0x0045A570: the file's other buttons sent out, all but back, and the three checks put where they begin.
void FileSelectList::enterAnimToDelete() {
    setHeadLine("HeadLineText_07");   // 0x007139C8
    playAnim(plays0F8[0], m1C, 0xF);    // Cancel of G_FileInfo_00
    playAnim(plays0F8[3], m1C, 0x13);   // InDelete
    if (settled(there(start, 0x0045A600)))
        start->leave();
    for (FileSelectChoice* const c : choices)
        if (settled(there(c, 0x0045A628)))
            c->leave();
    m228 = 0;
    for (int32_t i = 0; i < kCommands; ++i) {
        plays158[i].layout = m1C;
        plays158[i].index = kCheckOn[i];
        plays158[i].mode = LayoutPlay::Forward;
        plays158[i].holdAtStart();   // 0x002313DC
    }
    stopWaiting();
    m210 = -1;
    there(FileSelectScreens::sInstance, 0x002DFB38).leaveFrame();
}

// 0x0045943C
void FileSelectList::executeAnimToDelete() {
    if (!plays0F8[0].playing() && !plays0F8[3].playing())
        screenState.changeState(DeleteWait);
}

// 0x0045A054
void FileSelectList::enterDeleteWait() {
    selectButton(kBack, false);
    m224 = 1;
    there(Object70B850::sInstance, 0x00166C00).takeInput(true);
    m228 = 0;
}

// 0x004580FC: X, L and R held together. A check comes on only for a button pressed here, and counts once its animation is past
// frame 0; a step without one of the three starts the count over. A and B are obeyed before the three are looked at, and leave
// the count as it is; while the console's buttons are not heard (m224), none of this is looked at and the count stays too.
void FileSelectList::executeDeleteWait() {
    watchButtons();
    const sead::ControllerBase& pad = there(GameInput::sInstance, 0x0045811C).wrapper(m70)->base;
    if (m224) {
        if (pad.padTrig & (kA | kB)) {
            if (!(pad.padTrig & kA))
                selectButton(kBack, false);
            pressButton();
            return;
        }
        bool all = true;
        for (int32_t i = 0; i < kCommands; ++i) {
            LayoutPlay& check = plays158[i];
            if (pad.padTrig & kCommandButtons[i])
                playAnim(check, m1C, kCheckOn[i]);
            if ((pad.padHold & kCommandButtons[i]) && check.index == kCheckOn[i] && check.frame() != 0) {
                // The three sounds follow one another in the archive; with none of the first's name they are sounds -1, 0 and 1.
                const uint32_t id = there(sound::SoundSystem::sInstance, 0x00587FE8).itemId(sead::SafeString("SE_S_FILE_DELETE_X"));
                sound::SoundSystem::holdSound(sound::SoundSystem::sInstance, id + uint32_t(i), nullptr);   // 0x00587B7C
            } else {
                all = false;
                m228 = 0;
            }
            if ((pad.padRelease & kCommandButtons[i]) && check.index == kCheckOn[i] && check.frame() != 0)
                playAnim(check, m1C, kCheckOff[i]);
        }
        if (all && ++m228 >= kHeldFor) {
            leaveButtons();
            screenState.changeState(DeleteCommandDecide);
            playSound("SE_S_FILE_DELETE");
            return;
        }
    }
    if (there(back, 0x004583A0).decided) {
        leaveButtons();
        screenState.changeState(DeleteCancel);
        playOn(*back, "SE_S_BACK");
    }
}

// 0x0045B384
void FileSelectList::enterDeleteCommandDecide() {
    playAnim(plays0F8[3], m1C, 0x1B);   // DecideCommand
    stopWaiting();
    m210 = -1;
    there(FileSelectScreens::sInstance, 0x002DFB38).leaveFrame();
}

// 0x0045AEC8
void FileSelectList::executeDeleteCommandDecide() {
    if (!plays0F8[3].playing())
        screenState.changeState(DeleteDecide);
}

// 0x0045A7A4
void FileSelectList::enterDeleteDecide() {
    setHeadLine("HeadLineText_08");   // 0x007139D0
    fileAt(m214).fileState.changeState(FileButton::DeleteDecide);
}

// 0x004594AC: once the file's button is still, the file is deleted; while the save data cannot take it, asked again each step.
void FileSelectList::executeDeleteDecide() {
    if (fileAt(m214).anim.playing())
        return;
    if (there(SaveData::sInstance, 0x004C382C).deleteFile(uint32_t(m214)))   // 0x004C3824
        screenState.changeState(Deleting);
}

void FileSelectList::enterDeleting() {}   // 0x0045969C

// 0x00457350: until the save data's status is idle again (0 or 1): the write has ended, however it went.
void FileSelectList::executeDeleting() {
    if (there(SaveData::sInstance, 0x00457358).m9C0 <= 1)
        screenState.changeState(DeleteFinish);
}

// 0x0045A808
void FileSelectList::enterDeleteFinish() {
    setHeadLine("HeadLineText_09");   // 0x007139D8
    fileAt(m214).fileState.changeState(FileButton::DeleteFinish);
    comeIn(there(choices[kOk], 0x0045A86C));
    selectButton(kOk, false);
}

// 0x00459504: OK. The console's buttons are taken again here while OK has not been pressed, and heard once the file's button
// has changed.
void FileSelectList::executeDeleteFinish() {
    Object70B850& menus = there(Object70B850::sInstance, 0x00459518);
    if (!menus.mA4) {
        const FileSelectChoice& ok = there(choices[kOk], 0x00459528);
        if (!ok.decided && !ok.byKeys) {
            if (!there(fileAt(m214).contents, 0x00532C78).changeState.playing())
                m224 = 1;
            menus.takeInput(true);
        }
    }
    watchButtons();
    const uint32_t pressed = pressedOn(*this, 0x00459580);
    if (m224 && (pressed & kA)) {
        pressButton();
        return;
    }
    if (there(choices[kOk], 0x004595C8).decided) {
        leaveButtons();
        screenState.changeState(DeleteFinishToWait);
        playSound("SE_S_DECIDE");
    }
}

// 0x0045B224
void FileSelectList::enterDeleteFinishToWait() {
    setHeadLine("HeadLineText_00");   // 0x00713990
    for (int32_t i = 0; i < 3; ++i)
        playAnim(plays0F8[i], m1C, int16_t(0x10 + i));   // Cancel of the three buttons' groups
    fileAt(m214).fileState.changeState(FileButton::DeleteToWait);
    stopWaiting();
    m210 = -1;
    there(FileSelectScreens::sInstance, 0x002DFB38).leaveFrame();
    there(Object70B850::sInstance, 0x00166C00).takeInput(false);
}

// 0x0045AAC8
void FileSelectList::executeDeleteFinishToWait() {
    if (!plays0F8[0].playing() && !plays0F8[1].playing() && !plays0F8[2].playing() &&
        fileAt(m214).fileState.current == FileButton::Wait && !plays0F8[3].playing())
        screenState.changeState(Wait);
}

// 0x0045A6E4: delete left: what the opened file showed comes back.
void FileSelectList::enterDeleteCancel() {
    setHeadLine("HeadLineText_01");   // 0x00713998
    playAnim(plays0F8[0], m1C, 0xF, LayoutPlay::Backward);   // Cancel of G_FileInfo_00
    playAnim(plays0F8[3], m1C, 0x1A);                        // CancelDelete
    stopWaiting();
    m210 = -1;
    there(FileSelectScreens::sInstance, 0x002DFB38).leaveFrame();
}

// 0x00459474
void FileSelectList::executeDeleteCancel() {
    if (!plays0F8[0].playing() && !plays0F8[3].playing())
        screenState.changeState(CntSelected);
}

// Copy.

namespace {

// The panes on the screen the two places of a copy hang under (the SafeStrings at 0x007139F8 and 0x00713A00).
constexpr const char* kCopyPaneOne = "N_CopyFileOne_00";
constexpr const char* kCopyPaneTwo = "N_CopyFileTwo_00";

// The screen's pane file `i`'s button hangs under. FIX (A): a number past the third reads past the table, at `at`.
const char* filePane(int32_t i, uint32_t at) {
    if (uint32_t(i) >= uint32_t(FileSelectList::kFiles))
        originalFaults(at, "a file past the third given a pane of the file select's list");
    return kFilePanes[i];
}

nw::lyt::Pane& rootOf(const FileButton& file) { return there(file.m1C->layout->rootPane, 0x003FF914); }

// `root` taken out of `from`'s children and put last among those of the screen's pane `to`. FIX (A): with either pane
// missing the original reads through null: at 0x00111F04 taking out (0x00111EF0), at 0x00112364 putting in.
void movePane(LayoutHolder& list, nw::lyt::Pane* from, nw::lyt::Pane& root, const char* to) {
    there(from, 0x00111F04).removeChild(&root);                        // 0x003FF904
    there(list.findPane(sead::SafeString(to)), 0x00112364).appendChild(&root);   // 0x003FF898
}

// A part in place, or on its way in, sent out.
void leaveIfThere(UiNode1B6E04& n) {
    if (n.state == UiNode::kIn || settled(n))
        n.leave();   // 0x0012C718
}

// The buttons' cursor taken away, and the frame with it.
void dropCursor(FileSelectList& list) {
    list.stopWaiting();
    list.m210 = -1;
    there(FileSelectScreens::sInstance, 0x002DFB38).leaveFrame();
}

// The third file of the three, by the two others. The number is as the original works it out, and may be none of them.
int32_t otherFile(uint32_t one, int32_t another) { return int32_t(3u - one - uint32_t(another)); }

}  // namespace

// 0x0045A918: no empty file to copy to. What the opened file shows of itself goes, the words for it come, and OK.
void FileSelectList::enterStartCopyFull() {
    setHeadLine("HeadLineText_02");   // 0x007139A0
    m1C->setVisible(fileAt(m214).m1C->findPane(sead::SafeString("L_FileStateOne_00")), false);   // 0x005229AC, 0x00167E04
    playAnim(plays0F8[0], m1C, 0xF);    // Cancel of G_FileInfo_00
    playAnim(plays0F8[4], m1C, 0x1C);   // InFileFull
    if (settled(there(start, 0x0045A9EC)))
        start->leave();
    if (settled(there(back, 0x0045AA04)))
        back->leave();
    for (FileSelectChoice* const c : choices)
        if (settled(there(c, 0x0045AA2C)))
            c->leave();
    comeIn(there(choices[kOk], 0x0045AA64));
    dropCursor(*this);
}

// 0x00459A4C
void FileSelectList::executeStartCopyFull() {
    if (!plays0F8[0].playing() && !plays0F8[4].playing())
        screenState.changeState(CopyFull);
}

// 0x00459634
void FileSelectList::enterCopyFull() {
    selectButton(kOk, false);
    m224 = 1;
    there(Object70B850::sInstance, 0x00166C00).takeInput(true);
}

// 0x004570F0: OK. There is no B here.
void FileSelectList::executeCopyFull() {
    watchButtons();
    const uint32_t pressed = pressedOn(*this, 0x0045712C);
    if (m224 && (pressed & kA)) {
        pressButton();
        return;
    }
    if (there(choices[kOk], 0x0045714C).decided) {
        leaveButtons();
        screenState.changeState(EndCopyFull);
        playSound("SE_S_DECIDE");
    }
}

// 0x0045A324
void FileSelectList::enterEndCopyFull() {
    setHeadLine("HeadLineText_01");   // 0x00713998
    playAnim(plays0F8[0], m1C, 0xF, LayoutPlay::Backward);   // Cancel of G_FileInfo_00
    playAnim(plays0F8[4], m1C, 0x1D);                        // OutFileFull
    dropCursor(*this);
}

// 0x00458A3C
void FileSelectList::executeEndCopyFull() {
    if (plays0F8[0].playing() || plays0F8[4].playing())
        return;
    m1C->setVisible(fileAt(m214).m1C->findPane(sead::SafeString("L_FileStateOne_00")), true);
    screenState.changeState(CntSelected);
}

// 0x0045AEF0: two empty files: which of them? Both go to the places of a copy and come in.
void FileSelectList::enterStartCopyChoice() {
    setHeadLine("HeadLineText_03");   // 0x007139A8
    headLineIn.mode = LayoutPlay::Forward;
    headLineIn.play(1.0f);
    fileAt(m214).fileState.changeState(FileButton::CopyMaster);
    playAnim(plays0F8[5], m1C, 0x1E, LayoutPlay::AtStart);   // CopyFinish
    const auto offer = [this](int32_t i, const char* to, uint32_t at) {
        FileButton& file = fileAt(i);
        nw::lyt::Pane& root = rootOf(file);
        movePane(*m1C, m1C->findPane(sead::SafeString(filePane(i, at))), root, to);
        if (gone(file)) {
            file.next = UiNode::kIn;
            file.fileState.changeState(FileButton::CopyChoice);
        }
    };
    offer(otherFile(m230, m214), kCopyPaneOne, 0x0045AFC0);
    offer(int32_t(m230), kCopyPaneTwo, 0x0045B07C);
    playAnim(plays0F8[0], m1C, 0xF);   // Cancel of G_FileInfo_00
    if (settled(there(start, 0x0045B144)))
        start->leave();
    for (FileSelectChoice* const c : choices)
        if (settled(there(c, 0x0045B16C)))
            c->leave();
    dropCursor(*this);
}

// 0x0045A538
void FileSelectList::executeStartCopyChoice() {
    if (!headLineIn.playing() && !plays0F8[0].playing())
        screenState.changeState(CopyChoice);
}

// 0x00459E48: the two places listen to a finger, and the cursor goes to the one that is not the last found empty.
void FileSelectList::enterCopyChoice() {
    for (int32_t i = 0; i < kFiles; ++i) {
        if (i == m214)
            continue;
        UiInput& input = there(there(files[i], 0x00459E70).input, 0x002C00AC);
        input.reset();   // 0x002C00A8
        input.flags |= UiInput::kHasPane;
    }
    m224 = 1;
    there(Object70B850::sInstance, 0x00166C00).takeInput(true);
    moveCursor(otherFile(m230, m214));
}

// 0x00457B90: where to. A finger chooses at once; A lights the place up first. Back leaves the copy.
void FileSelectList::executeCopyChoice() {
    watchButtons();
    for (int32_t i = 0; i < kFiles; ++i) {
        if (i == m214)
            continue;
        const UiInput& input = there(there(files[i], 0x00457BD0).input, 0x00457BD4);
        if (input.flags & UiInput::kTouched)
            m224 = 0;
        if (input.flags & UiInput::kLetGo) {
            m230 = uint32_t(i);
            screenState.changeState(StartCopy);
            playSound("SE_S_DECIDE");
            return;
        }
        if (input.flags & UiInput::kSlidOff)
            m224 = 1;
    }
    if (m224) {
        const uint32_t pressed = pressedOn(*this, 0x00457C84);
        if (pressed & kA) {
            if (m210 == kBack) {
                pressButton();
                return;
            }
            m230 = uint32_t(m210);
            screenState.changeState(ButtonDecideToStartCopy);
            playSound("SE_S_DECIDE");
            return;
        }
        if (pressed & kB) {
            selectButton(kBack, false);
            pressButton();
            return;
        }
        // The two places and back, the file copied stepped over; past either end is back.
        const auto go = [this](int32_t to) {
            if (to < 0 || to >= kFiles) {
                selectButton(kBack, true);
                return;
            }
            moveCursor(to);
            playSound("SE_S_SELECT");
        };
        if (pressed & UiCursor::kDown) {
            int32_t to = m210 == kBack ? 0 : int32_t(uint32_t(m210) + 1);
            if (to == m214)
                to = int32_t(uint32_t(to) + 1);
            go(to);
        }
        if (pressedOn(*this, 0x00457EA0) & UiCursor::kUp) {
            int32_t to = m210 == kBack ? kFiles - 1 : int32_t(uint32_t(m210) - 1);
            if (to == m214)
                to = int32_t(uint32_t(to) - 1);
            go(to);
        }
    }
    if (there(back, 0x00457F14).decided) {
        leaveButtons();
        screenState.changeState(CopyCancel);
        playOn(*back, "SE_S_BACK");
    }
}

// 0x0045B400
void FileSelectList::enterButtonDecideToStartCopy() {
    fileAt(int32_t(m230)).fileState.changeState(FileButton::KeyOnCopy);
    dropCursor(*this);
}

// 0x0045B33C: on once the place's light is on
void FileSelectList::executeButtonDecideToStartCopy() {
    const FileButton& file = fileAt(int32_t(m230));
    if (file.fileState.current == FileButton::KeyOnCopy && !file.anim.playing())
        screenState.changeState(StartCopy);
}

// 0x0045972C: the place is settled: chosen of two, or the only empty one, straight from the opened file. OK comes in.
void FileSelectList::enterStartCopy() {
    setHeadLine("HeadLineText_04");   // 0x007139B0: it is given the two files' numbers
    if (screenState.previous != CntSelected) {
        fileAt(int32_t(m230)).fileState.changeState(FileButton::CopyChoiced);
        // With the third file one of the two, the buttons of the question are two files apart: the other place's way.
        if (m230 == 2 || (m214 == 2 && m230 == 1))
            playAnim(plays0F8[5], m1C, 0x1F);   // CopyBtn2to1
        for (int32_t i = 0; i < kFiles; ++i)
            if (i != m214 && uint32_t(i) != m230)
                leaveIfThere(fileAt(i));
    } else {
        headLineIn.mode = LayoutPlay::Forward;
        headLineIn.play(1.0f);
        fileAt(m214).fileState.changeState(FileButton::CopyMaster);
        playAnim(plays0F8[5], m1C, 0x1E, LayoutPlay::AtStart);   // CopyFinish
        FileButton& file = fileAt(int32_t(m230));
        nw::lyt::Pane& root = rootOf(file);
        movePane(*m1C, m1C->findPane(sead::SafeString(filePane(int32_t(m230), 0x00459840))), root, kCopyPaneOne);
        if (gone(file)) {
            file.next = UiNode::kIn;
            file.fileState.changeState(FileButton::CopyDest);
        }
        playAnim(plays0F8[0], m1C, 0xF);   // Cancel of G_FileInfo_00
        if (settled(there(start, 0x00459908)))
            start->leave();
        for (FileSelectChoice* const c : choices)
            if (settled(there(c, 0x00459930)))
                c->leave();
    }
    comeIn(there(choices[kOk], 0x00459A00));
    dropCursor(*this);
}

// 0x00457594: on once the frame is away and, of two places, the chosen one is where it goes; it is then moved up to the first.
void FileSelectList::executeStartCopy() {
    FileSelectScreens* const screens = FileSelectScreens::sInstance;
    if (screenState.previous != CntSelected) {
        const FileButton& file = fileAt(int32_t(m230));
        if (file.fileState.current != FileButton::CopyDest || !there(screens, 0x00547404).frameGone())
            return;
        nw::lyt::Pane& root = rootOf(file);
        movePane(*m1C, root.parent, root, kCopyPaneOne);
    } else if (plays0F8[0].playing() || headLineIn.playing() || fileAt(m214).anim.playing() ||
               !there(screens, 0x00547404).frameGone()) {
        return;
    }
    screenState.changeState(CopyWait);
}

// 0x00459668
void FileSelectList::enterCopyWait() {
    selectButton(kOk, false);
    m224 = 1;
    there(Object70B850::sInstance, 0x00166C00).takeInput(true);
}

// 0x004571B0: are you sure? OK and back, left and right between them.
void FileSelectList::executeCopyWait() {
    watchButtons();
    if (m224) {
        const uint32_t pressed = pressedOn(*this, 0x004571EC);
        if (pressed & (kA | kB)) {
            if (!(pressed & kA))
                selectButton(kBack, false);
            pressButton();
            return;
        }
    }
    if (there(choices[kOk], 0x00457238).decided) {
        leaveButtons();
        screenState.changeState(CopyDecide);
        playSound("SE_S_DECIDE");
        return;
    }
    if (there(back, 0x00457284).decided) {
        leaveButtons();
        screenState.changeState(CopyCancel);
        playOn(*back, "SE_S_BACK");
        return;
    }
    if (m224 && (pressedOn(*this, 0x004572E8) & (UiCursor::kLeft | UiCursor::kRight)))
        selectButton(m210 == kBack ? kOk : int32_t(kBack), true);
}

// 0x00459ECC
void FileSelectList::enterCopyDecide() {
    setHeadLine("HeadLineText_05");   // 0x007139B8
    fileAt(int32_t(m230)).fileState.changeState(FileButton::CopyDecide);
    dropCursor(*this);
}

// 0x00457F88: the copy is asked for, again each step while the save data cannot take it.
void FileSelectList::executeCopyDecide() {
    if (there(SaveData::sInstance, 0x004C37A0).copyFile(m230, uint32_t(m214)))   // 0x004C3798
        screenState.changeState(Copying);
}

void FileSelectList::enterCopying() {}   // 0x00458AFC

// 0x00456FD0: until the save data's status is idle again (0 or 1) and more than 30 steps have gone by. How the write went is
// not looked at.
void FileSelectList::executeCopying() {
    if (there(SaveData::sInstance, 0x00456FD8).m9C0 <= 1 && int32_t(screenState.count) > 0x1E)
        screenState.changeState(CopyFinish);
}

// 0x00459F54: the file copied leaves, the copy appears in its place, and OK comes in.
void FileSelectList::enterCopyFinish() {
    setHeadLine("HeadLineText_06");   // 0x007139C0
    leaveIfThere(fileAt(m214));
    playAnim(plays0F8[5], m1C, 0x1E);   // CopyFinish
    fileAt(int32_t(m230)).fileState.changeState(FileButton::CopyFinish);
    comeIn(there(choices[kOk], 0x0045A024));
    selectButton(kOk, false);
}

// 0x00457FC0: OK, the console's buttons taken again only once the copy stands there.
void FileSelectList::executeCopyFinish() {
    Object70B850& menus = there(Object70B850::sInstance, 0x00457FD4);
    if (!menus.mA4) {
        const FileSelectChoice& ok = there(choices[kOk], 0x00457FE4);
        if (!ok.decided && !ok.byKeys && !plays0F8[5].playing() && !fileAt(int32_t(m230)).anim.playing()) {
            m224 = 1;
            menus.takeInput(true);
        }
    }
    watchButtons();
    const uint32_t pressed = pressedOn(*this, 0x00458074);
    if (m224 && (pressed & kA)) {
        pressButton();
        return;
    }
    if (there(choices[kOk], 0x00458094).decided) {
        leaveButtons();
        screenState.changeState(EndCopy);
        playSound("SE_S_DECIDE");
    }
}

// 0x00458B00: back to the three files: each button under its own pane again.
void FileSelectList::enterEndCopy() {
    setHeadLine("HeadLineText_00");   // 0x00713990
    headLineIn.mode = LayoutPlay::Backward;
    headLineIn.play(1.0f);
    for (int32_t i = 0; i < 3; ++i)
        playAnim(plays0F8[i], m1C, int16_t(0x10 + i));   // Cancel of the three buttons' groups
    fileAt(m214).fileState.changeState(FileButton::Wait);
    for (int32_t i = 0; i < kFiles; ++i) {
        if (i == m214)
            continue;
        nw::lyt::Pane& root = rootOf(fileAt(i));
        movePane(*m1C, root.parent, root, kFilePanes[i]);
        if (uint32_t(i) != m230)
            fileAt(i).fileState.changeState(FileButton::Wait);
    }
    fileAt(int32_t(m230)).fileState.changeState(FileButton::CopyToWait);
    dropCursor(*this);
    there(Object70B850::sInstance, 0x00166C00).takeInput(false);
}

// 0x00457008
void FileSelectList::executeEndCopy() {
    if (!headLineIn.playing() && !plays0F8[0].playing() && !plays0F8[1].playing() && !plays0F8[2].playing() &&
        fileAt(int32_t(m230)).fileState.current == FileButton::Wait)
        screenState.changeState(Wait);
}

// 0x00459CD0: the copy left: the places go, and the opened file is as it was.
void FileSelectList::enterCopyCancel() {
    setHeadLine("HeadLineText_01");   // 0x00713998
    headLineIn.mode = LayoutPlay::Backward;
    headLineIn.play(1.0f);
    fileAt(m214).fileState.changeState(FileButton::CopyCancel);
    leaveIfThere(fileAt(int32_t(m230)));
    if (m22C == 2)
        leaveIfThere(fileAt(otherFile(m230, m214)));
    playAnim(plays0F8[0], m1C, 0xF, LayoutPlay::Backward);   // Cancel of G_FileInfo_00
    dropCursor(*this);
}

// 0x00457974
void FileSelectList::executeCopyCancel() {
    if (headLineIn.playing() || plays0F8[0].playing() || fileAt(m214).fileState.current != FileButton::Selected)
        return;
    for (int32_t i = 0; i < kFiles; ++i) {
        if (i == m214)
            continue;
        nw::lyt::Pane& root = rootOf(fileAt(i));
        movePane(*m1C, root.parent, root, kFilePanes[i]);
        fileAt(i).fileState.changeState(FileButton::Wait);
    }
    screenState.changeState(CntSelected);
}

}  // namespace albw
