// A model's animator (0xA8 bytes, 0x0016A2FC): the game's hold on the animations it plays on a model instance, made by
// hundreds of the game's objects (docs/bch.md, "The animator"). Its table holds the animations (a .bch file's
// animation objects, BchAnimation), its slots each a track's targets and frames, sized by the longest animation in
// the table. The binary has no type names; these names are ours, after what the code does.
#ifndef ALBW_GAME_GRAPHICS_MODEL_ANIMATOR_H
#define ALBW_GAME_GRAPHICS_MODEL_ANIMATOR_H

#include <cstdint>

#include "game/sdk/h3d_animation.h"

namespace albw {
namespace display {

class BchAnimation;
class ModelInstance;

// 0x00270A2C (0x28 bytes): -1, 0, 0.0, 0.0, 1.0, 0.0, 0 and bytes 0, 0xFF, 0, 1 at +0x1C and +0x24 to +0x26; +0x1D to
// +0x23 and +0x27 are left as the heap had them. The play's meanings are 0x00169344's.
struct AnimatorPlay {
    static constexpr uint32_t k3dsSize = 0x28;
    int32_t m00 = -1;      // +0x00: the animation's place in the table
    BchAnimation* m04 = nullptr;   // +0x04: the animation playing
    float m08 = 0.0f;      // +0x08
    float m0C = 0.0f;      // +0x0C
    float m10 = 1.0f;      // +0x10
    float m14 = 0.0f;      // +0x14: its last frame
    uint32_t m18 = 0;      // +0x18
    uint8_t m1C = 0;       // +0x1C: it goes round
    float m20 = 0.0f;      // +0x20: 1.0 for the post effects' (what reads it is not traced)
    bool m20Set = false;   // ours: whether +0x20 was written
    uint8_t m24 = 0xFF;    // +0x24: its slot
    uint8_t m25 = 0;       // +0x25
    uint8_t m26 = 1;       // +0x26
};

// A slot (0x14 bytes, 0x00169A28 clears its first four words): a track's targets and its frames; +0x10 is cleared
// once the animator is set up.
struct AnimatorSlot {
    static constexpr uint32_t k3dsSize = 0x14;
    H3dTargets targets;        // +0x00
    H3dFrames frames;          // +0x08
    uint8_t m10 = 0;           // +0x10: a play has it
    bool m10Set = false;       // ours: whether +0x10 was written
    uint8_t m11 = 0;           // +0x11: the animation's kind (its record's +0x05) is 1
    bool m11Set = false;       // ours: whether +0x11 was written
};

// What an animator is asked to play (0x5C bytes on the 3DS): up to three animations together, faded in from what plays now.
struct AnimatorRequest {
    struct Play {              // 0x18 bytes
        int32_t number = -1;   // +0x00: the animation's place in the table; below 0, none
        float from = 0.0f;     // +0x04: the frame it starts at; 0 with a rate below 0, its last
        float rate = 1.0f;     // +0x08
        float last = -1.0f;    // +0x0C: its last frame; below 0, the animation's own
        float m10 = 1.0f;      // +0x10: the play's +0x20
        int8_t loop = -1;      // +0x14: whether it goes round; below 0, as the animation says
    };
    int32_t count = 0;         // +0x00
    Play plays[3];             // +0x0C (+0x04 is their room, 3, and +0x08 points to them)
    int32_t frames = 0;        // +0x54: the fade's
    uint8_t keep = 0;          // +0x58: what played before goes on while it fades out; 0, it stands still
};

// sead's Buffer and PtrArray as the animator lays them out: a count (or size), its room and a pointer.
template <class T>
struct AnimatorArray {
    int32_t num = 0;           // +0x00
    int32_t max = 0;           // +0x04
    T* ptr = nullptr;          // +0x08
};

class ModelAnimator {
public:
    static constexpr uint32_t k3dsSize = 0xA8;

    // 0x0016A2FC: room for `count` animations in the table (each none) and `plays` of each play array, and twice as
    // many slots, all from the current heap. The second argument is not read.
    ModelAnimator(int32_t count, const void* unused, int32_t plays);

    // 0x0016A2A4: animation `i` of the table (the first when past it), its kind (+0x00) taken from the first one set
    // while the kind is below 0.
    void set(uint32_t i, BchAnimation* animation);

    // 0x0016A02C: each slot given room for the longest animation's tracks (its record's +0x10) and frames (+0x06), or
    // `tracks` and `frames` when above 0, in one block of the current heap; an array of tracks + 1 halfwords; each
    // animation bound to `instance` (0x0013388C) when one is given.
    void setUp(int32_t tracks, int32_t frames, ModelInstance* instance);

    // 0x001696F8: what `request` asks for played, and what plays now left to fade out over the request's frames. What is
    // fading out already goes on doing so when half of it or more is still to be seen; the plays between are then dropped.
    // Whether anything was started: not when the same animations play already.
    uint32_t play(const AnimatorRequest& request);
    // 0x00169344: each animation of the request given a play and a free slot, its tracks' targets and frames cleared.
    void start(const AnimatorRequest& request);

    uint32_t address3ds = 0;              // ours: where the 3DS has it
    int32_t kind = -1;                    // +0x00: the first animation's kind (its record's +0x05)
    int32_t tableSize = 0;                // +0x04
    BchAnimation** table = nullptr;       // +0x08: `tableSize` of them
    AnimatorArray<AnimatorPlay> plays0;   // +0x0C
    AnimatorArray<AnimatorPlay> plays1;   // +0x18
    // +0x24: sead's FixedPtrArray of 3: its count, room and pointer to its own +0x30 (0x48 bytes the constructor
    // leaves as they were), then 10 and 0
    int32_t m24 = 0;                      // +0x24
    int32_t m28 = 3;                      // +0x28
                                          // +0x2C: the animator's +0x30 (the test's image writes it)
    uint32_t m78 = 10;                    // +0x78
    uint8_t m7C = 0;                      // +0x7C
    uint32_t m80 = 0;                     // +0x80
    uint8_t m84 = 0;                      // +0x84
    uint8_t ready = 0;                    // +0x85: 1 once set up
    float m88 = 0.0f;                     // +0x88: how much of plays1 is still to be seen
    float m8C = 1.0f;                     // +0x8C: a frame's part of its fade
    int32_t slotCount = 0;                // +0x90
    AnimatorSlot* slots = nullptr;        // +0x94
    int32_t stepNum = 0;                  // +0x98
    int32_t stepMax = 0;                  // +0x9C
    uint16_t* steps = nullptr;            // +0xA0: tracks + 1 halfwords, left as the heap had them
    uint32_t mA4 = 0;                     // +0xA4
    void* slotBlock = nullptr;            // ours: setUp's block of targets and frames
    uint32_t slotBlockSize = 0;           // ours: its bytes
};

}  // namespace display
}  // namespace albw

#endif
