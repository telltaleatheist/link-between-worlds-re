// The scene tasks (scene_tasks.h), decompiled by hand.
#include "game/common/scene_tasks.h"

#include <new>

#include "game/app/engine_singleton.h"
#include "game/app/game_input.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/app/streetpass.h"
#include "game/common/message_window.h"
#include "game/common/not_ported.h"
#include "game/sead/heap.h"
#include "game/sead/safe_string.h"

namespace albw {

// 0x0025D9E8
SceneTask25D9E8::SceneTask25D9E8(const sead::TaskFactoryArg& arg, const char* name_, uint32_t address3ds)
    : Task48D088(arg, name_, address3ds) {}

namespace {
// A singleton the scene reads, which the start has made by then.
template <class T>
T& there(T* instance, uint32_t at) {
    if (!instance)
        originalFaults(at, "a singleton of the start is not made: read through null");
    return *instance;
}
}  // namespace

// 0x0025D9A0
void SceneTask25D9E8::prepare() {
    there(ResourceRoot::sInstance, 0x001E0F10).openScene();
    sead::TaskRender::startScene();   // 0x0014B188 reads nothing of the task it is given
    prepareScene();                   // slot +0x5C
    adjustOwnHeap();                  // 0x0049F734
}

// 0x0025D994
void SceneTask25D9E8::enter() { enterScene(); }

// 0x0025D92C
void SceneTask25D9E8::exit() {
    sead::TaskRender::endScene();
    exitScene();   // slot +0x68
    there(ResourceRoot::sInstance, 0x001E0F10).closeScene();
    EngineSingleton& engine = there(EngineSingleton::sInstance, 0x0014A814);
    engine.setSecondDisplayMode(0);
    engine.setM20(1);
    engine.setM18B(0);
}

// 0x0025D920
void SceneTask25D9E8::slot58() { calcScene(); }

namespace {

struct Row {
    const char* name;
    StateMgr<TaskFileFormatCheck>::Func enter, execute;
};
// The texts at 0x0037B6DC to 0x0037B80C and the table at 0x006A48D0.
const Row kRows[TaskFileFormatCheck::kStates] = {
    {"cState_Wait", &TaskFileFormatCheck::enterWait, &TaskFileFormatCheck::executeWait},
    {"cState_Preparing", &TaskFileFormatCheck::enterPreparing, &TaskFileFormatCheck::executePreparing},
    {"cState_Prepared", &TaskFileFormatCheck::enterPrepared, &TaskFileFormatCheck::executePrepared},
    {"cState_Ask", &TaskFileFormatCheck::enterAsk, &TaskFileFormatCheck::executeAsk},
    {"cState_Confirm", &TaskFileFormatCheck::enterConfirm, &TaskFileFormatCheck::executeConfirm},
    {"cState_DeleteStart", &TaskFileFormatCheck::enterDeleteStart, &TaskFileFormatCheck::executeDeleteStart},
    {"cState_Deleting", &TaskFileFormatCheck::enterDeleting, &TaskFileFormatCheck::executeDeleting},
    {"cState_Deleted", &TaskFileFormatCheck::enterDeleted, &TaskFileFormatCheck::executeDeleted},
    {"cState_DeleteEnd", &TaskFileFormatCheck::enterDeleteEnd, &TaskFileFormatCheck::executeDeleteEnd},
};

}  // namespace

// 0x0037B310; the name's text is at 0x0037B6B8.
TaskFileFormatCheck::TaskFileFormatCheck(const sead::TaskFactoryArg& arg, uint32_t address3ds)
    : SceneTask25D9E8(arg, "TaskFileFormatCheck", address3ds) {
    if (!EngineSingleton::sInstance)
        originalFaults(0x0037B36C, "no engine singleton: its +0x25 is written through null");
    EngineSingleton::sInstance->m25 = 1;
    state.owner = this;
    state.allocTables(kStates, nullptr, nullptr, 0x0037B3B4, 0x0037B3F0);   // 0x0010BA78
    state.allocNames(kStates);   // 0x0010CEE0 with the array's cookie, 0x0010BDF0 for each
    for (int32_t i = 0; i < kStates; ++i) {
        state.setStateName(i, sead::SafeString(kRows[i].name), 0x0010BEE4);   // 0x0010BEC4
        state.enter[i] = kRows[i].enter;
        state.execute[i] = kRows[i].execute;
        state.exit[i] = nullptr;
    }
    if (!Singleton00712588::sInstance)
        originalFaults(0x002DF3E8, "the singleton at 0x00712588 is not made: its +0x16 is written through null");
    Singleton00712588::sInstance->setM16();
}

// 0x0037AFFC
void TaskFileFormatCheck::prepareScene() {
    if (!StreetPass::sInstance)
        StreetPass::createInstance(nullptr);
    if (!SystemMessage::createInstance(nullptr))   // 0x002DF790
        originalFaults(0x004B9948, "no room for the holder of the messages' window");
    SystemMessage::sInstance->makeWindow();   // 0x004B9930
    state.changeState(Wait);                  // 0x0066777C
    there(Singleton00712588::sInstance, 0x002DF3E8).setM16();
}

// 0x0037AED4
void TaskFileFormatCheck::enterScene() {
    EngineSingleton& engine = there(EngineSingleton::sInstance, 0x0037AEE4);
    there(SaveData::sInstance, 0x004C36E0).open(engine.save);
    engine.setM20(1);
    engine.setM18B(1);
    engine.setSecondDisplayMode(1);
    there(Singleton00712588::sInstance, 0x002DF3F8).allowApplets();
}

// 0x0037AE48
void TaskFileFormatCheck::calcScene() {
    there(Singleton00712588::sInstance, 0x002DF5C4).clearM16();
    state.executeState(0x0037AE94);
}

// 0x0037B080
void TaskFileFormatCheck::enterWait() {
    if (there(SaveData::sInstance, 0x0037B088).m9C0 > 1)
        state.changeState(Preparing);
}

// 0x0037B2B8
void TaskFileFormatCheck::executeWait() {
    constexpr uint32_t kDeleteButtons = 0x1B;
    if (mBC <= 0) {
        there(EngineSingleton::sInstance, 0x0014AA54).requestNextScene();
        return;
    }
    --mBC;
    // +0x5DC: the held buttons of the game's fourth wrapper
    if ((there(GameInput::sInstance, 0x0037B2EC).wrapper(3)->base.padHold & kDeleteButtons) == kDeleteButtons)
        state.changeState(Ask);
}

void TaskFileFormatCheck::enterPreparing() { notPorted(0x0037B224); }
void TaskFileFormatCheck::executePreparing() { notPorted(0x0037B124); }
void TaskFileFormatCheck::enterPrepared() { notPorted(0x0037B1F4); }
void TaskFileFormatCheck::executePrepared() { notPorted(0x0037B0AC); }
void TaskFileFormatCheck::enterAsk() { notPorted(0x0037AFC4); }
void TaskFileFormatCheck::executeAsk() { notPorted(0x0037B254); }
void TaskFileFormatCheck::enterConfirm() { notPorted(0x0037B1C0); }
void TaskFileFormatCheck::executeConfirm() { notPorted(0x0037AF34); }
void TaskFileFormatCheck::enterDeleteStart() { notPorted(0x0037B234); }
void TaskFileFormatCheck::executeDeleteStart() { notPorted(0x0037B174); }
void TaskFileFormatCheck::enterDeleting() {}   // 0x0037B1F0: bx lr
void TaskFileFormatCheck::executeDeleting() { notPorted(0x0037B054); }
void TaskFileFormatCheck::enterDeleted() { notPorted(0x0037B1E0); }
void TaskFileFormatCheck::executeDeleted() { notPorted(0x0037AF94); }
void TaskFileFormatCheck::enterDeleteEnd() { notPorted(0x0037B214); }
void TaskFileFormatCheck::executeDeleteEnd() { notPorted(0x0037B0E8); }

// 0x00688458
void* createTaskFileFormatCheck(void* arg) {
    const auto* a = static_cast<const sead::TaskFactoryArg*>(arg);
    void* block = sead::allocFromHeap(TaskFileFormatCheck::k3dsSize, a->make->heapForIndex(), 4,
                                      sizeof(TaskFileFormatCheck));   // 0x0010CF28
    return block ? new (block) TaskFileFormatCheck(*a, sead::Heap::address3ds(block)) : nullptr;
}

void* createTask00688254(void*) { notPorted(0x00688254); }
void* createTask00688308(void*) { notPorted(0x00688308); }
void* createTask00688340(void*) { notPorted(0x00688340); }
void* createTask00688378(void*) { notPorted(0x00688378); }

}  // namespace albw
