// The light singleton at 0x0070BB18 (0xFAC bytes): the lights' GPU buffers, two arrays of the lights' objects, the
// colors, two "LightHeap" heaps and the two lights made from World/Environment/LightSet's cmn_eflight.bch
// (docs/render-task.md, "The light singleton"). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_COMMON_OBJECT_0070BB18_H
#define ALBW_GAME_COMMON_OBJECT_0070BB18_H

#include <cstdint>

#include "game/graphics/light_buffers.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
class LoadedResource;
}  // namespace sead

namespace albw {
namespace display {
class LightCtrl;
struct LightList;
}  // namespace display


// What +0xF74's +0x08 and +0x14 point to, and an entry's of the array at +0x90: +0x04, a color set's number (of the 51 at
// +0x284), which is the material states' number too.
struct Object70BB18Number {
    uint32_t m04 = 0;   // +0x04
};

// One of the eight objects the array at +0x90 holds (0x38 bytes).
struct Object70BB18Entry {
    static constexpr uint32_t k3dsSize = 0x38;
    Object70BB18Entry* m00 = nullptr;   // +0x00: the next free slot, while the slot is free
    int16_t m06 = 0;       // +0x06: the rooms it is for, by their +0x3FC
    const Object70BB18Number* m08 = nullptr;   // +0x08: the number of its second lights
    const Object70BB18Number* m14 = nullptr;   // +0x14: and of its first
    void* m20 = nullptr;   // +0x20: Link's StageIn gives each of these and +0x24 Link's place (0x003879AC)
    void* m24 = nullptr;   // +0x24
};

// One of the 32 objects the array at +0x7C holds (0x54 bytes).
struct Object70BB18Item {
    static constexpr uint32_t k3dsSize = 0x54;
    Object70BB18Item* m00 = nullptr;   // +0x00: the next free slot, while the slot is free
};

// A pair of colors and their settings (0x38 bytes, 0x00234AA4): 51 at +0x284 and 6 at +0xDAC.
struct LightColorSet {
    static constexpr uint32_t k3dsSize = 0x38;
    display::LightList* m00 = nullptr;             // +0x00: its lights (+0x04 is not written)
    float m08 = 0.0f, m0C = 0.0f, m10 = 0.0f;      // +0x08 (the float at 0x00234B24)
    uint8_t m14 = 0, m15 = 1, m16 = 1, m17 = 1;    // +0x14
    float colors[2][4] = {{0, 0, 0, 1}, {0, 0, 0, 1}};   // +0x18 (0x006A8B44's 0.0 and 0x006A8B40's 1.0)
};

// The two 0x38-byte objects at +0xEFC (vtable 0x006CEEEC, whose one slot, 0x001B7980, gives back the blocks at +0x20
// and +0x24).
struct LightBlockPair {
    static constexpr uint32_t k3dsSize = 0x38;
    int16_t m04 = -1, m06 = -1;                    // +0x04
    uint32_t m08[6] = {};                          // +0x08
    void* m20 = nullptr;                           // +0x20
    void* m24 = nullptr;                           // +0x24
    uint32_t m28 = 0, m2C = 0;                     // +0x28
    float m30 = 1.0f;                              // +0x30
    uint8_t m34 = 0, m35 = 0;                      // +0x34
};

struct Object70BB18PartF74 {
    Object70BB18Number* m08 = nullptr;   // +0x08
    Object70BB18Number* m14 = nullptr;   // +0x14
};

// The singleton's members past its disposer (+0x00, LightSingleton's): the tests' stand-ins are made as these alone.
struct Object70BB18 {
    static constexpr uint32_t k3dsSize = 0xFAC;

    static Object70BB18* sInstance;   // 0x0070BB18
    // 0x0016B550: made once in `heap` (the current heap when null); null when there is no room.
    static Object70BB18* createInstance(sead::Heap* heap);

    Object70BB18() = default;
    Object70BB18(const Object70BB18&) = delete;
    Object70BB18& operator=(const Object70BB18&) = delete;

    // 0x00522DDC: +0xF74's +0x14's +0x04, or 3 when either is null. Type 2's model instances give it to
    // 0x004CE804 as their material states' number.
    uint32_t stateNumber() const;
    // 0x00522C70 and 0x00522D28: the number for the room `room`, of the first entry (+0x90) for that room's kind (its
    // +0x3FC, -1 for no room): of its +0x14, 3 with none; of its +0x08, 0 with none. With no entry for it stateNumber's
    // and colorSetNumber's. The second takes the room Link is in when there is no such room.
    static uint32_t firstNumberOf(const Object70BB18* lights, int32_t room);
    static uint32_t secondNumberOf(const Object70BB18* lights, int32_t room);

    // 0x00522E00: the color set in use (of the 51 at +0x284): +0xF74's +0x08's +0x04, or 0 when either is null.
    static uint32_t colorSetNumber(const Object70BB18* lights);

    // 0x0016AAAC, from the render singleton's calc: with a scene running and the lights on (+0xF74 set, +0xFA7 and
    // +0xFA8 clear), the lights stepped, each color set's row of the GPU's lights filled from its lists, the table's
    // commands written, and how much the first light looks along the camera kept at +0xF88. `left` and `right` are
    // the first stereo set's two cameras' views.
    static void calc(Object70BB18* self, const float left[12], const float right[12]);
    void step(const float left[12], const float right[12]);

    uint32_t address3ds = 0;
    display::LightBuffers buffers;                             // +0x10
    // +0x7C: an ObjArray of 32 items over a block of 0xB00 bytes from the current heap, made after the lights
    int32_t items7CNum = 0, items7CMax = 0;   // +0x7C, +0x80
    Object70BB18Item** items7C = nullptr;     // +0x84
    Object70BB18Item* items7CFree = nullptr;  // +0x88
    void* items7CBlock = nullptr;             // +0x8C
    // +0x90: an ObjArray of 8 entries over the slots at +0xA4 and the pointers at +0x264
    int32_t m90 = 0;                       // +0x90: the entries at +0x98
    int32_t m94 = 0;                       // +0x94
    Object70BB18Entry** m98 = nullptr;     // +0x98
    Object70BB18Entry* m9C = nullptr;      // +0x9C: the first free slot
    Object70BB18Entry* mA0 = nullptr;      // +0xA0: the slots
    Object70BB18Entry slotsA4[8];          // +0xA4
    Object70BB18Entry* ptrs264[8] = {};    // +0x264
    LightColorSet colors284[51];           // +0x284
    LightColorSet colorsDAC[6];            // +0xDAC
    LightBlockPair pairs[2];               // +0xEFC
    Object70BB18PartF74* mF74 = nullptr;   // +0xF74
    uint32_t mF78 = 0;                     // +0xF78
    float mF7C = 1.0f, mF80 = 0.5f, mF84 = 1.0f, mF88 = 0.85f;   // +0xF7C
    sead::Heap* heaps[2] = {};             // +0xF8C: the two "LightHeap"s
    uint8_t mF94 = 0, mF95 = 0xFF;         // +0xF94
    uint32_t mF98 = 0;                     // +0xF98
    display::LightCtrl* lights[2] = {};    // +0xF9C: the two 0x74-byte lights (0x0026FCE8)
    uint8_t mFA4 = 1, mFA5 = 0xFF, mFA6 = 0, mFA7 = 1, mFA8 = 1;   // +0xFA4
    uint8_t mFA9 = 0;   // +0xFA9: Link's Out stairs set it each frame
    uint8_t mFAA = 0;   // +0xFAA: the byte kind 0's Landing sets
    uint8_t mFAB = 0;   // +0xFAB
    // What the render manager's load of cmn_eflight.bch gave, which the constructor keeps in a register for the lights
    sead::LoadedResource* lightSet = nullptr;
};

// The singleton as 0x0016B550 makes it: its disposer, then the rest.
struct LightSingleton : Object70BB18 {
    static sead::SingletonDisposer<LightSingleton>* sSingletonDisposer_;   // 0x0070BB1C
    // What the singleton disposer's destructor (vtable 0x006EF60C, 0x0016B880) does past its check. Not ported, stops
    // the program.
    static void deleteSingleton_();
    // The making of light `i` (0 or 1) in the constructor's loop: the allocation, 0x0026FCE8 and 0x0026F2F4. The tests
    // put a cut in its place (its whole turn of the loop skipped, the light's place left unwritten).
    static void (*sMakeLight)(LightSingleton& s, int32_t i);
    // 0x0016C9B0, run once the disposer is made in `heap` (0x0010DA7C with option 3); `address3ds_` is the block's.
    LightSingleton(sead::Heap* heap, uint32_t address3ds_);

    sead::SingletonDisposer<LightSingleton> singletonDisposer;   // +0x00
};

}  // namespace albw

#endif
