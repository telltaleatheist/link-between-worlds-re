// The engine singleton: 0x1144 bytes made once in the heap the root task gives (0x0014A834). It holds the names of the
// region and the language the game boots with, which build the paths of the boot archives (src/game/app/
// resource_root.cpp), and two nodes the engine registers. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_APP_ENGINE_SINGLETON_H
#define ALBW_GAME_APP_ENGINE_SINGLETON_H

#include <cstdint>

#include "game/sead/delegate.h"
#include "game/sead/delegate_event.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"
#include "game/sead/task.h"

namespace sead {
class Heap;
class TaskBase;
class TaskMgr;
class Framework;
}

namespace albw {

class EngineSingleton;
class BackgroundLoadThread;
class SaveThread;
class GameCoinThread;

// The console's settings as the game keeps them (0x1084 bytes at +0x2C of the singleton): the Japanese names and zeros
// 0x00297C44 starts them with, then what 0x00297AD8 reads (docs/regions.md).
struct BootLocale {
    BootLocale();   // 0x00297C44
    // 0x00297AD8: the region and the US folder names, the language's folder for English, French or Spanish (English
    // for any other), and the rest of the console's settings, read through albw::systemSettings().
    void readSystemSettings();

    uint8_t m00 = 0;                       // +0x00
    uint8_t m01 = 0;                       // +0x01: the language: 1 English, 3 French, 4 Spanish
    uint8_t m02 = 0;                       // +0x02: the EULA agreed to
    uint8_t m03 = 0;                       // +0x03: the parental controls' restriction bit 5
    uint16_t m04 = 0;                      // +0x04
    sead::FixedSafeString<32> region;      // +0x08: "JP" (0x00297E04)
    sead::FixedSafeString<32> language;    // +0x34: "JP_Japanese" (0x00297E18)
    uint8_t region3ds = 0;                 // +0x60: the console's region
    uint16_t m62 = 0;                      // +0x62: the country
    uint8_t address[0x1008];               // +0x64: cleared (0x00110490), then the console's simple address
    uint32_t m106C = 0;                    // +0x106C: from here 0x18 bytes of the console's user name
    uint32_t m1070 = 0;                    // +0x1070
    uint32_t m1074 = 0;                    // +0x1074
    uint32_t m1078 = 0;                    // +0x1078
    uint32_t m107C = 0;                    // +0x107C
    uint32_t m1080 = 0;                    // +0x1080
};

// A disposer with a node the engine puts in its list at 0x0079DB94, and a delegate (0x3C bytes; vtable 0x006F54DC, its
// destructor 0x00688938): sead's slot (delegate_event.h) for an event with no argument. The delegate is made in the
// listener, at +0x24; a listener not yet registered has its flag clear.
template <class DelegateT>
class EngineListener : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x3C;
    EngineListener(uint32_t address3ds, DelegateT delegate_)
        : IDisposer(address3ds), node(this), delegate(delegate_) {}
    // Leaves the list it is in, when the flag says it is in one.
    ~EngineListener() override { release(); }

    // The first half of 0x0048BD40, and the whole of the two destructors: out of the list when registered.
    void release() {
        if (registered) {
            if (sead::ListImpl* list = node.list) {
                node.list = nullptr;
                node.erase_();
                --list->count;
            }
            registered = false;
        }
    }

    sead::TListMember<EngineListener> node;   // +0x10: its place in the list at 0x0079DB94 (data at +0x18)
    DelegateT delegate;                       // +0x24
    bool registered = false;                  // +0x38
};

class EngineSingleton : public sead::SingletonDisposer<EngineSingleton> {
public:
    static constexpr uint32_t k3dsSize = 0x1144;

    static EngineSingleton* sInstance;                                    // 0x00712468
    static sead::SingletonDisposer<EngineSingleton>* sSingletonDisposer_;   // 0x0071246C
    // 0x0014A834: made once in `heap` (the current heap when null); with no room, null.
    static EngineSingleton* createInstance(sead::Heap* heap);
    // What the singleton disposer's destructor (0x0014A898) does past its check besides destroying the two
    // listeners (our destructor's part): the instance forgotten.
    static void deleteSingleton_();

    EngineSingleton(sead::Heap* disposerHeap, uint32_t address3ds);   // 0x0014AE80, after the disposer
    // 0x0014A898: the listeners are destroyed only by the one that is the singleton's disposer (0x0014A8B4); any
    // other leaves them as they are.
    ~EngineSingleton() override;

    // 0x0014A9B4, the first listener's: the task kept at +0x28, then the render task's detachCalc (slot +0x44, through
    // 0x0049F76C).
    void setM28(sead::TaskBase* task);
    // 0x0014A830: nothing.
    void nothing();

    // 0x0014A6A4, as the root task's prepare calls it (0x004ECBCC): the root task, its task manager and the framework kept, the console's
    // settings read, the game's input singleton made with its buffer (in the root task's second heap when there are
    // two root heaps), the three game threads made and started, then the save data made.
    void prepare(sead::TaskBase* rootTask, sead::TaskMgr* taskMgr, sead::Framework* framework);
    // 0x0014ADB4, from the root task's enter: the first scene's task ("TaskFileFormatCheck") asked for, with the fader
    // set's first fader when it is free, the first listener told of it.
    void startFirstScene();
    // 0x0014AC44, from the root task's step each frame: +0x10 one more and the save data's step; then the soft reset: with
    // the bits 0x6800 all held on the input's fourth wrapper and one of them just pressed (docs/input.md), and nothing in
    // the way, the race ended and the scene after the first (0x00688340's task) asked for. +0x23 cleared.
    void step();
    // 0x0014A70C: +0x20 and, on a change, the framework's +0x70 set to `on`.
    void setM20(uint8_t on);
    // 0x0014A814: +0x21 and, on a change, the top screen's display mode (0x00103198) set to `second`.
    void setSecondDisplayMode(uint8_t second);
    // 0x0014A980: the framework's +0x18B set to `on`.
    void setM18B(uint8_t on);
    // 0x0014AC28: whether the bottom screen is cleared to a color each frame (bit 2 of the framework's +0x168); 0x0014A998: the same
    // for all three pictures (bits 0 to 2).
    void clearBottom(bool on);
    void clearScreens(bool on);
    // 0x0014ABEC: the scene after the first (0x00688340's task) asked for with fader 0.
    void requestNextScene();
    // 0x0014AA1C: the scene of class `id` asked for, the current one (+0x28) fading out by fader `fader` of the set. Some
    // scenes have a fader of their own: 5 for the classes 0x00688308 and 0x00688378; 14 for 0x00688340 while no task of
    // class 0x00688254 runs. True once asked: +0x28 is null until the new scene runs, and the sound system is told
    // (0x004EB6BC). False, with nothing changed, while the object at 0x00709DF8 has +0x60 or +0x61 set, with
    // no current scene, or with a fader of the set at work; false too when the fade cannot start.
    bool requestScene(const sead::TaskClassId& id, int32_t fader);
    // 0x0014A728: the three game threads made in the root task's first heap (current meanwhile, when it has one),
    // each started and then told to wait after its work.
    void makeThreads(sead::TaskBase* rootTask);

    uint32_t m10 = 0;        // +0x10
    sead::TaskBase* rootTask = nullptr;   // +0x14
    sead::TaskMgr* m18 = nullptr;      // +0x18: the root task's task manager
    sead::Framework* m1C = nullptr;    // +0x1C: the framework (the task manager's +0x20)
    uint8_t m20 = 1;         // +0x20
    uint8_t m21 = 0;         // +0x21: the top screen's second display mode asked for
    uint8_t m22 = 0;         // +0x22
    uint8_t m23 = 0;         // +0x23
    uint8_t m24 = 1;         // +0x24
    uint8_t m25 = 0xFE;      // +0x25
    sead::TaskBase* m28 = nullptr;   // +0x28: the current scene's task
    BootLocale locale;       // +0x2C
    union {
        sead::TaskSlot<EngineSingleton> listenerA;   // +0x10B0: told of the first scene's task
    };
    union {
        EngineListener<sead::Delegate<EngineSingleton>> listenerB;   // +0x10EC: registered at the end
    };
    BackgroundLoadThread* backgroundLoad = nullptr;   // +0x1128
    SaveThread* save = nullptr;                       // +0x112C
    GameCoinThread* gameCoin = nullptr;               // +0x1130
    void* block = nullptr;   // +0x1134: 0x10000 bytes from the current heap
    uint8_t m1138 = 0;       // +0x1138
    uint32_t m113C = 0;      // +0x113C
    uint16_t m1140 = 0;      // +0x1140
    uint8_t m1142 = 0;       // +0x1142

    // The list the engine's listeners join (0x0079DB94, count at +0x08).
    static sead::ListImpl sListeners;
};

}  // namespace albw

#endif
