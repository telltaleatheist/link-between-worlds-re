// The file select's screen on the top screen (file_select_info.h), decompiled by hand.
#include "game/common/file_select_info.h"

#include <iterator>

#include "crt/arm_float.h"
#include "game/app/save_data.h"
#include "game/common/file_select.h"
#include "game/common/file_select_button.h"
#include "game/common/message_window.h"
#include "game/common/not_ported.h"
#include "game/layout/pane.h"
#include "game/layout/text_box.h"
#include "game/message/msg_mgr.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

// The names the static initializer 0x005EF5EC makes (0x00713A48 on).
const char* const kLayout = "Mn_FileSelectT";
const char* const kNumberLabel = "T_FileNumber_00";
const char* const kHardNumberLabel = "T_FileNumber_Hard_00";
const char* const kRupeesLabel = "T_Rupee_00";

struct Row {
    const char* name;
    StateMgr<FileSelectInfo>::Func enter, execute;
};
#define ALBW_STATE_ROW(name, entryAt, frameAt) {"cState_" #name, &FileSelectInfo::enter##name, &FileSelectInfo::execute##name},
#define ALBW_IN_OUT_ROW(name, entryAt, frameAt) \
    {"cInOutState_" #name, &FileSelectInfo::enter##name, &FileSelectInfo::execute##name},
#define ALBW_TELOP_ROW(name, entryAt, frameAt) \
    {"cTelopState_" #name, &FileSelectInfo::enter##name, &FileSelectInfo::execute##name},
constexpr Row kRows[] = {ALBW_FILE_INFO_STATES(ALBW_STATE_ROW)};
constexpr Row kInOutRows[] = {ALBW_FILE_INFO_IN_OUT_STATES(ALBW_IN_OUT_ROW)};
constexpr Row kTelopRows[] = {ALBW_FILE_INFO_TELOP_STATES(ALBW_TELOP_ROW)};
#undef ALBW_STATE_ROW
#undef ALBW_IN_OUT_ROW
#undef ALBW_TELOP_ROW

// 0x0066D8D0, then the constructor's own filling of the tables, and the first state (0x0066D78C).
template <int N>
void setUp(StateMgr<FileSelectInfo>& m, FileSelectInfo* owner, const Row (&rows)[N], int8_t first) {
    m.owner = owner;
    m.allocTables(N, nullptr, nullptr, 0x0066D94C, N & 1 ? 0x0066D98C : 0x0066D9B0);   // 0x0010BA78
    m.allocNames(N);                                                                   // 0x0010CEE0, 0x00100118
    for (int32_t i = 0; i < N; ++i) {
        m.setStateName(i, sead::SafeString(rows[i].name), 0x0010BEE4);   // 0x0010BEC4
        m.enter[i] = rows[i].enter;
        m.execute[i] = rows[i].execute;
    }
    m.changeState(first);
}

LayoutPlay playOf(LayoutHolder* layout, int16_t index, LayoutPlay::Mode mode) {
    LayoutPlay p;
    p.layout = layout;
    p.index = index;
    p.mode = mode;
    return p;
}

// The pane of the screen named `name` when it is a text box of the game's.
nw::lyt::GameTextBox* textBox(const LayoutHolder& holder, const char* name) {
    nw::lyt::Pane* const pane = holder.findPane(sead::SafeString(name));   // 0x005229AC
    if (pane && nw::lyt::isDerivedFrom(pane->typeInfo3ds(), 0x0070B880))
        return static_cast<nw::lyt::GameTextBox*>(pane);
    return nullptr;
}

// FIX (A): with no pane, the original writes through null at `writer`.
void moveTo(nw::lyt::Pane* pane, float x, float y, uint32_t writer) {
    if (!pane)
        originalFaults(writer, "the hard mode's notice with a pane missing");
    pane->translate[0] = x;
    pane->translate[1] = y;
    pane->translate[2] = 0.0f;
    pane->flags |= 0x10;
}

const SaveFiles& saves(uint32_t reader) {
    if (!SaveData::sInstance)   // FIX (A)
        originalFaults(reader, "a file shown with no save data");
    return SaveData::sInstance->files;
}

// A message with a number in it, written and put into `box`. FIX (A): with no room for the text, the original writes the number
// through null at `writer`.
void writeNumber(MessageText* text, nw::lyt::GameTextBox& box, const FoundMessage& found, uint16_t number, uint32_t writer) {
    if (!text)
        originalFaults(writer, "no room for the text of the file select's top screen");
    text->m60[0] = number;
    text->begin(found);   // 0x001788DC
    text->lines = 0;
    text->idCount = 0;
    box.setString(text->text, 0, uint16_t(text->m20 >> 1), text->buffer + text->bytes / 2);   // slot +0x60
}

// The kinds of place that have the first of the two save point pictures.
bool isFirstKind(int32_t kind) {
    switch (kind) {
    case 0: case 2: case 4: case 9: case 0xA: case 0xB: case 0xC: case 0x12: case 0x16:
        return true;
    default:
        return false;
    }
}

}  // namespace

// 0x0045E644
FileSelectInfo::FileSelectInfo(uint32_t address3ds) : UiNode4B9A10(0, address3ds) {
    text = game_new<MessageText>(uint16_t(0x400), nullptr, uint8_t(0));   // 0x0017A520
    loadNodeLayout(*this, sead::SafeString(kLayout), nullptr);            // slot +0x38
    LayoutHolder* const holder = m1C;
    holder->allocAnims(kAnims);
    static const struct {
        const char* name;
        const char* group;
    } kBound[kAnims] = {{"In", nullptr},
                        {"ChangeFile", nullptr},
                        {"Out", nullptr},
                        {"SetEquipmentIcon", "G_Sword_00"},
                        {"SetEquipmentIcon", "G_Clothes_00"},
                        {"SetEquipmentIcon", "G_Shield_00"},
                        {"SetSavePointIcon", nullptr},
                        {"InAttention", "G_AttentionBase_00"},
                        {"InAttention", "G_AttentionText_00"}};
    for (int32_t i = 0; i < kAnims; ++i)
        holder->bindAnim(i, sead::SafeString(kBound[i].name),   // 0x00166C20, 0x003FDF90
                         kBound[i].group ? nw::lyt::findGroupByName(holder->layout->groups, kBound[i].group) : nullptr);
    changeFile = playOf(holder, kChangeFile, LayoutPlay::Forward);
    sword = playOf(holder, kSword, FileStateNode::kHeld);
    clothes = playOf(holder, kClothes, FileStateNode::kHeld);
    shield = playOf(holder, kShield, FileStateNode::kHeld);
    savePoint = playOf(holder, kSavePoint, FileStateNode::kHeld);
    attentionBase = playOf(holder, kAttentionBase, LayoutPlay::Forward);
    attentionText = playOf(holder, kAttentionText, LayoutPlay::Forward);

    number = textBox(*holder, "T_FileNumber_00");
    rupees = textBox(*holder, "T_Rupy_00");
    placeName = textBox(*holder, "T_SavePlace_00");
    scrolled = holder->findPane(sead::SafeString("N_AttentionText_00"));
    attention = textBox(*holder, "T_HardModeAttention_00");
    secondMark = holder->findPane(sead::SafeString("P_HardModeAttention_01"));
    secondText = holder->findPane(sead::SafeString("T_HardModeAttention_01"));

    setUp(fileState, this, kRows, Wait);
    setUp(inOutState, this, kInOutRows, OutWait);
    setUp(telopState, this, kTelopRows, ScrollNone);
}

void FileSelectInfo::startShown() {
    UiNode232540::startShown();
    if (!attention)   // FIX (A)
        originalFaults(0x00569324, "the hard mode's notice has no text box to measure");
    const nw::font::Rect r = attention->textRect();   // 0x00569310
    textWidth = albw_f32_canon((r.right - r.left) + 24.0f);
    placeCopy();
}

// The notice comes in while the hard mode is open and no file is in it, and leaves otherwise.
void FileSelectInfo::shown() {
    fileState.executeState(0x0045D9E8);
    inOutState.executeState(0x0045DA50);
    telopState.executeState(0x0045DAB4);
    const SaveFiles& s = saves(0x0045DAFC);
    bool notice = s.hardModeOpen();
    for (int32_t i = 0; notice && i < 3; ++i)
        notice = !s.slots[i].hardMode();
    if (notice) {
        if (telopState.current == ScrollNone) {
            attentionBase.mode = LayoutPlay::Forward;
            attentionBase.play(1.0f);   // 0x002317C0
            telopState.changeState(ScrollWait);
        }
    } else if (telopState.current != ScrollOut && telopState.current != ScrollNone) {
        attentionBase.mode = LayoutPlay::Backward;
        attentionBase.play(1.0f);
        telopState.changeState(ScrollOut);
    }
}

void FileSelectInfo::showFile(FileSelectScreens* screens, uint8_t file) {
    if (!screens)   // FIX (A), as is the next
        originalFaults(0x0045E4AC, "a file shown with no file select's screens");
    FileSelectInfo* const info = screens->file;
    if (!info)
        originalFaults(0x0045E4C0, "a file shown with no screen for it");
    if (info->state == kShown && info->next == kShown && info->file == file)
        return;
    info->file = file;
    const SaveSlot& slot = saves(0x0054D224).slots[file];
    const bool in = info->inOutState.current == In || info->inOutState.current == InWait;
    if (slot.isNew() && !slot.hasName()) {   // 0x0054D240
        if (in)
            info->inOutState.changeState(Out);
    } else if (!in) {
        info->fill();
        info->inOutState.changeState(In);
    } else if (info->fileState.current == Wait) {
        info->fileState.changeState(ChangeStart);
    } else if (info->fileState.current == ChangeEnd) {
        info->changeOver();
    }
}

void FileSelectInfo::fileGone(FileSelectScreens* screens) {
    if (!screens)   // FIX (A), as is the next
        originalFaults(0x0045E5C4, "a file gone with no file select's screens");
    FileSelectInfo* const info = screens->file;
    if (!info)
        originalFaults(0x0045E5CC, "a file gone with no screen for it");
    if (info->inOutState.current == In || info->inOutState.current == InWait)
        info->inOutState.changeState(Out);
}

bool FileSelectInfo::showEquipment(LayoutPlay& icon, uint8_t level, uint8_t best, const char* pane) {
    constexpr uint8_t kFirst = 2;   // the first that has a picture
    const bool has = level >= kFirst;
    if (pane)
        m1C->setVisible(m1C->findPane(sead::SafeString(pane)), has);   // 0x005229AC, then 0x00167E04 inline
    if (has)
        icon.holdAt(float((level > best ? best : level) - kFirst));   // 0x002316CC
    return has;
}

void FileSelectInfo::fill() {
    const SaveSlot& slot = saves(0x00110D50).slots[file];
    showEquipment(sword, slot.sword(), 5, "P_Sword_00");
    if (!showEquipment(clothes, slot.clothes(), 4, nullptr))
        clothes.holdAt(0.0f);
    showEquipment(shield, slot.shield(), 3, "P_Shield_00");

    FoundMessage found;
    const auto find = [&](const char* label) {
        return MsgMgr::findIn(MsgMgr::sInstance, &found, sead::SafeString(kLayout), sead::SafeString(label));   // 0x005826A4
    };
    if (number && find(slot.hardMode() ? kHardNumberLabel : kNumberLabel))
        writeNumber(text, *number, found, uint16_t(file + 1), 0x0045DF64);
    if (rupees && find(kRupeesLabel))
        writeNumber(text, *rupees, found, slot.rupees(), 0x0045DFFC);

    savePoint.holdAt(isFirstKind(slot.placeKind()) || slot.isNew() ? 0.0f : 1.0f);

    const sead::SafeString place(slot.placeName());
    if (!place.cstr()[0]) {
        m1C->setVisible(placeName, false);
    } else if (MsgMgr::findByPath(MsgMgr::sInstance, &found, place)) {   // 0x005823E0
        constexpr int32_t kRoom = 0x20;
        uint16_t plain[kRoom] = {};
        const int32_t n = found.copyPlain(plain, kRoom);   // 0x00583794
        if (!placeName)   // FIX (A)
            originalFaults(0x0045E1BC, "a place's name with no text box");
        placeName->setString(plain, 0, uint16_t(n), plain + kRoom);   // slot +0x60; the 0 at its end counted
        m1C->setVisible(placeName, true);
    }
}

void FileSelectInfo::placeCopy() {
    moveTo(secondMark, textWidth - 154.0f, 107.0f, 0x0045E35C);
    if (!secondText)   // FIX (A)
        originalFaults(0x0045E394, "the hard mode's notice with a pane missing");
    moveTo(secondText, ((textWidth - 186.0f) + 45.0f) + secondText->size[0] * 0.5f, 108.0f, 0x0045E394);
}

void FileSelectInfo::changeOver() {
    changeFile.play(1.0f);
    changeFile.setFrame(4);   // 0x0023194C
    fill();
}

void FileSelectInfo::playInOut(int16_t index) {
    inOut.stop();   // 0x00231448
    inOut = playOf(m1C, index, LayoutPlay::Forward);
    inOut.play(1.0f);
}

void FileSelectInfo::placeScrolled(uint32_t reader) { moveTo(scrolled, -scroll, 0.0f, reader); }

void FileSelectInfo::enterWait() {}      // 0x0045E288
void FileSelectInfo::executeWait() {}    // 0x0045E640
void FileSelectInfo::enterChangeStart() { changeFile.play(1.0f); }   // 0x0045E49C
// 0x0045E308
void FileSelectInfo::executeChangeStart() {
    if (int32_t(fileState.count) >= 4)
        fileState.changeState(ChangeEnd);
}
void FileSelectInfo::enterChangeEnd() { changeOver(); }   // 0x0045E3D8
// 0x0045E28C
void FileSelectInfo::executeChangeEnd() {
    if (!changeFile.playing())   // 0x00532C78
        fileState.changeState(Wait);
}

// 0x0045E328
void FileSelectInfo::enterOutWait() {
    inOut = playOf(m1C, kIn, LayoutPlay::Forward);
    inOut.holdAtStart();   // 0x002313DC
}
void FileSelectInfo::executeOutWait() {}            // 0x0045E284
void FileSelectInfo::enterIn() { playInOut(kIn); }   // 0x0045DBFC
// 0x0045E5F0
void FileSelectInfo::executeIn() {
    if (!inOut.playing())
        inOutState.changeState(InWait);
}
void FileSelectInfo::enterInWait() {}                 // 0x0045E2DC
void FileSelectInfo::executeInWait() {}               // 0x0045DBF8
void FileSelectInfo::enterOut() { playInOut(kOut); }   // 0x0045E248
// 0x0045E618
void FileSelectInfo::executeOut() {
    if (!inOut.playing())
        inOutState.changeState(OutWait);
}

// 0x0045E438
void FileSelectInfo::enterScrollWait() {
    scroll = 0.0f;
    attentionText.mode = LayoutPlay::Forward;
    attentionText.play(1.0f);
    placeScrolled(0x0045E470);
}
// 0x0045E2E8
void FileSelectInfo::executeScrollWait() {
    if (telopState.count >= 160)
        telopState.changeState(Scroll);
}
void FileSelectInfo::enterScroll() {}   // 0x0045E2E0
// 0x0045DC34
void FileSelectInfo::executeScroll() {
    scroll += 1.0f;
    placeScrolled(0x0045DC50);
    m1C->flags |= 2;
    if (scroll >= textWidth)
        scroll = scroll - (textWidth + 32.0f);
}
// 0x0045E408
void FileSelectInfo::enterScrollOut() {
    attentionText.mode = LayoutPlay::Backward;
    attentionText.play(1.0f);
}
// 0x0045E2B4
void FileSelectInfo::executeScrollOut() {
    if (!attentionText.playing())
        telopState.changeState(ScrollNone);
}
// 0x0045E424
void FileSelectInfo::enterScrollNone() {
    attentionText.mode = LayoutPlay::Forward;
    attentionText.holdAtStart();
}
void FileSelectInfo::executeScrollNone() {}   // 0x0045E2E4

}  // namespace albw
