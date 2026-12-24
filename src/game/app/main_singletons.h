// The two small singletons main makes in the first root heap after the resource root (0x00101ED4, 0x00101FBC), and
// what main hands the framework's run (0x001031B4, 0x00103220) (docs/native-objects.md, "The start-up"). What either
// singleton is for is not known yet: they are named by their instance's address.
#ifndef ALBW_GAME_APP_MAIN_SINGLETONS_H
#define ALBW_GAME_APP_MAIN_SINGLETONS_H

#include <cstdint>

#include "game/sead/critical_section.h"
#include "game/sead/list.h"
#include "game/sead/ptr_array.h"
#include "game/sead/singleton.h"
#include "game/sead/task.h"
#include "game/sdk/os_sync.h"

namespace sead {
class Heap;
}

namespace albw {

class GameThread;

// Two lists of objects whose list nodes are at +0x90 and +0x98, and a lock (0x4C bytes).
class Singleton007125B0 {
public:
    static constexpr uint32_t k3dsSize = 0x4C;
    static Singleton007125B0* sInstance;                                   // 0x007125B0
    static sead::SingletonDisposer<Singleton007125B0>* sSingletonDisposer_;     // 0x007125B4
    // 0x00101ED4: made once in `heap` (the current heap when null); with no room, null.
    static Singleton007125B0* createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // the disposer's destructor (0x001E2618) past its check: not ported

    Singleton007125B0(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x001E2720: each game thread parked in the list at +0x10 (0x001E2664) taken off and woken.
    void wakeAll();
    // 0x001E256C: the calling thread sleeps `us` microseconds, with `wake` once the parked threads are woken (wakeAll).
    static void sleepFor(int32_t us, bool wake);
    // 0x001E26CC: under the lock, the thread's node (at the list's offset, +0x1C) taken out of the list at +0x10 when it
    // is there (0x0058080C).
    void unpark(GameThread* thread);

    // 0x001E252C, as a stage is left (world_stage.cpp): each thread of the list at +0x20 taken off and ended (0x0025D4F4).
    void endThreads();

    sead::SingletonDisposer<Singleton007125B0> singletonDisposer;   // +0x00
    sead::ListImpl list10;                                          // +0x10
    int32_t nodeOffset1C = 0x90;                                    // +0x1C: where an element's node is
    sead::ListImpl list20;                                          // +0x20
    int32_t nodeOffset2C = 0x98;                                    // +0x2C
    sead::CriticalSection cs;                                       // +0x30
};

// nn::os's light event (game/sdk/os_sync.h): 0x00104164 makes it, and the game threads wait on it (0x0010A7BC).
using LightEvent = nn::os::LightEvent;

// A flag word, four bytes, an array of up to four pointers and the event (0x40 bytes). Its address goes in the
// pointer at 0x00712470.
class Singleton00712588 {
public:
    static constexpr uint32_t k3dsSize = 0x40;
    static Singleton00712588* sInstance;                                   // 0x00712588
    static sead::SingletonDisposer<Singleton00712588>* sSingletonDisposer_;     // 0x0071258C
    // 0x00101FBC: made once in `heap` (the current heap when null); with no room, null.
    static Singleton00712588* createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // the disposer's destructor (0x002DF418) past its check: not ported

    Singleton00712588(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x002DF504: `thread` put at the end of the array at +0x18 unless it is there (when the array has room), and the
    // flag at +0x14 set; a thread already there changes nothing.
    void addBusy(GameThread* thread);
    // 0x002DF44C: `thread` taken out of the array (0x0048C320) when it is there, and the flag set to whether any is left;
    // a thread not there changes nothing.
    void removeBusy(GameThread* thread);
    // 0x002DF3E4
    void setM16() { m14[2] = 1; }
    // 0x002DF5C4
    void clearM16() { m14[2] = 0; }
    // 0x002DF3F0: once (+0x17), the console told that the program can be suspended (0x00102A2C with 1, which readies its
    // applet calls, 0x00105820). FIX (A): a PC has no applets, so only +0x17 is set.
    void allowApplets() { m14[3] = 1; }
    // 0x002DF2B4, at each frame's end: the console closed (+0x10 is 1) and the program asked to sleep. It waits until
    // nothing is busy (+0x14, +0x16, the Save thread) and has not been for +0x34 frames, says yes and stops here until the
    // console is opened (the event); or, when it may not (+0x15, or +0x17 not set yet), shows the LCDs again and says no.
    // FIX (A): on a PC nothing asks.
    static void step(Singleton00712588* self);

    sead::SingletonDisposer<Singleton00712588> singletonDisposer;   // +0x00
    uint32_t m10 = 0;                                               // +0x10
    uint8_t m14[4] = {};                                            // +0x14
    sead::PtrArrayImpl array18;                                     // +0x18, over `buffer24`
    void* buffer24[4] = {};                                         // +0x24
    uint32_t m34 = 0xF;                                             // +0x34
    LightEvent event38;                                             // +0x38
};

// The word at +8 of the struct at 0x00712468, which main sets to the singleton above; 167 places read that struct.
extern Singleton00712588* gSingleton00712588At00712470;

// 0x00103C10: the factory of the task manager's root task (sead::TaskRoot, 0x110 bytes aligned to 4, in the heap of the
// argument's index), given to the run.
void* createTaskRoot(void* arg);

// What main builds on its stack for the framework's run (0x80 bytes; 0x001031B4), from {2, createTaskRoot}: sead's
// task argument, with its first two words set.
struct RunArg : sead::TaskCreateArg {
    RunArg(uint8_t kind, void* (*factory_)(void*));   // 0x001031B4
};

// The argument for a task made under the root task (0x0049F920): RunArg's two words, then every root heap's entry told
// to shrink its heap once the task is prepared, the entries of the other root heaps than the argument's index told to
// make none, and the priority 0.
struct ScenePartArg : RunArg {
    ScenePartArg(uint8_t kind, void* (*factory_)(void*));   // 0x0049F920
};

// What 0x00103220 makes for the run: {0, -1}.
struct RunArg2 {
    uint32_t m00 = 0;
    int32_t m04 = -1;
};

}  // namespace albw

#endif
