// Link's drawn model (docs/link-models.md, "His body"): the object of 0x144 bytes at the Player's +0x600, with an instance of each of
// the two models of Link_model's file, the animations that choose the version of each part of him, the two that move him and the
// picture of him drawn beforehand. The binary has no type names; these names are ours. effect_slots.h's Model is the part of it that
// Link's state machine is tested with.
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

class LinkModel : public sead::IDisposer {   // vtable 0x006DA424
public:
    static constexpr uint32_t k3dsSize = 0x144;

    // What the first instance asks as its joints are placed (vtable 0x006E5940).
    struct JointCall final : display::H3dJointCall {
        explicit JointCall(LinkModel* of) : owner(of) {}
        // 0x003790A0, for the head, the chest, the left hand and the left shoulder: which way each stands, noted in the owner. Not
        // ported, and stops: the head and the two of the arm turned after the way they stood by the motion that plays (0x00379108,
        // 0x003792CC), the head turned by hand (0x00379520), and the chest (0x00379A28).
        int32_t placed(display::BchSkeleton& skeleton, int32_t joint) override;
        LinkModel* owner;   // +0x04
    };

    // One of the two animators that move him (0x20 bytes): the upper body's leaves out what is below the waist, and the lower body's
    // what is below the stomach.
    struct Motion {
        // 0x0028DD64: an animator with all 0xB0 of his motions, which plays the first, already written into `instance`.
        Motion(display::ModelInstance* instance, bool upper);

        uint32_t m00 = 0;                             // +0x00
        uint8_t upper;                                // +0x04
        uint8_t m05 = 0;                              // +0x05
        uint8_t m06 = 0;                              // +0x06: 0, and a motion starts with no fade
        uint32_t m08 = 0;                             // +0x08
        display::ModelInstance* instance;             // +0x0C
        display::ModelAnimator* animator = nullptr;   // +0x10
        int16_t m14 = -2;                             // +0x14
        int16_t number = 0;                           // +0x16: the motion that plays
        uint32_t m18 = 0, m1C = 0;                    // +0x18
    };

    // The parts of him that have versions: a material animation each, of one frame for each version.
    enum Part { kBody, kSheath, kBracelets, kGloves, kBoots, kFace, kParts };

    // 0x0028C954. FIX (A): what is not there, or has no room, is used through null.
    explicit LinkModel(uint32_t address3ds);
    ~LinkModel() override;   // 0x0028D570: everything it holds is left to the heap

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
    uint32_t mAC = 0;                               // +0xAC
    float mB0[3] = {0.0f, 0.0f, 0.0f};              // +0xB0
    float mBC[3] = {0.0f, 1.0f, 0.0f};              // +0xBC: the way the left arm's joints are turned toward
    uint8_t mC8 = 0;                                // +0xC8
    uint8_t mC9 = 1;                                // +0xC9
    uint8_t mCA = 0;                                // +0xCA
    uint8_t mCB = 0;                                // +0xCB: the head is turned by hand
    uint8_t mCC = 0;                                // +0xCC
    uint8_t mCD = 0;                                // +0xCD
    float mD0[3] = {0.0f, 0.0f, 0.0f};              // +0xD0: what the head is turned toward
    float headUp[3] = {0.0f, 0.0f, 0.0f};           // +0xDC: the head's second axis when it was last placed
    float mE8[3] = {0.0f, 0.0f, 0.0f};              // +0xE8
    uint32_t mF4 = 0;                               // +0xF4
    int32_t mF8 = -1;                               // +0xF8
    float mFC = 1.0f, m100 = 1.0f, m104 = 1.0f;     // +0xFC
    uint32_t bodyColors[3];                         // +0x108: the first three words of his first material's state past its +0x24
    uint32_t m114 = 0, m118 = 0;                    // +0x114: the chest's turns
    float m11C[2] = {0.1f, 0.6f};                   // +0x11C
    uint32_t m124 = 0;                              // +0x124: an angle
    int32_t m128 = 0;                               // +0x128
    float shoulderUp[3] = {0.0f, 1.0f, 0.0f};       // +0x12C: the left shoulder's second axis, the same
    float handOut[3] = {0.0f, 1.0f, 0.0f};          // +0x138: the left hand's third axis
};

}  // namespace albw

#endif
