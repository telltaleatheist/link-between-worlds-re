// Link's drawn model (docs/link-models.md, "His body"): the object of 0x144 bytes at the Player's +0x600, with an instance of each of
// the two models of Link_model's file, the animations that choose the version of each part of him, the two that move him and the
// picture of him drawn beforehand. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_PLAYER_PLAYER_MODEL_H
#define ALBW_GAME_PLAYER_PLAYER_MODEL_H

#include <cstdint>

#include "game/sdk/h3d_pose.h"
#include "game/sead/disposer.h"

namespace albw {

namespace display {
class ModelAnimator;
class ModelInstance;
struct FollowingView;
}  // namespace display

class ActorEffects;
struct EffectLinkArg;
namespace player {
class StateMachine;
}

class LinkModel : public sead::IDisposer {   // vtable 0x006DA424
public:
    static constexpr uint32_t k3dsSize = 0x144;

    // What the first instance asks as its joints are placed (vtable 0x006E5940).
    struct JointCall final : display::H3dJointCall {
        explicit JointCall(LinkModel* of) : owner(of) {}
        // 0x003790A0, for the head, the chest, the left hand and the left shoulder (docs/link.md, "How Link moves"): the arm is
        // held to the way of +0xBC by some motions, the head turned toward what he looks at, and the chest turned by +0x114 and
        // +0x118; which way each of the first three stands is noted in the owner.
        int32_t placed(display::BchSkeleton& skeleton, int32_t joint) override;
        LinkModel* owner;   // +0x04
    };

    // One of the two animators that move him (0x20 bytes): the upper body's leaves out what is below the waist, and the lower body's
    // what is below the stomach.
    struct Motion {
        // 0x0028DD64: an animator with all 0xB0 of his motions, which plays the first, already written into `instance`.
        Motion(display::ModelInstance* instance, bool upper);

        // 0x0028D580: motion `n` asked for, in the version for what he holds; the next step starts it. -2 asks for nothing, and -1
        // for none at all. One that goes round and plays already goes on, and what was asked for before is dropped.
        void ask(int32_t n, uint8_t again, uint8_t fade, int32_t frames);
        // 0x0028D820: a step of 1/60 s: what is asked for started, with the effects and sounds of its name; the frame moved on,
        // unless `held`; and the joints written into the model. `wall` is the first float of the Player's +0x5B0.
        void step(float wall, bool held);
        // 0x0028D700: every animation of it at the frame `at`, to go on by `rate` a step; at 0 with a rate below 0, at its end.
        void setFrame(float at, float rate);
        // 0x0028D7DC: his motions as they are now (LinkModels::motions), once a stage's own are read. FIX (A): used through null when not there.
        void takeMotions();
        void endFade();       // 0x0028D7B4: the motion that plays shown alone from now on
        float frame() const;       // 0x0053EE30: the frame it is at
        float lastFrame() const;   // 0x0053EDAC
        bool ended() const;   // 0x0053EDBC: it plays once and is at its end

        player::StateMachine* owner = nullptr;        // +0x00: his state machine
        uint8_t upper;                                // +0x04
        uint8_t m05 = 0;                              // +0x05: the one asked for starts, though it plays already
        uint8_t m06 = 0;                              // +0x06: 0, and a motion starts with no fade
        int32_t m08 = 0;                              // +0x08: the frames it fades in over
        display::ModelInstance* instance;             // +0x0C
        display::ModelAnimator* animator = nullptr;   // +0x10
        int16_t m14 = -2;                             // +0x14: the motion asked for; -2 for no change, -1 for none
        int16_t number = 0;                           // +0x16: the motion that plays
        uint32_t m18 = 0;                             // +0x18: its steps in the wall
        ActorEffects* effects = nullptr;              // +0x1C: his
    };

    // The parts of him that have versions: a material animation each, of one frame for each version.
    enum Part { kBody, kSheath, kBracelets, kGloves, kBoots, kFace, kParts };

    // 0x0028C954. FIX (A): what is not there, or has no room, is used through null.
    explicit LinkModel(uint32_t address3ds);
    ~LinkModel() override;   // 0x0028D570: everything it holds is left to the heap

    // What plays him is in link_motion.cpp (docs/link.md, "How Link moves").
    // 0x0028C068: a step: put at `position` turned by `yaw`, both motions moved on, his flashing, the versions of his parts, and how
    // much of him is seen brought nearer to +0x100 * +0x104.
    void step(const float scale[3], uint32_t yaw, const float position[3], float wall);
    // 0x0053F7CC: the motion of standing about: by the water, what he carries, the hearts he has left and the place; -2 while the one
    // that leads over to it plays.
    int32_t standing(const player::StateMachine& machine) const;
    void face(uint32_t version);        // 0x0028C8EC
    void show();                        // 0x0028C76C: all of him seen at once
    void glow(bool on);                 // 0x0028C4F8: the light of being invincible, on or off
    void stepGlow();                    // 0x0028C5D0: a step of it
    void flash();                       // 0x0028C1B0: a step of the flash of red after a hit
    void setLit(bool on);               // 0x0028C788: his materials drawn with a color laid over them
    void plainColor(int32_t word);      // 0x0028C8A0: a color of all his materials as it was made
    void colorAll(int32_t word, uint32_t color);
    // What he wears and what of him is shown (link_shown.cpp). The first five put a part's version animation at the frame of the level of
    // the item it goes by.
    void wearClothes(int32_t level);              // 0x0028C4CC
    void wearSheath(int32_t level, bool gear);    // 0x0028C45C: seen when he has a sword, unless without his `gear`
    void wearBracelet(bool shown, bool awake);    // 0x004CE9C4
    void wearGloves(int32_t level);               // 0x0028C40C
    void wearBoots(int32_t level);                // 0x00169A40
    void place(const float matrix[12], const float scale[3]);   // 0x0028BFC0
    // 0x0028C920: what his head is turned toward, how hard and how much of its speed it keeps; not `on`, and it goes back.
    void lookAt(bool on, const float at[3], float pull, float keep);
    void placeJoints();                           // 0x0028C010: his joints placed, and his motions no longer held
    void setShown(int32_t shown);                 // 0x0028C02C: both models, the second only when +0xC9 lets it
    void showSecond(int32_t shown);               // 0x0028C318: +0xC9, and the second model
    void lightBy(int32_t kind, int32_t light);    // 0x0028C3E8: what he stands on: his colors
    // 0x0028BF6C: `effects`, which are his, put on his model and told where it is; `arg` is what they will be made with. FIX (A):
    // with no `self` it is used through null.
    static void giveEffects(LinkModel* self, ActorEffects* effects, EffectLinkArg& arg);

    display::ModelInstance* instance;               // +0x10: Link_model
    display::ModelInstance* second = nullptr;       // +0x14: Link_model_sl, posed by the first one's skeleton
    display::ModelAnimator* parts[kParts];          // +0x18
    display::FollowingView* view;                   // +0x30: 128 by 128 pixels, with room for two pointers
    JointCall jointCall{this};                      // +0x34
    Motion upper;                                   // +0x3C
    Motion lower;                                   // +0x5C
    // +0x7C: the numbers of ten of his joints, by name.
    struct Joints {
        uint32_t root, center, chest, head, neck, leftHand, rightHand, leftShoulder, leftLeg, rightLeg;
    } joints;
    int32_t sheathMesh = -1;                        // +0xA4: the places of two of his meshes, -1 for none
    int32_t braceletMesh = -1;                      // +0xA8
    uint32_t mAC = 0;                               // +0xAC: how far he is tipped
    float mB0[3] = {0.0f, 0.0f, 0.0f};              // +0xB0: added to his place
    float mBC[3] = {0.0f, 1.0f, 0.0f};              // +0xBC: the way the left arm's joints are turned toward: up from the ground he is on
    uint8_t mC8 = 0;                                // +0xC8: his motions stand still
    uint8_t mC9 = 1;                                // +0xC9: the second model is shown with the first
    uint8_t mCA = 0;                                // +0xCA: he looks at +0xD0; 0, and the head goes back to its motion
    uint8_t mCB = 0;                                // +0xCB: the head is turned by hand
    uint8_t mCC = 0;                                // +0xCC: he glows
    uint8_t mCD = 0;                                // +0xCD: the head turns at once
    float mD0[3] = {0.0f, 0.0f, 0.0f};              // +0xD0: what the head is turned toward
    float headUp[3] = {0.0f, 0.0f, 0.0f};           // +0xDC: the head's second axis when it was last placed
    float mE8[3] = {0.0f, 0.0f, 0.0f};              // +0xE8: how fast that turns
    uint32_t mF4 = 0;                               // +0xF4: where the flashing's wave is
    int32_t mF8 = -1;                               // +0xF8: the frames of a flash of red so far; -1 for none
    float mFC = 1.0f;                               // +0xFC: his size
    float m100 = 1.0f, m104 = 1.0f;                 // +0x100: how much of him is to be seen, the two multiplied
    uint32_t bodyColors[3];                         // +0x108: the first three words of his first material's state past its +0x24
    uint32_t m114 = 0, m118 = 0;                    // +0x114: the chest's turns
    float m11C[2] = {0.1f, 0.6f};                   // +0x11C: how hard the head is pulled round, and what it keeps of its speed
    uint32_t m124 = 0;                              // +0x124: the way he faces
    int32_t m128 = 0;                               // +0x128: how steep the ground is he stands on
    float shoulderUp[3] = {0.0f, 1.0f, 0.0f};       // +0x12C: the left shoulder's second axis, the same
    float handOut[3] = {0.0f, 1.0f, 0.0f};          // +0x138: the left hand's third axis
};

// 0x0055B350: how steep ground is whose way up is `up`: 0 for level ground, a quarter turn for a wall.
uint32_t slopeOf(const float up[3]);

}  // namespace albw

#endif
