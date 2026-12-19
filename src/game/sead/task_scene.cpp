// The game's own tasks above sead::TaskBase, decompiled by hand (task_scene.h).
#include "game/sead/task_scene.h"

#include <new>

#include "game/common/not_ported.h"
#include "game/effect/effect_holder.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/viewport.h"
#include "game/sead/framework.h"
#include "game/sead/heap.h"
#include "game/sound/audio_mgr.h"
#include "game/sead/task_mgr.h"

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

void Task48D088::slot58() { albw::notPorted(0x0048D018); }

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

void Task4900D0::slot58() { albw::notPorted(0x0048FF78); }
void Task4900D0::slot5C() { albw::notPorted(0x0048FF80); }
void Task4900D0::slot60() { albw::notPorted(0x0048FF7C); }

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

TaskRoot::TaskRoot(const TaskFactoryArg& arg, uint32_t address3ds) : Task105C7C(arg, "TaskRoot", address3ds) {}

void TaskRoot::prepare() { albw::notPorted(0x004ECA48); }
void TaskRoot::enter() { albw::notPorted(0x004ECA20); }
void TaskRoot::slot58() { albw::notPorted(0x004EC9F8); }

// 0x0049FE74
Task49FE74::Task49FE74(const TaskFactoryArg& arg, const char* name_, uint32_t address3ds)
    : Task4900D0(arg, name_, address3ds), node3(nullptr, address3ds + 0x15C) {
    node3.setPauseFlag(3);
    setUpNode(node3, &delegate3, name_);
}

void Task49FE74::slot5C() { albw::notPorted(0x0049FDEC); }
void Task49FE74::slot68() { albw::notPorted(0x0049FDFC); }

TaskRender* TaskRender::sInstance = nullptr;

// 0x0014CEE4
TaskRender::TaskRender(const TaskFactoryArg& arg, uint32_t address3ds) : Task49FE74(arg, "TaskRender", address3ds) {}

void AudioTask::pauseCalc(bool) { albw::notPorted(0x0048D01C); }
void AudioTask::pauseDraw(bool) { albw::notPorted(0x0048D084); }
void AudioTask::prepare() { albw::sound::AudioMgr::prepareTask(m2C); }
void AudioTask::enter() { albw::notPorted(0x004A0818); }
void AudioTask::exit() { albw::notPorted(0x004A07FC); }
void AudioTask::attachCalc() { albw::notPorted(0x0048CF74); }
void AudioTask::attachDraw() { albw::notPorted(0x0048D000); }
void AudioTask::detachCalc() { albw::notPorted(0x00490C30); }
void AudioTask::detachDraw() { albw::notPorted(0x0048D004); }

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

// 0x0014BDE0, up to the render manager's load of the default shader (0x00505094 stops at the resource root's load).
void TaskRender::prepare() {
    using namespace albw::display;
    m224 = 0;
    if (made.heaps[0])
        HeapMgr::setCurrentHeap_(made.heaps[0]);   // put back at the prepare's end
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
    albw::notPorted(0x00272570);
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
