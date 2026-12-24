// A model instance placed: its matrix with its scale, leaned with the camera when it asks for that, then its joints
// (docs/poses.md). Decompiled by hand; the binary has no names for these.
#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_mul_fz.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/engine/camera_math.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_singleton.h"
#include "game/sdk/h3d_pose.h"

#include <cstring>

namespace albw {
namespace display {

// 0x0051E8AC. A NaN share is kept.
float RenderSingleton::leanShare(const float facing[3], float share, float upright) const {
    if (!m2B80)
        return 1.0f;
    float up = albw_f32_mul_fz(m2B74[0], facing[0]);
    up = up + albw_f32_mul_fz(m2B74[1], facing[1]);
    up = up + albw_f32_mul_fz(m2B74[2], facing[2]);
    if (up < 0.0f)
        up = 0.0f;
    return albw_f32_mul_fz(albw_f32_mul_fz(share, upright) - share, up) + share;
}

// 0x0051E5F8
void RenderSingleton::leanTurn(float out[9], const float facing[3], float share, float upright) const {
    if (m2B80) {
        const float part = leanShare(facing, share, upright);
        if (part != 1.0f) {
            const float angle = albw_f32_mul_fz(float(int32_t(m2B80)), part);
            uint32_t turn = uint32_t(albw_f32_to_s32(angle));   // rounded down; a NaN is one below 0
            if (float(int32_t(turn)) != angle && !(angle >= 0.0f))
                turn -= 1;
            float q[4];
            quat_from_axis_angle(gameTables().sinCos, q, m2B68, turn);   // 0x0048B5D4
            quat_to_mtx33(out, q);                                       // 0x00491404
            return;
        }
    }
    std::memcpy(out, m2B84, sizeof m2B84);   // 0x001151CC: the whole lean, the identity with none
}

// 0x004CEAF0. FIX (A): with no render singleton for the lean, no skeleton or one with no joints for an instance that has
// joints, read through null or written past them (docs/fixes.md).
void ModelInstance::placeJoints() {
    const float leans = albw_f32_from_bits(m134);
    if (leans > 0.0f) {
        const float facing[3] = {matrix80[2], matrix80[6], matrix80[10]};
        const RenderSingleton* const render = RenderSingleton::sInstance;
        if (!render)
            originalFaults(0x0051E608, "no render singleton: how far its camera leans read through null");
        render->leanTurn(rotation, facing, leans, albw_f32_from_bits(m138));
    }
    if (flags & 0x40000000) {
        for (int row = 0; row < 3; ++row) {
            for (int axis = 0; axis < 3; ++axis)
                matrixB0[4 * row + axis] = albw_f32_mul_fz(matrix80[4 * row + axis], scale[axis]);
            std::memcpy(&matrixB0[4 * row + 3], &matrix80[4 * row + 3], 4);
        }
        flags &= ~0x40000000u;
    }
    std::memcpy(matrix104, matrixB0, sizeof matrix104);   // 0x001151EC
    if (leans > 0.0f) {   // turned where it stands: its place stays
        float axes[9];
        mtx33_from_mtx34(axes, matrixB0);
        mtx33_multiply(axes, rotation, axes);
        for (int i = 0; i < 9; ++i)
            matrix104[i / 3 * 4 + i % 3] = axes[i];
    }
    if (skinned) {
        const bool moved = !(flags & 0x1000000);
        if (!skeleton)
            originalFaults(!moved ? (m16C ? 0x00676F24 : 0x00676C00) : leans > 0.0f ? 0x004CEDD8 : 0x004CEEF4,
                           "an instance with joints and no skeleton: read through null");
        if (moved) {   // the first joint has the instance's place to take
            if (!skeleton->poses || !skeleton->poseCount)
                originalFaults(leans > 0.0f ? 0x004CEDDC : 0x004CEEF8, "a skeleton with no joints: its first one's flags changed");
            skeleton->poses[0].flags |= joint::kMoved;
        }
        h3dPlaceJoints(*skeleton, matrix104, m16C);
    }
    flags |= 0x8000000;
}

// 0x004CFF28
void ModelInstance::sphere(float middle[3], float& radius) {
    if (!(flags & 0x8000000))
        placeJoints();
    mtx34_transform_point_copy(middle, matrix104, shadowCenter);   // 0x00115CA8
    const float x = scale[0], y = scale[1], z = scale[2];
    float most = z;   // also when one is a NaN
    if (x > y) {
        if (x > z)
            most = x;
    } else if (y > z) {
        most = y;
    }
    radius = albw_f32_mul_fz(shadowCenter[3], most);
}

}  // namespace display
}  // namespace albw
