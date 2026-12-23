// The game's input singleton (0x007124F0, 0xA80 bytes), which 342 places in the game read: four controller wrappers
// following the input task's first controller, a random generator, and a block of settings with a buffer made for them
// (docs/input.md, "The game's input singleton"). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_APP_GAME_INPUT_H
#define ALBW_GAME_APP_GAME_INPUT_H

#include <cstdint>

#include "game/sead/controller_wrapper.h"
#include "game/sead/random.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

// The game's wrapper (vtable 0x006E6E20, made by 0x0038F438): sead's ControllerWrapper with nothing of its own; its
// vtable's destructor entry is the base's (0x0049828C).
class GamePadWrapper : public sead::ControllerWrapper {
public:
    explicit GamePadWrapper(uint32_t address3ds) : ControllerWrapper(address3ds) {}   // 0x0038F438
};

// The settings at +0x674 (0x355 bytes), as 0x003E40F4 fills them; 0x003E41D0 works a buffer's size out from them.
// Which library they are for is not checked: the code reaches no library call.
struct InputSettings {
    // 0x003E40F4. Until it runs the bytes are the heap's (the singleton's constructor leaves them).
    void init();
    // 0x003E41D0: with +0x10 set, -1 from 3 up and 0 below; otherwise the larger of two sums of rounded parts (+0x20,
    // +0x22, and +0x1C's bits 0 and 1, or `a` and `b`), rounded up to 0x1000.
    uint32_t bufferSize(bool a, bool b) const;

    uint32_t m00;          // +0x00: 0
    uint32_t m04;          // +0x04: 1
    uint32_t m08;          // +0x08
    uint32_t m0C;          // +0x0C
    uint32_t m10;          // +0x10
    uint32_t m14;          // +0x14
    uint32_t m18;          // +0x18
    uint32_t m1C;          // +0x1C
    uint16_t m20;          // +0x20: 0xFDE8
    uint16_t m22;          // +0x22
    uint16_t m24;          // +0x24
    uint8_t m26[0x66];     // +0x26
    uint32_t m8C;          // +0x8C
    uint8_t m90[0x82];     // +0x90
    uint8_t m112[0xC];     // +0x112
    uint32_t m120[4];      // +0x120: -1 each
    uint32_t m130;         // +0x130
    uint16_t m134;         // +0x134
    uint32_t m138[4];      // +0x138: -1 each; the last (+0x144): where in the buffer the text typed is, -1 with none
    uint16_t m148;         // +0x148
    uint32_t m14C;         // +0x14C
    uint8_t m150[0x202];   // +0x150
    uint8_t m354;          // +0x354
};

class GameInput : public sead::SingletonDisposer<GameInput> {
public:
    static constexpr uint32_t k3dsSize = 0xA80;
    static constexpr int32_t kWrappers = 4;

    static GameInput* sInstance;                                    // 0x007124F0
    static sead::SingletonDisposer<GameInput>* sSingletonDisposer_;   // 0x007124F4
    static const char16_t kDefaultName[];                           // 0x006FC390: "Link"
    static const char16_t* sDefaultName;                            // 0x007124F8: kDefaultName

    // 0x0019AB64: made once in `heap` (the current heap when null); with no room, null.
    static GameInput* createInstance(sead::Heap* heap);
    // 0x0019ABC8 past its check: the wrappers destroyed (as members), the instance forgotten.
    static void deleteSingleton_();

    // 0x0019AF4C, after the disposer: the wrappers made (0x0038F438) and registered with the input task's first
    // controller (or none), each with the repeat of bits 16 to 23 at a delay of 20 frames and a pulse of 6; the
    // generator seeded from the system tick (twice; the second tick read once more, inline, and its low word used).
    GameInput(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x0019ACC8: once (while there is no buffer), the settings made and set, and a buffer of their size made in
    // `heap`, aligned to 0x1000.
    void prepareBuffer(sead::Heap* heap);

    // 0x0019AA9C: wrapper `i` (0 to 3) let go of its controller for `frames` frames at least (its count from +0x650 on
    // raised to it); wrapper 2 is made idle too when +0x670 is set. Its caller 0x0014AA1C asks for wrapper 2 and 1 frame.
    void release(int32_t i, int32_t frames);

    // 0x004AB57C, from the render task's calc: wrappers 0 and 1, the menus' input (0x00166720), the interface's nodes stepped
    // (0x0012E878), then wrapper 2; +0x670 set while the first of it runs. FIX (A): with no singleton the original
    // writes through null.
    static void step();
    // 0x0019ADE8: wrapper `i` following the input task's first controller, or let go of it while a fader works or a scene's
    // own object or the engine singleton (+0x22) asks (docs/input.md, "The menus' input"); its count from +0x650 one less.
    void follow(int32_t i);

    // 0x0019AD50: wrapper `i` (but 3), when it is not enabled, made to follow the first controller again, idle, with what wrapper 3
    // held and pointed at taken for its last frame's. FIX (A): with no singleton the original reads through null.
    static void followAgain(int32_t i);

    GamePadWrapper* wrapper(int32_t i) { return reinterpret_cast<GamePadWrapper*>(wrapperStorage[i]); }
    const GamePadWrapper* wrapper(int32_t i) const { return reinterpret_cast<const GamePadWrapper*>(wrapperStorage[i]); }

    alignas(GamePadWrapper) unsigned char wrapperStorage[kWrappers][sizeof(GamePadWrapper)];   // +0x10, 0x190 each
    int32_t released[kWrappers] = {};   // +0x650
    sead::Random random;       // +0x660
    uint8_t m670 = 0;          // +0x670
    uint8_t m671 = 0;          // +0x671: the console's keyboard asked for (0x0019AC24), until it has been closed (0x0019AAFC)
    uint8_t m672 = 0;          // +0x672: it has been closed since it was last asked for
    uint8_t m673 = 0;          // +0x673
    InputSettings settings;    // +0x674: set by 0x0019ACC8, which also sets the size below (never 0 then)
    uint32_t bufferSize = 0;   // +0xA74
    void* buffer = nullptr;    // +0xA78
    const char16_t* name = nullptr;   // +0xA7C: the player's name (sDefaultName until 0x0019AC24 sets another)
};

}  // namespace albw

#endif
