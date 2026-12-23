// The title screen and the file select's own scene (file_select.h), decompiled by hand.
#include "game/common/file_select.h"

#include <new>

#include "game/app/engine_singleton.h"
#include "game/app/game_input.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/app/streetpass.h"
#include "game/common/fader_set.h"
#include "game/common/fader_tasks.h"
#include "game/common/file_select_info.h"
#include "game/common/file_select_list.h"
#include "game/common/layout_holder.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070b898.h"
#include "game/common/scene_tasks.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_holder.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/heap.h"
#include "game/sead/safe_string.h"
#include "game/sound/sound_system.h"
#include "platform/ctr/le_bytes.h"

namespace albw {

using display::RenderMgr;
using display::RenderSingleton;
using sound::SoundSystem;

namespace {

// What a function reads or writes through a pointer, which the start or the scene's prepare has set by then. FIX (A): null
// where the original goes through null, `at`.
template <class T>
T& there(T* p, uint32_t at) {
    if (!p)
        originalFaults(at, "something the scene needs is not made: it is reached through null");
    return *p;
}

FileSelectScreens& screens(uint32_t at) { return there(FileSelectScreens::sInstance, at); }

// The render singleton's +0x2C18 to +0x2C1F.
uint8_t& renderByte(uint32_t i, uint32_t at) { return there(RenderSingleton::sInstance, at).m2C18[i]; }

}  // namespace

FileSelectParts gFileSelectParts = {
    Object70A500::readLinks,
    [](Object00709DF8* world) { Object00709DF8::step(world); },
    [](Object00709DF8* world, const Room& room, int32_t fade, int32_t whole) -> bool {
        return there(world, 0x004EF440).ask(room, fade, whole != 0);
    },
    [](void*) -> TitleLogo* { notPorted(0x0025FCB4); },
    [](TitleLogo*, bool) { notPorted(0x0025F9FC); },
    [](TitleLogo*, int8_t) { notPorted(0x006600C4); },
    [](TaskFileSelect* task) { task->startTour(); },
    [](FileSelectCamera* camera) { camera->step(); },
    [](FileSelectCamera* camera) { there(camera, 0x002E1B70).leave(); },
    [](TaskFileSelect* task) { task->fileSelect(); },
    [](void*) -> UiNode4B9A10* { notPorted(0x00475CC4); },
};

// 0x001E3228
SceneTask1E3228::SceneTask1E3228(const sead::TaskFactoryArg& arg, const char* name_, uint32_t address3ds)
    : SceneTask25D9E8(arg, name_, address3ds) {
    there(EngineSingleton::sInstance, 0x001E3248).m25 = 0;
    there(Singleton00712588::sInstance, 0x002DF3E8).setM16();
}

// 0x001E316C
void SceneTask1E3228::prepare() {
    there(Singleton00712588::sInstance, 0x002DF3E8).setM16();
    there(ResourceRoot::sInstance, 0x001E0F10).openScene();
    sead::TaskRender::startScene();                         // 0x0014B188 reads nothing of the task it is given
    effect::EffectHolder::start(effect::EffectHolder::sInstance);   // 0x002E32DC
    gFileSelectParts.readLinks(Object70A500::sInstance);
    Object00709DF8::createInstance(nullptr);
    there(Object00709DF8::sInstance, 0x004EE6EC).make(*taskMgr, *this, *this);
}

// 0x001E3134
void SceneTask1E3228::enterScene() {
    EngineSingleton& engine = there(EngineSingleton::sInstance, 0x0014A70C);
    engine.setM20(1);
    engine.setM18B(1);
    engine.setSecondDisplayMode(1);
}

// 0x001E30D0
void SceneTask1E3228::calcScene() { gFileSelectParts.stepWorld(Object00709DF8::sInstance); }

// 0x001E30E0
void SceneTask1E3228::exitScene() {
    Object00709DF8::leave();
    there(RenderSingleton::sInstance, 0x001E3104).poolB.array.ptrNum = 0;
    effect::EffectHolder::leave(effect::EffectHolder::sInstance);
    Object70A500::leave(Object70A500::sInstance);
}

FileSelectScreens* FileSelectScreens::sInstance = nullptr;
sead::SingletonDisposer<FileSelectScreens>* FileSelectScreens::sSingletonDisposer_ = nullptr;

// 0x002DFB9C
FileSelectScreens* FileSelectScreens::createInstance(sead::Heap* heap) {
    if (sInstance)
        return sInstance;
    void* const block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(FileSelectScreens));   // 0x0010CEE0
    if (!block)   // FIX (A)
        originalFaults(0x0010DA88, "no room for the holder of the seven screens: its disposer made through null");
    auto* const made = new (block) FileSelectScreens(heap, sead::Heap::address3ds(block));
    sSingletonDisposer_ = &made->singletonDisposer;
    sInstance = made;
    return made;
}

// 0x002DFC88, the disposer's destructor past its check: the holder's own destructor, then the instance let go. That
// destructor (0x002DFF3C) lets Lyt_Menu's archive go; the screens themselves are left to the heap they are in.
void FileSelectScreens::deleteSingleton_() {
    constexpr uint32_t kMenuArchive = 0xA;
    Object70B898::dropArchive(Object70B898::sInstance, kMenuArchive);   // 0x00503970
    sInstance = nullptr;
}

namespace {
// A screen made in its block of the current heap (none when there is no room), kept, and put in the interface's list.
template <class Node>
void makeScreen(Node*& screen, uint32_t size, Node* (*make)(void* block), uint32_t order) {
    void* const block = sead::allocFromCurrentHeap(size, sizeof(Node));   // 0x0010BAB4
    screen = block ? make(block) : nullptr;
    registerNode(screen, order);   // 0x004B9958
}

template <class Node>
Node* construct(void* block) {
    return new (block) Node(sead::Heap::address3ds(block));
}
}  // namespace

// 0x002DFDA8
void FileSelectScreens::makeScreens() {
    constexpr int32_t kMenuArchive = 0xA;   // Lyt_Menu
    there(Object70B898::sInstance, 0x00503CC4).loadArchive(kMenuArchive, nullptr);
    const FileSelectParts& p = gFileSelectParts;
    makeScreen(files, FileSelectList::k3dsSize, construct<FileSelectList>, 4);   // 0x0045BB5C
    makeScreen(frame, SelectFrameNode::k3dsSize, construct<SelectFrameNode>, 4);   // 0x0045020C
    makeScreen(backdrop, UiNode6F400C::k3dsSize, construct<UiNode6F400C>, 4);   // 0x00486EE8
    makeScreen(file, FileSelectInfo::k3dsSize, construct<FileSelectInfo>, 2);   // 0x0045E644
    makeScreen(title, UiNode6F4070::k3dsSize, construct<UiNode6F4070>, 2);   // 0x00487038
    makeScreen(logo, TitleLogoNode::k3dsSize, construct<TitleLogoNode>, 2);   // 0x00489264
    makeScreen(guide, 0x7C, p.makeGuide, 2);
    backdrop->next = UiNode::kIn;
    title->next = UiNode::kIn;
}

// 0x002DFB68
void FileSelectScreens::showLogo() { logo->next = UiNode::kIn; }

// 0x0054743C
bool FileSelectScreens::logoShown() const { return logo->stage == 2; }

// 0x002DFEC0
void FileSelectScreens::showTitle() {
    title->m80.play(1.0f);
    backdrop->m74.play(1.0f);
    backdrop->m80.play(1.0f);
    logo->next = UiNode::kShown;
    if (logo->stage == 0) {
        logo->stage = 1;
        logo->shown();   // slot +0x28
    }
}

// 0x002DFC2C
void FileSelectScreens::leaveTitle() {
    if (title->state == UiNode::kIn || (title->state == UiNode::kShown && title->next == UiNode::kShown))
        title->leave();   // 0x0012C718
    backdrop->m74.mode = LayoutPlay::Backward;
    backdrop->m74.play(1.0f);
    backdrop->m80.stop();
}

// 0x002DFD00
void FileSelectScreens::dropFileSelect() {
    for (UiNode4B9A10* const n : {static_cast<UiNode4B9A10*>(file), static_cast<UiNode4B9A10*>(files), static_cast<UiNode4B9A10*>(frame), guide})
        if (n->state != UiNode::kHidden || n->next != UiNode::kHidden) {
            n->dismiss();   // 0x0012C790
            n->finish();    // 0x001B6B38
        }
}

namespace {
void comeIn(UiNode& n) {
    if (n.state == UiNode::kHidden && n.next == UiNode::kHidden)
        n.next = UiNode::kIn;
}
}  // namespace

// 0x0012C738
void FileSelectScreens::showFileSelect() {
    comeIn(*files);
    comeIn(*file);
    title->dismiss();   // 0x0012C790
    backdrop->dismiss();
    logo->dismiss();
}

void FileSelectScreens::showFrame() { comeIn(*frame); }

// 0x002DFB38
void FileSelectScreens::leaveFrame() {
    if (frame->state == UiNode::kIn || (frame->state == UiNode::kShown && frame->next == UiNode::kShown))
        frame->leave();   // 0x0012C718
}

// 0x002DFCD8
void FileSelectScreens::showGuide() {
    if (guide)
        guide->bringBack();   // 0x001B6C2C
}

// 0x002DFCEC
void FileSelectScreens::dismissGuide() {
    if (guide)
        guide->dismiss();   // 0x0012C790
}

bool FileSelectScreens::guideGone() const { return !guide || (guide->state == UiNode::kHidden && guide->next == UiNode::kHidden); }
bool FileSelectScreens::frameGone() const { return !frame || (frame->state == UiNode::kHidden && frame->next == UiNode::kHidden); }
bool FileSelectScreens::guideShown() const { return guide && guide->state == UiNode::kShown && guide->next == UiNode::kShown; }
int32_t FileSelectScreens::takenFile() const { return files->taken(); }
int32_t FileSelectScreens::chosenFile() const { return files->m214; }

namespace {

struct Row {
    const char* name;
    StateMgr<TaskFileSelect>::Func enter, execute;
};
// The texts at 0x0029D820 to 0x0029D978, as they are spelled there, and the table at 0x006A4978.
const Row kRows[TaskFileSelect::kStates] = {
    {"cState_Stanby", &TaskFileSelect::enterStandby, &TaskFileSelect::executeStandby},
    {"cState_TriForce", &TaskFileSelect::enterTriForce, &TaskFileSelect::executeTriForce},
    {"cState_Wait", &TaskFileSelect::enterWait, &TaskFileSelect::executeWait},
    {"cState_LogoFadeOut", &TaskFileSelect::enterLogoFadeOut, &TaskFileSelect::executeLogoFadeOut},
    {"cState_FileSelect", &TaskFileSelect::enterFileSelect, &TaskFileSelect::executeFileSelect},
};

// The place shown behind the title for a file never played, and until the saves are read.
Room newFileRoom() {
    Room r;
    r.kind = 0;
    r.number = 0x11;
    r.m08 = 0;
    r.m0A = 1;
    return r;
}

// The place `file` was saved in, or a new file's.
Room roomOf(const SaveSlot& file) {
    if (file.isNew())   // 0x0054D224
        return newFileRoom();
    Room r;
    r.kind = int8_t(file.head[0]);
    r.number = int32_t(albw_ctr::le32(file.head + 4));
    r.m08 = int16_t(albw_ctr::le16(file.head + 8));
    r.m0A = int32_t(albw_ctr::le32(file.head + 8)) < 0 ? 0 : 1;
    return r;
}

// "Environment/<name>.bch" from the "World" archive, from whichever boot record has it.
sead::LoadedResource* loadModel(const char* path) {
    RenderMgr::LoadArg arg = RenderMgr::loadArg(sead::SafeString(path));   // inlined
    arg.arg.b35 = 0xFF;
    arg.arg.b37 = 1;
    arg.arg.b38 = 1;
    arg.m4C = 0;
    return RenderMgr::load(RenderMgr::sInstance, arg);   // 0x00504D48
}

}  // namespace

// 0x0029D43C; the name's text is at 0x0029D7E4.
TaskFileSelect::TaskFileSelect(const sead::TaskFactoryArg& arg, uint32_t address3ds)
    : SceneTask1E3228(arg, "TaskFileSelect", address3ds), listener(address3ds + 0xFC, this) {
    roomE0 = newFileRoom();
    void* const cameraBlock = sead::allocFromCurrentHeap(FileSelectCamera::k3dsSize, sizeof(FileSelectCamera));
    camera = cameraBlock ? new (cameraBlock) FileSelectCamera() : nullptr;
    void* const roomBlock = sead::allocFromCurrentHeap(FileSelectRoom::k3dsSize, sizeof(FileSelectRoom));
    m138 = roomBlock ? new (roomBlock) FileSelectRoom(this, sead::Heap::address3ds(roomBlock)) : nullptr;
    EngineSingleton& engine = *EngineSingleton::sInstance;
    engine.m25 = 2;
    Singleton00712588::sInstance->setM16();
    state.owner = this;
    state.allocTables(kStates, nullptr, nullptr, 0x0029D660, 0x0029D69C);   // 0x0010BA78
    state.allocNames(kStates);   // 0x0010CEE0 with the array's cookie, 0x0010BDF0 for each
    for (int32_t i = 0; i < kStates; ++i) {
        state.setStateName(i, sead::SafeString(kRows[i].name), 0x0010BEE4);   // 0x0010BEC4
        state.enter[i] = kRows[i].enter;
        state.execute[i] = kRows[i].execute;
        state.exit[i] = nullptr;
    }
    state.changeState(Standby);   // 0x00661C18
    there(SaveData::sInstance, 0x004C36E0).open(engine.save);
}

// 0x0029D1F4
void TaskFileSelect::makeScene() {
    if (!StreetPass::sInstance)
        StreetPass::createInstance(nullptr);
    FileSelectScreens::createInstance(nullptr);
    FileSelectScreens::sInstance->makeScreens();

    SaveData& save = there(SaveData::sInstance, 0x0029D234);
    const uint32_t lastFile = albw_ctr::le32(save.files.common + 4);
    save.setCurrent(lastFile);
    save.giveCurrent();
    slot13C = lastFile;
    roomE0 = roomOf(*save.current);
    there(room(), 0x0029C43C).giveEventFlags(roomE0);

    sead::LoadedResource* const model = loadModel("Environment/TitleLogo.bch");
    void* const block = sead::allocFromCurrentHeap(TitleLogo::k3dsSize, sizeof(TitleLogo));   // 0x0010BAB4
    logo = block ? gFileSelectParts.makeLogo(block) : nullptr;
    there(logo, 0x0029D350).setUp(model);
    cameraFile = loadModel("Environment/TitleCamera.bch");
}

// 0x0029B930
void TaskFileSelect::enterScene() {
    SceneTask1E3228::enterScene();
    Object0070FB60::putAt(kLinkAway, 0);
    there(room(), 0x0029BD94).giveFlags(roomE0);
    Object0070B728::connect(Object0070B728::sInstance, listener);
    gFileSelectParts.startTour(this);
}

// 0x0029B698
void TaskFileSelect::calcScene() {
    if (!FaderSet::busy(FaderSet::sInstance)) {
        const sead::ControllerBase& pad = there(GameInput::sInstance, 0x0029B6C8).wrapper(3)->base;
        constexpr uint32_t kTouched = 2;
        if ((pad.padTrig & kButtons) != 0 || (pad.pointerFlag & kTouched) != 0) {
            if (state.current < Wait) {
                gFileSelectParts.finishLogo(logo, true);
                state.changeState(Wait);
            } else if (state.current == Wait) {
                SoundSystem::startChecked(SoundSystem::sInstance, sead::SafeString("SE_S_START_FILE_SELECT"), nullptr);
                state.changeState(LogoFadeOut);
            }
        }
    }
    there(logo, 0x0029B74C).step();
    state.executeState(0x0029B790);
    if (state.current >= TriForce) {
        FileSelectRoom& behind = there(room(), 0x0029B7D4);
        there(camera, 0x0029B7E4).m90 = behind.mE8 != 0 ? 15.0f : 1.0f;
        gFileSelectParts.stepCamera(camera);
        behind.state.executeState(0x0029B82C);
    }
    if (logo->m194 != 0) {
        there(camera, 0x0029B870).m94 = 0;
        renderByte(3, 0x0029B884) = 0;
    }
    SceneTask1E3228::calcScene();
}

// 0x0029B8D0
void TaskFileSelect::exitScene() {
    gFileSelectParts.leaveCamera(camera);
    renderByte(7, 0x0029B8F0) &= uint8_t(~1u);
    there(Object70B800::sInstance, 0x0012E61C).dropCapture(true);
    screens(0x002DFD08).dropFileSelect();
    SceneTask1E3228::exitScene();
}

// 0x0029B99C
void TaskFileSelect::executeStandby() {
    if (!FaderSet::covered(FaderSet::sInstance))
        state.changeState(TriForce);
}

// 0x0029D104. FIX (A): with no sound system the original plays the music on null.
void TaskFileSelect::enterTriForce() {
    if (logo->state == TitleLogo::Sleep)
        gFileSelectParts.changeLogo(logo, TitleLogo::Playing);
    constexpr int32_t kFrames = 60;
    there(SoundSystem::sInstance, 0x00259364).playMusicFor(sead::SafeString("BGM_TITLE"), kFrames);   // the name at 0x00712944
}

// 0x0029CC38
void TaskFileSelect::executeTriForce() {
    if (logo->m195 != 0)
        screens(0x002DFB68).showLogo();
    if (!screens(0x0054743C).logoShown())
        return;
    gFileSelectParts.finishLogo(logo, false);
    state.changeState(Wait);
}

// 0x0029CBF8
void TaskFileSelect::enterWait() {
    screens(0x002DFED0).showTitle();
    there(camera, 0x0029CC14).m94 = 0;
    renderByte(3, 0x0029CC28) = 0;
}

// 0x0029D1C0
void TaskFileSelect::enterLogoFadeOut() {
    constexpr int8_t kLeaving = 3;
    if (logo->state == TitleLogo::Wait)
        gFileSelectParts.changeLogo(logo, kLeaving);
    screens(0x002DFC34).leaveTitle();
}

// 0x0029D0E0
void TaskFileSelect::executeLogoFadeOut() {
    if (logo->state == TitleLogo::Sleep)
        state.changeState(FileSelect);
}

void TaskFileSelect::enterFileSelect() { step = 0; }   // 0x0029D1B4
void TaskFileSelect::executeFileSelect() { gFileSelectParts.fileSelect(this); }

namespace {
enum Step : uint8_t { kShow, kChoose, kSave, kSaving, kLeave, kLeft };
constexpr int32_t kPlayedFader = 0, kBlackFader = 5;
}  // namespace

// 0x0029CD88. A new file is written before the game is asked for, with the black fader; one played goes there with the
// loading fader, which shows the picture of its place.
void TaskFileSelect::enterGame(int32_t file) {
    SaveData& save = there(SaveData::sInstance, 0x004C38B8);
    save.setCurrent(uint32_t(file));
    save.current->bytes()[0x1600] = 0;
    // The place the file was saved in, left for the main game with the engine.
    const uint8_t* const at = save.current->head;
    const uint32_t kind = albw_ctr::le32(at), number = albw_ctr::le32(at + 4), word8 = albw_ctr::le32(at + 8);
    EngineSingleton& engine = there(EngineSingleton::sInstance, 0x0029CDE8);
    engine.m1138 = uint8_t(kind);
    engine.m113C = number;
    engine.m1140 = uint16_t(word8);
    engine.m1142 = int32_t(word8) < 0 ? 0 : 1;
    if (save.files.slots[file].isNew()) {   // 0x0054D224
        m150 = kBlackFader;
        sead::Task* const black = there(FaderSet::sInstance, 0x0014A368).start(kBlackFader);
        if (black) {
            // The original's cast asks for the type 0x007263D0, which this fader's slot +0x08 (0x005394DC) answers yes to.
            m154 = static_cast<SimpleFader*>(black);
            m154->setTimes(0x28, 2, 0x5A);   // 0x003C2154
        }
        step = kSave;
    } else {
        m150 = kPlayedFader;
        if (sead::Task* const loading = there(FaderSet::sInstance, 0x0014A368).start(kPlayedFader))
            static_cast<LoadingFaderSteps*>(loading)->showPlace(int8_t(save.current->head[0]),
                                                                int32_t(albw_ctr::le32(save.current->head + 4)));
        step = kLeave;
    }
}

// 0x0029CC88. FIX (A): with no sound system or no save data the original goes through null.
void TaskFileSelect::fileSelect() {
    if (step != kLeave && step != kLeft) {
        // The title's music gives way after a while: once it is so many of its samples in.
        constexpr int32_t kLongEnough = 600000, kFrames = 120;
        SoundSystem& sound = there(SoundSystem::sInstance, 0x00540A70);
        const sead::SafeString title("BGM_TITLE");   // at 0x00712944
        if (sound.musicPlays(title) && sound.musicPosition(title) >= kLongEnough) {
            sound.stopMusic(kFrames);
            sound.playMusicFor(sead::SafeString("BGM_SELECT"), kFrames);   // 0x00259354; at 0x00712948
        }
    }
    switch (step) {
    case kShow:
        screens(0x0012C740).showFileSelect();
        step = kChoose;
        return;
    case kChoose:
        break;
    case kSave:   // 0x0029D004: a new file, written
        if (there(SaveData::sInstance, 0x004C3F90).saveCurrent())
            step = kSaving;
        return;
    case kSaving:   // 0x0029D020
        if (there(SaveData::sInstance, 0x0029D024).m9C0 <= 1)
            step = kLeave;
        return;
    case kLeave: {   // 0x0029D038: the main game asked for, once the room behind is at rest
        if (there(room(), 0x0029D03C).state.current != FileSelectRoom::Wait)
            return;
        sead::TaskClassId mainGame;
        mainGame.kind = 2;
        mainGame.factory = createTask00688254;
        if (!there(EngineSingleton::sInstance, 0x0014AA54).requestScene(mainGame, m150))
            return;
        if (m150 == kBlackFader && m154) {
            m154->setTimes(0x1E, 2, 0x1E);   // 0x003C2160
            m154 = nullptr;
        }
        step = kLeft;
        return;
    }
    default:
        return;
    }

    const int32_t taken = screens(0x00576158).takenFile();
    if (taken > -1)
        return enterGame(taken);
    if (there(Object00709DF8::sInstance, 0x0029CF3C).m60 != 0)
        return;
    const int32_t chosen = screens(0x00547430).chosenFile();
    if (chosen >= 0 && uint32_t(chosen) != slot13C) {
        slot13C = uint32_t(chosen);
        m145 = 1;
    }
    if (!m145)
        return;
    FileSelectRoom& behind = there(room(), 0x0029CF78);
    if (behind.state.current != FileSelectRoom::Wait)
        return;
    behind.state.changeState(FileSelectRoom::PreFileChange);   // 0x0066BD18
    if (slot13C >= 3)   // FIX (A): what lies past the slots read as one
        originalFaults(0x0054D224, "the place of a file past the third");
    roomE0 = roomOf(there(SaveData::sInstance, 0x0054D224).files.slots[slot13C]);
    m145 = 0;
}

// 0x0029D164
void TaskFileSelect::eventChanged(Object0070B728Part44*) {
    if (step < 4) {
        if (m144 == 0)
            return;
        if (!gFileSelectParts.roomReached(Object00709DF8::sInstance, roomE0, 0xC, 0))
            return;
    }
    m144 = 0;
}

// 0x00688340
void* createTask00688340(void* arg) {
    const auto* a = static_cast<const sead::TaskFactoryArg*>(arg);
    void* block = sead::allocFromHeap(TaskFileSelect::k3dsSize, a->make->heapForIndex(), 4,
                                      sizeof(TaskFileSelect));   // 0x0010CF28
    return block ? new (block) TaskFileSelect(*a, sead::Heap::address3ds(block)) : nullptr;
}

}  // namespace albw
