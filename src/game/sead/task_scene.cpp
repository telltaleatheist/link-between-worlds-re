// The game's own tasks above sead::TaskBase, decompiled by hand (task_scene.h).
#include "game/sead/task_scene.h"

#include <new>

#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_input.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/effect/effect_holder.h"
#include "game/effect/effect_system.h"
#include "game/actor/actor_profile.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070b850.h"
#include "game/common/object_0070b898.h"
#include "game/demo/demo.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/display.h"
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
#include "game/sdk/gx.h"
#include "platform/gfx/record/draw_record.h"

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

// The node a task goes under, its parent's for `which`. The original gives a null one to 0x00490A18 or 0x00490AB8,
// which read its lock at `at`.
MethodTreeNode* nodeOf(TaskBase* parent, int32_t which, uint32_t at) {
    MethodTreeNode* node = parent->getMethodTreeNode(which);
    if (!node)
        albw::originalFaults(at, "the parent task has no node of this kind: its lock is read through null");
    return node;
}

}  // namespace

// 0x0048D088
Task48D088::Task48D088(const TaskFactoryArg& arg, const char* name_, uint32_t address3ds)
    : TaskBase(*arg.make, arg.mgr, name_, address3ds, arg.parameter), node(nullptr, address3ds + 0x6C) {
    node.setPauseFlag(3);
    setUpNode(node, &slot58Delegate, name_);
}

void Task48D088::slot58() {}   // 0x0048D018

// 0x0048D01C
void Task48D088::pauseCalc(bool pause) { node.setPauseFlag(pause ? 1 : 0); }

// 0x00109630, which runs on into the node's unlock (0x00109698).
void Task48D088::pauseTree(bool pause) { node.setPauseFlag(pause ? 3 : 0); }

// 0x0048CF74
void Task48D088::attachCalc() {
    MethodTreeMgr* trees = taskMgr->framework->methodTreeMgr;   // 0x00580850
    CriticalSection& lock = trees->cs;
    lock.lock();
    TaskBase* parent = treeNode.parent ? static_cast<TTreeNode<TaskBase*>*>(treeNode.parent)->data : nullptr;
    if (m61 == 0)
        trees->attachMethod(0, &node);   // 0x0049F9B0
    else if (parent)
        nodeOf(parent, 1, 0x00490A24)->attachChild(&node);   // 0x00490A18
    else
        trees->attachMethod(1, &node);
    lock.unlock();
}

void Task48D088::detachCalc() { albw::notPorted(0x00490C30); }

// 0x0048D008
MethodTreeNode* Task48D088::getMethodTreeNode(int32_t which) { return uint32_t(which) <= 1 ? &node : nullptr; }

AudioTask* AudioTask::sInstance = nullptr;

// 0x004A08BC
AudioTask::AudioTask(const TaskFactoryArg& arg, uint32_t address3ds) : Task48D088(arg, "AudioTask", address3ds) {
    name2 = albw::game_new<SafeString>("");
}

// 0x004A07E0
void AudioTask::slot58() { albw::sound::AudioMgr::calcTask(); }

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

// 0x0048FF84
void Task4900D0::pauseCalc(bool pause) { node0.setPauseFlag(pause ? 1 : 0); }

// 0x0048FFEC
void Task4900D0::pauseDraw(bool pause) {
    node1.setPauseFlag(pause ? 1 : 0);
    node2.setPauseFlag(pause ? 1 : 0);
}

// 0x0048FC48, under the method tree's lock. FIX (A): with no task manager, the original reads its framework through null.
void Task4900D0::attachCalc() {
    if (!taskMgr)
        albw::originalFaults(0x00580854, "a task with no manager put in the method tree");
    MethodTreeMgr* trees = taskMgr->framework->methodTreeMgr;   // 0x00580850
    CriticalSection& lock = trees->cs;
    lock.lock();
    TaskBase* parent = treeNode.parent ? static_cast<TTreeNode<TaskBase*>*>(treeNode.parent)->data : nullptr;
    if (m61 == 0)
        trees->attachMethod(0, &node0);   // 0x0049F9B0
    else if (parent)
        nodeOf(parent, 1, 0x00490A24)->attachChild(&node0);   // 0x00490A18
    else
        trees->attachMethod(1, &node0);
    lock.unlock();
}

// 0x0048FE08. For 2 to 4 the screen is the one the method tree names (+0x390, +0x391), read through sead's runtime type
// check of the manager (0x0048FE54 to 0x0048FEB8; ours dynamic_cast): node2 for the bottom screen, node1 for any other.
MethodTreeNode* Task4900D0::getMethodTreeNode(int32_t which) {
    switch (static_cast<uint32_t>(which)) {
    case 0:
    case 1: return &node0;
    case 2:
    case 3:
    case 4: {
        auto* trees = dynamic_cast<MethodTreeMgr49A188*>(taskMgr->framework->methodTreeMgr);
        if (!trees)   // FIX (A)
            albw::originalFaults(which == 2 ? 0x0048FEBC : 0x0048FF38, "no method tree of the kind: its screen read through null");
        return (which == 2 ? trees->m390 : trees->m391) != 0 ? &node2 : &node1;
    }
    case 5:
    case 6:
    case 7: return &node1;
    case 8:
    case 9:
    case 10: return &node2;
    default: return nullptr;
    }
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

void Task105C7C::pauseCalc(bool pause) { node0.setPauseFlag(pause ? 1 : 0); }   // 0x0049B968
void Task105C7C::pauseDraw(bool pause) { node1.setPauseFlag(pause ? 1 : 0); }   // 0x0049B9D0

// 0x0049B800, under the method tree's lock.
void Task105C7C::attachCalc() {
    MethodTreeMgr* trees = taskMgr->framework->methodTreeMgr;   // 0x00580850
    CriticalSection& lock = trees->cs;
    lock.lock();
    TaskBase* parent = treeNode.parent ? static_cast<TTreeNode<TaskBase*>*>(treeNode.parent)->data : nullptr;
    if (m61 == 0)
        trees->attachMethod(0, &node0);   // 0x0049F9B0
    else if (parent)
        nodeOf(parent, 1, 0x00490A24)->attachChild(&node0);   // 0x00490A18
    else
        trees->attachMethod(1, &node0);
    lock.unlock();
}

// 0x0049B88C
void Task105C7C::attachDraw() {
    MethodTreeMgr* trees = taskMgr->framework->methodTreeMgr;
    CriticalSection& lock = trees->cs;
    lock.lock();
    TaskBase* parent = treeNode.parent ? static_cast<TTreeNode<TaskBase*>*>(treeNode.parent)->data : nullptr;
    if (m61 == 0)
        trees->attachMethod(2, &node1);
    else if (parent)
        nodeOf(parent, 3, 0x00490AC4)->attachChildFirst(&node1);   // 0x00490AB8
    else
        trees->attachMethod(3, &node1);
    lock.unlock();
}

void Task105C7C::detachCalc() { node0.detachAll(); }   // 0x0049B918
void Task105C7C::detachDraw() { node1.detachAll(); }   // 0x0049B920

// 0x0049B928
MethodTreeNode* Task105C7C::getMethodTreeNode(int32_t which) {
    switch (static_cast<uint32_t>(which)) {
    case 0:
    case 1: return &node0;
    case 2:
    case 3:
    case 4: return &node1;
    default: return nullptr;
    }
}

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
void (*TaskRoot::sStartFirstScene)(albw::EngineSingleton*) = [](albw::EngineSingleton* engine) {
    engine->startFirstScene();
};

// 0x004ECA20
void TaskRoot::enter() {
    sStartFirstScene(albw::EngineSingleton::sInstance);   // 0x0014ADB4
    albw::sound::SoundSystem* const sound = albw::sound::SoundSystem::sInstance;
    if (!sound)
        albw::originalFaults(0x00296AD4, "no sound system: the original reads its +0x38 through null");
    sound->setUpActors();   // 0x00296ACC
}

// 0x004EC9F8
void TaskRoot::slot58() {
    if (!albw::EngineSingleton::sInstance)
        albw::originalFaults(0x0014AC4C, "no engine singleton");
    albw::EngineSingleton::sInstance->step();   // 0x0014AC44
    if (!albw::sound::SoundSystem::sInstance)
        albw::originalFaults(0x004E9A6C, "no sound system");
    albw::sound::SoundSystem::sInstance->step();   // 0x004E9A68
}

// 0x0049FE74
Task49FE74::Task49FE74(const TaskFactoryArg& arg, const char* name_, uint32_t address3ds)
    : Task4900D0(arg, name_, address3ds), node3(nullptr, address3ds + 0x15C) {
    node3.setPauseFlag(3);
    setUpNode(node3, &delegate3, name_);
}

void Task49FE74::slot68() {}   // 0x0049FDFC

// 0x0049FE00
void Task49FE74::pauseDraw(bool pause) {
    Task4900D0::pauseDraw(pause);   // 0x0048FFEC
    node3.setPauseFlag(pause ? 1 : 0);
}

// 0x0048FDC8: 0xB to 0xD as 6, 0xE to 0x10 the fourth node, the rest as the base's.
MethodTreeNode* Task49FE74::getMethodTreeNode(int32_t which) {
    const uint32_t k = static_cast<uint32_t>(which) - 0xB;
    if (k < 3)
        return Task4900D0::getMethodTreeNode(6);
    if (k < 6)
        return &node3;
    return Task4900D0::getMethodTreeNode(which);
}

TaskRender* TaskRender::sInstance = nullptr;

// 0x0014CEE4
TaskRender::TaskRender(const TaskFactoryArg& arg, uint32_t address3ds) : Task49FE74(arg, "TaskRender", address3ds) {}

void AudioTask::prepare() { albw::sound::AudioMgr::prepareTask(m2C); }
void AudioTask::exit() { albw::notPorted(0x004A07FC); }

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
// 0x0014B768
void TaskRender::enter() {
    faderSet = albw::FaderSet::sInstance;
    albw::display::RenderSingleton* const s = albw::display::RenderSingleton::sInstance;
    if (!s)   // FIX (A): docs/fixes.md
        albw::originalFaults(0x001323A8, "no render singleton: its +0x2C1E cleared at null");
    s->start();   // 0x00132384
}

// 0x0010EE50, under the method tree's lock: the nodes for 7, 0x10 and 0xA put in the tree as those kinds.
void TaskRender::attachDraw() {
    MethodTreeMgr* trees = taskMgr->framework->methodTreeMgr;   // 0x00580850
    CriticalSection& lock = trees->cs;
    lock.lock();
    for (int32_t kind : {7, 0x10, 0xA})
        trees->attachMethod(kind, getMethodTreeNode(kind));   // 0x0049F9B0
    lock.unlock();
}
void TaskRender::detachCalc() { node0.detachAll(); }   // 0x0048FDA4
void TaskRender::detachDraw() { albw::notPorted(0x0049FDD4); }

// 0x0014B610
void TaskRender::slot58() {
    m210 = albw::FaderSet::covered(faderSet);                                  // 0x00520A8C
    albw::Object70A500::stepCounters(albw::Object70A500::sInstance);           // 0x004A7528
    if (!(m214 & 1))
        albw::display::RenderSingleton::calc(albw::display::RenderSingleton::sInstance, m210 != 0);   // 0x001312BC
    if (m210 == 0) {
        if (!(m214 & 4)) {
            albw::Object70A500::stepLinks(albw::Object70A500::sInstance);         // 0x004C8F04
            albw::effect::EffectHolder::step(albw::effect::EffectHolder::sInstance);   // 0x002E3DF4
        }
        if (!(m214 & 1)) {
            albw::display::ShadowShapes::step(albw::display::ShadowShapes::sInstance);   // 0x001B9410
            albw::display::Holder2C3034::step(albw::display::Holder2C3034::sInstance);   // 0x002C329C
        }
        if (!(m214 & 2))
            albw::GameInput::step();   // 0x004AB57C
    }
    if (!(m214 & 0x20) && albw::Object70B800::sInstance)   // 0x0014A5B8
        albw::Object70B800::sInstance->stepLateNodes();
    albw::FaderSet::step(albw::FaderSet::sInstance);
}

void TaskRender::takeCaptures(uint8_t given, uint8_t screen) {
    using albw::originalFaults;
    // where each reads a picture's +0x10, and the target for two pictures and for one
    static const uint32_t kReaders[3][2][3] = {{{0x0014C24C, 0x0014C268, 0x0014C340}, {0x0014C568, 0x0014C580, 0x0014C658}},
                                               {{0x0014C908, 0x0014C924, 0x0014C9FC}, {0x0014CC0C, 0x0014CC24, 0x0014CCF4}},
                                               {{0x0014B83C, 0x0014B858, 0x0014B930}, {0x0014BB4C, 0x0014BB64, 0x0014BC3C}}};
    const uint32_t* const readers = kReaders[screen][given];
    for (int32_t i = 0; i < m1D0;) {
        const auto place = [&](int32_t k) { return m1CC + k >= m1C8 ? m1CC + k - m1C8 : m1CC + k; };
        const CaptureRequest& c = captures[place(i)];
        if (c.given != given || c.screen != screen) {
            ++i;
            continue;
        }
        if (!c.taken)   // FIX (A)
            originalFaults(readers[0], "a picture asked for with nowhere to say it was taken");
        *c.taken = 1;
        const albw::display::ScreenTarget* const target = albw::display::currentTarget();   // 0x00715148
        if (!target)   // FIX (A)
            originalFaults(readers[c.two ? 1 : 2], "no target to take a picture of");
        const ScreenSetup& s = target->setup;
        const uint32_t image = Heap::address3dsOf(c.images[0]);
        if (c.two && s.m40 >= c.width) {
            albw::gpu::appendPictureCopy({s.m00, uint32_t(s.m40), uint32_t(s.m44), 0x8D62, image, c.width, c.height, 0x8D62,
                                          0x500, 0, 8});   // 0x005FF018
        } else {
            const uint32_t size = uint32_t(s.m08) * uint32_t(s.m0C) * 2;
            const int32_t gap = int32_t((c.width - uint32_t(s.m08)) << 4);
            const int32_t line = gap ? int32_t(uint32_t(s.m08) << 4) : int32_t(size);
            albw::gpu::appendLineCopy({s.m00, int32_t(size), 0, image, line, gap, size});   // 0x005FF064
            if (albw_gfx::record::told && gap >= 0) {   // the screen's picture, from where the wider one begins
                albw_gfx::record::Copy t;
                t.from = nn::gx::virtualToPhysical(s.m00);
                t.to = nn::gx::virtualToPhysical(image);
                t.from_width = uint16_t(s.m08);
                t.from_height = uint16_t(s.m0C);
                t.to_width = c.width;
                t.to_height = c.height;
                t.from_format = t.to_format = albw_gfx::TexFormat::RGB565;
                albw_gfx::record::told->copy(t);
            }
            if (c.two)
                albw::gpu::appendPictureCopy({image, c.width, c.height, 0x8D62, Heap::address3dsOf(c.images[1]),
                                              c.width, c.height, 0x8D62, 0x500, 0, 8});
        }
        for (int32_t k = i; k < m1D0 - 1; ++k)
            captures[place(k)] = captures[place(k + 1)];
        --m1D0;
    }
}

// 0x0014B258
void TaskRender::drawDemoCover() {
    const albw::Demo* const demo = albw::Demo::sInstance;   // 0x0070A210
    if (!demo || !demo->m2414)
        return;
    albw::FaderSet::drawOver(m1B8);
    PrimitiveRenderer* const r = PrimitiveRenderer::sInstance;
    if (!albw::display::DisplayState::sInstance)   // FIX (A)
        albw::originalFaults(0x0010E0E8, "no display state: its lock read through null");
    albw::display::DisplayState::sInstance->acquire();   // 0x0010E0E0
    albw::display::Viewport::apply(m1B8);
    PrimitiveRenderer::begin(r);
    r->drawQuad(PrimitiveRenderer::quadOver(*m1B8, demo->color2418));
    PrimitiveRenderer::end(r);
    albw::display::DisplayState::sInstance->release();   // 0x0010E15C
}

// 0x0014C108. While the faders cover the screen only they are drawn. Each word at +0x214 and +0x218 leaves parts out.
void TaskRender::slot64() {
    using albw::display::RenderSingleton;
    using albw::effect::EffectHolder;
    m1B8 = m1B0;
    if (!m210) {
        if (!(m218[0] & 1))
            albw::display::Holder2C3034::drawViews(albw::display::Holder2C3034::sInstance, 0);
        RenderSingleton* const scene = RenderSingleton::sInstance;
        if (!(m214 & 1))
            RenderSingleton::recordLayer0(scene);
        if (!(m218[0] & 1))
            RenderSingleton::drawLayer0(scene, 0);
        if (!(m218[0] & 4))
            EffectHolder::draw(EffectHolder::sInstance, 0, true);
        if (!(m214 & 1))
            RenderSingleton::recordLayer1(scene);
        if (!(m218[0] & 1))
            RenderSingleton::drawLayer1(scene, 0);
        if (!(m218[0] & 4))
            EffectHolder::draw(EffectHolder::sInstance, 1, true);
        takeCaptures(0, 0);
        if (!(m214 & 2))
            albw::Object70B800::recordScene(albw::Object70B800::sInstance);
        if (!(m218[0] & 2)) {
            albw::Object70B800::playScene(albw::Object70B800::sInstance, 0);
            albw::PauseMenuHolder::drawLeft(albw::PauseMenuHolder::sInstance);
        }
        if (!(m214 & 2))
            RenderSingleton::recordLayer2(scene);
        if (!(m218[0] & 2))
            RenderSingleton::drawLayer2(scene, 0);
        if (!(m218[0] & 4))
            EffectHolder::draw(EffectHolder::sInstance, 2, true);
        takeCaptures(1, 0);
    }
    if (!(m218[0] & 0x20))
        albw::FaderSet::draw(faderSet, {0, m1B8});
    drawDemoCover();
    albw::FaderSet::drawCovers(faderSet, m1B8, true);
    albw::Object70B800::drawLoadIcon(albw::Object70B800::sInstance);
    m1B8 = nullptr;
}

// 0x0014C804: the top screen again for the right eye, with its own word at +0x21C; some parts go by +0x218's.
void TaskRender::slot68() {
    using albw::display::RenderSingleton;
    using albw::effect::EffectHolder;
    m1B8 = m1B0;
    if (!m210) {
        RenderSingleton* const scene = RenderSingleton::sInstance;
        if (!(m218[1] & 1))
            RenderSingleton::drawLayer0(scene, 1);
        if (!(m218[1] & 4))
            EffectHolder::draw(EffectHolder::sInstance, 0, false);
        if (!(m218[0] & 1))
            RenderSingleton::drawLayer1(scene, 1);
        if (!(m218[1] & 4))
            EffectHolder::draw(EffectHolder::sInstance, 1, false);
        takeCaptures(0, 1);
        if (!(m218[1] & 2)) {
            albw::Object70B800::playScene(albw::Object70B800::sInstance, 1);
            albw::PauseMenuHolder::drawRight(albw::PauseMenuHolder::sInstance);
        }
        if (!(m218[0] & 2))
            RenderSingleton::drawLayer2(scene, 1);
        if (!(m218[0] & 4))
            EffectHolder::draw(EffectHolder::sInstance, 2, false);
        takeCaptures(1, 1);
    }
    if (!(m218[1] & 0x20))
        albw::FaderSet::draw(faderSet, {1, m1B8});
    drawDemoCover();
    albw::FaderSet::drawCovers(faderSet, m1B8, true);
    albw::Object70B800::drawLoadIcon(albw::Object70B800::sInstance);
    m1B8 = nullptr;
}

// 0x0014B788: the bottom screen. What still waits to be captured after it is dropped.
void TaskRender::slot60() {
    using albw::display::RenderSingleton;
    using albw::effect::EffectHolder;
    m1B8 = m1B4;
    if (!m210) {
        RenderSingleton* const scene = RenderSingleton::sInstance;
        if (!(m218[2] & 1))
            RenderSingleton::drawLayer0(scene, 2);
        takeCaptures(0, 2);
        if (!m211 && !(m218[2] & 2))
            albw::Object70B800::drawSceneBottom(albw::Object70B800::sInstance);
        if (!(m218[2] & 2))
            RenderSingleton::drawLayer2(scene, 2);
        if (!(m218[0] & 4))
            EffectHolder::draw(EffectHolder::sInstance, 3, true);
        takeCaptures(1, 2);
        m1D0 = 0;
        m1CC = 0;
    }
    if (!(m218[2] & 0x20))
        albw::FaderSet::draw(faderSet, {2, m1B8});
    albw::FaderSet::drawCovers(faderSet, m1B8, false);
    albw::Object70B800::drawHomeSign(albw::Object70B800::sInstance);
    m1B8 = nullptr;
}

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

// 0x0014B188
void TaskRender::startScene() {
    albw::display::RenderSingleton* const s = albw::display::RenderSingleton::sInstance;
    if (!s)   // FIX (A)
        albw::originalFaults(0x001323A8, "no render singleton: its +0x2C1E cleared at null");
    s->start();
}

// 0x0014CEA4
void TaskRender::endScene() {
    const albw::effect::EffectHolder* effects = albw::effect::EffectHolder::sInstance;
    if (!effects)
        albw::originalFaults(0x003F7D70, "no effect holder: its system is read through null");
    if (!effects->system)
        albw::originalFaults(0x001104A0, "no effect system: its lists are cleared through null");
    effects->system->clear();
    if (!sInstance)
        albw::originalFaults(0x0014CEC8, "no render task: its words are cleared through null");
    sInstance->m214 = 0;
    for (uint32_t& w : sInstance->m218)
        w = 0;
}

// 0x0014B1D4
void TaskRender::leaveOut(bool out, bool more) {
    const auto set = [out](uint32_t& w, uint32_t bit) { w = out ? w | bit : w & ~bit; };
    for (uint32_t& w : m218)
        set(w, 1);
    if (!more)
        return;
    set(m214, 4);
    for (uint32_t& w : m218)
        set(w, 4);
}

// 0x0014B370
void TaskRender::endFrame() {
    if (albw::display::Holder2C3034* const holder = albw::display::Holder2C3034::sInstance)
        holder->endFrame();
    if (albw::Object70BB18::sInstance && !m210)
        albw::Object70BB18::sInstance->turnTable();   // 0x0016B6A4
    if (faderSet)
        faderSet->endFrame();
    if (albw::Object70B800* const ui = albw::Object70B800::sInstance)
        ui->endFrame();
}

void TaskRender::pushCapture(const CaptureRequest& request) {
    if (m1D0 >= m1C8)
        return;
    int32_t at = m1D0++ + m1CC;
    if (at >= m1C8)
        at -= m1C8;
    captures[at] = request;
}

}  // namespace sead
