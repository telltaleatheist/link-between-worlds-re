// sead::TaskMgr as the framework's run makes it (0x0049CE98, 0x0049E510): the manager of the game's tasks, its lists,
// a heap per root heap for its tasks, the Prepare Thread and the first task (docs/native-objects.md, "The framework's
// run"). The binary has no type names: TaskMgr is sead's name (not in this binary), matched by layout.
#ifndef ALBW_GAME_SEAD_TASK_MGR_H
#define ALBW_GAME_SEAD_TASK_MGR_H

#include <cstdint>

#include "game/sead/critical_section.h"
#include "game/sead/list.h"
#include "game/sead/method_tree.h"
#include "game/sead/task.h"
#include "game/sead/thread.h"

namespace sead {

class Framework;
class Heap;

// A request to make a task kept until the manager's Prepare Thread takes it (0x9C bytes, from the pool; vtable
// 0x006F550C at +0x84).
struct TaskCreateRequest {
    TaskCreateRequest* freeNext;   // +0x00: the next free one while it is in the pool
    TaskBase* task = nullptr;      // +0x00 as well, once the request's task is made (0x0049CEC8)
    TaskCreateArg arg;             // +0x04
    TaskEvent event;               // +0x84: its slots are told of the task once it runs
    ListNode node;                 // +0x94: its place in the pool's list of requests
};

// The pool of requests (0x18 bytes, made by 0x0049E064): the list of requests made, then the free ones.
struct TaskCreateRequestPool {
    static constexpr uint32_t k3dsSize = 0x18;
    ListImpl requests;                       // +0x00
    TaskCreateRequest* freeHead = nullptr;   // +0x0C
    TaskCreateRequest* buffer = nullptr;     // +0x10: the array of `capacity` requests
    int32_t capacity = 0;                    // +0x14
};

class TaskMgr {
public:
    static constexpr uint32_t k3dsSize = 0x180;
    static constexpr int32_t kMaxRootHeaps = 4;
    static const char kEmptyName[1];   // 0x0049E724: the empty text of the node at +0x130

    // What 0x004A12E0 builds for the manager's maker, 0x18 bytes (kept at +0x118).
    struct InitializeArg {
        uint32_t poolSize = 0x20;       // +0x00: requests in the pool
        uint32_t stackSize = 0x8000;    // +0x04: the Prepare Thread's stack
        int32_t priority = -1;          // +0x08: its priority, or -1 for 0x11
        const TaskCreateArg* createArg = nullptr;   // +0x0C: the first task's argument (on main's stack)
        Heap* heap = nullptr;           // +0x10: where the manager is made
        Framework* framework = nullptr; // +0x14
    };

    // 0x0049CE98: the manager made in arg.heap, aligned to 4; null when there is no room.
    static TaskMgr* create(const InitializeArg& arg);

    // 0x0049E510
    TaskMgr(const InitializeArg& arg, uint32_t address3ds);
    virtual ~TaskMgr() = default;   // vtable 0x006F7610
    TaskMgr(const TaskMgr&) = delete;
    TaskMgr& operator=(const TaskMgr&) = delete;

    // 0x0049DC40: `arg` copied into a free request of the pool, which joins the list of requests; `slot` and the
    // argument's own slot (+0x70), when there are, connected to it. False when the pool is full.
    bool addCreateRequest(const TaskCreateArg& arg, TaskEvent::Slot* slot = nullptr);
    // 0x0049DBDC, under the lock: the request made by the argument's fader (0x0048D9D0) when it names one, else added.
    bool requestTask(const TaskCreateArg& arg);
    // 0x0049D884, under the lock: the fade from the argument's task (+0x68) started by its fader (+0x64), or by the
    // manager's own when it names none; false when a fade has that task already (its +0x30 bit 0) or the fader will not.
    bool requestTaskFrom(const TaskCreateArg& arg);
    // 0x0049E254, under the lock: the first task running (state 4, list 2) of the class `id` names, or null.
    TaskBase* findTask(const TaskClassId& id);
    // 0x0049E3C8, the Prepare Thread's delegate (each message): the first task of list 0 prepared in its own heap,
    // each of its root heaps its request asks for adjusted, the task moved to state 2; then the thread yields.
    void prepareThreadMain(Thread* thread, MessageQueue::Element message);
    // 0x0049DA04: the task moved to `state` under the lock, with what each state does on the way in (into a list,
    // the Prepare Thread told, the task's own calls); false when it was in that state already, the move is not one
    // the state allows, or the Prepare Thread refused the message.
    bool changeTaskState(TaskBase* task, int32_t state);
    // 0x0049D0D8: the task out of its list and into `list`, before the first task of a lower priority (+0x61).
    void insertTask(ListImpl& list, TaskBase* task);
    // 0x0049D4A8: a task made as `arg` says, in the heaps it asks for, under the lock, its heaps named after it, prepared
    // in its own heap, moved to state 2 and then 4, and stored where the argument says. Null when its factory makes
    // none.
    TaskBase* createTask(const TaskCreateArg& arg);
    // 0x0049CEC8: the heaps for each root heap `arg` asks for, made in `made` (+0x00, +0x14 the index of the heap it
    // runs in); none where it asks for none or its parent has none there.
    void makeTaskHeaps(TaskBase::MakeArg& made, const TaskCreateArg& arg);
    // 0x0049D3D8 with 0x0057D87C: the task made by the argument's factory in the heap of `made`'s index, its kind and
    // factory, its priority and its place under its parent kept.
    TaskBase* makeTask(const TaskCreateArg& arg, const TaskBase::MakeArg& made);
    // 0x0049D774: the task and, first, all below it moved to state 7, their heaps destroyed (the tasks live in them).
    void killTask(TaskBase* task);
    // 0x0049D83C: the task killed, when the method tree's lock can be taken without waiting. That lock is not held
    // afterwards: the function releases it, held or not.
    void destroyTask(TaskBase* task);
    // 0x0049D1E8 (into 0x0049D1EC), when the manager's lock can be had at once: the first request of the pool moved one
    // step. With no task yet, its task made in the heaps it asks for, the heaps named after it, the task moved to state
    // 1 (the Prepare Thread is told). With its task prepared (state 2), the task moved to state 4 and stored where the
    // argument says, and the request back among the pool's free ones. Otherwise nothing.
    void beforeCalc();
    // 0x0049D8E0 (into 0x0049D8E4): node +0x130 called; then, when the lock can be had at once, each task of list 3
    // whose kill was asked (+0x30 bit 1) and that canDestroy allows moved to state 6, and each task of list 5 detached
    // and killed (the list read again each time).
    void afterCalc();
    // 0x0049D060, under the lock: true when the task's +0x30 has bits 1 and 2, it is in state 4 and it has no child
    // left. With a first child it asks again of that child; while that answers true it asks again, of the same child
    // (the original reads no next child), so such a tree never answers (docs/native-objects.md, "The wait for the first
    // task").
    bool canDestroy(TaskBase* task);

    CriticalSection cs;       // +0x04
    Framework* framework;     // +0x20
    DelegateThread* prepareThread = nullptr;   // +0x24: "Prepare Thread"
    NullFaderTask* nullFader = nullptr;        // +0x28
    ListImpl lists[6];        // +0x2C, +0x38, +0x44, +0x50, +0x5C, +0x68: empty
    Heap* heaps[kMaxRootHeaps] = {};   // +0x74: one in each root heap, "sead::TaskMgr"
    uint32_t m84 = 0;         // +0x84
    int32_t heapIndex = 0;    // +0x88: the heap the Prepare Thread and the first task are made in
    TaskCreateRequestPool* pool = nullptr;   // +0x8C
    uint32_t poolSize;        // +0x90
    TaskBase* m94 = nullptr;  // +0x94: where the first task's argument says its task is stored
    TaskCreateArg createArg;  // +0x98: a copy of the first task's argument
    InitializeArg initArg;    // +0x118
    MethodTreeNode node130;   // +0x130: no lock, no method, an empty name
    uint32_t address3ds_;     // not in the original: this manager's 3DS address

private:
    void makePrepareThreadAndFirstTask();   // 0x0049E064
};

}  // namespace sead

#endif
