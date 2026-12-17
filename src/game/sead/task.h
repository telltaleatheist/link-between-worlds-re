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
class TaskMgr;

// One of TaskCreateArg's four entries (0x14 bytes; 0x00105C38): zeros.
struct TaskCreateArgEntry {
    uint32_t words[4] = {};   // +0x00
    uint8_t bytes[3] = {};    // +0x10
};

// What describes a task to make, 0x80 bytes (0x0049FA78 sets it empty). The word at +0x6C holds, in a copy kept by the
// task manager, the 3DS address of a word of the manager's.
struct TaskCreateArg {
    TaskCreateArg() = default;   // 0x0049FA78
    uint8_t m00 = 0;                 // +0x00: the word's other three bytes are what memory held
    void* (*factory)(void*) = nullptr;   // +0x04: makes the task (host pointer)
    TaskCreateArgEntry entries[4];   // +0x08
    uint32_t m58[7] = {};            // +0x58
    int32_t m74 = -1;                // +0x74
    uint8_t m78 = 1;                 // +0x78
    uint32_t m7C = 0;                // +0x7C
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
    // What the task is made in and from: the heap, three words of the maker's stack the original leaves as they were
    // (here zero), and two zeros.
    struct MakeArg {
        Heap* heap;
        uint32_t stackResidue[3] = {};
        uint32_t zero10 = 0;
        uint32_t zero14 = 0;
    };

    // 0x00109868: `name` is the SafeString's text, `parameter` the word kept at +0x2C.
    TaskBase(const MakeArg& arg, TaskMgr* mgr, const char* name_, uint32_t address3ds);

    TTreeNode<TaskBase*> treeNode;   // +0x10: its data (+0x20) is the task itself
    SafeString name;                 // +0x24
    uint32_t m2C = 0;                // +0x2C
    uint32_t m30 = 0;                // +0x30
    uint32_t m34 = 0;                // +0x34
    uint32_t m38 = 0;                // +0x38
    TaskBase* self3C;                // +0x3C: itself
    uint32_t m40 = 0;                // +0x40
    MakeArg made;                    // +0x44: the six words
    TaskMgr* taskMgr;                // +0x5C
    uint8_t m60 = 0;                 // +0x60
    uint8_t m61 = 1;                 // +0x61
    uint8_t m64 = 0;                 // +0x64
    uint32_t m68 = 0;                // +0x68
};

// sead::Task (vtable 0x006F554C while it is built): a task with its create argument, a delegate holder and two method
// tree nodes, made by 0x0048E140.
class Task : public TaskBase {
public:
    static constexpr uint32_t kMakeState = 5;

    // 0x0048E140
    Task(const MakeArg& arg, TaskMgr* mgr, const char* name_, uint32_t address3ds);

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

    // The nodes' delegates (the 3DS keeps each inside its node, +0x2C): the original's functions are not ported, so
    // calling one stops the program.
    virtual void prepare();   // vtable slot +0x60: 0x0048DBB0
    void calc();              // 0x0048DD08
    void holderFunction();    // 0x0048D934
    Delegate<Task> prepareDelegate{this, &Task::prepare};
    Delegate<Task> calcDelegate{this, &Task::calc};
};

// "NullFaderTask" (vtable 0x006F5654, 0x1EC bytes; the name's text is at 0x0048E904): the task the task manager's
// Prepare Thread starts with. Its name is later set to "NullFader" (0x0049E248) and its +0x60 byte to 4.
class NullFaderTask : public Task {
public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    // 0x0048E8DC
    NullFaderTask(const MakeArg& arg, TaskMgr* mgr, uint32_t address3ds);
};

}  // namespace sead

#endif
