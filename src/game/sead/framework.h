// sead's framework as the start-up makes it: the static start-up that builds the heap tree and the managers, and the
// framework object's constructors (docs/native-objects.md, "The start-up"). The binary has no type names: sead's names
// are used where its layout matches sead's; the two classes between sead's and the game's carry their addresses.
#ifndef ALBW_GAME_SEAD_FRAMEWORK_H
#define ALBW_GAME_SEAD_FRAMEWORK_H

#include <cstdint>

#include "game/sead/list.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace albw {
class GxAllocator;
namespace display {
class ScreenTarget;
}
}

namespace sead {

class Arena;
class Heap;
class TaskBase;
class MethodTreeMgr;
struct TaskCreateArg;
class TaskMgr;

// sead::Framework (vtable 0x006F7DB0).
class Framework {
public:
    // What the start-up is given (0x00103210 makes one: 48 MB, no arena; main then sets the device memory's size).
    struct InitializeArg {
        uint32_t heapSize = 0x3000000;   // +0x00
        Arena* arena = nullptr;          // +0x04
    };

    // 0x0010CDB8: the root heap, the thread manager and the main thread in "sead::ThreadMgr", and the global random
    // generator in the root heap.
    static void initialize(const InitializeArg& arg);

    Framework();   // 0x0010DA3C
    virtual ~Framework() = default;
    Framework(const Framework&) = delete;
    Framework& operator=(const Framework&) = delete;

    uint8_t m04 = 0;            // +0x04
    uint32_t m08 = 0;           // +0x08
    // +0x0C: the 3DS address of a read-only object at 0x006F551C (zero but for 0x00688A58 at +0x10); nothing in the
    // start-up reads it.
    uint32_t m0C = 0x006F551C;
    ListImpl list10;            // +0x10
    TaskMgr* taskMgr = nullptr;                 // +0x1C: made by the run
    MethodTreeMgr* methodTreeMgr = nullptr;     // +0x20: made by the run's slot +0x30
    Heap* methodTreeHeap = nullptr;             // +0x24: "sead::MethodTreeMgr", shrunk to what the manager holds
};

// sead::GameFramework (vtable 0x006F55C8).
class GameFramework : public Framework {
public:
    // 0x0010B480: Framework::initialize, then "sead::SystemManagers" in the root heap's free space, and inside it
    // "sead::ResourceMgr" and "sead::FileDeviceMgr" with their managers, each heap shrunk to what it holds.
    static void initialize(const InitializeArg& arg);

    GameFramework();   // 0x0010CA4C

    uint8_t m28 = 0;            // +0x28
    SafeString s2C;             // +0x2C
    SafeString s34;             // +0x34
    SafeString s3C;             // +0x3C
    uint32_t m44 = 0;           // +0x44
    void (*m48)(int32_t);       // +0x48: callback10D3D0

    // 0x0010D3D0: the display state's lock (the object at 0x00715160) taken with a flag (0x0010E0E0), let go without
    // (0x0010E15C).
    static void callback10D3D0(int32_t enter);
    uint32_t m4C = 0;           // +0x4C
};

// The 0x48 bytes 0x0010BF5C sets up at +0xD4 of the framework: two parts, each pointing at the whole (+0x20 and +0x3C),
// with the 3DS top screen's 240 by 400 pixels. The name is ours.
struct ScreenSetup {
    ScreenSetup();   // 0x0010BF5C

    uint32_t m00 = 0;           // +0x00
    uint8_t m04 = 0;            // +0x04
    uint8_t m05 = 0;            // +0x05
    int32_t m08 = 0xF0;         // +0x08
    int32_t m0C = 0x190;        // +0x0C
    float m10 = 0.0f;           // +0x10
    float m14 = 0.0f;           // +0x14
    float m18 = 0.0f;           // +0x18
    float m1C = 0.0f;           // +0x1C
    ScreenSetup* m20;           // +0x20
    uint32_t m24 = 0;           // +0x24
    uint8_t m28 = 3;            // +0x28
    int32_t m2C = 0xF0;         // +0x2C
    int32_t m30 = 0x190;        // +0x30
    float m34 = 1.0f;           // +0x34
    uint8_t m38 = 0;            // +0x38
    ScreenSetup* m3C;           // +0x3C
    int32_t m40 = 0xF0;         // +0x40
    int32_t m44 = 0x190;        // +0x44
};

// sead::GameFrameworkCtr (vtable 0x006F6D28): holds a copy of what it was made with.
class GameFrameworkCtr : public GameFramework {
public:
    // Its default values are what the constructor inlined in main (0x00100F68) writes before main sets its own.
    struct CreateArg {
        int32_t m00 = 0x100;            // +0x00
        int32_t m04 = 0x1A0;            // +0x04
        int32_t m08 = 0x100;            // +0x08
        int32_t m0C = 0x140;            // +0x0C
        uint32_t m10 = 0;               // +0x10
        uint32_t m14 = 0;               // +0x14
        uint32_t m18 = 0;               // +0x18
        uint32_t m1C = 0;               // +0x1C
        uint32_t m20 = 1;               // +0x20
        float m24 = 0.3f;               // +0x24
        float m28 = 0.3f;               // +0x28
        float m2C = 1.0f;               // +0x2C
        float m30 = 1.0f;               // +0x30: a constant 1.0 read from 0x006A8B40
        uint32_t m34 = 0x100000;        // +0x34
        uint32_t m38 = 0x100;           // +0x38
        albw::GxAllocator* allocator = nullptr;   // +0x3C: the graphics allocator (0x0070BB50) in main
        uint32_t m40 = 0x600000;        // +0x40
        uint32_t m44 = 0x8051;          // +0x44: a GPU format (GL_RGB8's number)
        uint32_t m48 = 0;               // +0x48
        uint32_t m4C = 0x4000;          // +0x4C
    };

    explicit GameFrameworkCtr(const CreateArg& arg);   // 0x0010B880

    // Slot +0x18 (0x0057F3D0): the screen target for a draw layer: 5 to 7 the top screen's, 8 to 10 the bottom's, 2 to
    // 4 the top's or the bottom's as the method tree manager's byte +0x390 (2) or +0x391 (3, 4) says; null otherwise.
    virtual albw::display::ScreenTarget* screenTarget(int32_t layer);

    CreateArg createArg;        // +0x50 (copied by 0x00110D44)
    uint32_t mA0 = 0;           // +0xA0
    uint32_t mA8 = 0;           // +0xA8
    uint32_t mAC = 0;           // +0xAC
    uint64_t tickB0;            // +0xB0: the system tick when made
    uint64_t tickB8;            // +0xB8: the same, read again
    uint32_t mC0 = 0;           // +0xC0
    ScreenSetup screens;        // +0xD4
    albw::display::ScreenTarget* m11C = nullptr;   // +0x11C: the top screen's target (slot +0x98)
    albw::display::ScreenTarget* m120 = nullptr;   // +0x120: the bottom's
    uint32_t m124 = 0;          // +0x124
};

// The class between sead's GameFrameworkCtr and the game's (vtable 0x006F7260); the last made is kept at 0x00714FA8.
class Framework1097FC : public GameFrameworkCtr {
public:
    explicit Framework1097FC(const CreateArg& arg);   // 0x001097FC
    static Framework1097FC* instance();

    uint32_t m148 = 0;          // +0x148
    uint32_t m14C = 0;          // +0x14C
    uint64_t tick150;           // +0x150: the system tick when made
    uint8_t m158 = 0;           // +0x158
};

// The next class up (vtable 0x006F7378), which adds nothing to the object.
class Framework105C64 : public Framework1097FC {
public:
    explicit Framework105C64(const CreateArg& arg) : Framework1097FC(arg) {}   // 0x00105C64

    // Slot +0x10 (0x004A12E0), as main calls it: startRun, then slot +0x2C, which never returns.
    [[noreturn]] void run(Heap* rootHeap, const TaskCreateArg& createArg, uint32_t stackSize, int32_t priority);
    // 0x004A12E0 up to its call of slot +0x2C: the empty slot +0x28, "sead::MethodTreeMgr" in `rootHeap` with the
    // manager made through slot +0x30 and the heap shrunk to it, then "sead::TaskMgr" (stack size and priority as the
    // run's second argument overrides them, 0 and -1 leaving them).
    void startRun(Heap* rootHeap, const TaskCreateArg& createArg, uint32_t stackSize, int32_t priority);

    virtual void slot28() {}                                  // 0x00496674: bx lr
    // Slot +0x18 (0x0057FEF0): layers 11 to 16 are the top screen's; the others as GameFrameworkCtr's.
    albw::display::ScreenTarget* screenTarget(int32_t layer) override;
    // Slot +0x2C (0x00496678): slot +0x58, then slot +0x60.
    [[noreturn]] virtual void runLoop();
    virtual MethodTreeMgr* createMethodTreeMgr(Heap* heap);   // slot +0x30: 0x0049AE90
    // Slot +0x58 (0x0048E7E4, sead's GameFramework's): until the first task is made (+0x94 of the task manager) or +0x28
    // is set, each pass under the display state's lock (0x00715160) the task manager's beforeCalc and afterCalc, then a
    // sleep of 10 ms of ticks; then the method trees' roots unpaused (slot +0x18 with false) and +0x28 set.
    virtual void waitForFirstTask();
    // Slot +0x60 (0x0049AD58): +0xA0 the vblanks counted (the GPU's 0x402), +0xB0 and +0xB8 the tick read twice, then
    // slot +0x64 for ever.
    [[noreturn]] virtual void mainLoop();
    // Slot +0x64 (0x0049A944): the frame.
    virtual void frame();
    // Slot +0x6C (0x00496734): the task manager's beforeCalc, the calc tree (RootCalc) called, the manager's afterCalc.
    // The original first checks the tree manager's type (its slot 0): it is always the class with the trees.
    virtual void calc();

    // What the root task's prepare gives slot +0x14 (0x10 bytes on its stack, all but +0x04 zero).
    struct SystemTaskArg {
        uint32_t m00 = 0;   // +0x00: given to slot +0x3C
        uint64_t m08 = 0;   // +0x08: its address given to slot +0x48
    };
    // Slot +0x14 (0x0048E670), from the root task's prepare: slots +0x38, +0x40, +0x44, +0x3C and +0x48 in that order,
    // each given the root task. A call before them (to 0x001E6CE8, which returns at once) is a no-op in the binary.
    virtual void makeSystemTasks(TaskBase* root, const SystemTaskArg& arg);
    // Slot +0x38 (0x0048E718): the input task (sead's ControllerMgr) made under the root task by the task manager, as
    // a scene part (0x0049F920) of the factory 0x006887A8 with the callback 0x0048D1EC. The original's type check of
    // the task made (its slot +0x08 against 0x007275F4) has no use for its answer.
    virtual void makeInputTask(TaskBase* root);
    virtual void slot3C(TaskBase*, uint32_t) {}           // 0x0048E668: bx lr
    // Slot +0x40 (0x0048C18C): the singleton at 0x00716638 made in the root task's own heap (that of its index).
    virtual void makeSingleton00716638(TaskBase* root);
    virtual void slot44(TaskBase*) {}                      // 0x00322940 (the game's own): bx lr
    virtual void slot48(TaskBase*, const uint64_t*) {}     // 0x0048E7E0: bx lr
};

// A singleton that is only its disposer (0x10 bytes, vtable 0x006F5124), made by the framework's slot +0x40 for the
// root task. Nothing else in the start-up reads it; what it is for is not known.
class Singleton00716638 {
public:
    static constexpr uint32_t k3dsSize = 0x10;
    static Singleton00716638* sInstance;                                    // 0x00716638
    static SingletonDisposer<Singleton00716638>* sSingletonDisposer_;      // 0x0071663C
    // 0x0048C19C: made once in `heap` (IDisposer's option 3: the current heap when null); with no room, both words null.
    static Singleton00716638* createInstance(Heap* heap);
    // The destructor (0x0048C1F8), not ported: nothing destroys the root task's heap yet. Stops the program.
    static void deleteSingleton_();

    Singleton00716638(Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {}

    SingletonDisposer<Singleton00716638> singletonDisposer;   // +0x00
};

}  // namespace sead

#endif
