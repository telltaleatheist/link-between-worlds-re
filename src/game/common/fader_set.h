// The 0x60-byte singleton at 0x00712450 (0x0014A250) that holds the start-up's 15 fader tasks, made by the render task's
// prepare under itself (0x0014A168; docs/render-task.md, "Start-up H"). The binary has no type names; ours.
#ifndef ALBW_GAME_COMMON_FADER_SET_H
#define ALBW_GAME_COMMON_FADER_SET_H

#include <cstdint>

#include "game/sead/singleton.h"

namespace sead {
class Heap;
class Task;
class TaskBase;
class TaskMgr;
}  // namespace sead

namespace albw {

class FaderSet {
public:
    static constexpr uint32_t k3dsSize = 0x60;
    static constexpr int kTasks = 15;

    static FaderSet* sInstance;                                    // 0x00712450
    static sead::SingletonDisposer<FaderSet>* sSingletonDisposer_;   // 0x00712454
    // 0x0014A250: made once in `heap` (the current heap when null); with no room, null.
    static FaderSet* createInstance(sead::Heap* heap);
    // 0x0014A3D8, the disposer's destructor past its check: the instance let go.
    static void deleteSingleton_();
    // 0x0014A168: the 15 tasks of the factories table (0x00796774, made by the static initializer 0x005A7CEC) made by
    // `mgr`, each under `parent` and adjusted in every root heap. FIX (A): with no set the original stores the first
    // task through null.
    static void makeTasks(FaderSet* set, sead::TaskBase* parent, sead::TaskMgr* mgr);

    // 0x0014A354: fader `i` ready for a fade (its slot +0x68), the framework's +0x168 with its three low bits set. Null
    // when a fader of the set is not idle or the list has an entry; null for the 13th, FaderNone, too, once it is reset.
    sead::Task* start(int32_t i);

    // Inlined in 0x0014A250, after the disposer.
    FaderSet(sead::Heap* disposerHeap, uint32_t address3ds);

    sead::SingletonDisposer<FaderSet> singletonDisposer;   // +0x00 (vtable 0x006EF5C8)
    sead::TaskBase* tasks[kTasks] = {};                    // +0x10
    // +0x4C: an empty list's head (its two links at itself, its count 0)
    void* listNext;                                        // +0x4C
    void* listPrev;                                        // +0x50
    int32_t listCount = 0;                                 // +0x54
    int32_t m58 = 0x30;                                    // +0x58: -1, then 0x30
    uint8_t m5C = 0;                                       // +0x5C
};

// The factories the table at 0x00796774 names, in its order (each entry kind 2: a factory). The first, the layout's
// task (0x006883B0), is not ported: it stops the program.
extern void* (*const kFaderFactories[FaderSet::kTasks])(void*);

}  // namespace albw

#endif
