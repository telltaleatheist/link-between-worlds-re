// sead's tasks as the framework's run makes them: the argument that describes a task, and the first task, "NullFader"
// (docs/native-objects.md, "The framework's run"). The binary has no type names: TaskBase, Task and TaskCreateArg are
// sead's names (not in this binary), matched by layout; the classes the game adds carry their string or address.
#ifndef ALBW_GAME_SEAD_TASK_H
#define ALBW_GAME_SEAD_TASK_H

#include <cstdint>

#include "game/sead/delegate_event.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/method_tree.h"
#include "game/sead/safe_string.h"

namespace sead {

class Heap;
class Task;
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
    Task* fader = nullptr;           // +0x64: the fader that makes the request itself (0x0049DBDC), or none
    TaskBase* from = nullptr;        // +0x68: the task its fader fades from, which dies for the new one (0x0049D884)
    TaskBase** result = nullptr;     // +0x6C: where the task made is stored, if anywhere
    TaskEvent::Slot* linked = nullptr;   // +0x70: a slot told of the task once it runs, or none
    int32_t m74 = -1;                // +0x74
    uint8_t m78 = 1;                 // +0x78
    void (*callback)(TaskBase*) = nullptr;   // +0x7C: called with the task made, once it is ready to prepare
};

// What names a task's class: a kind and, by it, a number (1), a factory (2) or a text (3).
struct TaskClassId {
    uint8_t kind = 0;                    // +0x00
    void* (*factory)(void*) = nullptr;   // +0x04: of the kinds 1 and 3, the number or the text in its place
    // 0x004A1688: the same kind, 1 to 3, and the same number, factory or text.
    bool isEqual(const TaskClassId& other) const;
};

// What a fader tells the scene tasks it fades between (slot +0x38; vtable 0x006F7E00, the kind at +0x04).
struct TaskFadeEvent {
    uint8_t kind;   // 0: shown again; 1: hidden; 2: shown; 3: the fade from it starts; 4: it is over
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

    // The task manager's calls into the task, by vtable slot. sead::TaskBase leaves +0x10 to +0x18 and +0x3C to +0x48
    // pure (0x00100ABB, the pure-virtual stop); the rest do nothing unless named.
    virtual void pauseCalc(bool pause);   // +0x10
    virtual void pauseDraw(bool pause);   // +0x14
    virtual void prepare();               // +0x28: 0x0049FA74, run by the Prepare Thread (0x0049E3C8)
    virtual void enterCommon();           // +0x2C: 0x0049F7D4, when the task starts (state 4)
    virtual void enter();                 // +0x30: 0x0049FA6C
    virtual void exit();                  // +0x34: 0x0049FA68, when the task is destroyed (state 7)
    virtual void onFade(const TaskFadeEvent&) {}   // +0x38: 0x0049FA70, nothing
    virtual void attachCalc();            // +0x3C
    virtual void attachDraw();            // +0x40
    virtual void detachCalc();            // +0x44: when the task dies (state 6)
    virtual void detachDraw();            // +0x48
    virtual void pauseTree(bool pause);   // +0x18: its nodes and those under them paused, or let run
    // +0x50: the task's method tree node for `which` (sead's getMethodTreeNode), pure in sead's TaskBase.
    virtual MethodTreeNode* getMethodTreeNode(int32_t which);
    // 0x0049F8C4: its two attaches (slots +0x3C and +0x40).
    void attach();
    // 0x0049F9C8: the task's heap in root heap `index` (the first when there are fewer root heaps), when it has one
    // and it is not adjusted yet: marked, given a block of `size` bytes first when `size` is not 0, adjusted, and the
    // block freed.
    void adjustHeap(int32_t index, uint32_t size);
    // 0x0049F734: adjustHeap under the manager's lock for the root heap it runs in (+0x58), with no block first.
    void adjustOwnHeap();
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

// sead::Task (vtable 0x006F554C while it is built): a task that fades from one scene task to the next, made by
// 0x0048E140. Its calc steps the change (docs/render-task.md, "A fader's calc").
class Task : public TaskBase {
public:
    static constexpr uint32_t kMakeState = 5;

    // 0x0048E140
    Task(const MakeArg& arg, TaskMgr* mgr, const char* name_, uint32_t address3ds, const void* parameter = nullptr);

    uint8_t state = kMakeState;   // +0x6C
    TaskBase* m70 = nullptr;      // +0x70: the task faded from
    TaskCreateArg createArg;      // +0x74: the request it makes
    TaskBase* mF4 = nullptr;      // +0xF4: the task faded to, once it is made
    TaskSlot<Task> holder;        // +0xF8: told of that task
    MethodTreeNode prepareNode;   // +0x134: its method is the task's virtual function at +0x60 (prepareDelegate)
    MethodTreeNode calcNode;      // +0x184: its method is the member function 0x0048DD08 (calcDelegate)
    int32_t m1D4 = 0;             // +0x1D4: the step it is at
    int32_t m1D8 = 0x1E;          // +0x1D8: the last step of the fade out
    int32_t m1DC = 0x1F;          // +0x1DC: the last step of the wait after it
    int32_t m1E0 = 0x3D;          // +0x1E0: the last step of the fade in
    float m1E4 = 0.0f;            // +0x1E4: how much is covered, 1 all
    uint8_t m1E8 = 0;             // +0x1E8: the task faded to is there
    uint8_t m1E9 = 0;             // +0x1E9: 0 idle, 1 fading out, 2 waiting, 3 fading in

    // +0x10 (0x0048E0B0): the prepare node's pause flag, 1 when `pause`.
    void pauseCalc(bool pause) override;
    // +0x18 (0x0048D8CC): the prepare node's tree paused, or let run. Not ported: stops the program.
    void pauseTree(bool pause) override;
    // +0x30 (0x0048DCD0): +0x1E9 cleared, then the task's detaches (+0x44, +0x48).
    void enter() override;
    // +0x3C (0x0048D960): the calc node under the manager's node at +0x130, the prepare node in the method tree as kind
    // 1, its pause flag cleared.
    void attachCalc() override;
    // +0x44 (0x0048D9C8): the prepare node out of its tree (0x00490C38).
    void detachCalc() override;
    // +0x50 (0x0048DB9C): the prepare node for 0 and 1, else none.
    MethodTreeNode* getMethodTreeNode(int32_t which) override;

    // +0x58 (0x0048DD04: nothing): the fader's own part of each step it counts.
    virtual void onCount() {}
    // +0x5C (0x0048D8C8: nothing): the fader itself told as it goes on: 2 the fade out's first step, 3 it is over, 0
    // the fade in starts, 1 it is over.
    virtual void onStep(const int32_t&) {}
    // 0x0048D9D0, under the manager's lock: when idle, `arg` kept and its task asked for, the screen covered at once
    // (state 2) and this task attached; false when it is not idle or the manager's pool is full.
    bool request(const TaskCreateArg& arg);
    // 0x0048DAB4, under the manager's lock: when idle, the fade out from `task` started (state 1): that task moved to
    // state 5, its +0x30 bit 0 set and told (slot +0x38, 3), `arg` kept for when the screen is covered, and this task
    // attached; false when it is not idle or the task is in state 5 already.
    bool requestFrom(TaskBase* task, const TaskCreateArg& arg);

    // The nodes' delegates (the 3DS keeps each inside its node, +0x2C).
    virtual void prepareMethod();   // vtable slot +0x60: 0x0048DBB0: the step counted, each frame
    void calc();                    // 0x0048DD08
    void taskMade(TaskBase* task);  // 0x0048D934, the holder's: `task` is the one to fade to, its +0x30 bit 0 set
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
    MethodTreeNode* getMethodTreeNode(int32_t) override { return nullptr; }   // +0x50: 0x0048E8D0
};

}  // namespace sead

#endif
