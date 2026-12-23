// The 0xA8-byte singleton the render task's prepare makes at 0x0070B850 (0x001664CC): a pair of floats, then an array
// of up to 32 pointers kept inside it, and two flags (docs/startup-world.md, "Start-up E"): the stack of the open menus, the
// top one given the player's input (docs/input.md, "The menus' input"). The binary has no type names; these are ours.
#ifndef ALBW_GAME_COMMON_OBJECT_0070B850_H
#define ALBW_GAME_COMMON_OBJECT_0070B850_H

#include <cstdint>

#include "game/sead/ptr_array.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

struct UiNode4B9A10;

class Object70B850 {
public:
    static constexpr uint32_t k3dsSize = 0xA8;

    static Object70B850* sInstance;                                    // 0x0070B850
    static sead::SingletonDisposer<Object70B850>* sSingletonDisposer_;   // 0x0070B854
    // 0x001664CC: made once in `heap` (the current heap when null); with no room, null.
    static Object70B850* createInstance(sead::Heap* heap);
    // 0x001666EC, the disposer's destructor (vtable 0x006EF5E8) past its check: the instance let go.
    static void deleteSingleton_();

    // Inlined in 0x001664CC, after the disposer.
    Object70B850(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x00166720, once a frame: the top menu's inputs, first the shortcuts, then the selected one's buttons, then touch,
    // the first to answer ending it; then its cursor put there, or moved by the directions, and what it is on selected.
    void step();
    // 0x00166488: wrapper `wrapper` was made idle: the top menu, when it listens to it and has flag 0x100, starts over.
    void restartFor(int32_t wrapper);
    UiNode4B9A10* top() const;   // inlined: null with none
    // 0x0016656C: `node` put on top of the stack, when it isn't in it and there is room.
    void push(UiNode4B9A10* node);
    // 0x005228A4: whether `node` is the one on top; false for null.
    bool isTop(const UiNode4B9A10* node) const;
    // 0x00166C00: the menus take input, or none does; the top one starts over when they do again.
    void takeInput(bool on);
    // 0x00166620: `node` taken out of the stack, the menu left on top starting over when it was the top one; nothing when
    // it isn't in it. A node destroyed does this.
    void remove(const UiNode4B9A10* node);
    // 0x00522828: whether the screen was touched this frame, by the wrapper of the menu on top: that one must be `node`, when given.
    bool touched(const UiNode4B9A10* node) const;
    // 0x00522958: whether the screen is held, by the wrapper of the menu on top; false with no menu.
    bool held() const;

    sead::SingletonDisposer<Object70B850> singletonDisposer;   // +0x00
    float m10[2];                                              // +0x10: where the panel was last touched, from its center, up positive
    sead::PtrArrayImpl m18;                                    // +0x18: over the pointers at +0x24
    void* m24[32];                                             // +0x24: UiNode4B9A10s; left as the heap's memory was
    uint8_t mA4 = 1;                                           // +0xA4: whether it takes input
    uint8_t mA5 = 0;                                           // +0xA5: the top menu starts over
};

}  // namespace albw

#endif
