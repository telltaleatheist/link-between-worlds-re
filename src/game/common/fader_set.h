// The 0x60-byte singleton at 0x00712450 (0x0014A250) that holds the start-up's 15 fader tasks, made by the render task's
// prepare under itself (0x0014A168; docs/render-task.md, "Start-up H"). The binary has no type names; ours.
#ifndef ALBW_GAME_COMMON_FADER_SET_H
#define ALBW_GAME_COMMON_FADER_SET_H

#include <cstdint>

#include "game/sead/list.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
class Task;
class TaskBase;
class TaskMgr;
}  // namespace sead

namespace albw {
namespace display {
class Viewport;
}

// An entry of the set's list (its node at +0x30). Which classes the game puts there: not checked; nothing ported does.
class FaderSetEntry {
public:
    virtual ~FaderSetEntry() = default;
    virtual bool finished() = 0;   // slot +0x08, once a frame: true takes the entry off the list
    uint16_t m10 = 0;              // +0x10
    uint16_t m12 = 0;              // +0x12
    uint8_t m17 = 0;               // +0x17: bit 0 and bit 1, the two halves of a cover
    float color[4] = {};           // +0x20: what the cover is drawn in
    sead::TListNode<FaderSetEntry> node{this};   // +0x30
};

// Which screen is drawn, for what draws over it (8 bytes).
struct ScreenDraw {
    uint8_t screen;                          // +0x00: 0 the top, 1 its right eye's picture, 2 the bottom
    const display::Viewport* viewport;       // +0x04
};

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

    // 0x00520A8C: whether the screen is covered: a fader's slot +0x64 says so, or, when the list holds entries, those
    // with +0x10 clear and +0x12 set have bit 0 and bit 1 of +0x17 between them. FIX (A): with no set or an empty place
    // the original reads through null.
    static bool covered(const FaderSet* set);
    // 0x00520B48: whether a fader of the set is not idle or the list has an entry. FIX (A): as covered.
    static bool busy(const FaderSet* set);
    // 0x0014B6DC to 0x0014B744, inlined in the render task's calc: each entry asked whether it is finished, and taken
    // off when it is. FIX (A): with no set the original reads its list through null.
    static void step(FaderSet* set);
    // 0x0014A310: each fader that is fading (+0x1E9 not 0) told that the frame has ended (its slot +0x70). FIX (A): an
    // empty place is read through null.
    void endFrame();

    // 0x0014A40C, what every screen's drawing opens with: the interface's part (0x0012D9A8 for the bottom screen,
    // 0x0012DCF4 for the others), then each fader not idle draws its cover (its slot +0x6C), the display state, the
    // projection and the camera set once before the first.
    static void draw(const FaderSet* set, const ScreenDraw& arg);
    static void drawOver(const display::Viewport* viewport);   // 0x003A10E0: the primitive renderer set to draw over it
    // 0x0014B3D8: the list's covers drawn, those with bit 0 of +0x17 for `first`, those with bit 1 otherwise.
    static void drawCovers(const FaderSet* set, const display::Viewport* viewport, bool first);

    // Inlined in 0x0014A250, after the disposer.
    FaderSet(sead::Heap* disposerHeap, uint32_t address3ds);

    sead::SingletonDisposer<FaderSet> singletonDisposer;   // +0x00 (vtable 0x006EF5C8)
    sead::TaskBase* tasks[kTasks] = {};                    // +0x10
    sead::ListImpl list;                                   // +0x4C
    int32_t m58 = 0x30;                                    // +0x58: -1, then the offset of an entry's node
    uint8_t m5C = 0;                                       // +0x5C
};

// The factories the table at 0x00796774 names, in its order (each entry kind 2: a factory).
extern void* (*const kFaderFactories[FaderSet::kTasks])(void*);

}  // namespace albw

#endif
