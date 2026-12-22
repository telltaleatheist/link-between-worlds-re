// The audio manager the AudioTask's prepare makes and starts (docs/sound.md, "The audio manager"): a sead singleton that
// holds the sound system's framework part, archive player and archive holder, and its members, and starts them in order.
// Its start opens the sound archive and starts nw::snd, before the sound system's own part of the root prepare runs.
#ifndef ALBW_GAME_SOUND_AUDIO_MGR_H
#define ALBW_GAME_SOUND_AUDIO_MGR_H

#include <cstdint>

#include "game/sead/obj_array.h"
#include "game/sead/singleton.h"
#include "game/sound/sound_parts.h"

namespace sead {
class Heap;
}

namespace albw {
namespace sound {

// 0x3C bytes (vtable 0x006F762C; its disposer's 0x006F761C).
class AudioMgr {
public:
    static constexpr uint32_t k3dsSize = 0x3C;
    static AudioMgr* sInstance;                                  // 0x007165A0
    static sead::SingletonDisposer<AudioMgr>* sSingletonDisposer_;   // 0x007165A4
    // 0x0049E74C: made once in `heap`. With no room the original builds the disposer at address 4 and faults.
    static AudioMgr* createInstance(sead::Heap* heap);
    // 0x0049E800: with a disposer, it is cleared and destroyed (slot 0), then the instance deleted (slot +0x08) and
    // cleared.
    static void deleteInstance();
    // 0x0049E84C past its check: the instance destroyed (slot +0x04, its block left to the heap going away) and cleared.
    static void deleteSingleton_();
    // 0x004A081C, the AudioTask's prepare: the manager made in the current heap and started with `parameter`, the
    // task's word, which the original takes only when its type test (0x0057F60C) finds a Links109758.
    static void prepareTask(const void* parameter);

    AudioMgr(sead::Heap* disposerHeap, uint32_t address3ds);
    // One in no heap, for a manager the tests make outside any heap.
    AudioMgr() : singletonDisposer() { members.offset = 4; }
    // 0x0049EC8C (and, deleting, 0x0049EBF8): stopped, then the parts it made itself deleted.
    virtual ~AudioMgr();

    // 0x0049E9DC: the list object's parts and members taken (any part it lacks made in `heap`, the current heap when
    // null), then each started in order: the framework part, the archive player, the third part, the archive holder's
    // open, each member, the holder's set-up.
    void start(Links109758* links, sead::Heap* heap);
    // 0x0049E92C: once started, the archive player, the holder, each member and the framework part stopped.
    void stop();
    // 0x004A07E0, the AudioTask's calc: the instance's calc, when there is one.
    static void calcTask();
    // 0x0049E89C: once started, the archive player's calc, the third part's update and each member's calc, once a frame.
    void calc();
    // 0x0057E050: true at the first member whose slot +0x2C answers true.
    bool anyMemberSlot2C() const;

    // +0x04. Never destroyed by the manager's destructor, as in the original: deleteInstance destroys it first, or its
    // heap does (and then destroys the manager).
    union {
        sead::SingletonDisposer<AudioMgr> singletonDisposer;
    };
    Part10B6E0* framework = nullptr;                       // +0x14
    Part493EAC* third = nullptr;                           // +0x18
    Part10B64C* player = nullptr;                          // +0x1C
    Archive1097A4* holder = nullptr;                       // +0x20
    sead::OffsetList members;                              // +0x24 (its offset 4)
    sead::Heap* heap = nullptr;                            // +0x34
    uint8_t started = 0;                                   // +0x38
    uint8_t ownsFramework = 0;                             // +0x39
    uint8_t ownsThird = 0;                                 // +0x3A
    uint8_t ownsPlayer = 0;                                // +0x3B
};

}  // namespace sound
}  // namespace albw

#endif
