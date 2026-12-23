// The 0x718-byte singleton the render task's prepare makes first (0x0050450C, at 0x0070B9E8): an array of up to ten
// entries of 0x94 bytes kept inside it, each a place's fog, and a perspective projection of 20 degrees
// (docs/render-task.md, "The camera holder"; docs/lighting-setup.md, "A place's light"). The names are ours, by the address
// that makes it.
#ifndef ALBW_GAME_GRAPHICS_HOLDER_50450C_H
#define ALBW_GAME_GRAPHICS_HOLDER_50450C_H

#include <cstdint>

#include "game/graphics/render_cameras.h"
#include "game/sead/obj_array.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
class SafeString;
}

namespace albw {
namespace display {

class BchResource;
struct LightBuffers;

// The fog record of a .bch file, in the file's own bytes, that an entry writes its environment from (0x00564B90): two
// entries of one file share it, and a fade writes it (+0x38).
struct EnvironmentSource {
    static constexpr uint32_t kBytes = 0x3C;   // as far as anything reads it
    float floatAt(uint32_t off) const;
    void setFloat(uint32_t off, float value);
    uint8_t bytes[kBytes];   // +0x29 bit 0: to the environment's +0x01; +0x2C: three to its +0x02; +0x38: the float faded
};

// An entry of the holder's array (0x94 bytes): one of the light buffers' environments, and a fade of its source's
// +0x38. 0x005045C4 and 0x0050462C write each entry's +0x78 to +0x84.
struct Entry50450C {
    static constexpr uint32_t k3dsSize = 0x94;
    Entry50450C();   // 0x00504AEC
    BchResource* resource;       // +0x00: the fog's file (while the slot is free, the next free slot)
    EnvironmentSource* source;   // +0x04
    float m08 = 0.0f, m0C = 0.0f;   // +0x08: its source's +0x30 and +0x34 (as the slot had them until useFog sets them)
    // +0x10: anything but the lowest float there is (0x0070B9F0) keeps the fog at two heights; nothing in the game sets it (docs/lighting-setup.md).
    // +0x14: that lowest float until the heights are known; useFog sets it.
    float m10, m14;
    LookAtCamera camera;         // +0x18
    uint8_t m70;                 // +0x70: the environment's number
    float m74 = 0.0f;            // +0x74: its source's +0x38 when useFog made it (the same)
    float m78 = 0.0f;            // +0x78: the value to reach (the same)
    uint32_t m7C;                // +0x7C: the steps taken
    uint32_t m80;                // +0x80: of these
    float m84;                   // +0x84: a step's share of the whole
    uint8_t m88;                 // +0x88: whether it is on
    uint8_t m89;                 // +0x89: its bytes changed
    uint8_t m8A;                 // +0x8A: the environment to be written again
    // +0x8C: the heights the fog starts and ends at, where the camera's middle line was at +0x08 and +0x0C (as the slot had them until then).
    float heights[2] = {};
    // 0x00504804: a fog kept at two heights: its source's start and end set to how far off the camera's middle line now comes to each. One
    // it doesn't come to is left as it was.
    void followHeights();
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

    // 0x0050419C: the fog of the file `name` (in World/Environment/Fog) for the environment `number`: the entry that has it,
    // or a new one with the file loaded, kept at +0x658; false when there is no such file.
    static bool useFog(Holder50450C* self, uint32_t number, const sead::SafeString& name);
    // 0x005044B8: every entry given back.
    static void clear(Holder50450C* self);

    LightBuffers* m10 = nullptr;                                // +0x010: the prepare sets it (0x0014BF3C)
    // +0x014: the first stereo set's inverse projection, from the last calc; the heap's memory before the first one.
    float inverseProjection[16] = {};
    sead::FixedObjArray<Entry50450C, 10> entries;               // +0x054: slots at +0x068, pointers at +0x630
    Entry50450C* m658 = nullptr;                                // +0x658: the last one asked for
    PerspectiveProjection perspective;                         // +0x65C
    uint8_t m714 = 0;                                           // +0x714
};

}  // namespace display
}  // namespace albw

#endif
