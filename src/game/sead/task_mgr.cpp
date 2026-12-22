// sead::TaskMgr, decompiled by hand (task_mgr.h).
#include "game/sead/task_mgr.h"

#include <cstddef>
#include <cstring>
#include <new>

#include "game/common/not_ported.h"
#include "game/sead/exp_heap.h"
#include "game/sead/framework.h"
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
    createArg.result = &m94;
    createArg.fader = nullptr;
    cs.lock();
    addCreateRequest(createArg);
    cs.unlock();
}

// 0x0049DC40
bool TaskMgr::addCreateRequest(const TaskCreateArg& arg, TaskEvent::Slot* slot) {
    cs.lock();
    TaskCreateRequestPool* p = pool;
    if (p->requests.count >= p->capacity) {
        cs.unlock();
        return false;
    }
    TaskCreateRequest* entry = p->freeHead;
    if (!entry)
        albw::originalFaults(0x0010F1E4, "no free request though the count says there is one: its node is linked at 0x94");
    p->freeHead = entry->freeNext;
    entry->freeNext = nullptr;
    entry->task = nullptr;
    new (&entry->arg) TaskCreateArg();   // 0x0049FA78
    new (&entry->event) TaskEvent();
    new (&entry->node) ListNode();
    p->requests.pushBack(&entry->node);
    entry->arg = arg;
    if (slot)
        entry->event.connect(slot);
    if (arg.linked)
        entry->event.connect(arg.linked);
    cs.unlock();
    return true;
}

// 0x0049DBDC
bool TaskMgr::requestTask(const TaskCreateArg& arg) {
    cs.lock();
    const bool asked = arg.fader ? arg.fader->request(arg) : addCreateRequest(arg);
    cs.unlock();
    return asked;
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
            if (entry.adjust != 0)
                task->adjustHeap(i, entry.adjustSize);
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

// 0x0049D884
bool TaskMgr::requestTaskFrom(const TaskCreateArg& arg) {
    cs.lock();
    if (!arg.from)
        albw::originalFaults(0x0049D8A4, "no task to fade from: its +0x30 is read through null");
    bool started = false;
    if (!(arg.from->m30 & 1)) {
        Task* fader = arg.fader ? arg.fader : nullFader;
        if (!fader)
            albw::originalFaults(0x0048DAC0, "no fader and no null fader: its manager is read through null");
        started = fader->requestFrom(arg.from, arg);
    }
    cs.unlock();
    return started;
}

// 0x0049E254
TaskBase* TaskMgr::findTask(const TaskClassId& id) {
    cs.lock();
    TaskBase* found = nullptr;
    for (ListNode* n = lists[2].front(); n != lists[2].end(); n = n->next) {
        TaskBase* t = static_cast<TListMember<TaskBase>*>(n)->data;
        if (t->m60 != 4)
            continue;
        TaskClassId own;
        own.kind = static_cast<uint8_t>(t->m64);
        own.factory = t->factory;
        if (own.isEqual(id)) {
            found = t;
            break;
        }
    }
    cs.unlock();
    return found;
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

// 0x0049CEC8
void TaskMgr::makeTaskHeaps(TaskBase::MakeArg& made, const TaskCreateArg& arg) {
    made.heapIndex = arg.heapIndex;
    cs.lock();
    const int32_t count = HeapMgr::sRootHeaps.count;
    for (int32_t i = 0; i < count; ++i) {
        const TaskCreateArgEntry& e = arg.entries[i];
        if (e.none) {
            made.heaps[i] = nullptr;
            continue;
        }
        Heap* parent = e.parentHeap;
        if (!parent)
            parent = arg.parent ? arg.parent->made.heaps[i] : heaps[i];
        if (!parent) {
            made.heaps[i] = nullptr;
            continue;
        }
        const int32_t direction = e.fromTop ? -1 : 1;
        Heap* heap = nullptr;
        if (e.reserve == 0 || e.size != 0) {
            heap = ExpHeap::create(e.size, "TaskHeap", parent, direction, false);   // 0x0010B954
        } else {
            const uint32_t free = parent->getMaxAllocatableSize(4);   // slot +0x3C
            if (e.reserve < free)
                heap = ExpHeap::create(free - e.reserve, "TaskHeap", parent, direction, false);
        }
        made.heaps[i] = heap;
    }
    cs.unlock();
}

namespace {

// The word the index names in the array of heaps (0x0049D410, 0x0049D55C): the heaps of the root heaps there are, then
// what the stack held. Only an index below four is read here.
Heap* heapAt(const TaskBase::MakeArg& made, int32_t index) {
    if (uint32_t(index) >= 4)
        albw::originalFaults(0x0049D410, "a heap index past the four heaps: the original reads the array's other words as a heap");
    return made.heaps[index];
}

// 0x0057D87C: what makes a task from its argument by its kind: 2 calls the factory; 1 and 3 call a handler in
// 0x00716650 and +4, which nothing in the binary sets (only a static initializer writes that struct's +8 and +0xC), so
// they make none.
TaskBase* makeByKind(const TaskCreateArg& arg, TaskFactoryArg& ctx) {
    if (arg.m00 == 2) {
        if (!arg.factory)
            albw::originalFaults(0x00000000, "kind 2 with no factory: the original calls address 0");
        return static_cast<TaskBase*>(arg.factory(&ctx));
    }
    return nullptr;
}

}  // namespace

// 0x0049D3D8
TaskBase* TaskMgr::makeTask(const TaskCreateArg& arg, const TaskBase::MakeArg& made) {
    cs.lock();
    TaskBase* task;
    {
        ScopedCurrentHeapSetter current(heapAt(made, made.heapIndex));
        TaskFactoryArg ctx{&made, this, arg.parameter};
        task = makeByKind(arg, ctx);
    }
    if (!task)
        albw::originalFaults(0x0049D460, "no task made: the original writes its kind and factory at +0x64 through null");
    task->m64 = arg.m00;
    task->kindKept = true;
    task->factory = arg.factory;
    task->m61 = arg.m78;
    if (arg.parent)
        arg.parent->treeNode.pushBackChild(&task->treeNode);   // 0x0049FBC4
    cs.unlock();
    return task;
}

// 0x0049D4A8
TaskBase* TaskMgr::createTask(const TaskCreateArg& arg) {
    cs.lock();
    // FIX (A): the original's array (0x0049D4A8's frame) keeps what the stack held in the words for root heaps past the count; ours are zero (docs/fixes.md)
    TaskBase::MakeArg made;
    makeTaskHeaps(made, arg);
    TaskBase* task = makeTask(arg, made);
    const int32_t count = HeapMgr::sRootHeaps.count;
    if (count > 0 && !task)
        albw::originalFaults(0x0049D508, "no task made: the original reads its heaps through null");
    for (int32_t i = 0; i < count; ++i)
        if (Heap* heap = task->made.heaps[i])
            heap->name = task->name.cstr();   // +0x14: the heap named after its task
    if (arg.callback)
        arg.callback(task);
    task->m60 = 1;
    {
        ScopedCurrentHeapSetter current(heapAt(made, made.heapIndex));
        task->prepare();   // slot +0x28
    }
    for (int32_t i = 0; i < count; ++i)
        if (arg.entries[i].adjust != 0)
            task->adjustHeap(i, arg.entries[i].adjustSize);
    changeTaskState(task, 2);
    changeTaskState(task, 4);
    if (arg.linked) {   // an event of its own on the stack, for the argument's slot alone
        TaskEvent event;
        event.connect(arg.linked);
        event.fire(task);
        event.disconnectAll();
    }
    if (arg.result)
        *arg.result = task;
    cs.unlock();
    return task;
}

// 0x0049D774
void TaskMgr::killTask(TaskBase* task) {
    cs.lock();
    while (TreeNode* c = task->treeNode.child)
        killTask(static_cast<TTreeNode<TaskBase*>*>(c)->data);
    if (changeTaskState(task, 7)) {
        task->treeNode.clearChildren();   // 0x0049FCE8
        Heap* own[kMaxRootHeaps];
        for (int32_t i = 0; i < kMaxRootHeaps; ++i)
            own[i] = task->made.heaps[i];
        const int32_t count = HeapMgr::sRootHeaps.count;
        for (int32_t i = 0; i < count; ++i)
            if (own[i])
                own[i]->destroy();   // slot +0x10: the task is in it
    }
    cs.unlock();
}

// 0x0049D83C
void TaskMgr::destroyTask(TaskBase* task) {
    CriticalSection& tree = framework->methodTreeMgr->cs;
    if (tree.cs.TryEnter()) {   // 0x003CD8E0
        killTask(task);
        tree.unlock();
    }
}

// 0x0049D1EC
void TaskMgr::beforeCalc() {
    if (!cs.tryLock())
        return;
    TaskCreateRequestPool* p = pool;
    if (!p)
        albw::originalFaults(0x0049D20C, "no pool of requests: its count is read through a null pointer");
    TaskCreateRequest* request = nullptr;
    if (p->requests.count > 0) {
        if (ListNode* f = p->requests.front())
            request = reinterpret_cast<TaskCreateRequest*>(reinterpret_cast<char*>(f) -
                                                           offsetof(TaskCreateRequest, node));
    }
    if (request) {
        TaskBase* task = request->task;
        if (!task) {
            // FIX (A): the original's array (0x0049D1EC's frame) keeps what the stack held in the words for root heaps
            // past the count, as 0x0049D4A8's does (docs/fixes.md); ours are zero
            TaskBase::MakeArg made;
            makeTaskHeaps(made, request->arg);
            task = makeTask(request->arg, made);
            const int32_t count = HeapMgr::sRootHeaps.count;
            if (count > 0 && !task)
                albw::originalFaults(0x0049D2A0, "no task made: the original reads its heaps through null");
            for (int32_t i = 0; i < count; ++i)
                if (Heap* heap = task->made.heaps[i])
                    heap->name = task->name.cstr();   // +0x14: the heap named after its task
            request->task = task;
            changeTaskState(task, 1);
        } else if (task->m60 == 2) {
            changeTaskState(task, 4);
            if (request->arg.result)
                *request->arg.result = task;
            request->event.fire(task);
            p->requests.erase(&request->node);   // 0x0010F1F8, then the count
            request->event.disconnectAll();
            request->task = nullptr;   // the word at +0x00 is the free list's link from here (see TaskCreateRequest)
            request->freeNext = p->freeHead;
            p->freeHead = request;
        }
    }
    cs.unlock();
}

// 0x0049D8E4
void TaskMgr::afterCalc() {
    node130.call();   // 0x00490B60
    if (!cs.tryLock())
        return;
    for (ListNode* n = lists[2].front(); n != lists[2].end();) {   // +0x44: the running tasks (state 4)
        TaskBase* task = static_cast<TListMember<TaskBase>*>(n)->data;
        n = n->next;
        if (!(task->m30 & 2))
            continue;
        if (canDestroy(task))   // inlined: the same lock taken and let go around the same test
            changeTaskState(task, 6);
    }
    while (lists[5].front() != lists[5].end()) {
        TaskBase* task = static_cast<TListMember<TaskBase>*>(lists[5].front())->data;
        task->detachCalc();            // slot +0x44
        task->detachDraw();            // slot +0x48
        task->treeNode.clearChildren();   // 0x0049FCE8
        killTask(task);                // 0x0049D774
    }
    cs.unlock();
}

// 0x0049D060
bool TaskMgr::canDestroy(TaskBase* task) {
    cs.lock();
    if ((task->m30 & 2) && (task->m30 & 4) && task->m60 == 4) {
        for (;;) {
            TreeNode* child = task->treeNode.child;
            if (!child) {
                cs.unlock();
                return true;
            }
            if (!canDestroy(static_cast<TTreeNode<TaskBase*>*>(child)->data))
                break;
        }
    }
    cs.unlock();
    return false;
}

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
