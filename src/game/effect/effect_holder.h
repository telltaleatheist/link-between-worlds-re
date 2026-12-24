// The object the render task's set-up makes for the effect system (0x002E38E0, 0xF4 bytes, at 0x0070A518) and its
// set-up (0x002E2F78): the system's own 0xA0000-byte heap, the system, two 512 KB blocks and four pools of 8-byte
// entries that twelve slots share (docs/effects.md, "The holder"). The names are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_HOLDER_H
#define ALBW_GAME_EFFECT_EFFECT_HOLDER_H

#include <cstdint>

#include "game/effect/effect_heap.h"
#include "game/effect/effect_system.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {
namespace effect {

// One of the sets a pool draws, with how far in front of the camera it is: the view's third row at its place, so the
// farthest is the least.
struct EffectEntry {
    Slot288* set;   // +0x00
    float depth;    // +0x04
};

// 0x002E3DD8 (0x14 bytes, five words cleared): the sets drawn together this frame, and their GPU commands.
struct EffectPool {
    int32_t used = 0;               // +0x00
    int32_t count = 0;              // +0x04
    EffectEntry* entries = nullptr; // +0x08: `count` entries of 8 bytes from the current heap, left as its memory was
    uint32_t* commands = nullptr;   // +0x0C
    int32_t words = 0;              // +0x10
};

// One of the twelve slots at +0x34: the pool it uses and a flag. The set-up writes both; bytes +5 to +7 are never
// written.
struct EffectPoolUse {
    EffectPool* pool;   // +0x00
    uint8_t flag;       // +0x04
};

// The two effect heaps at +0x30: new[] of two (0x001DB504 each: the vtable 0x006D1A70 and no sead heap), with the C
// library's header of the element size and count before them.
struct EffectHeapPair {
    uint32_t elementSize = 8;   // +0x00
    uint32_t count = 2;         // +0x04
    EffectHeap heaps[2] = {EffectHeap(nullptr), EffectHeap(nullptr)};   // +0x08
};

class EffectHolder {
public:
    static constexpr uint32_t k3dsSize = 0xF4;

    static EffectHolder* sInstance;                                    // 0x0070A518
    static sead::SingletonDisposer<EffectHolder>* sSingletonDisposer_;   // 0x0070A51C

    // 0x002E38E0: made once, in `heap` (the current heap when null); its disposer (vtable 0x006EF780) joins that heap.
    static EffectHolder* createInstance(sead::Heap* heap);
    // 0x002E39B4, the disposer's slot 0, past its check: not ported, stops the program.
    static void deleteSingleton_();

    // 0x002E3608: whether the effects of the group `i` (12 or more: the first) go on. FIX (A): with no holder the original writes through null.
    static void letGoOn(EffectHolder* self, uint32_t i, bool on);

    // 0x002E2F78: the 0xA0000-byte heap "nw::eft::System" made in `parent`, the system made in it with the game's
    // configuration, the system's word 0 set, the blocks and pools made, then 0x002E32DC. The third argument is unused.
    void setUp(sead::Heap* parent);

    // 0x002E32DC, called at the end of setUp: with no resource at the system's number 0 yet, the effect file
    // "Effect/JackAll.ptcl" loaded from the "World" archive through the resource root and taken in as that resource
    // (0x003F7CC4), in the first effect heap, whose sead heap becomes the root's current heap; then every slot's flag
    // set.
    static void start(EffectHolder* holder);
    // What setUp calls at its end: start. Tests set it to stand in for the call.
    static void (*sStart)(EffectHolder* holder);

    // 0x002E4324, as the world's scene ends: the resource of each effect heap that has a sead heap let go, the heap then
    // forgotten. The first is the whole game's, which `start` loads anew. FIX (A): with no holder the original reads through
    // null.
    static void leave(EffectHolder* holder);

    // 0x002E3494 and 0x002E2F20, for a new kind of place and when it is dropped. The kinds 8 and 0x26 bring the effect file
    // "Effect/Demo.ptcl" as the system's second, unless there is one, in the second effect heap (the root's current heap);
    // dropped, every set goes and so does that file. FIX (A): with something missing the original goes through null.
    static void prepareKind(EffectHolder* self, int32_t kind);
    static void dropKind(EffectHolder* self);

    // 0x002E3DF4, from the render task's calc: unless +0xA0 or the engine singleton's +0x22 holds them, each group's sets put in
    // their pool with their depth, then each pool's sorted and drawn into the frame's command block (docs/effects.md, "The
    // holder's step"); the frame counted either way. Nothing while bit 0 of 0x0070A524 is set. FIX (A): with no holder the
    // original reads through null.
    static void step(EffectHolder* self);
    // 0x002E39E8, from the render task's draws: pool `pool`'s effects drawn over the screen's picture, for the left eye (or the
    // bottom screen) or not: the camera's constants, then what the step wrote for the pool played back. The bottom screen's,
    // pool 3, are stepped and written there and then. Nothing with an empty pool, or while bit 1 of 0x0070A524 is set
    // (docs/effects.md, "The drawing").
    static void draw(EffectHolder* self, int pool, bool left);
    // EffectSystem::drawSet (0x003F8250). The tests put their own answer in its place.
    static uint32_t* (*sDraw)(EffectSystem* system, uint32_t* commands, Slot288* set, int32_t hidden);
    static uint32_t sHold;   // 0x0070A524: bit 0 no step, bit 1 no drawing; cleared by the static initializer 0x005DE8E0

    EffectHolder(sead::Heap* disposerHeap, uint32_t address3ds);

    sead::SingletonDisposer<EffectHolder> singletonDisposer;   // +0x00 (vtable 0x006EF780)
    EffectSystem* system = nullptr;   // +0x10
    uint32_t m14 = 0;                 // +0x14
    uint32_t m18 = 0;                 // +0x18: the frames stepped
    EffectHeap heap;                  // +0x1C: the system's heap; its sead heap (+0x20) is the one setUp makes
    EffectHeap heap2;                 // +0x24
    uint32_t heapCount = 0;           // +0x2C
    EffectHeap* heaps = nullptr;      // +0x30: the two of an EffectHeapPair
    EffectPoolUse uses[12];           // +0x34: left as the heap's memory was until setUp
    void* blocks[2];                  // +0x94: each other frame's commands, 0x80000 bytes each at alignment 0x10, left until setUp
    uint32_t m9C;                     // +0x9C: the block in use; left until setUp
    uint8_t bA0 = 0;                  // +0xA0
    uint8_t bA1 = 0;                  // +0xA1
    EffectPool pools[4];              // +0xA4 (0x002E3DD8 each, through the C library's array constructor)

private:
    EffectHeap& kindHeap(uint32_t at);   // the second effect heap, the first when there is one only; read by the instruction at `at`
    int32_t hiddenFlag(const Slot288& set) const;   // what 0x003F8250 is given for a set, inline in both callers
};

// 0x003CBA0C: the stencil test turned off at the 3DS address `at` and, with `flush`, what was drawn so far written out of the
// GPU's caches. The end.
uint32_t putStencilOff(uint32_t at, bool flush);

// 0x002E361C, the function setUp gives the system as its first (0x003F8500): the emitter's particles that have left the top
// screen, by the first camera set, brought in again at the other side (their +0x2C). Writes no commands.
uint32_t* wrapRoundScreen(const EffectSystem::SlotCall& call);

}  // namespace effect
}  // namespace albw

#endif
