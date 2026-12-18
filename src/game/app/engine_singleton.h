// The engine singleton: 0x1144 bytes made once in the heap the root task gives (0x0014A834). It holds the names of the
// region and the language the game boots with, which build the paths of the boot archives (src/game/app/
// resource_root.cpp), and two nodes the engine registers. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_APP_ENGINE_SINGLETON_H
#define ALBW_GAME_APP_ENGINE_SINGLETON_H

#include <cstdint>

#include "game/sead/delegate.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

class EngineSingleton;

// The two names the singleton starts with (0x00297C44, 0x1084 bytes at +0x2C of the singleton) and a block of zeros.
struct BootLocale {
    BootLocale();   // 0x00297C44

    uint8_t m00 = 0;                       // +0x00
    uint8_t m01 = 0;                       // +0x01
    uint8_t m02 = 0;                       // +0x02
    uint8_t m03 = 0;                       // +0x03
    uint16_t m04 = 0;                      // +0x04
    sead::FixedSafeString<32> region;      // +0x08: "JP" (0x00297E04)
    sead::FixedSafeString<32> language;    // +0x34: "JP_Japanese" (0x00297E18)
    uint16_t m62 = 0;                      // +0x62
    uint8_t zeros[0x1008];                 // +0x64: cleared (0x00110490)
    uint32_t m106C = 0;                    // +0x106C
    uint32_t m1070 = 0;                    // +0x1070
    uint32_t m1074 = 0;                    // +0x1074
    uint32_t m1078 = 0;                    // +0x1078
    uint32_t m107C = 0;                    // +0x107C
    uint32_t m1080 = 0;                    // +0x1080
};

// A disposer with a node the engine puts in its list at 0x0079DB94, and a delegate (0x3C bytes; vtables 0x006F54FC and
// 0x006F54DC for the two the singleton holds, destructors 0x00688A00 and 0x00688938). The delegate is made in the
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
    // What the singleton disposer's destructor (0x0014A898) does past its check: the two listeners are destroyed
    // as members, the instance forgotten.
    static void deleteSingleton_();

    EngineSingleton(sead::Heap* disposerHeap, uint32_t address3ds);   // 0x0014AE80, after the disposer

    // 0x0014A9B4: the word kept at +0x28, then the render task's detachCalc (slot +0x44, through 0x0049F76C).
    void setM28(uint32_t value);
    // 0x0014A830: nothing.
    void nothing();

    uint32_t m10 = 0;        // +0x10
    uint32_t m14 = 0;        // +0x14
    uint32_t m18 = 0;        // +0x18
    uint32_t m1C = 0;        // +0x1C
    uint8_t m20 = 1;         // +0x20
    uint8_t m21 = 0;         // +0x21
    uint8_t m22 = 0;         // +0x22
    uint8_t m23 = 0;         // +0x23
    uint8_t m24 = 1;         // +0x24
    uint8_t m25 = 0xFE;      // +0x25
    uint32_t m28 = 0;        // +0x28
    BootLocale locale;       // +0x2C
    EngineListener<sead::Delegate1<EngineSingleton, uint32_t>> listenerA;   // +0x10B0
    EngineListener<sead::Delegate<EngineSingleton>> listenerB;               // +0x10EC: registered at the end
    uint32_t m1128 = 0;      // +0x1128
    uint32_t m112C = 0;      // +0x112C
    uint32_t m1130 = 0;      // +0x1130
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
