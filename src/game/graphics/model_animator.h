// A model's animator (0xA8 bytes, 0x0016A2FC): the game's hold on the animations it plays on a model instance, made by
// hundreds of the game's objects (docs/bch.md, "The animator"). Its table holds the animations (a .bch file's
// animation objects, BchAnimation), its slots each a track's targets and frames, sized by the longest animation in
// the table. The binary has no type names; these names are ours, after what the code does.
#ifndef ALBW_GAME_GRAPHICS_MODEL_ANIMATOR_H
#define ALBW_GAME_GRAPHICS_MODEL_ANIMATOR_H

#include <cstdint>

#include "game/sdk/h3d_animation.h"
#include "game/sead/safe_string.h"

namespace albw {

class ActorEffects;

namespace display {

class BchAnimation;
class BchResource;
class ModelInstance;

// An animation playing (0x28 bytes; 0x00270A2C): -1, 0, 0.0, 0.0, 1.0, 0.0, 0 and bytes 0, 0xFF, 0, 1 at +0x1C and +0x24
// to +0x26; +0x1D to +0x23 and +0x27 are left as the heap had them.
struct AnimatorPlay {
    static constexpr uint32_t k3dsSize = 0x28;
    int32_t m00 = -1;      // +0x00: the animation's place in the table
    BchAnimation* m04 = nullptr;   // +0x04: the animation playing
    float m08 = 0.0f;      // +0x08: the frame it is at
    float m0C = 0.0f;      // +0x0C: the frame it was at before its last step
    float m10 = 1.0f;      // +0x10: the frames it moves on by each step (below 0, backward)
    float m14 = 0.0f;      // +0x14: its last frame
    uint32_t m18 = 0;      // +0x18: how many times it went round
    uint8_t m1C = 0;       // +0x1C: it goes round
    float m20 = 0.0f;      // +0x20: its share while another fades into it or out of it
    bool m20Set = false;   // ours: whether +0x20 was written
    uint8_t m24 = 0xFF;    // +0x24: its slot
    uint8_t m25 = 0;       // +0x25: just started, so the next step leaves it where it is
    uint8_t m26 = 1;       // +0x26: it is still to be written into the model, though it may stand still by now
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
    static constexpr int32_t kRoom = 3;   // +0x04
    AnimatorRequest() = default;
    // 0x002C11E8: one animation (below 0, none: what plays stops) from its start to its end, once or round as it says.
    AnimatorRequest(int32_t number, int32_t frames, uint8_t keep);
    struct Play {              // 0x18 bytes
        int32_t number = -1;   // +0x00: the animation's place in the table; below 0, none
        float from = 0.0f;     // +0x04: the frame it starts at; 0 with a rate below 0, its last
        float rate = 1.0f;     // +0x08
        float last = -1.0f;    // +0x0C: its last frame; below 0, the animation's own
        float m10 = 1.0f;      // +0x10: the play's +0x20
        int8_t loop = -1;      // +0x14: whether it goes round; below 0, as the animation says
    };
    int32_t count = 0;         // +0x00
    Play plays[kRoom];         // +0x0C (+0x08 points to them)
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

    ModelAnimator() = default;   // ours: with nothing in it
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

    // 0x00169608: animation `i` of the table the material animation of `resource` named `name`, or none when it has none
    // of that name. 0x00169688 is the same for a skeletal one. FIX (A): no animator, no table or no resource is used through null.
    static void setMaterials(ModelAnimator* self, uint32_t i, const sead::SafeString& name, const BchResource* resource);
    static void setJoints(ModelAnimator* self, uint32_t i, const sead::SafeString& name, const BchResource* resource);
    // 0x00133870: animation `i` of the table (the first when past it) bound to `instance` (BchAnimation::rebind).
    uint32_t bindTo(uint32_t i, ModelInstance& instance);
    // 0x005229E8: the name of animation `i` of the table (the first when past it); an empty one when there is none.
    const char* nameOf(uint32_t i) const;

    // 0x00584D1C: the joint of `instance` named `name` and every joint below it left out of what the animator's animations
    // move from then on, as far as there is room for them.
    void leaveOut(const ModelInstance& instance, const sead::SafeString& name);
    void leaveOut(uint16_t joint);   // inlined: that joint alone

    // 0x001696F8: what `request` asks for played, and what plays now left to fade out over the request's frames. What is
    // fading out already goes on doing so when half of it or more is still to be seen; the plays between are then dropped.
    // Whether anything was started: not when the same animations play already.
    uint32_t play(const AnimatorRequest& request);
    // 0x0016898C: as play, but the same animations as play already start again where they are, with no fade.
    void playAgain(const AnimatorRequest& request);
    // 0x001692F8: what the next step is to start; nothing changes when `request` has none.
    void ask(const AnimatorRequest& request);
    // 0x00169344: each animation of the request given a play and a free slot, its tracks' targets and frames cleared.
    void start(const AnimatorRequest& request);

    // 0x00169A80: a step of 1/60 s. First what `next` asks for is started, as play does it, but the same animations as
    // play already start again where they are, with no fade. Then each animation moves on by its rate, round again or held
    // at its end; one just started stays where it is, and those fading out move only while they are still to be seen.
    void step();

    // 0x00168E9C: the animations' values at the frames they are at written into `instance`: an animation that has not moved
    // is left out unless `always` is not 0. While another fades out (skeletal animations only) a step of the fade is
    // taken, both are added up by their shares and every joint is written.
    void apply(ModelInstance& instance, int32_t always);

    uint32_t address3ds = 0;              // ours: where the 3DS has it
    int32_t kind = -1;                    // +0x00: the first animation's kind (its record's +0x05)
    int32_t tableSize = 0;                // +0x04
    BchAnimation** table = nullptr;       // +0x08: `tableSize` of them
    AnimatorArray<AnimatorPlay> plays0;   // +0x0C
    AnimatorArray<AnimatorPlay> plays1;   // +0x18
    // +0x24 (0x5C bytes): what the next step is to start; nothing with a count of 0. The constructor writes its count, room
    // and pointer, a fade of 10 frames and no keep, and leaves its plays as they were (ours have their defaults).
    AnimatorRequest next;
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
    ActorEffects* effects = nullptr;      // +0xA4: the effects and sounds that go by its animations' names
    void* slotBlock = nullptr;            // ours: setUp's block of targets and frames
    uint32_t slotBlockSize = 0;           // ours: its bytes

private:
    // Where the original faults in the copies of the code that makes room for a new start, or starts the same again.
    struct ChangePlaces {
        uint32_t freeNew, freeOld, copy, last, loop;
        uint32_t playing, animation, record;   // as the first animation's name is read for `effects`
    };
    // Inlined at the end of each start: the effects and sounds that go by the first animation's name (0x0010DBB4).
    void tellEffects(const ChangePlaces& at) const;
    // playAgain's part that the step has too, for a request that asks for something.
    void changeOrRestart(const AnimatorRequest& request, const ChangePlaces& at);
    // Whether what plays now is what `request` asks for.
    bool plays(const AnimatorRequest& request) const;
    // What plays now left to fade out (or dropped, while half or more of what fades out already is still to be seen), and
    // what `request` asks for started.
    void change(const AnimatorRequest& request, const ChangePlaces& at);
};

}  // namespace display
}  // namespace albw

#endif
