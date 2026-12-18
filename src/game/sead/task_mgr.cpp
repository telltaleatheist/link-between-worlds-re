// sead::TaskMgr, decompiled by hand (task_mgr.h).
#include "game/sead/task_mgr.h"

#include <cstddef>
#include <cstring>
#include <new>

#include "game/common/not_ported.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "game/sdk/ctr_host.h"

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
    entry->task = nullptr;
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

namespace {

// The task out of the manager's list it is in, if any (inlined in 0x0049DA04 and 0x0049D0D8).
void leaveList(TaskBase* task) {
    if (ListImpl* list = task->mgrNode.list) {
        task->mgrNode.list = nullptr;
        list->erase(&task->mgrNode);
    }
}

}  // namespace

// 0x0049E3C8
void TaskMgr::prepareThreadMain(Thread*, MessageQueue::Element) {
    TaskBase* task = nullptr;
    cs.lock();
    if (lists[0].front() != lists[0].end())
        task = static_cast<TListMember<TaskBase>*>(lists[0].front())->data;
    cs.unlock();
    if (task) {
        Heap* own = task->made.heaps[task->made.heapIndex];
        Heap* previous = own ? HeapMgr::setCurrentHeap_(own) : nullptr;
        task->prepare();
        // The task's request: the first in the pool's list made for it.
        if (!pool)
            albw::originalFaults(0x0049E43C, "no pool of requests");
        TaskCreateRequest* request = nullptr;
        if (pool->requests.count > 0) {
            for (ListNode* n = pool->requests.front(); n && n != pool->requests.end(); n = n->next) {
                TaskCreateRequest* r = reinterpret_cast<TaskCreateRequest*>(
                    reinterpret_cast<char*>(n) - offsetof(TaskCreateRequest, node));
                if (r->task == task) {
                    request = r;
                    break;
                }
            }
        }
        for (int32_t i = 0; i < HeapMgr::sRootHeaps.count; ++i) {
            if (!request)
                albw::originalFaults(0x0049E4AC, "no request for the task: the original reads its heap sizes through a "
                                                 "null pointer");
            const TaskCreateArgEntry& entry = request->arg.entries[i];
            if (entry.bytes[0] != 0)
                task->adjustHeap(i, entry.words[3]);
        }
        changeTaskState(task, 2);
        if (own)
            HeapMgr::setCurrentHeap_(previous);
    }
    nn::os::SleepThread(0);   // 0x00106388: a yield
}

// 0x0049DA04
bool TaskMgr::changeTaskState(TaskBase* task, int32_t state) {
    cs.lock();
    bool changed = false;
    if (task->m60 != state) {
        switch (state) {
        case 1:
            if (task->m60 != 0)
                break;
            task->m60 = 1;
            insertTask(lists[0], task);
            changed = !prepareThread || prepareThread->sendMessage(1, MessageQueue::BlockType::NoBlocking);
            break;
        case 2:
            task->m60 = 2;
            leaveList(task);
            changed = true;
            break;
        case 4:
            task->m60 = 4;
            leaveList(task);
            insertTask(lists[2], task);
            if (ResourceMgr* resources = ResourceMgr::instance())
                resources->processList1C();
            task->enterCommon();
            changed = true;
            break;
        case 5:
            task->m60 = 5;
            changed = true;
            break;
        case 6:
            if (task->m60 != 4)
                break;
            task->m60 = 6;
            task->detachCalc();
            task->detachDraw();
            insertTask(lists[5], task);
            changed = true;
            break;
        case 7:
            task->exit();
            task->m60 = 7;
            leaveList(task);
            changed = true;
            break;
        default:   // 0, 3 and anything past 7 (the jump table at 0x0049DA3C)
            break;
        }
    }
    cs.unlock();
    return changed;
}

// 0x0049D0D8
void TaskMgr::insertTask(ListImpl& list, TaskBase* task) {
    cs.lock();
    leaveList(task);   // 0x0049D140 and 0x0049D19C look again: it has just left
    for (ListNode* n = list.front(); n != list.end(); n = n->next) {
        TaskBase* other = static_cast<TListMember<TaskBase>*>(n)->data;
        if (other->m61 < task->m61) {
            ListImpl* theirs = other->mgrNode.list;
            task->mgrNode.list = theirs;
            other->mgrNode.insertFront_(&task->mgrNode);
            ++theirs->count;
            cs.unlock();
            return;
        }
    }
    task->mgrNode.list = &list;
    list.startEnd.insertFront_(&task->mgrNode);
    ++list.count;
    cs.unlock();
}

// 0x0049D83C
void TaskMgr::destroyTask(TaskBase*) { albw::notPorted(0x0049D83C); }

// 0x0049E064
void TaskMgr::makePrepareThreadAndFirstTask() {
    Heap* heap = heaps[heapIndex];

    // The Prepare Thread: its block first, then its delegate, then the thread (queue, stack and OS object after).
    void* threadBlock = allocFromHeap(DelegateThread::k3dsSize, heap, 4, sizeof(DelegateThread));
    DelegateThread* thread = nullptr;
    if (threadBlock) {
        using PrepareDelegate = Delegate2<TaskMgr, Thread*, MessageQueue::Element>;
        PrepareDelegate* delegate = albw::game_new_in<PrepareDelegate>(heap, 4, this, &TaskMgr::prepareThreadMain);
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
    TaskBase::MakeArg made;
    made.heaps[0] = heap;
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
