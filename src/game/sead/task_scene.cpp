// The game's own tasks above sead::TaskBase, decompiled by hand (task_scene.h).
#include "game/sead/task_scene.h"

#include <new>

#include "game/common/not_ported.h"
#include "game/sead/heap.h"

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
AudioParts gAudioParts;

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
    if (gAudioParts.first)
        AudioParts::takeDown();
    if (isInstance)
        sInstance = nullptr;
}

// 0x0049E800
void AudioParts::takeDown() {
    if (!gAudioParts.second)
        return;
    AudioPart* b = gAudioParts.second;
    gAudioParts.second = nullptr;
    b->slot0();
    if (gAudioParts.first)
        gAudioParts.first->slot8();
    gAudioParts.first = nullptr;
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
void AudioTask::prepare() { albw::notPorted(0x004A081C); }
void AudioTask::enter() { albw::notPorted(0x004A0818); }
void AudioTask::exit() { albw::notPorted(0x004A07FC); }
void AudioTask::attachCalc() { albw::notPorted(0x0048CF74); }
void AudioTask::attachDraw() { albw::notPorted(0x0048D000); }
void AudioTask::detachCalc() { albw::notPorted(0x00490C30); }
void AudioTask::detachDraw() { albw::notPorted(0x0048D004); }

void TaskRender::pauseCalc(bool) { albw::notPorted(0x0048FF84); }
void TaskRender::pauseDraw(bool) { albw::notPorted(0x0049FE00); }
void TaskRender::prepare() { albw::notPorted(0x0014BDE0); }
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
