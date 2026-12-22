// sead's tasks, decompiled by hand (task.h).
#include "game/sead/task.h"

#include <cstdio>

#include "game/common/not_ported.h"
#include "game/sead/framework.h"
#include "game/sead/heap.h"
#include "game/sead/task_mgr.h"

namespace sead {

// 0x0048DBB0. The step is counted past its limits too: calc() is what stops it.
void Task::prepareMethod() {
    switch (m1E9) {
    case 1:
        m1E4 = m1D8 > 0 ? float(m1D4) / float(int32_t(uint32_t(m1D8) + 1)) : 0.0f;
        if (m1D4 == 0)
            onStep(2);
        onCount();
        break;
    case 2:
        onCount();
        m1E4 = 1.0f;
        break;
    case 3:
        onCount();
        if (m1E0 != m1DC)
            m1E4 = 1.0f - float(int32_t(uint32_t(m1D4) - uint32_t(m1DC))) / float(int32_t(uint32_t(m1E0) - uint32_t(m1DC)));
        break;
    default:
        return;
    }
    m1D4 = int32_t(uint32_t(m1D4) + 1);
}

namespace {

TaskBase* parentOf(TaskBase* task) {
    TreeNode* p = task->treeNode.parent;
    return p ? static_cast<TTreeNode<TaskBase*>*>(p)->data : nullptr;
}

TaskBase* there(TaskBase* task, uint32_t at, const char* what) {
    if (!task)
        albw::originalFaults(at, what);
    return task;
}

constexpr const char* kNoOld = "no task to fade from: it is read through null";
constexpr const char* kNoNew = "no task to fade to: its vtable is read through null";

}  // namespace

// 0x0048DD08
void Task::calc() {
    switch (m1E9) {
    case 3: {
        if (m1D4 <= m1E0)
            return;
        onStep(1);
        m1D4 = m1E0 + 1;
        m1E9 = 0;
        detachCalc();
        detachDraw();
        if (m70)
            m70->m30 &= ~1u;
        if (mF4)
            mF4->m30 &= ~1u;
        return;
    }
    case 2:
        if (m1D4 <= m1DC)
            return;
        m1D4 = m1DC + 1;
        if (!m1E8)
            return;
        if (state == 1)
            there(mF4, 0x0048E06C, kNoNew)->onFade({4});
        onStep(0);
        m1E9 = 3;
        return;
    case 1:
        break;
    default:
        return;
    }
    if (m1D4 <= m1D8)
        return;
    m1D4 = m1D8 + 1;
    CriticalSection& lock = taskMgr->cs;
    if (!lock.tryLock())   // 0x003CD8E0
        return;
    onStep(3);
    m1E9 = 2;
    switch (state) {
    case 1:   // the old task killed before the new one is asked for
        taskMgr->cs.lock();
        taskMgr->killTask(there(m70, 0x0049D790, kNoOld));
        m70 = nullptr;
        taskMgr->addCreateRequest(createArg, &holder);
        taskMgr->cs.unlock();
        break;
    case 2:   // both are there: the old one paused, the new one let run
        there(m70, 0x0048DF60, kNoOld)->pauseCalc(true);
        m70->pauseDraw(true);
        there(mF4, 0x0048DF88, kNoNew)->pauseCalc(false);
        mF4->pauseDraw(false);
        m70->onFade({1});
        mF4->onFade({2});
        m1E8 = 1;
        break;
    case 3:
        there(m70, 0x0048DFF8, kNoOld)->pauseCalc(true);
        m70->pauseDraw(true);
        break;
    case 4: {   // back to the task the old one was made under
        TaskBase* back = parentOf(there(m70, 0x0048DE50, kNoOld));
        taskMgr->killTask(m70);
        if (mF4) {
            while (mF4 != back) {
                there(back, 0x0049D790, "the task to go back to is not above the old one: null is killed");
                // The original reads the parent of the task it has just killed, whose links the kill clears; a kill
                // that does nothing (state 7 already) leaves them.
                TaskBase* above = back->m60 == 7 ? parentOf(back) : nullptr;
                taskMgr->killTask(back);
                back = above;
            }
        }
        there(back, 0x0048DEB4, "the old task has no parent: its vtable is read through null")->pauseCalc(false);
        back->pauseDraw(false);
        back->onFade({0});
        m1E8 = 1;
        break;
    }
    default:
        break;
    }
    lock.unlock();
}

// 0x0048D934
void Task::taskMade(TaskBase* task) {
    mF4 = task;
    task->m30 |= 1;
    if (state == 0 || state == 1 || state == 3)
        m1E8 = 1;
}

// 0x0048D9D0. The original looks at the state again to kill the old task, as the calc does; it has just set it to 0.
bool Task::request(const TaskCreateArg& arg) {
    CriticalSection& lock = taskMgr->cs;
    lock.lock();
    if (m1E9 != 0) {
        lock.unlock();
        return false;
    }
    state = 0;
    createArg = arg;
    lock.lock();
    const bool asked = taskMgr->addCreateRequest(createArg, &holder);
    lock.unlock();
    if (asked) {
        m70 = nullptr;
        m1D4 = m1D8;
        m1E9 = 2;
        m1E8 = 0;
        m1E4 = 1.0f;
        attach();
    }
    lock.unlock();
    return asked;
}
// 0x0048DAB4
bool Task::requestFrom(TaskBase* task, const TaskCreateArg& arg) {
    CriticalSection& lock = taskMgr->cs;
    lock.lock();
    bool started = false;
    if (m1E9 == 0) {
        state = 1;
        if (taskMgr->changeTaskState(task, 5)) {
            m70 = task;
            task->m30 |= 1;
            task->onFade({3});
            createArg = arg;   // 0x00110D44
            m1D4 = 0;
            m1E9 = 1;
            m1E8 = 0;
            m1E4 = 0.0f;
            attach();
            started = true;
        }
    }
    lock.unlock();
    return started;
}

// 0x004A1688, inlined again in 0x0049E254
bool TaskClassId::isEqual(const TaskClassId& other) const {
    if (kind != other.kind)
        return false;
    if (kind == 1 || kind == 2)
        return factory == other.factory;
    if (kind == 3)
        return SafeString(reinterpret_cast<const char*>(factory))
            .isEqual(SafeString(reinterpret_cast<const char*>(other.factory)));
    return false;
}

void Task::pauseTree(bool) { albw::notPorted(0x0048D8CC); }
void TaskBase::pauseTree(bool) { albw::notPorted(0x00109630); }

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

// 0x0049F8C4
void TaskBase::attach() {
    attachCalc();
    attachDraw();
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

// 0x0049F734
void TaskBase::adjustOwnHeap() {
    taskMgr->cs.lock();
    adjustHeap(made.heapIndex, 0);
    taskMgr->cs.unlock();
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
      holder(address3ds + 0xF8, this, &Task::taskMade),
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
