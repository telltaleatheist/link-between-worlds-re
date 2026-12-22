// The 0x718-byte singleton the render task's prepare makes first (0x0050450C, at 0x0070B9E8): an array of up to ten
// entries of 0x94 bytes kept inside it, and a perspective projection of 20 degrees (docs/render-task.md, "The camera
// holder"). What the entries hold is not known yet: the names are ours, by the address that makes it.
#ifndef ALBW_GAME_GRAPHICS_HOLDER_50450C_H
#define ALBW_GAME_GRAPHICS_HOLDER_50450C_H

#include <cstdint>

#include "game/graphics/render_cameras.h"
#include "game/sead/obj_array.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

struct LightBuffers;

// What an entry writes its environment from (0x00564B90), as far as the calc reads it.
struct EnvironmentSource {
    uint8_t m29 = 0;        // +0x29: its bit 0 to the environment's +0x01
    uint8_t m2C[3] = {};    // +0x2C: to its +0x02
    float m38 = 0.0f;       // +0x38: the value faded
};

// An entry of the holder's array (0x94 bytes): one of the light buffers' environments, and a fade of its source's
// +0x38. Nothing in the start-up makes one; 0x005045C4 and 0x0050462C write each entry's +0x78 to +0x84.
struct Entry50450C {
    static constexpr uint32_t k3dsSize = 0x94;
    EnvironmentSource* source = nullptr;   // +0x04
    uint8_t m70 = 0;                       // +0x70: the environment's number
    float m78 = 0.0f;                      // +0x78: the value to reach
    uint32_t m7C = 0;                      // +0x7C: the steps taken
    uint32_t m80 = 0;                      // +0x80: of these
    float m84 = 0.0f;                      // +0x84: a step's share of the whole
    uint8_t m88 = 0;                       // +0x88: whether it is on
    uint8_t m89 = 0;                       // +0x89: its bytes changed
    uint8_t m8A = 0;                       // +0x8A: the environment to be written again
};

class Holder50450C {
public:
    static constexpr uint32_t k3dsSize = 0x718;

    static Holder50450C* sInstance;                                    // 0x0070B9E8
    static sead::SingletonDisposer<Holder50450C>* sSingletonDisposer_;   // 0x0070B9EC
    // 0x0050450C: made once in `heap` (the current heap when null); with no room, null.
    static Holder50450C* createInstance(sead::Heap* heap);
    // 0x00504574, the disposer's destructor past its check: the instance let go.
    static void deleteSingleton_();

    // 0x00504698
    Holder50450C(sead::Heap* disposerHeap, uint32_t address3ds);

    sead::SingletonDisposer<Holder50450C> singletonDisposer;   // +0x000 (vtable 0x006F8154)
    // 0x00503F50, from the render singleton's calc: each entry stepped and its environment written when it, or the
    // camera's projection, changed; the inverse projection kept at +0x14.
    static void calc(Holder50450C* self);

    LightBuffers* m10 = nullptr;                                // +0x010: the prepare sets it (0x0014BF3C)
    // +0x014: the first stereo set's inverse projection, from the last calc; the heap's memory before the first one.
    float inverseProjection[16] = {};
    sead::FixedObjArray<Entry50450C, 10> entries;               // +0x054: slots at +0x068, pointers at +0x630
    uint32_t m658 = 0;                                          // +0x658
    PerspectiveProjection perspective;                         // +0x65C
    uint8_t m714 = 0;                                           // +0x714
};

}  // namespace display
}  // namespace albw

#endif
