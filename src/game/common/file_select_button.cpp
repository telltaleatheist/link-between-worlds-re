// The file select's buttons and the frame around what is chosen (file_select_button.h), decompiled by hand.
#include "game/common/file_select_button.h"

#include <cstring>
#include <new>

#include "game/app/save_data.h"
#include "game/common/file_select.h"
#include "game/common/file_select_info.h"
#include "game/common/not_ported.h"
#include "game/engine/camera_math.h"
#include "game/layout/layout.h"
#include "game/layout/pane.h"
#include "game/sead/heap.h"
#include "game/sound/sound_system.h"

namespace albw {

FileButtonParts gFileButtonParts = {
    [](FileStateNode*, uint8_t) { notPorted(0x0047F9CC); },
};

namespace {

LayoutPlay playOf(LayoutHolder* layout, int16_t index, LayoutPlay::Mode mode = LayoutPlay::Forward) {
    LayoutPlay p;
    p.layout = layout;
    p.index = index;
    p.mode = mode;
    return p;
}

struct Row {
    const char* name;
    StateMgr<FileButton>::Func enter, execute;
};
#define ALBW_STATE_ROW(name, entryAt, frameAt) {"cState_" #name, &FileButton::enter##name, &FileButton::execute##name},
constexpr Row kRows[FileButton::kStates] = {ALBW_FILE_BUTTON_STATES(ALBW_STATE_ROW)};
#undef ALBW_STATE_ROW

}  // namespace

// 0x0014CFF0
void UiButtonNode::addOther(UiNode* node) {
    if (others.ptrNum < others.ptrNumMax)
        others.ptrs[others.ptrNum++] = node;
    if (othersIn && m10)
        m10->addChild(node);   // 0x004B948C
}

void UiButtonNode::removeOther(UiNode* node) {
    const int32_t at = others.indexOf(node);
    if (at >= 0)
        others.erase(at, 1);   // 0x0048C320
    if (othersIn && m10)
        m10->removeChild(node);   // 0x004B9528
}

// 0x0014CFA0
void UiButtonNode::startIn() {
    UiNode1B6E04::startIn();
    if (m10)
        for (int32_t i = 0; i < others.ptrNum; ++i)
            m10->addChild(static_cast<UiNode*>(others.ptrs[i]));
    othersIn = 1;
}

// 0x001B6D8C, which runs on into 0x001B6DE0
void UiButtonNode::hide() {
    if (m10)
        for (int32_t i = 0; i < others.ptrNum; ++i)
            m10->removeChild(static_cast<UiNode*>(others.ptrs[i]));   // 0x004B9528
    othersIn = 0;
    UiNode1B6E04::hide();
}

// 0x0047FE9C
FileStateNode::FileStateNode(LayoutHolder* button, const sead::SafeString& part) {
    LayoutHolder* const holder = game_new<LayoutHolder>();   // 0x00168434
    if (!holder)   // FIX (A)
        originalFaults(0x00168110, "what a file's button shows given no layout holder");
    holder->attach(button, part);   // 0x00168100
    m1C = holder;
    m18 |= 0x10;
    holder->allocAnims(kAnims);
    holder->bindAnim(kChangeState, sead::SafeString("ChangeState"), nullptr);
    holder->bindAnim(kSetState, sead::SafeString("SetState"), nullptr);
    holder->bindAnim(kInWait, sead::SafeString("InWait"), nullptr);
    holder->bindAnim(kWait, sead::SafeString("Wait"), nullptr);
    holder->bindAnim(kOutWait, sead::SafeString("OutWait"), nullptr);
    holder->bindAnim(kNumber, sead::SafeString("Number"), nullptr);
    for (int32_t i = 0; i < kHearts; ++i) {
        const sead::FormatFixedSafeString<32> group("G_Heart_%02d", int(i));   // 0x004994B0
        holder->bindAnim(kHeart + i, sead::SafeString("Heart"),
                         nw::lyt::findGroupByName(holder->layout->groups, group.cstr()));   // 0x003FDF90
        hearts[i] = playOf(holder, int16_t(kHeart + i), kHeld);
    }
    holder->bindAnim(kHardMode, sead::SafeString("HardMode"), nullptr);
    changeState = playOf(holder, kChangeState);
    setState = playOf(holder, kSetState);
    wait = playOf(holder, kWait);
    number = playOf(holder, kNumber, kHeld);
    hardMode = playOf(holder, kHardMode);
    hardMode.holdAtStart();   // 0x002313DC
}

void FileStateNode::startWaiting() {
    wait.play(1.0f);
    inOut.layout = m1C;
    inOut.index = kInWait;
    inOut.mode = LayoutPlay::Forward;
    inOut.play(1.0f);
}

void FileStateNode::leaveWaiting() {
    changeState.play(1.0f);
    wait.stop();   // 0x00231448
    inOut.layout = m1C;
    inOut.index = kOutWait;
    inOut.mode = LayoutPlay::Forward;
    inOut.play(1.0f);
}

// 0x00474FCC
FileButton::FileButton(uint8_t file_) : file(file_) {
    LayoutHolder* const holder = loadNodeLayout(*this, sead::SafeString("Mn_FileSelectBtn"), nullptr);   // slot +0x38; 0x00713970
    m18 &= ~2u;
    holder->allocAnims(kAnims);
    static const char* const kNames[kAnims] = {"Out",    "In",           "TouchOn",    "KeyOn",    "Decide",
                                               "CopyMaster", "CopyCancel", "Cancel",    "DeleteDecide", "TouchOn_01",
                                               "KeyOn_01",   "Decide_01",  "CopyFinish", "SetBtn"};
    for (int32_t i = 0; i < kAnims; ++i)
        holder->bindAnim(i, sead::SafeString(kNames[i]), nullptr);   // 0x00166C20
    UiNode1B6E04::in = playOf(holder, kIn);
    out = playOf(holder, kOut);
    UiNode1B6E04::in.holdAtStart();   // 0x002313DC
    contents = game_new<FileStateNode>(holder, sead::SafeString("L_FileStateOne_00"));
    addOther(contents);
    input = game_new<UiInput>();   // 0x002C0294
    if (!input)                    // FIX (A)
        originalFaults(0x002C00D8, "no room for a file button's input object: it is set up through null");
    input->setUp(this, holder);    // 0x002C00D4
    input->flags &= uint16_t(~UiInput::kHasPane);

    fileState.owner = this;
    fileState.allocTables(kStates, nullptr, nullptr, 0x00475308, 0x00475350);   // 0x0010BA78
    fileState.allocNames(kStates);                                              // 0x0010CEE0, 0x00100118
    for (int32_t i = 0; i < kStates; ++i) {
        fileState.setStateName(i, sead::SafeString(kRows[i].name), 0x0010BEE4);   // 0x0010BEC4
        fileState.enter[i] = kRows[i].enter;
        fileState.execute[i] = kRows[i].execute;
    }
    fileState.changeState(Wait);   // 0x0066E58C
}

// 0x0047F9B0, which runs on into 0x0047F9CC
void FileButton::startIn() {
    UiButtonNode::startIn();
    readContents();
}
void FileButton::startShown() { UiNode232540::startShown(); }
void FileButton::shown() { fileState.executeState(0x0047485C); }

void FileButton::set(int16_t index, LayoutPlay::Mode mode) {
    anim.layout = m1C;
    anim.index = index;
    anim.mode = mode;
}

void FileButton::play(int16_t index, LayoutPlay::Mode mode) {
    set(index, mode);
    anim.play(1.0f);   // 0x002317C0
}

void FileButton::readContents() { gFileButtonParts.readFile(contents, file); }

// On to `next` once the state's animation has ended.
void FileButton::whenEnded(FileState next) {
    if (!anim.playing())   // 0x00532C78
        fileState.changeState(next);
}

// Its input object. FIX (A): with none, the original reads it through null at `reader`.
UiInput& FileButton::inputAt(uint32_t reader) const {
    if (!input)
        originalFaults(reader, "a file's button with no input object");
    return *input;
}

// Lit up as a finger is on it, the frame put around it, and its file shown on the top screen while the button is waiting.
void FileButton::touched(int16_t index) {
    set(index);
    anim.holdAtEnd();   // 0x00231524
    const nw::lyt::Pane* const place = m1C->findPane(sead::SafeString("N_SelectFrame_00"));   // 0x005229AC; 0x00713A08
    SelectFrameNode::moveTo(FileSelectScreens::sInstance, place);
    if (fileState.current == Wait)
        FileSelectInfo::showFile(FileSelectScreens::sInstance, file);   // 0x0045E4AC
}

// 0x004748EC
void FileButton::enterWait() {
    set(kCancel);
    anim.holdAtEnd();
}
// 0x00474EB0
void FileButton::executeWait() {
    const uint16_t flags = inputAt(0x00474EC0).flags;
    if (flags & UiInput::kTouched) {
        touched(kTouchOn);
        if ((input->flags & UiInput::kTouched) && input->m08 == 0)
            sound::SoundSystem::startOn(sound::SoundSystem::sInstance, sead::SafeString("SE_S_SELECT"), m1C, nullptr);   // 0x00533078
    } else if (flags & UiInput::kLetGo) {
        fileState.changeState(Decide);
        return;
    }
    if (input->flags & UiInput::kSlidOff) {
        set(kTouchOn);
        anim.holdAtStart();   // 0x002313DC
    }
}
void FileButton::enterKeyOn() { play(kKeyOn); }        // 0x0047490C
void FileButton::executeKeyOn() {}                     // 0x00474818
void FileButton::enterDecide() { play(kDecide); }      // 0x00474AA0
void FileButton::executeDecide() { whenEnded(Selected); }   // 0x004748C0
void FileButton::enterSelected() {}                    // 0x00474B58
void FileButton::executeSelected() {}                  // 0x00474908
void FileButton::enterCancel() { play(kCancel); }      // 0x00474A7C
void FileButton::executeCancel() { whenEnded(Wait); }  // 0x00474898
// 0x00474D7C
void FileButton::enterDeleteDecide() {
    play(kDeleteDecide);
    contents->startWaiting();
}
void FileButton::executeDeleteDecide() {}              // 0x00474AEC
// 0x00474DF0
void FileButton::enterDeleteFinish() {
    FileSelectInfo::fileGone(FileSelectScreens::sInstance);   // 0x0045E5C4
    contents->leaveWaiting();
    if (contents->hardModeShown) {
        contents->hardModeShown = 0;
        contents->hardMode.mode = LayoutPlay::Backward;
        contents->hardMode.play(1.0f);
    }
}
// 0x00474AF0
void FileButton::executeDeleteFinish() {
    if (fileState.count == 8)
        readContents();
}
void FileButton::enterDeleteToWait() { play(kSetBtn); }     // 0x00474E8C
void FileButton::executeDeleteToWait() { whenEnded(Wait); }   // 0x00474B0C
void FileButton::enterCopyMaster() { play(kCopyMaster); }   // 0x00474CE0
void FileButton::executeCopyMaster() {}                     // 0x00474A50
void FileButton::enterCopyCancel() { play(kCopyCancel); }   // 0x00474B80
void FileButton::executeCopyCancel() { whenEnded(Selected); }   // 0x00474934
// 0x00474BA4
void FileButton::enterCopyChoice() {
    set(kTouchOn1);
    anim.holdAtStart();
}
// 0x0047495C
void FileButton::executeCopyChoice() {
    const uint16_t flags = inputAt(0x00474968).flags;
    if (flags & UiInput::kTouched) {
        touched(kTouchOn1);
    } else if (flags & UiInput::kLetGo) {
        fileState.changeState(CopyChoiced);
        return;
    }
    if (input->flags & UiInput::kSlidOff) {
        set(kTouchOn1);
        anim.holdAtStart();
    }
}
void FileButton::enterKeyOnCopy() { play(kKeyOn1); }        // 0x00474B5C
void FileButton::executeKeyOnCopy() {}                      // 0x00474930
void FileButton::enterCopyChoiced() { play(kDecide1); }     // 0x00474D58
void FileButton::executeCopyChoiced() { whenEnded(CopyDest); }   // 0x00474AC4
void FileButton::enterCopyDest() { play(kDecide1, LayoutPlay::AtEnd); }   // 0x00474B34
void FileButton::executeCopyDest() {}                       // 0x004748E8
void FileButton::enterCopyDecide() { contents->startWaiting(); }   // 0x00474BC0
void FileButton::executeCopyDecide() {}                     // 0x00474A20
// 0x00474C0C
void FileButton::enterCopyFinish() {
    play(kCopyFinish);
    contents->leaveWaiting();
    if (!SaveData::sInstance)   // FIX (A)
        originalFaults(0x00474CA4, "a file copied with no save data");
    if (SaveData::sInstance->files.slots[file].hardMode()) {
        contents->hardModeShown = 1;
        contents->hardMode.mode = LayoutPlay::Forward;
        contents->hardMode.play(1.0f);
    }
    copied = 1;
}
// 0x00474A24
void FileButton::executeCopyFinish() {
    if (fileState.count == 8) {
        readContents();
        copied = 0;
    }
}
// 0x00474D04
void FileButton::enterCopyToWait() {
    play(kSetBtn);
    if (copied) {
        readContents();
        copied = 0;
    }
}
void FileButton::executeCopyToWait() { whenEnded(Wait); }   // 0x00474A54

FileSelectButton::FileSelectButton(LayoutHolder* list, const sead::SafeString& part, const char* decideAnim) {
    LayoutHolder* const holder = game_new<LayoutHolder>();   // 0x00168434
    if (!holder)   // FIX (A)
        originalFaults(0x00168110, "a button of the file select given no layout holder");
    holder->attach(list, part);   // 0x00168100
    m1C = holder;
    m18 |= 0x10;
    holder->allocAnims(kAnims);
    const char* const names[kAnims] = {"In", "TouchOn", "KeyOn", decideAnim, "Out", "InWait", "Wait", "OutWait"};
    for (int32_t i = 0; i < kAnims; ++i)
        holder->bindAnim(i, sead::SafeString(names[i]), nullptr);   // 0x00166C20
    in = playOf(holder, kIn);
    out = playOf(holder, kOut);
    waiting = playOf(holder, kWait);
    touchOff = playOf(holder, kTouchOn, LayoutPlay::AtStart);
    touchOn = playOf(holder, kTouchOn, LayoutPlay::AtEnd);
    selecting = playOf(holder, kKeyOn);
    deciding = playOf(holder, kDecide);
    attachInput();
    input->flags &= uint16_t(~UiInput::kHasPane);
    in.holdAtStart();   // 0x002313DC
}

void FileSelectButton::startIn() {
    byKeys = 0;
    inputAt(0x004827B4).flags &= uint16_t(~UiInput::kSelected);
    touchOn.stop();   // 0x00231448
    selecting.stop();
    deciding.stop();
    buttonState.changeState(Stanby);
    input->flags |= UiInput::kHasPane;
    UiNode1B6E04::startIn();
}

void FileSelectButton::hide() {
    inputAt(0x002C00AC).reset();
    input->flags &= uint16_t(~UiInput::kHasPane);
    byKeys = 0;
    UiPushButton::hide();
}

void FileSelectButton::tick() {
    if ((input->flags & UiInput::kTouched) && input->m08 == 0 && buttonState.current == Stanby)
        sound::SoundSystem::startOn(sound::SoundSystem::sInstance, sead::SafeString("SE_S_SELECT"), m1C, nullptr);   // 0x00533078
}

bool FileSelectButton::pressedOut() { return buttonState.current == Decide && !deciding.playing(); }

bool FileSelectButton::frame() {
    UiPushButton::shown();
    const bool now = !decided && buttonState.current == Decide;
    if (now) {
        decided = 1;
        input->flags &= uint16_t(~UiInput::kHasPane);
    }
    if (byKeys && buttonState.current == Stanby && !selecting.playing())
        buttonState.changeState(Decide);
    return now;
}

void FileSelectButton::shown() {
    inputAt(0x004826B4);
    tick();
    if (pressedOut())
        next = kHidden;
    else
        frame();
}

// The original asks for DecideOut unless it is the name's button, which stays where it is.
FileSelectChoice::FileSelectChoice(LayoutHolder* list, const sead::SafeString& part)
    : FileSelectButton(list, part, part.isEqual(sead::SafeString("L_SetName_00")) ? "Decide" : "DecideOut") {}

void FileSelectChoice::shown() {
    pressed = 0;
    over = 0;
    inputAt(0x00482234);
    tick();
    if (!pressedOut()) {
        pressed = frame();
        return;
    }
    byKeys = 0;
    over = 1;
    input->flags &= uint16_t(~UiInput::kSelected);
    buttonState.changeState(Stanby);
    input->flags |= UiInput::kHasPane;
}

// 0x0045020C
SelectFrameNode::SelectFrameNode(uint32_t address3ds) : UiNode4B9A10(0, address3ds) {
    LayoutHolder* const holder = loadNodeLayout(*this, sead::SafeString("Cm_SelectFrame"), nullptr);   // slot +0x38; 0x00713FC8
    holder->allocAnims(3);
    holder->bindAnim(0, sead::SafeString("In"), nullptr);
    holder->bindAnim(1, sead::SafeString("Out"), nullptr);
    holder->bindAnim(2, sead::SafeString("Wait"), nullptr);
    in = playOf(holder, 0);
    out = playOf(holder, 1);
    waiting = playOf(holder, 2);
    m0F = 0x13;
    m18 |= 0x40;
}

// 0x00450158
void SelectFrameNode::startShown() {
    UiNode4B9A10::startShown();
    waiting.play(1.0f);
}

// FIX (A): with no screens, no frame, or either pane missing, the original goes through null.
void SelectFrameNode::moveTo(const FileSelectScreens* screens, const nw::lyt::Pane* pane) {
    if (!screens)
        originalFaults(0x00450178, "the file select's frame moved with no screens");
    if (!screens->frame)
        originalFaults(0x0045018C, "a file select with no frame");
    const LayoutHolder& holder = *screens->frame->m1C;
    nw::lyt::Pane* const cursor = holder.findPane(sead::SafeString("W_SelectCursor_00"));   // 0x005229AC; 0x00713FD0
    if (!pane)
        originalFaults(0x004501A4, "the file select's frame put around no pane");
    if (!cursor)
        originalFaults(0x004501A8, "the file select's frame has no cursor");
    std::memcpy(cursor->size, pane->size, sizeof cursor->size);
    cursor->flags |= 0x10;
    float place[12];
    mtx34_copy(place, pane->mtx);   // 0x001119F4
    nw::lyt::Pane& root = *holder.layout->rootPane;
    root.translate[0] = place[3];
    root.translate[1] = place[7];
    root.translate[2] = 0.0f;
    root.flags |= 0x10;
}

}  // namespace albw
