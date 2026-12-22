// sead's tasks as the framework's run makes them: the argument that describes a task, and the first task, "NullFader"
// (docs/native-objects.md, "The framework's run"). The binary has no type names: TaskBase, Task and TaskCreateArg are
// sead's names (not in this binary), matched by layout; the classes the game adds carry their string or address.
#ifndef ALBW_GAME_SEAD_TASK_H
#define ALBW_GAME_SEAD_TASK_H

#include <cstdint>

#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/method_tree.h"
#include "game/sead/safe_string.h"

namespace sead {

class Heap;
class TaskBase;
class TaskMgr;

// One of TaskCreateArg's four entries (0x14 bytes; 0x00105C38): what to make of the task's heap in one root heap
// (0x0049CEC8): zeros, which leaves it to the task's parent or to the manager's heap with a heap of all that is free.
struct TaskCreateArgEntry {
    Heap* parentHeap = nullptr;   // +0x00: the heap it is made in, or the parent's or the manager's heap in that root
    uint32_t size = 0;            // +0x04: its size; 0 with `reserve` set means all that is free less `reserve`
    uint32_t reserve = 0;         // +0x08
    uint32_t adjustSize = 0;      // +0x0C: the block 0x0049F9C8 asks for before it shrinks the heap (0: none)
    uint8_t adjust = 0;           // +0x10: the heap is shrunk once the task is prepared
    uint8_t fromTop = 0;          // +0x11: made from the top of its parent (the direction -1)
    uint8_t none = 0;             // +0x12: no heap in this root heap
};

// What describes a task to make, 0x80 bytes (0x0049FA78 sets it empty). The word at +0x6C holds, in a copy kept by the
// task manager, the 3DS address of a word of the manager's.
struct TaskCreateArg {
    TaskCreateArg() = default;   // 0x0049FA78
    uint8_t m00 = 0;                 // +0x00: the word's other three bytes are what memory held
    void* (*factory)(void*) = nullptr;   // +0x04: makes the task (host pointer)
    TaskCreateArgEntry entries[4];   // +0x08
    int32_t heapIndex = 0;           // +0x58: the root heap whose heap the task runs in (0x0049CEC8, 0x0049F920)
    TaskBase* parent = nullptr;      // +0x5C: the task this one is made under, or none
    const void* parameter = nullptr; // +0x60: the word the factory is given: a number, or an object (0x00588054)
    uint32_t m64 = 0;                // +0x64
    uint32_t m68 = 0;                // +0x68
    TaskBase** result = nullptr;     // +0x6C: where the task made is stored, if anywhere
    const void* linked = nullptr;    // +0x70: an object whose tasks the new one is told of; not ported (0x0049D5F8)
    int32_t m74 = -1;                // +0x74
    uint8_t m78 = 1;                 // +0x78
    void (*callback)(TaskBase*) = nullptr;   // +0x7C: called with the task made, once it is ready to prepare
};

// A delegate holder in a task (+0xF8 of a Task, vtable 0x006F54FC, 0x3C bytes): an IDisposer, a list head, and a
// delegate (vtable 0x006F7C08) for a member function of the task.
class Task;

class TaskDelegateHolder : public IDisposer {
public:
    // 0x0048E140, inlined: it joins the heap holding it.
    TaskDelegateHolder(Task* task, uint32_t address3ds);

    uint32_t m10 = 0;             // +0x10
    uint32_t m14 = 0;             // +0x14
    TaskDelegateHolder* self18;   // +0x18: itself
    uint32_t m1C = 0;             // +0x1C
    // +0x20 points at the delegate (+0x24..+0x33): the task's member function 0x0048D934.
    Delegate<Task> delegate;
    uint8_t m38 = 0;              // +0x38
};

// sead::TaskBase (vtable 0x006F78DC while it is built): a node of the task tree and its name, made by 0x00109868.
class TaskBase : public IDisposer {
public:
    // What the task is made in and from (copied to +0x44): a heap in each root heap, of which the maker gives the
    // first and leaves the other three as its stack held them (here zero); the flags 0x0049F9C8 sets; the index of
    // the heap the task runs in.
    struct MakeArg {
        Heap* heaps[4] = {};          // +0x00
        uint8_t heapAdjusted[4] = {}; // +0x10
        int32_t heapIndex = 0;        // +0x14
        // The heap the task's factory makes it in (0x0049CEC8's one heap per root heap, the word at +0x14 telling
        // which). Only the first is ever filled in the start-up; another index reads what the stack held.
        Heap* heapForIndex() const;
    };

    // 0x00109868: `name` is the SafeString's text, `parameter` the word kept at +0x2C.
    TaskBase(const MakeArg& arg, TaskMgr* mgr, const char* name_, uint32_t address3ds, const void* parameter = nullptr);
    // 0x0049FAD8: its children are destroyed by the manager, its state set to 7, its tree links cleared, and it leaves
    // the manager's list it is on.
    ~TaskBase() override;

    // The task manager's calls into the task, by vtable slot. sead::TaskBase leaves +0x10, +0x14 and +0x3C to +0x48
    // pure (0x00100ABB, the pure-virtual stop); the rest do nothing unless named.
    virtual void pauseCalc(bool pause);   // +0x10
    virtual void pauseDraw(bool pause);   // +0x14
    virtual void prepare();               // +0x28: 0x0049FA74, run by the Prepare Thread (0x0049E3C8)
    virtual void enterCommon();           // +0x2C: 0x0049F7D4, when the task starts (state 4)
    virtual void enter();                 // +0x30: 0x0049FA6C
    virtual void exit();                  // +0x34: 0x0049FA68, when the task is destroyed (state 7)
    virtual void attachCalc();            // +0x3C
    virtual void attachDraw();            // +0x40
    virtual void detachCalc();            // +0x44: when the task dies (state 6)
    virtual void detachDraw();            // +0x48
    // +0x50: the task's method tree node for `which` (sead's getMethodTreeNode), pure in sead's TaskBase.
    virtual MethodTreeNode* getMethodTreeNode(int32_t which);
    // 0x0049F9C8: the task's heap in root heap `index` (the first when there are fewer root heaps), when it has one
    // and it is not adjusted yet: marked, given a block of `size` bytes first when `size` is not 0, adjusted, and the
    // block freed.
    void adjustHeap(int32_t index, uint32_t size);
    // 0x0049F838: each of its heaps not adjusted yet marked and adjusted, under the manager's lock.
    void adjustAllHeaps();

    TTreeNode<TaskBase*> treeNode;   // +0x10: its data (+0x20) is the task itself
    SafeString name;                 // +0x24
    const void* m2C = nullptr;       // +0x2C: the word its factory was given
    uint32_t m30 = 0;                // +0x30
    TListMember<TaskBase> mgrNode{this};   // +0x34: its place in one of the manager's lists (data +0x3C, list +0x40)
    MakeArg made;                    // +0x44
    TaskMgr* taskMgr;                // +0x5C
    uint8_t m60 = 0;                 // +0x60: its state as the manager keeps it (0x0049DA04)
    uint8_t m61 = 1;                 // +0x61: its priority in the manager's lists (higher first)
    uint32_t m64 = 0;                // +0x64: the argument's kind (0x0049D3D8 copies its first eight bytes here)
    bool kindKept = false;           // that copy was made: all of the word is written, not only its byte
    void* (*factory)(void*) = nullptr;   // +0x68: and its factory
};

// What a task's factory is given (0x0049D3D8 builds it on its stack): the heaps' array, the manager and the word the
// task keeps at +0x2C.
struct TaskFactoryArg {
    const TaskBase::MakeArg* make;   // +0x00
    TaskMgr* mgr;                    // +0x04
    const void* parameter;           // +0x08
};

// sead::Task (vtable 0x006F554C while it is built): a task with its create argument, a delegate holder and two method
// tree nodes, made by 0x0048E140.
class Task : public TaskBase {
public:
    static constexpr uint32_t kMakeState = 5;

    // 0x0048E140
    Task(const MakeArg& arg, TaskMgr* mgr, const char* name_, uint32_t address3ds, const void* parameter = nullptr);

    uint8_t state = kMakeState;   // +0x6C
    uint32_t m70 = 0;             // +0x70
    TaskCreateArg createArg;      // +0x74
    uint32_t mF4 = 0;             // +0xF4
    TaskDelegateHolder holder;    // +0xF8
    MethodTreeNode prepareNode;   // +0x134: its method is the task's virtual function at +0x60 (prepareDelegate)
    MethodTreeNode calcNode;      // +0x184: its method is the member function 0x0048DD08 (calcDelegate)
    uint32_t m1D4 = 0;            // +0x1D4
    uint32_t m1D8 = 0x1E;         // +0x1D8
    uint32_t m1DC = 0x1F;         // +0x1DC
    uint32_t m1E0 = 0x3D;         // +0x1E0
    float m1E4 = 0.0f;            // +0x1E4
    uint8_t m1E8 = 0;             // +0x1E8
    uint8_t m1E9 = 0;             // +0x1E9

    // +0x10 (0x0048E0B0): the prepare node's pause flag, 1 when `pause`.
    void pauseCalc(bool pause) override;
    // +0x30 (0x0048DCD0): +0x1E9 cleared, then the task's detaches (+0x44, +0x48).
    void enter() override;
    // +0x3C (0x0048D960): the calc node under the manager's node at +0x130, the prepare node in the method tree as kind
    // 1, its pause flag cleared.
    void attachCalc() override;
    // +0x44 (0x0048D9C8): the prepare node out of its tree (0x00490C38).
    void detachCalc() override;
    // +0x50 (0x0048DB9C): the prepare node for 0 and 1, else none.
    MethodTreeNode* getMethodTreeNode(int32_t which) override;

    // The nodes' delegates (the 3DS keeps each inside its node, +0x2C): the original's functions are not ported, so
    // calling one stops the program.
    virtual void prepareMethod();   // vtable slot +0x60: 0x0048DBB0
    void calc();                    // 0x0048DD08
    void holderFunction();          // 0x0048D934
    Delegate<Task> prepareDelegate{this, &Task::prepareMethod};
    Delegate<Task> calcDelegate{this, &Task::calc};
};

// "NullFaderTask" (vtable 0x006F5654, 0x1EC bytes; the name's text is at 0x0048E904): the task the task manager's
// Prepare Thread starts with. Its name is later set to "NullFader" (0x0049E248) and its +0x60 byte to 4.
class NullFaderTask : public Task {
public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    // 0x0048E8DC
    NullFaderTask(const MakeArg& arg, TaskMgr* mgr, uint32_t address3ds, const void* parameter = nullptr);
    void pauseDraw(bool) override {}   // +0x14: 0x0048E8D8, nothing
    void attachDraw() override {}      // +0x40: 0x0048E8C8, nothing
    void detachDraw() override {}      // +0x48: 0x0048E8CC, nothing
};

}  // namespace sead

#endif
