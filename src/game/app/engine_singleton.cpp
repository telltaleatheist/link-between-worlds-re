// The engine singleton's start-up, decompiled by hand.
#include "game/app/engine_singleton.h"

#include <cstring>
#include <new>

#include "game/app/app_framework.h"
#include "game/app/game_input.h"
#include "game/app/game_threads.h"
#include "game/app/main_singletons.h"
#include "game/app/save_data.h"
#include "game/common/mem_copy.h"
#include "game/common/fader_set.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070b800.h"
#include "game/common/scene_tasks.h"
#include "game/common/world_objects.h"
#include "game/sead/heap.h"
#include "game/sead/task.h"
#include "game/sead/task_mgr.h"
#include "game/sead/task_scene.h"
#include "game/sdk/system_settings.h"
#include "game/sound/sound_system.h"

namespace albw {

EngineSingleton* EngineSingleton::sInstance;
sead::SingletonDisposer<EngineSingleton>* EngineSingleton::sSingletonDisposer_;
sead::ListImpl EngineSingleton::sListeners;

// 0x0014A834
EngineSingleton* EngineSingleton::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(EngineSingleton));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        EngineSingleton* engine = new (block) EngineSingleton(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = engine;
        sInstance = engine;
    }
    return sInstance;
}

// 0x0014ADB4
void EngineSingleton::startFirstScene() {
    if (!FaderSet::sInstance)
        originalFaults(0x0014A368, "no fader set: its first task is read through null");
    sead::Task* fader = FaderSet::sInstance->start(0);
    RunArg arg(2, createTaskFileFormatCheck);   // 0x001031B4
    arg.linked = &listenerA;
    arg.fader = fader;
    m18->requestTask(arg);   // 0x0049DBDC
}

// What 0x0014A898 does once it has the instance: the listeners (members) are destroyed, then the instance forgotten.
void EngineSingleton::deleteSingleton_() {
    sInstance = nullptr;
}

// 0x00297C44: the two names are copies of the literals at 0x00297E04 and 0x00297E18.
BootLocale::BootLocale() {
    region.copy(sead::SafeString("JP"));
    language.copy(sead::SafeString("JP_Japanese"));
    mem_clear(address, sizeof(address));
}

// 0x00297AD8
void BootLocale::readSystemSettings() {
    SystemSettings& cfg = systemSettings();
    region3ds = cfg.region();
    region.copy(sead::SafeString("US"), 2);           // 0x006A4554
    language.copy(sead::SafeString("US_English"), -1);   // 0x006A4548
    m01 = 1;
    switch (cfg.language()) {
    case 1:
        m01 = 1;
        language.copy(sead::SafeString("US_English"), -1);   // 0x00297C20
        break;
    case 2:
        m01 = 3;
        language.copy(sead::SafeString("US_French"), -1);    // 0x00297C2C
        break;
    case 5:
        m01 = 4;
        language.copy(sead::SafeString("US_Spanish"), -1);   // 0x00297C38
        break;
    default:
        break;
    }
    m62 = cfg.country();
    cfg.simpleAddress(address);
    m02 = cfg.eulaAgreed() ? 1 : 0;
    m03 = cfg.restrictionBit5() ? 1 : 0;
    uint8_t name[SystemSettings::kUserNameSize];
    cfg.userName(name);
    std::memcpy(&m106C, name, sizeof(name));   // the six words from +0x106C
}

// 0x0014AE80. The first listener's delegate is the singleton's setM28 (0x0014A9B4), the second's its 0x0014A830; the
// second is registered at the end (0x00048BD40), after a block of 0x10000 bytes is taken from the current heap.
EngineSingleton::EngineSingleton(sead::Heap* disposerHeap, uint32_t address3ds)
    : sead::SingletonDisposer<EngineSingleton>(disposerHeap, address3ds),
      listenerA(address3ds + 0x10B0, this, &EngineSingleton::setM28),
      listenerB(address3ds + 0x10EC, sead::Delegate<EngineSingleton>(this, &EngineSingleton::nothing)) {
    block = sead::allocFromCurrentHeap(0x10000, 0x10000);
    // 0x0048BD40
    listenerB.release();
    sListeners.pushBackMember(&listenerB.node);
    listenerB.registered = true;
}

EngineSingleton::~EngineSingleton() {
    if (static_cast<sead::SingletonDisposer<EngineSingleton>*>(this) != sSingletonDisposer_)
        return;
    listenerB.~EngineListener();
    listenerA.~TaskSlot();
}

// 0x0014A6A4
void EngineSingleton::prepare(sead::TaskBase* rootTask_, sead::TaskMgr* taskMgr, sead::Framework* framework) {
    rootTask = rootTask_;
    m18 = taskMgr;
    m1C = framework;
    locale.readSystemSettings();
    GameInput::createInstance(nullptr);
    sead::Heap* heap = sead::HeapMgr::sRootHeaps.count > 1 ? rootTask_->made.heaps[1] : rootTask_->made.heaps[0];
    GameInput* input = GameInput::sInstance;
    if (!input)
        originalFaults(0x0019ACD4, "no room for the game's input singleton: its buffer is looked for through null");
    input->prepareBuffer(heap);
    makeThreads(rootTask_);
    SaveData::createInstance(nullptr);
}

namespace {

// One of 0x0014A728's three: made in `heap` (the current heap when null), started, then told to wait after its work.
template <class T>
T* makeGameThread(sead::Heap* heap, uint32_t faultAt) {
    void* block = sead::allocFromHeap(T::k3dsSize, heap, 4, sizeof(T));
    if (!block)
        originalFaults(faultAt, "no room for a game thread: it is started through null");
    T* thread = new (block) T(heap, sead::Heap::address3ds(block));
    thread->start();
    thread->waitAfterWork = 1;
    return thread;
}

}  // namespace

// 0x0014A728
void EngineSingleton::makeThreads(sead::TaskBase* rootTask_) {
    sead::Heap* heap = rootTask_->made.heaps[0];
    sead::Heap* previous = heap ? sead::HeapMgr::setCurrentHeap_(heap) : nullptr;
    backgroundLoad = makeGameThread<BackgroundLoadThread>(heap, 0x0014A778);
    save = makeGameThread<SaveThread>(heap, 0x0014A7AC);
    gameCoin = makeGameThread<GameCoinThread>(heap, 0x0014A7E0);
    if (heap)
        sead::HeapMgr::setCurrentHeap_(previous);
}

// 0x0014A9B4, with 0x0049F76C, which falls into 0x0049F790: the render task's calc is taken out of the tree and put back,
// so it runs after the scene just made.
void EngineSingleton::setM28(sead::TaskBase* made) {
    m28 = made;
    sead::TaskBase* task = sead::TaskRender::sInstance;
    if (!task)
        originalFaults(0x0049F774, "no render task: its vtable is read");
    task->detachCalc();   // slot +0x44
    task->attachCalc();   // slot +0x3C
}

// 0x0014A830
void EngineSingleton::nothing() {}

namespace {
AppFramework& frameworkOf(const EngineSingleton* e, uint32_t at) {
    if (!e->m1C)
        originalFaults(at, "no framework: a field of it is written through null");
    return *static_cast<AppFramework*>(e->m1C);
}
}  // namespace

// 0x0014A70C
void EngineSingleton::setM20(uint8_t on) {
    if (m20 == on)
        return;
    m20 = on;
    frameworkOf(this, 0x0014A720).createArg.m20 = on;
}

// 0x0014A814: 0x00103198 reads nothing of the framework it is given.
void EngineSingleton::setSecondDisplayMode(uint8_t second) {
    if (m21 == second)
        return;
    m21 = second;
    AppFramework::selectDisplayMode(second != 0);
}

// 0x0014A980
void EngineSingleton::setM18B(uint8_t on) { frameworkOf(this, 0x0014A984).m18B = on; }

// 0x0014AC28
void EngineSingleton::clearBottom(bool on) {
    int32_t& cleared = frameworkOf(this, 0x0014AC30).m168;
    cleared = on ? cleared | 4 : cleared & ~4;
}

// 0x0014A998
void EngineSingleton::clearScreens(bool on) {
    int32_t& cleared = frameworkOf(this, 0x0014A9A0).m168;
    cleared = on ? cleared | 7 : cleared & ~7;
}

// 0x0014ABEC
void EngineSingleton::requestNextScene() {
    sead::TaskClassId id;
    id.kind = 2;
    id.factory = createTask00688340;
    requestScene(id, 0);
}

// 0x0014AC44
void EngineSingleton::step() {
    m10 += 1;
    if (!SaveData::sInstance)
        originalFaults(0x004C4118, "no save data");
    SaveData::sInstance->step();   // 0x004C4110
    if (!Singleton00712588::sInstance)
        originalFaults(0x0014AC7C, "no singleton at 0x00712588");
    if (Singleton00712588::sInstance->m10 == 0) {
        if (!GameInput::sInstance)
            originalFaults(0x0014AC88, "no game input");
        const sead::ControllerBase& pad = GameInput::sInstance->wrapper(3)->base;
        constexpr uint32_t kReset = 0x6800;
        if ((pad.padHold & kReset) == kReset && (pad.padTrig & kReset) != 0) {
            const Object70B800* const screens = Object70B800::sInstance;
            const bool sign = screens && screens->homeSignOn();
            const bool saving = save && save->state != 0;
            if (!sign && !saving && m25 != 1) {
                if (!sound::SoundSystem::sInstance)
                    originalFaults(0x0014AD00, "no sound system");
                sound::SoundSystem::sInstance->m78[9] = 1;   // +0x81
                Object0070D858* const race = Object0070D858::sInstance;
                if (race && race->m70 != 9)
                    race->cancel();
                sead::TaskClassId id;
                id.kind = 2;
                id.factory = createTask00688340;
                requestScene(id, 0);
            }
        }
    }
    m23 = 0;
}

// 0x0014AA1C
bool EngineSingleton::requestScene(const sead::TaskClassId& id, int32_t fader) {
    const Object00709DF8* o = Object00709DF8::sInstance;
    if (o && (o->m61 != 0 || o->m60 != 0))
        return false;
    if (!m28)
        return false;
    const auto factoryId = [](void* (*factory)(void*)) {
        sead::TaskClassId c;
        c.kind = 2;
        c.factory = factory;
        return c;
    };
    if (!m18->findTask(factoryId(createTask00688254)) && id.isEqual(factoryId(createTask00688340)))
        fader = 14;
    if (id.isEqual(factoryId(createTask00688308)) || id.isEqual(factoryId(createTask00688378)))
        fader = 5;
    if (!FaderSet::sInstance)
        originalFaults(0x0014A368, "no fader set: its first task is read through null");
    sead::Task* const task = FaderSet::sInstance->start(fader);
    if (!task)
        return false;
    static_cast<sead::TaskRoot*>(rootTask)->m10C = 0;
    if (m22 != 0) {
        m28->pauseTree(false);   // slot +0x18
        if (!GameInput::sInstance)   // FIX (A)
            originalFaults(0x0019AAAC, "no game input: its counts are read through null");
        GameInput::sInstance->release(2, 1);
        m23 = 1;
        m22 = 0;
    }
    RunArg arg(id.kind, id.factory);   // 0x0049F79C
    arg.fader = task;
    arg.from = m28;
    arg.linked = &listenerA;
    if (!m18->requestTaskFrom(arg))
        return false;
    m28 = nullptr;
    sound::SoundSystem::sceneAsked(sound::SoundSystem::sInstance);
    return true;
}

}  // namespace albw
