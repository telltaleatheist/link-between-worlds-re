// sead's tasks, decompiled by hand (task.h).
#include "game/sead/task.h"

namespace sead {

// 0x0048E140 inlines it: the IDisposer, the list head pointing at itself, the delegate.
TaskDelegateHolder::TaskDelegateHolder(void* task, uint32_t function3ds, uint32_t address3ds)
    : IDisposer(address3ds), self18(this), delegate{task, function3ds} {}

// 0x00109868
TaskBase::TaskBase(const MakeArg& arg, TaskMgr* mgr, const char* name_, uint32_t address3ds)
    : IDisposer(address3ds), name(name_), self3C(this), made(arg), taskMgr(mgr) {
    treeNode.data = this;
}

// 0x0048E140. The two method tree nodes join the heap holding the task, after the delegate holder, as the original
// makes them; each gets the task's lock-free state (no lock), then the methods and the pause flag below.
Task::Task(const MakeArg& arg, TaskMgr* mgr, const char* name_, uint32_t address3ds)
    : TaskBase(arg, mgr, name_, address3ds),
      holder(this, 0x0048D934, address3ds + 0xF8),
      prepareNode(nullptr, address3ds + 0x134),
      calcNode(nullptr, address3ds + 0x184) {
    prepareNode.name = SafeString(name_);
    prepareNode.setPauseFlag(3);
    prepareNode.lock();
    prepareNode.method = {MethodDelegate::kMemberVtable3ds, this, 0x60, 1};
    prepareNode.unlock();
    calcNode.lock();
    calcNode.method = {MethodDelegate::kMemberVtable3ds, this, 0x0048DD08, 0};
    calcNode.unlock();
    calcNode.name = SafeString("calcCore_");   // 0x0048E38C
}

// 0x0048E8DC: Task, then its last three words zeroed
NullFaderTask::NullFaderTask(const MakeArg& arg, TaskMgr* mgr, uint32_t address3ds)
    : Task(arg, mgr, "NullFaderTask", address3ds) {   // the text at 0x0048E904
    m1D8 = 0;
    m1DC = 0;
    m1E0 = 0;
}

}  // namespace sead
