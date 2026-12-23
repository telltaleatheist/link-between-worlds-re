#include "game/sdk/h3d_pose.h"

#include <cstring>

#include "crt/arm_mul_fz.h"
#include "game/engine/mtx_math.h"

namespace albw {
namespace display {

namespace {

bool hasAll(uint32_t flags, uint32_t bits) { return (flags & bits) == bits; }

// `m` with its three axes scaled, its place as it is.
void scaleAxes(float out[12], const float m[12], const float scale[3]) {
    for (int row = 0; row < 3; ++row) {
        for (int axis = 0; axis < 3; ++axis)
            out[4 * row + axis] = albw_f32_mul_fz(m[4 * row + axis], scale[axis]);
        std::memcpy(&out[4 * row + 3], &m[4 * row + 3], 4);
    }
}

// The same with the scale taken away again: a scale of 0 gives infinities and NaNs, as on the 3DS.
void unscaleAxes(float out[12], const float m[12], const float scale[3]) {
    const float over[3] = {1.0f / scale[0], 1.0f / scale[1], 1.0f / scale[2]};
    scaleAxes(out, m, over);
}

float* scaleSoFar(BchSkeleton& sk, uint32_t joint) { return reinterpret_cast<float*>(sk.m1C + 12 * joint); }

// A joint with no parent, the same for every kind.
void placeRoot(BchSkeleton& sk, uint32_t i, const float* root) {
    const BchBonePose& pose = sk.poses[i];
    float* const place = sk.inverses[i];
    if (hasAll(pose.flags, joint::kNoMove)) {
        if (root)
            std::memcpy(place, root, sizeof sk.inverses[i]);
        else
            mtx34_identity(place);   // 0x003E2134's
    } else if (root) {
        mtx34_multiply(place, root, pose.matrix);   // 0x00114E74
    } else {
        std::memcpy(place, pose.matrix, sizeof pose.matrix);
    }
    if (sk.kind == 2) {
        const float one[3] = {1.0f, 1.0f, 1.0f};
        std::memcpy(scaleSoFar(sk, i), hasAll(pose.flags, joint::kNoScale) ? one : pose.scale, sizeof one);
    }
}

// Kind 0: a joint takes its parent's scale. A parent placed in this pass has its scale put on only at the end
// (h3dPlaceJoints), so it is put on here for the child; one placed earlier has it already.
void placeScaled(BchSkeleton& sk, uint32_t i, uint32_t parent) {
    const BchBonePose& from = sk.poses[parent];
    const float* parentPlace = sk.inverses[parent];
    float scaled[12];
    if (!hasAll(from.flags, joint::kNoScale) && (from.flags & joint::kPlaced)) {
        scaleAxes(scaled, parentPlace, from.scale);
        parentPlace = scaled;
    }
    mtx34_multiply(sk.inverses[i], parentPlace, sk.poses[i].matrix);
}

// A joint that keeps its own size: the parent's scale moves it but does not reach its axes. `onAxes` is the scale the
// parent's axes have when it was placed before this pass.
void placeUnscaled(BchSkeleton& sk, uint32_t i, uint32_t parent, const float onAxes[3]) {
    const BchBonePose& from = sk.poses[parent];
    float* const place = sk.inverses[i];
    std::memcpy(place, sk.poses[i].matrix, sizeof sk.inverses[i]);
    for (int row = 0; row < 3; ++row)
        place[4 * row + 3] = albw_f32_mul_fz(place[4 * row + 3], from.scale[row]);
    if (from.flags & joint::kPlaced) {
        mtx34_multiply(place, sk.inverses[parent], place);
    } else {
        float plain[12];
        unscaleAxes(plain, sk.inverses[parent], onAxes);
        mtx34_multiply(place, plain, place);
    }
}

// Kind 2: no joint takes its parent's scale by its place; the scales are multiplied apart, down the tree.
void placeByScaleSoFar(BchSkeleton& sk, uint32_t i, uint32_t parent) {
    BchBonePose& pose = sk.poses[i];
    const uint32_t own = pose.flags & ~joint::kFromParent;
    pose.flags = own | (sk.poses[parent].flags & own << 4 & joint::kFromParent);
    if (hasAll(sk.poses[parent].flags, joint::kNoScaleSoFar))
        mtx34_multiply(sk.inverses[i], sk.inverses[parent], pose.matrix);
    else
        placeUnscaled(sk, i, parent, scaleSoFar(sk, parent));
    float* const all = scaleSoFar(sk, i);
    const float* const parents = scaleSoFar(sk, parent);
    if (hasAll(pose.flags, joint::kNoScale))
        std::memmove(all, parents, 12);
    else
        for (int axis = 0; axis < 3; ++axis)
            all[axis] = albw_f32_mul_fz(parents[axis], pose.scale[axis]);
}

}  // namespace

// 0x00676BF4, 0x006772EC, 0x00677B90; with a call 0x00676F18, 0x006776F8, 0x00677FEC
void h3dPlaceJoints(BchSkeleton& sk, const float root[12], H3dJointCall* call) {
    if (sk.kind > 2)
        return;
    const int32_t count = int32_t(sk.idCount);
    for (int32_t i = 0; i < count; ++i) {
        BchBonePose& pose = sk.poses[i];
        pose.flags &= ~joint::kPlaced;
        const int32_t parent = sk.ids[i];
        const bool hasParent = parent < count;   // the file has 0xFFFF for none
        if ((pose.flags & joint::kMoved) || (hasParent && (sk.poses[parent].flags & joint::kPlaced))) {
            if (!hasParent)
                placeRoot(sk, uint32_t(i), root);
            else if (sk.kind == 2)
                placeByScaleSoFar(sk, uint32_t(i), uint32_t(parent));
            else if (sk.kind == 1 && (pose.flags & joint::kOwnSize) && !hasAll(sk.poses[parent].flags, joint::kNoScale))
                placeUnscaled(sk, uint32_t(i), uint32_t(parent), sk.poses[parent].scale);
            else
                placeScaled(sk, uint32_t(i), uint32_t(parent));
            pose.flags = (pose.flags & ~joint::kMoved) | joint::kPlaced;
        }
        if (call && (pose.flags & joint::kAsked) && call->placed(sk, i))
            pose.flags = (pose.flags & ~joint::kChanged) | joint::kPlaced;
    }
    // each joint placed gets its scale on its axes, last, so that its children above saw it without
    for (int32_t i = 0; i < int32_t(sk.idCount); ++i) {
        const BchBonePose& pose = sk.poses[i];
        if ((pose.flags & joint::kPlaced) && !hasAll(pose.flags, sk.kind == 2 ? joint::kNoScaleSoFar : joint::kNoScale))
            scaleAxes(sk.inverses[i], sk.inverses[i], sk.kind == 2 ? scaleSoFar(sk, uint32_t(i)) : pose.scale);
    }
}

}  // namespace display
}  // namespace albw
