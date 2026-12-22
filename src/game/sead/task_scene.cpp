// The game's own tasks above sead::TaskBase, decompiled by hand (task_scene.h).
#include "game/sead/task_scene.h"

#include <new>

#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/effect/effect_holder.h"
#include "game/actor/actor_profile.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070b850.h"
#include "game/common/object_0070b898.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/font_holder.h"
#include "game/graphics/holder_2c3034.h"
#include "game/graphics/holder_50450c.h"
#include "game/graphics/shader_holder.h"
#include "game/graphics/shadow_shapes.h"
#include "game/input/pause_menu.h"
#include "game/message/msg_mgr.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/primitive_renderer.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/viewport.h"
#include "game/sead/framework.h"
#include "game/sead/heap.h"
#include "game/sound/audio_mgr.h"
#include "game/sound/sound_system.h"
#include "game/sead/task_mgr.h"
#include "game/common/object_0070a500.h"
#include "game/common/fader_set.h"
#include "game/common/numeric_leaves.h"
#include "game/sead/exp_heap.h"

namespace sead {

namespace {

// What each constructor does for a node it makes in place (0x0048D088, 0x004900D0, 0x0049FE74), after the pause flag
// is set: its method set under its lock, and the task's name, when there is one, as its own.
void setUpNode(MethodTreeNode& node, IDelegate* method, const char* name) {
    node.lock();
    node.method = method;
    node.unlock();
    if (name)
        node.name = SafeString(name);
}

}  // namespace

// 0x0048D088
Task48D088::Task48D088(const TaskFactoryArg& arg, const char* name_, uint32_t address3ds)
    : TaskBase(*arg.make, arg.mgr, name_, address3ds, arg.parameter), node(nullptr, address3ds + 0x6C) {
    node.setPauseFlag(3);
    setUpNode(node, &slot58Delegate, name_);
}

void Task48D088::slot58() {}   // 0x0048D018

// 0x0048D01C. Pausing (0x0048D02C on) is not ported: nothing pauses a task yet.
void Task48D088::pauseCalc(bool pause) {
    if (pause)
        albw::notPorted(0x0048D02C);
    node.setPauseFlag(0);
}

// 0x0048CF74
void Task48D088::attachCalc() {
    MethodTreeMgr* trees = taskMgr->framework->methodTreeMgr;   // 0x00580850
    CriticalSection& lock = trees->cs;
    lock.lock();
    // A task asking for its own place (+0x61 set) goes under its parent's node or the manager's appCalc (0x0048CFA4 on),
    // not ported: the start-up's tasks all go under sysCalc
    if (m61 != 0)
        albw::notPorted(0x0048CFA4);
    trees->attachMethod(0, &node);   // 0x0049F9B0
    lock.unlock();
}

void Task48D088::detachCalc() { albw::notPorted(0x00490C30); }

MethodTreeNode* Task48D088::getMethodTreeNode(int32_t) { albw::notPorted(0x0048D008); }

AudioTask* AudioTask::sInstance = nullptr;

// 0x004A08BC
AudioTask::AudioTask(const TaskFactoryArg& arg, uint32_t address3ds) : Task48D088(arg, "AudioTask", address3ds) {
    name2 = albw::game_new<SafeString>("");
}

void AudioTask::slot58() { albw::notPorted(0x004A07E0); }

// 0x004A07BC
void AudioTask::makeInstance() {
    if (!sInstance) {
        sInstance = this;
        isInstance = 1;
    }
}

// 0x004A0928
AudioTask::~AudioTask() {
    if (name2) {
        freeBlock(name2);
        name2 = nullptr;
    }
    if (albw::sound::AudioMgr::sInstance)
        albw::sound::AudioMgr::deleteInstance();   // 0x0049E800
    if (isInstance)
        sInstance = nullptr;
}

// 0x004900D0
Task4900D0::Task4900D0(const TaskFactoryArg& arg, const char* name_, uint32_t address3ds)
    : TaskBase(*arg.make, arg.mgr, name_, address3ds, arg.parameter),
      node0(nullptr, address3ds + 0x6C),
      node1(nullptr, address3ds + 0xBC),
      node2(nullptr, address3ds + 0x10C) {
    node0.setPauseFlag(3);
    node1.setPauseFlag(3);
    node2.setPauseFlag(3);
    setUpNode(node0, &delegate0, name_);
    setUpNode(node1, &delegate1, name_);
    setUpNode(node2, &delegate2, name_);
}

void Task4900D0::slot58() {}   // 0x0048FF78
void Task4900D0::slot5C() {}   // 0x0048FF80
void Task4900D0::slot60() {}   // 0x0048FF7C

// 0x00105C7C
Task105C7C::Task105C7C(const TaskFactoryArg& arg, const char* name_, uint32_t address3ds)
    : TaskBase(*arg.make, arg.mgr, name_, address3ds, arg.parameter),
      node0(nullptr, address3ds + 0x6C),
      node1(nullptr, address3ds + 0xBC) {
    node0.setPauseFlag(3);
    node1.setPauseFlag(3);
    setUpNode(node0, &delegate0, name_);
    setUpNode(node1, &delegate1, name_);
}

void Task105C7C::pauseCalc(bool) { albw::notPorted(0x0049B968); }
void Task105C7C::pauseDraw(bool) { albw::notPorted(0x0049B9D0); }
void Task105C7C::attachCalc() { albw::notPorted(0x0049B800); }
void Task105C7C::attachDraw() { albw::notPorted(0x0049B88C); }
void Task105C7C::detachCalc() { albw::notPorted(0x0049B918); }
void Task105C7C::detachDraw() { albw::notPorted(0x0049B920); }

MethodTreeNode* Task105C7C::getMethodTreeNode(int32_t) { albw::notPorted(0x0049B928); }

TaskRoot::TaskRoot(const TaskFactoryArg& arg, uint32_t address3ds) : Task105C7C(arg, "TaskRoot", address3ds) {}

TaskBase* (*TaskRoot::sMakeRenderTask)(TaskMgr*, const TaskCreateArg&) = [](TaskMgr* mgr, const TaskCreateArg& arg) {
    return mgr->createTask(arg);   // 0x0049D4A8
};

// 0x004ECA48
void TaskRoot::prepare() {
    if (!taskMgr)
        albw::originalFaults(0x004ECA5C, "a root task with no task manager: its framework is read through null");
    TaskMgr* const mgr = taskMgr;
    // The framework, when sead's type check (its slot +0x00 against 0x00726A44, made once behind 0x00726A40) finds
    // the game's; else null, whose slot +0x14 is read.
    albw::AppFramework* const framework = dynamic_cast<albw::AppFramework*>(mgr->framework);
    if (!framework)
        albw::originalFaults(0x004ECADC, "the task manager's framework is not the game's: its slot +0x14 is read through null");
    Heap* const heap = HeapMgr::getCurrentHeap();   // the heap the prepare runs in
    framework->makeSystemTasks(this, Framework105C64::SystemTaskArg());   // slot +0x14

    // The AudioTask (factory 0x006887E0, callback 0x004A07BC), its heap's size and word set by the sound system.
    albw::ScenePartArg audio(2, createAudioTask);
    audio.parent = this;
    albw::sound::SoundSystem* const sound = albw::sound::SoundSystem::sInstance;
    if (!sound)
        albw::originalFaults(0x0058806C, "no sound system: its links are read through null");
    sound->presetTaskArg(audio);
    TaskCreateArg audioArg = audio;   // 0x00110D44, 0x80 bytes
    audioArg.callback = [](TaskBase* task) { static_cast<AudioTask*>(task)->makeInstance(); };
    taskMgr->createTask(audioArg);    // the task's type check (its slot +0x08 against 0x00727734) has no use for its answer
    sound->prepare();

    albw::EngineSingleton::createInstance(nullptr);
    albw::EngineSingleton* const engine = albw::EngineSingleton::sInstance;
    if (!engine)
        albw::originalFaults(0x0014A6AC, "no room for the engine singleton: its prepare writes through null");
    engine->prepare(this, mgr, framework);
    albw::ResourceRoot::sInstance->makeBootRecord(0, SafeString("RegionBoot.szs"));
    albw::ResourceRoot::sInstance->makeBootRecord(1, SafeString("LanguageBoot.szs"));

    // TaskRender (factory 0x0068821C, callback 0x0014B1B0): RunArg's two words, each root heap's heap shrunk once the
    // task is prepared, and made inside this task's first heap (its second, when there are two root heaps).
    albw::RunArg render(2, createTaskRender);
    const int32_t count = HeapMgr::sRootHeaps.count;
    for (int32_t i = 0; i < count; ++i)
        render.entries[i].adjust = 1;
    render.entries[0].parentHeap = made.heaps[0];
    if (static_cast<uint32_t>(HeapMgr::sRootHeaps.count) > 1)
        render.entries[1].parentHeap = made.heaps[1];
    else
        render.entries[0].parentHeap = made.heaps[0];
    TaskCreateArg renderArg = render;   // 0x00110D44
    renderArg.callback = [](TaskBase* task) { static_cast<TaskRender*>(task)->makeInstance(); };
    sMakeRenderTask(taskMgr, renderArg);   // its type check (slot +0x08 against 0x0072772C) has no use for its answer

    PrimitiveRenderer::createInstance(nullptr);
    PrimitiveRenderer* const primitive = PrimitiveRenderer::sInstance;
    if (!primitive)
        albw::originalFaults(0x00495110, "no room for the primitive renderer: its implementation is stored through null");
    primitive->prepare(heap, SafeString("World/Shader/primitive_renderer_ctr.bsm"));
    adjustAllHeaps();
    m10C = 0;
}
void (*TaskRoot::sStartFirstScene)(albw::EngineSingleton*) = [](albw::EngineSingleton*) {
    albw::notPorted(0x0014ADB4);
};

// 0x004ECA20
void TaskRoot::enter() {
    sStartFirstScene(albw::EngineSingleton::sInstance);   // 0x0014ADB4
    albw::sound::SoundSystem* const sound = albw::sound::SoundSystem::sInstance;
    if (!sound)
        albw::originalFaults(0x00296AD4, "no sound system: the original reads its +0x38 through null");
    sound->setUpActors();   // 0x00296ACC
}
void TaskRoot::slot58() { albw::notPorted(0x004EC9F8); }

// 0x0049FE74
Task49FE74::Task49FE74(const TaskFactoryArg& arg, const char* name_, uint32_t address3ds)
    : Task4900D0(arg, name_, address3ds), node3(nullptr, address3ds + 0x15C) {
    node3.setPauseFlag(3);
    setUpNode(node3, &delegate3, name_);
}

void Task49FE74::slot5C() { albw::notPorted(0x0049FDEC); }
void Task49FE74::slot68() {}   // 0x0049FDFC

TaskRender* TaskRender::sInstance = nullptr;

// 0x0014CEE4
TaskRender::TaskRender(const TaskFactoryArg& arg, uint32_t address3ds) : Task49FE74(arg, "TaskRender", address3ds) {}

void AudioTask::prepare() { albw::sound::AudioMgr::prepareTask(m2C); }
void AudioTask::exit() { albw::notPorted(0x004A07FC); }

void TaskRender::pauseCalc(bool) { albw::notPorted(0x0048FF84); }
void TaskRender::pauseDraw(bool) { albw::notPorted(0x0049FE00); }
namespace {

// What the prepare makes for each screen (0x0014BE28 to 0x0014BE64): a viewport of the framework's target for `layer`,
// its commands in VRAM; null when the current heap has no room.
albw::display::RenderViewport* makeViewport(TaskBase& task, int32_t layer) {
    using albw::display::RenderViewport;
    void* block = allocFromCurrentHeap(RenderViewport::k3dsSize, sizeof(RenderViewport));   // 0x0010BAB4
    if (!block)
        return nullptr;
    if (!task.taskMgr)
        albw::originalFaults(0x00580844, "no task manager: its framework is read through null");
    Framework* fw = task.taskMgr->framework;   // 0x00580844
    if (!fw)
        albw::originalFaults(0x0014BE44, "no framework: its vtable is read through null");
    const albw::display::ScreenTarget* target = static_cast<GameFrameworkCtr*>(fw)->screenTarget(layer);
    RenderViewport::checkTarget(target);
    return new (block) RenderViewport(*target, true);   // 0x0016E5A0
}

}  // namespace

// 0x0014BDE0
void TaskRender::prepare() {
    using namespace albw::display;
    m224 = 0;
    // The current heap the task's first heap replaces, put back at the end (none when the task has no heap).
    const bool switched = made.heaps[0] != nullptr;
    Heap* const previous = switched ? HeapMgr::setCurrentHeap_(made.heaps[0]) : nullptr;
    RenderMgr::createInstance(nullptr);
    m1B0 = makeViewport(*this, 6);
    m1B4 = makeViewport(*this, 9);
    RenderMgr::loadDefaults(RenderMgr::sInstance);
    Holder2330F8::createInstance(nullptr);
    Holder2330F8* holder = Holder2330F8::sInstance;
    if (!holder)
        albw::originalFaults(0x00232CF0, "no holder: its first half is written through null");
    holder->reset(HeapMgr::sRootHeaps.count > 1 ? made.heaps[1] : made.heaps[0]);
    RenderSingleton::createInstance(nullptr);
    albw::effect::EffectHolder::createInstance(nullptr);   // 0x002E38E0
    albw::effect::EffectHolder* effects = albw::effect::EffectHolder::sInstance;   // 0x0070A518
    if (!effects)
        albw::originalFaults(0x002E3014, "no effect holder: its heap is stored through null");
    effects->setUp(made.heaps[0]);
    AssetSingleton::createInstance(nullptr);
    albw::Object70BB18::createInstance(nullptr);   // 0x0016B550, the light singleton
    // Start-up C (docs/render-task.md): the camera holder gets the light singleton's buffers (+0x10).
    Holder50450C::createInstance(nullptr);
    if (!Holder50450C::sInstance)   // FIX (A)
        albw::originalFaults(0x0014BF4C, "no camera holder: the light buffers stored through null");
    // FIX (A): with no light singleton the original stores 0x10 (null's +0x10); ours stores null (docs/fixes.md).
    albw::Object70BB18* const light = albw::Object70BB18::sInstance;
    Holder50450C::sInstance->m10 = light ? &static_cast<albw::LightSingleton*>(light)->buffers : nullptr;
    ShaderHolder::createInstance(nullptr);
    if (!albw::ResourceRoot::sInstance)   // FIX (A)
        albw::originalFaults(0x001E0750, "no resource root: the boot record's slot read through null");
    albw::ResourceRoot::sInstance->makeBootRecord(2, sead::SafeString("ActorCommon.szs"));   // 0x001E06D0
    albw::loadActorGroup(0);   // 0x002610A0
    ShadowShapes::createInstance(nullptr);
    // Start-up D: the screen buffer holder and the message manager.
    Holder2C3034::createInstance(nullptr);
    albw::MsgMgr::createInstance(nullptr);
    // Start-up E and F: the fonts, the pause menu, the layout and the game UI's singletons.
    albw::FontHolder::createInstance(nullptr);
    albw::FontHolder::loadFonts(albw::FontHolder::sInstance, made.heaps[0]);   // 0x0013B020
    albw::PauseMenuHolder::createInstance(nullptr);
    albw::Object70B850::createInstance(nullptr);
    albw::Object70B898::createInstance(nullptr);
    if (!albw::Object70B898::sInstance)   // FIX (A)
        albw::originalFaults(0x0048B8CC, "no layout singleton: its factory registered from null's +0x120");
    albw::Object70B898::sInstance->setUp();   // 0x00503A8C
    albw::Object70B800::createInstance(nullptr);
    albw::Object70B800::sInstance->setUp();   // 0x0012D18C
    // Start-up H: the singleton at 0x0070A500 and its set-up, the capture fader's heap, the faders' holder and its 15
    // tasks (docs/render-task.md, "Start-up H").
    albw::Object70A500::createInstance(nullptr);
    if (!albw::Object70A500::sInstance)   // FIX (A)
        albw::originalFaults(0x004C8754, "no singleton at 0x0070A500: its set-up stores through null");
    albw::Object70A500::sInstance->setUp(made.heaps[0]);
    captureFader = ExpHeap::create(albw::size_constant_140294(), "CaptureFader", made.heaps[0], 1, false);
    albw::FaderSet::createInstance(nullptr);
    albw::FaderSet::makeTasks(albw::FaderSet::sInstance, this, taskMgr);
    m214 = 0;
    m218[0] = m218[1] = m218[2] = 0;
    if (switched)
        HeapMgr::setCurrentHeap_(previous);
}
void TaskRender::enter() { albw::notPorted(0x0014B768); }
void TaskRender::attachCalc() { albw::notPorted(0x0048FC48); }
void TaskRender::attachDraw() { albw::notPorted(0x0010EE50); }
void TaskRender::detachCalc() { albw::notPorted(0x0048FDA4); }
void TaskRender::detachDraw() { albw::notPorted(0x0049FDD4); }

void TaskRender::slot58() { albw::notPorted(0x0014B610); }
void TaskRender::slot60() { albw::notPorted(0x0014B788); }
void TaskRender::slot68() { albw::notPorted(0x0014C804); }

// 0x0014B1B0
void TaskRender::makeInstance() {
    if (!sInstance) {
        sInstance = this;
        isInstance = 1;
    }
}

// 0x0014CF70
TaskRender::~TaskRender() {
    if (isInstance)
        sInstance = nullptr;
}

namespace {

template <class T>
void* makeTask(void* arg) {
    const TaskFactoryArg* a = static_cast<const TaskFactoryArg*>(arg);
    Heap* heap = a->make->heapForIndex();
    void* block = allocFromHeap(T::k3dsSize, heap, 4, sizeof(T));
    return block ? new (block) T(*a, Heap::address3ds(block)) : nullptr;
}

}  // namespace

// 0x006887E0
void* createAudioTask(void* arg) { return makeTask<AudioTask>(arg); }
// 0x0068821C
void* createTaskRender(void* arg) { return makeTask<TaskRender>(arg); }

}  // namespace sead
