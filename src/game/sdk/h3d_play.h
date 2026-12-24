// NintendoWare's h3d animation player's work on a model (docs/animations.md, "How the game plays one"): an animation's
// tracks at a frame written into a model's joints, its materials or its meshes' visibility, and two animations' joints
// added up by weight. All are read from a .bch file as its loader leaves it. 3DS-level: no game header. The binary has
// no type names; these names are ours.
#ifndef ALBW_GAME_SDK_H3D_PLAY_H
#define ALBW_GAME_SDK_H3D_PLAY_H

#include <cstdint>

#include "game/sdk/h3d_animation.h"
#include "game/sdk/h3d_model.h"

namespace albw {
namespace display {

// How much of each joint has been added up so far: three floats a joint, of its size, its turn and its place.
struct H3dJointWeights {
    float* data = nullptr;
    uint32_t count = 0;   // the floats
};

// How the first track of an animation holds its values (its entry's +0x06), which the whole animation goes by.
enum H3dTrackForm : uint16_t {
    kTrackCurves = 4,     // nine curves or numbers: size, turn, place
    kTrackBaked = 7,      // a size, a quaternion and a place for each frame
    kTrackMatrices = 9,   // a whole matrix for each frame
};
uint16_t h3dTrackForm(const H3dResource& h, BchRef animation, uint32_t listPc, uint32_t entryPc, uint32_t formPc);

// 0x006905DC: each track of the skeletal animation at `frame` written into the pose of the joint it moves (`targets`): the
// parts it has, the others left as they are. An animation of whole matrices writes the joint's matrix in the model
// (the skeleton's +0x14) instead.
void h3dPlayJoints(const H3dResource& h, BchRef animation, BchSkeleton& skeleton, const H3dTargets& targets,
                   const H3dFrames& slots, float frame);

// 0x00568068: one track (`i`) at `frame` written into `pose`, its curves' keys searched each time. An animation of whole matrices writes
// nothing.
void h3dPlayTrack(const H3dResource& h, BchRef animation, uint32_t i, BchBonePose& pose, float frame);

// 0x0069077C: as above, but each part times `weight` added to what is in the pose, or to nothing when no weight has been
// added to that part yet. A turn is added as a quaternion, which the first four places of the matrix's rotation (0, 1, 2
// and 4) hold until h3dFinishJoints. FIX (A): whole matrices (which its callers keep from it) are read as baked values.
void h3dBlendJoints(const H3dResource& h, BchRef animation, BchSkeleton& skeleton, const H3dJointWeights& weights,
                    const H3dTargets& targets, const H3dFrames& slots, float frame, float weight);

// 0x00678674: each joint's added parts divided by their weights and its turn made a matrix again. A joint no weight was
// added to keeps its pose. Once a joint's turns have added up to nothing, the joints after it are left as they are (added
// up, not divided), as the original leaves them.
void h3dFinishJoints(const H3dJointWeights& weights, BchSkeleton& skeleton);

// 0x00567588 and 0x0068FDFC: each track of the material animation at `frame` written into the state of the material it
// moves: a color, a texture's turn, size or place, or which of `textures` it shows.
void h3dPlayMaterials(const H3dResource& h, BchRef animation, BchStateSet* states, const H3dTargets& targets,
                      const H3dTextures& textures, const H3dFrames& slots, float frame);

// 0x00567F30: each track of the visibility animation at `frame`: a mesh's bit (kind 0x2F), or whether the whole model is
// shown.
void h3dPlayVisibility(const H3dResource& h, BchRef animation, BchBits& bits, const H3dTargets& targets, float frame);

}  // namespace display
}  // namespace albw

#endif
