// sead's tasks, decompiled by hand (task.h).
#include "game/sead/task.h"

#include <cstdio>

#include "game/common/not_ported.h"
#include "game/sead/framework.h"
#include "game/sead/heap.h"
#include "game/sead/task_mgr.h"

namespace sead {

// 0x0048E140 inlines it: the IDisposer, the list head pointing at itself, the delegate.
TaskDelegateHolder::TaskDelegateHolder(Task* task, uint32_t address3ds)
    : IDisposer(address3ds), self18(this), delegate(task, &Task::holderFunction) {}

void Task::prepareMethod() { albw::notPorted(0x0048DBB0); }
void Task::calc() { albw::notPorted(0x0048DD08); }
void Task::holderFunction() { albw::notPorted(0x0048D934); }
// 0x0048E0B0
void Task::pauseCalc(bool pause) { prepareNode.setPauseFlag(pause ? 1 : 0); }

// 0x0048DCD0
void Task::enter() {
    m1E9 = 0;
    detachCalc();
    detachDraw();
}

// 0x0048D960
void Task::attachCalc() {
    taskMgr->node130.attachChild(&calcNode);                              // 0x00490A18
    taskMgr->framework->methodTreeMgr->attachMethod(1, &prepareNode);   // 0x0049F9B0
    prepareNode.setPauseFlag(0);
}

// 0x0048D9C8
void Task::detachCalc() { prepareNode.detachAll(); }

// 0x0048DB9C
MethodTreeNode* Task::getMethodTreeNode(int32_t which) { return which == 0 || which == 1 ? &prepareNode : nullptr; }

namespace {

[[noreturn]] void pureVirtual(const char* slot) {
    char line[96];
    std::snprintf(line, sizeof line, "the game stopped: sead::TaskBase's pure virtual function (slot %s) was called", slot);
    albw::stopProgram(albw::kExitGameStopped, line);
}

}  // namespace

// 0x00109868
TaskBase::TaskBase(const MakeArg& arg, TaskMgr* mgr, const char* name_, uint32_t address3ds, const void* parameter)
    : IDisposer(address3ds), name(name_), m2C(parameter), made(arg), taskMgr(mgr) {
    treeNode.data = this;
}

void TaskBase::pauseCalc(bool) { pureVirtual("+0x10"); }
void TaskBase::pauseDraw(bool) { pureVirtual("+0x14"); }
void TaskBase::prepare() {}   // 0x0049FA74
void TaskBase::enter() {}     // 0x0049FA6C
void TaskBase::exit() {}      // 0x0049FA68
void TaskBase::attachCalc() { pureVirtual("+0x3C"); }
void TaskBase::attachDraw() { pureVirtual("+0x40"); }
void TaskBase::detachCalc() { pureVirtual("+0x44"); }
void TaskBase::detachDraw() { pureVirtual("+0x48"); }
MethodTreeNode* TaskBase::getMethodTreeNode(int32_t) { pureVirtual("+0x50"); }

// 0x0049F7D4
void TaskBase::enterCommon() {
    attachCalc();
    attachDraw();
    pauseCalc(false);
    pauseDraw(false);
    enter();
}

// 0x0049F9C8
void TaskBase::adjustHeap(int32_t index, uint32_t size) {
    Heap* heap = static_cast<uint32_t>(HeapMgr::sRootHeaps.count) > static_cast<uint32_t>(index) ? made.heaps[index]
                                                                                                : made.heaps[0];
    if (!heap || made.heapAdjusted[index] == 1)
        return;
    made.heapAdjusted[index] = 1;
    void* block = size != 0 ? heap->tryAlloc(size, 4, size) : nullptr;   // slot +0x18
    heap->adjust();                                                 // slot +0x14
    if (block)
        heap->free(block);                                          // slot +0x1C
}

// 0x0049F838
void TaskBase::adjustAllHeaps() {
    CriticalSection& lock = taskMgr->cs;
    lock.lock();
    const int32_t count = HeapMgr::sRootHeaps.count;
    for (int32_t i = 0; i < count; ++i) {
        Heap* heap = made.heaps[i];
        if (!heap)
            continue;
        if (made.heapAdjusted[i] != 1) {
            made.heapAdjusted[i] = 1;
            heap->adjust();   // slot +0x14
        }
    }
    lock.unlock();
}

// 0x0049CEC8's array, as the factories read it (0x006887E8): the heap its index names.
Heap* TaskBase::MakeArg::heapForIndex() const {
    if (heapIndex != 0)
        albw::originalFaults(0x006887F4, "a task made in the second or a later root heap: the heap's entry is what the stack held");
    return heaps[0];
}

// 0x0049FAD8
TaskBase::~TaskBase() {
    if (taskMgr) {
        while (TreeNode* c = treeNode.child)
            taskMgr->destroyTask(static_cast<TTreeNode<TaskBase*>*>(c)->data);   // 0x0049D83C
    }
    m60 = 7;
    treeNode.clearChildren();
    if (ListImpl* l = mgrNode.list) {
        mgrNode.list = nullptr;
        mgrNode.erase_();
        --l->count;
    }
}

// 0x0048E140. The two method tree nodes join the heap holding the task, after the delegate holder, as the original
// makes them; each gets the task's lock-free state (no lock), then the methods and the pause flag below.
Task::Task(const MakeArg& arg, TaskMgr* mgr, const char* name_, uint32_t address3ds, const void* parameter)
    : TaskBase(arg, mgr, name_, address3ds, parameter),
      holder(this, address3ds + 0xF8),
      prepareNode(nullptr, address3ds + 0x134),
      calcNode(nullptr, address3ds + 0x184) {
    prepareNode.name = SafeString(name_);
    prepareNode.setPauseFlag(3);
    prepareNode.lock();
    prepareNode.method = &prepareDelegate;
    prepareNode.unlock();
    calcNode.lock();
    calcNode.method = &calcDelegate;
    calcNode.unlock();
    calcNode.name = SafeString("calcCore_");   // 0x0048E38C
}

// 0x0048E8DC: Task, then its last three words zeroed
NullFaderTask::NullFaderTask(const MakeArg& arg, TaskMgr* mgr, uint32_t address3ds, const void* parameter)
    : Task(arg, mgr, "NullFaderTask", address3ds, parameter) {   // the text at 0x0048E904
    m1D8 = 0;
    m1DC = 0;
    m1E0 = 0;
}

}  // namespace sead
