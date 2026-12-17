// sead::TaskMgr, decompiled by hand (task_mgr.h).
#include "game/sead/task_mgr.h"

#include <cstring>
#include <new>

#include "game/common/not_ported.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"

namespace sead {

const char TaskMgr::kEmptyName[1] = {0};   // 0x0049E724

// 0x0049CE98
TaskMgr* TaskMgr::create(const InitializeArg& arg) {
    void* block = allocFromHeap(k3dsSize, arg.heap, 4, sizeof(TaskMgr));
    if (!block)
        return nullptr;
    return new (block) TaskMgr(arg, Heap::address3ds(block));
}

// 0x0049E510
TaskMgr::TaskMgr(const InitializeArg& arg, uint32_t address3ds)
    : cs(address3ds + 0x04),
      framework(arg.framework),
      poolSize(arg.poolSize),
      initArg(arg),
      node130(nullptr, address3ds + 0x130),
      address3ds_(address3ds) {
    createArg = *arg.createArg;
    node130.name = SafeString(kEmptyName);   // 0x0049E724, not the shared one at 0x0010971C
    const int32_t rootCount = HeapMgr::sRootHeaps.count;
    if (rootCount > kMaxRootHeaps)
        albw::originalFaults(0x0049E684, "more root heaps than the manager's four slots: the original writes past +0x84");
    for (int32_t i = 0; i < rootCount; ++i)
        heaps[i] = ExpHeap::create(0, "sead::TaskMgr", HeapMgr::sRootHeaps.items[i], 1, false);   // 0x0049E73C
    makePrepareThreadAndFirstTask();
    createArg.m78 = 1;
    createArg.m58[5] = address3ds + 0x94;
    createArg.m58[3] = 0;
    cs.lock();
    addCreateRequest(createArg);
    cs.unlock();
}

// 0x0049DC40, the path the constructor takes: no parent request (the third argument), none linked from the argument
// (+0x70 is 0).
bool TaskMgr::addCreateRequest(const TaskCreateArg& arg) {
    cs.lock();
    TaskCreateRequestPool* p = pool;
    if (p->requests.count >= p->capacity) {
        cs.unlock();
        return false;
    }
    TaskCreateRequest* entry = p->freeHead;
    if (!entry)
        albw::originalFaults(0x0049DCBC, "the pool is short of a free request though its count says otherwise");
    p->freeHead = entry->freeNext;
    entry->freeNext = nullptr;
    new (&entry->arg) TaskCreateArg();   // 0x0049FA78
    new (&entry->children) ListImpl();
    new (&entry->node) ListNode();
    p->requests.pushBack(&entry->node);
    entry->arg = arg;
    if (arg.m58[6] != 0)
        albw::notPorted(0x0049DD80);   // a request linked from the argument: not reached in the start-up
    cs.unlock();
    return true;
}

// 0x0049E3C8
void TaskMgr::prepareThreadMain() { albw::notPorted(0x0049E3C8); }

// 0x0049E064
void TaskMgr::makePrepareThreadAndFirstTask() {
    Heap* heap = heaps[heapIndex];

    // The Prepare Thread: its block first, then its delegate, then the thread (queue, stack and OS object after).
    void* threadBlock = allocFromHeap(DelegateThread::k3dsSize, heap, 4, sizeof(DelegateThread));
    DelegateThread* thread = nullptr;
    if (threadBlock) {
        Delegate<TaskMgr>* delegate = albw::game_new_in<Delegate<TaskMgr>>(heap, 4, this, &TaskMgr::prepareThreadMain);
        Thread::Params params;
        params.priority = initArg.priority == -1 ? 0x11 : initArg.priority;
        params.flag6C = 0;
        params.value70 = 0x7FFFFFFF;
        params.stackSize = initArg.stackSize;
        params.queueSize = 0x20;
        thread = new (threadBlock) DelegateThread("Prepare Thread", delegate, heap, params, Heap::address3ds(threadBlock));
    }
    prepareThread = thread;
    if (!thread)
        albw::originalFaults(0x0049E11C, "no room for the Prepare Thread: the original starts it through a null pointer");
    thread->start();

    // The first task.
    TaskBase::MakeArg made{heap};
    void* taskBlock = allocFromHeap(NullFaderTask::k3dsSize, heap, 4, sizeof(NullFaderTask));
    nullFader = taskBlock ? new (taskBlock) NullFaderTask(made, this, Heap::address3ds(taskBlock)) : nullptr;
    if (!nullFader)
        albw::originalFaults(0x0049E15C, "no room for the first task: the original writes through a null pointer");
    nullFader->name = SafeString("NullFader");   // 0x0049E248
    nullFader->m60 = 4;

    // The pool of requests.
    void* poolBlock = allocFromHeap(TaskCreateRequestPool::k3dsSize, heap, 4, sizeof(TaskCreateRequestPool));
    TaskCreateRequestPool* made_pool = poolBlock ? new (poolBlock) TaskCreateRequestPool() : nullptr;
    if (made_pool && static_cast<int32_t>(poolSize) > 0) {
        const uint32_t n = poolSize;
        void* buffer = allocFromHeap(0x9C * n, heap, 4, sizeof(TaskCreateRequest) * n);
        if (buffer) {
            TaskCreateRequest* requests = static_cast<TaskCreateRequest*>(buffer);
            for (uint32_t i = 0; i + 1 < n; ++i)
                requests[i].freeNext = &requests[i + 1];
            requests[n - 1].freeNext = nullptr;
            made_pool->freeHead = requests;
            made_pool->buffer = requests;
            made_pool->capacity = static_cast<int32_t>(n);
        }
    }
    pool = made_pool;
}

}  // namespace sead
