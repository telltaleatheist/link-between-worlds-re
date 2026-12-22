// The room behind the title and the file select (file_select.h), decompiled by hand.
#include "game/app/engine_singleton.h"
#include "game/common/fader_tasks.h"
#include "game/common/file_select.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b800.h"
#include "game/common/world_objects.h"
#include "game/sead/random.h"
#include "game/sead/safe_string.h"

namespace albw {

namespace {

// What is reached through a pointer. FIX (A): null where the original goes through null, `at`.
template <class T>
T& there(T* p, uint32_t at) {
    if (!p)
        originalFaults(at, "something the room behind needs is not made: it is reached through null");
    return *p;
}

struct Row {
    const char* name;
    StateMgr<FileSelectRoom>::Func enter, execute;
};
// The texts at 0x0029CB7C to 0x0029CBE4 and the table at 0x006A49D0.
const Row kRows[FileSelectRoom::kStates] = {
    {"cState_Sleep", nullptr, &FileSelectRoom::executeSleep},
    {"cState_Wait", &FileSelectRoom::enterWait, &FileSelectRoom::executeWait},
    {"cState_FadeOut", &FileSelectRoom::enterFadeOut, &FileSelectRoom::executeFadeOut},
    {"cState_FadeOut2", &FileSelectRoom::enterFadeOut2, &FileSelectRoom::executeFadeOut2},
    {"cState_Change", &FileSelectRoom::enterChange, &FileSelectRoom::executeChange},
    {"cState_PreFileChange", &FileSelectRoom::enterPreFileChange, &FileSelectRoom::executePreFileChange},
    {"cState_FileChange", &FileSelectRoom::enterFileChange, &FileSelectRoom::executeFileChange},
};

constexpr uint32_t kFramesToHold = 3;   // a state's frames before it goes on: the held picture is taken by then

// Whether the world is still on its way to the room asked for.
bool worldBusy(uint32_t at) { return there(Object00709DF8::sInstance, at).m60 != 0; }

// A place of `count`, drawn.
int32_t draw(int32_t count) {
    sead::Random& random = there(sead::GlobalRandom::sInstance, 0x00111A68);
    return int32_t((uint64_t(random.getU32()) * uint32_t(count)) >> 32);
}

}  // namespace

// 0x0051D5CC. FIX (A): with no camera the original reads its path through null.
bool FileSelectCamera::ended() const { return path && path->frames <= m8C; }

// 0x00122670
void FileSelectCamera::restart() {
    if (path)
        m8C = 0.0f;
}

void FileSelectRoom::Shown::add(const Room& room) {
    if (count < size)
        at(count++) = room;
}

bool FileSelectRoom::Shown::has(int8_t kind, int32_t number) const {
    for (int32_t i = 0; i < count; ++i)
        if (at(i).kind == kind && at(i).number == number)
            return true;
    return false;
}

TaskFileSelect* FileSelectRoom::owner() const { return static_cast<TaskFileSelect*>(m00); }

// 0x0029C760
FileSelectRoom::FileSelectRoom(TaskFileSelect* owner_, uint32_t address3ds)
    : cover(sead::IDisposer::HeapNullOption::CurrentHeap, address3ds + 0xB0) {
    m00 = owner_;
    shown.add(owner_->roomE0);
    state.owner = this;
    state.allocTables(kStates, nullptr, nullptr, 0x0029C86C, 0x0029C8A8);   // 0x0010BA78
    state.allocNames(kStates);   // 0x0010CEE0 with the array's cookie, 0x0010BDF0 for each
    for (int32_t i = 0; i < kStates; ++i) {
        state.setStateName(i, sead::SafeString(kRows[i].name), 0x0010BEE4);   // 0x0010BEC4
        state.enter[i] = kRows[i].enter;
        state.execute[i] = kRows[i].execute;
        state.exit[i] = nullptr;
    }
    state.changeState(Sleep);   // 0x0066BD18
}

// 0x0029BCE4
void FileSelectRoom::executeSleep() {
    if (owner()->state.current >= TaskFileSelect::TriForce)
        state.changeState(Wait);
}

// 0x0029BFC8
void FileSelectRoom::enterWait() {
    mE9 = 0;
    Object0070FB60::putAt(kLinkAway, 0);
}

// 0x0029C5C8
void FileSelectRoom::executeWait() {
    TaskFileSelect& scene = *owner();
    FileSelectCamera& camera = there(scene.camera, 0x0051D5CC);
    if (!camera.ended())
        return;
    if (scene.step >= 4) {
        camera.restart();
        return;
    }
    if (scene.state.current > TaskFileSelect::Wait) {
        state.changeState(FadeOut);
        return;
    }
    constexpr int32_t kBlackFader = 5;
    FaderSet& faders = there(FaderSet::sInstance, 0x0014A368);
    // The original's cast asks for the type 0x007263D0, which this fader's slot +0x08 answers yes to: only null is
    // turned down.
    auto* const black = static_cast<SimpleFader*>(faders.start(kBlackFader));
    if (black)
        black->setTimes(0x78, 2, 0x1E);   // 0x003C2154
    EngineSingleton& engine = *EngineSingleton::sInstance;   // the fader's start went through it
    engine.m1138 = 8;
    engine.m113C = 9;
    engine.m1140 = 0;
    engine.m1142 = 1;
    sead::TaskClassId mainGame;
    mainGame.kind = 2;
    mainGame.factory = createTask00688254;
    if (engine.requestScene(mainGame, kBlackFader))
        camera.restart();
    if (black)
        black->setTimes(0x1E, 2, 0x1E);   // 0x003C2160
}

// 0x0029C0B8
void FileSelectRoom::enterFadeOut() {
    const FileRoomPicks* const picks = gameTables().fileRoomPicks;
    int32_t part = 0;
    for (int32_t i = kFileRoomPicks - 1; i > 0; --i)
        if (slotHas(flagBit(picks[i].flag), 0x0029C114)) {
            part = i;
            break;
        }
    const FileRoomPicks& pick = picks[part];
    const FileRoomPicks::Place* to = nullptr;
    // The original numbers the rooms in a ring and takes the drawn one out, but never reads the ring: it takes the room by
    // the drawn place itself. Each room turned down so leaves one room fewer at the list's end to draw from.
    for (int32_t left = pick.count; left > 0 && !to; --left) {
        const FileRoomPicks::Place& drawn = pick.rooms[draw(left)];
        if (!shown.has(drawn.kind, drawn.number))
            to = &drawn;
    }
    Room& now = owner()->roomE0;
    if (!to) {
        shown.clear();
        do
            to = &pick.rooms[draw(pick.count)];
        while (to->kind == now.kind && to->number == now.number);
    }
    now.kind = to->kind;
    now.number = to->number;
    now.m08 = 0;
    now.m0A = 1;
    shown.add(now);
    there(Object70B800::sInstance, 0x0012E710).takeCapture(true);
}

// 0x0029BF74
void FileSelectRoom::executeFadeOut() {
    if (state.count != kFramesToHold)
        return;
    giveFlags(owner()->roomE0);
    state.changeState(Change);
}

// 0x0029C3C4
void FileSelectRoom::enterFadeOut2() { there(Object70B800::sInstance, 0x0012E710).takeCapture(true); }

// 0x0029BFA8
void FileSelectRoom::executeFadeOut2() {
    if (state.count == kFramesToHold)
        state.changeState(Change);
}

// 0x0029C0A8
void FileSelectRoom::enterChange() { owner()->m144 = 1; }

void FileSelectRoom::showCamera() {
    TaskFileSelect* const scene = owner();
    gFileSelectParts.leaveCamera(scene->camera);
    gFileSelectParts.startTour(scene);
}

// 0x0029BD08
void FileSelectRoom::executeChange() {
    if (int32_t(state.count) < int32_t(kFramesToHold) || worldBusy(0x0029BD24))
        return;
    showCamera();
    there(owner()->camera, 0x0029BD50).m94 = 0;
    if (owner()->step < 4)
        there(Object70B800::sInstance, 0x0012E79C).leaveCapture();
    state.changeState(Wait);
}

// 0x0029C594
void FileSelectRoom::enterPreFileChange() {
    constexpr uint32_t kFrames = 20, kHold = 2;
    constexpr uint8_t kTopScreen = 1;
    cover.start(kFrames, kHold, kFrames, ScreenCover::kGray, kTopScreen, true);
}

// 0x0029C3D8
void FileSelectRoom::executePreFileChange() {
    if (cover.m10 != 0 || cover.m12 == 0)
        return;
    cover.paused = 1;
    giveFlags(owner()->roomE0);
    state.changeState(FileChange);
}

// 0x0029C420
void FileSelectRoom::enterFileChange() { owner()->m144 = 1; }

// 0x0029C008
void FileSelectRoom::executeFileChange() {
    if (int32_t(state.count) < int32_t(kFramesToHold) || worldBusy(0x0029C024))
        return;
    cover.paused = 0;
    shown.clear();
    shown.add(owner()->roomE0);
    showCamera();
    there(owner()->camera, 0x0029C094).m94 = 0;
    state.changeState(Wait);
}

}  // namespace albw
