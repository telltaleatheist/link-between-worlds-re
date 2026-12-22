// The 0x28-byte singleton the render task's prepare makes after the shadow shapes (0x002C3034, at 0x0070BBD8): an
// empty list, VRAM from the graphics allocator (kind 0x30000) of 2 bytes for each pixel of 240 by 400 (the size its
// statics hold), and a GPU command list of its own (docs/render-task.md, "The screen buffer holder"). What draws into
// it is not checked; the class's name is ours, by the address that makes it.
#ifndef ALBW_GAME_GRAPHICS_HOLDER_2C3034_H
#define ALBW_GAME_GRAPHICS_HOLDER_2C3034_H

#include <cstdint>

#include "game/sead/list.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

// What the holder's list holds, as far as the frame's end calls it. Which classes the game puts there: not checked.
struct Holder2C3034Entry {
    virtual ~Holder2C3034Entry() = default;
    virtual void frameEnded(bool on) = 0;   // slot +0x10
    sead::TListNode<Holder2C3034Entry> node{this};
};

class Holder2C3034 {
public:
    static constexpr uint32_t k3dsSize = 0x28;

    static Holder2C3034* sInstance;                                    // 0x0070BBD8
    static sead::SingletonDisposer<Holder2C3034>* sSingletonDisposer_;   // 0x0070BBDC
    // The statics beside them, as the static initializer 0x005CDB6C sets them.
    static int32_t sWords[2];      // 0x0070BBE0: -1, -1
    static uint32_t sWords2[2];    // 0x0070BBE8: 0, 0
    static uint32_t sWidth;        // 0x0070BBF0: 240
    static uint32_t sHeight;       // 0x0070BBF4: 400

    // 0x002C3034: made once in `heap` (the current heap when null); with no room, null.
    static Holder2C3034* createInstance(sead::Heap* heap);
    // 0x002C30B4, the disposer's destructor past its check: the instance let go.
    static void deleteSingleton_();

    // 0x002C2FFC: each entry of the list told, with true.
    void endFrame();

    // 0x002C3304
    Holder2C3034(sead::Heap* disposerHeap, uint32_t address3ds);

    sead::SingletonDisposer<Holder2C3034> singletonDisposer;   // +0x00 (vtable 0x006EF734)
    sead::ListImpl list;                                        // +0x10
    uint32_t vram = 0;                                          // +0x1C: the graphics allocator's answer (a 3DS address)
    uint32_t* commands = nullptr;                               // +0x20: the command list's copy
    uint32_t commandWords = 0;                                  // +0x24
};

}  // namespace display
}  // namespace albw

#endif
