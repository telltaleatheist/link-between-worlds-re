// NintendoWare's h3d pose (0x00676BF4 to 0x006784F8): a skeleton's joints placed, each from its parent's place and its own
// matrix and scale, by the three ways a model's scales can work (docs/poses.md). 3DS-level: no game header. The binary has
// no names for these; these are ours.
#ifndef ALBW_GAME_SDK_H3D_POSE_H
#define ALBW_GAME_SDK_H3D_POSE_H

#include <cstdint>

#include "game/sdk/h3d_model.h"

namespace albw {
namespace display {

// The bits of a joint's flags (BchBonePose::flags) this reads or writes. A pair stands for its meaning only when both are set.
namespace joint {
constexpr uint32_t kMoved = 0x2;               // its own matrix or scale changed: it must be placed
constexpr uint32_t kPlaced = 0x4;              // placed by this pass, so its children must be too
constexpr uint32_t kAsked = 0x10;              // an object is told once its turn has come (H3dJointCall)
constexpr uint32_t kOwnSize = 0x400000;        // kind 1: its parent's scale is not handed to it
constexpr uint32_t kNoScale = 0x2800000;       // the pair: its scale is 1
constexpr uint32_t kNoMove = 0xC000000;        // the pair: its matrix is the identity
constexpr uint32_t kNoScaleSoFar = 0x28000000; // the pair, kind 2: its scale times every parent's is 1
constexpr uint32_t kFromParent = 0xE8000000;   // kind 2: what a joint keeps when both it (4 bits lower) and its parent have it
constexpr uint32_t kChanged = 0xCC000000;      // what no longer holds once the object asked has changed the joint
}  // namespace joint

// What an instance can be given to change joints of its own choice (the bit kAsked) as they are placed: its vtable's first
// slot, given the skeleton and the joint's number. Nonzero: it changed the joint's place (BchSkeleton::inverses).
class H3dJointCall {
public:
    virtual int32_t placed(BchSkeleton& skeleton, int32_t joint) = 0;

protected:
    ~H3dJointCall() = default;
};

// 0x00676F18, or 0x00676BF4 with no `call`: every joint whose own pose changed, or whose parent was placed, placed in
// `inverses`, which from then on hold the joints' places; the joints with no parent from `root` (the origin when null).
// The scales of a skeleton of kind 0 are 0x00676BF4's own part, of kind 1 0x006772EC and 0x006776F8, of kind 2 0x00677B90
// and 0x00677FEC; any other kind is left as it is.
void h3dPlaceJoints(BchSkeleton& skeleton, const float root[12], H3dJointCall* call);

}  // namespace display
}  // namespace albw

#endif
