// What the collision makes ready for those who go flat along walls (wall_shapes.h), decompiled by hand.
#include "game/collision/wall_shapes.h"

#include <cstring>
#include <new>

#include "crt/arm_arith.h"
#include "game/collision/collision_file.h"
#include "game/collision/shape.h"
#include "game/common/not_ported.h"
#include "game/engine/vec_math.h"
#include "game/sead/heap.h"

namespace albw {

WallShape gWallShapes[kWallShapes];
int32_t gWallCorners[0x100];
WallMemory* WallMemory::sInstance;

namespace {

constexpr float kFar = 1000.0f;
// 0x0073483C, set by 0x00435920 itself
constexpr float kPlaneCorners[2][3][3] = {{{-kFar, -kFar, 0.0f}, {kFar, -kFar, 0.0f}, {-kFar, kFar, 0.0f}},
                                          {{kFar, kFar, 0.0f}, {-kFar, kFar, 0.0f}, {kFar, -kFar, 0.0f}}};
constexpr float kPlaneNormal[3] = {0.0f, 0.0f, 1.0f};   // 0x007A9248
// 0x00734E9C and 0x00734EFC, set by the static initializer 0x005AEFA8
constexpr float kBoxCorners[8][3] = {{-0.5f, -0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, 0.5f}, {-0.5f, -0.5f, 0.5f},
                                     {0.5f, -0.5f, 0.5f},   {0.5f, 0.5f, 0.5f},   {0.5f, 0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}};
constexpr float kBoxNormals[12][3] = {{-1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f},  {0.0f, 0.0f, 1.0f},
                                      {1.0f, 0.0f, 0.0f},  {1.0f, 0.0f, 0.0f},  {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f, -1.0f},
                                      {0.0f, -1.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, {0.0f, 1.0f, 0.0f},  {0.0f, 1.0f, 0.0f}};
constexpr uint16_t kBoxTriangles[12][3] = {{2, 1, 0}, {3, 2, 0}, {5, 2, 3}, {4, 5, 3}, {6, 5, 7}, {7, 5, 4},   // 0x006947A4
                                           {1, 6, 0}, {6, 7, 0}, {0, 7, 3}, {3, 7, 4}, {1, 2, 6}, {2, 5, 6}};

WallTriangle gPlaneTriangles[2];   // 0x007348EC
WallTriangle gBoxTriangles[12];    // 0x007349BC

void across(float out[3], const float a[3], const float b[3]) {
    vec3_cross(out, a, b);
    vec3_normalize(out);
}

}  // namespace

// 0x00434E18
void WallTriangle::make(const float corners[3][3], const float normal_[3]) {
    std::memcpy(corner, corners[0], sizeof corner);
    std::memcpy(normal, normal_, sizeof normal);
    float side[3];
    vec3_sub(side, corners[1], corners[0]);
    across(sides[1], side, normal_);
    vec3_sub(side, corners[2], corners[0]);
    across(sides[0], normal_, side);
    vec3_sub(side, corners[1], corners[2]);
    across(sides[2], normal_, side);
    vec3_sub(side, corners[1], corners[0]);
    height = albw_vfp_mla(albw_vfp_mla(sides[2][0] * side[0], sides[2][1], side[1]), sides[2][2], side[2]);
    depth = CollisionFile::sSmallest.depth;
    depthSquared = depth * depth;
}

// 0x00435920
void makeWallShapes() {
    for (int32_t type = 0; type < kWallShapes; ++type) {
        WallShape& shape = gWallShapes[type];
        if (shape.triangles)
            continue;
        if (type == Shape::Plane) {
            for (int32_t i = 0; i < 2; ++i)
                gPlaneTriangles[i].make(kPlaneCorners[i], kPlaneNormal);
            shape = {2, gPlaneTriangles};
        } else if (type == Shape::Cylinder || type == Shape::Box || type == Shape::Capsule) {
            for (int32_t i = 0; i < 12; ++i) {
                float corners[3][3];
                for (int32_t k = 0; k < 3; ++k)
                    std::memcpy(corners[k], kBoxCorners[kBoxTriangles[i][k]], sizeof corners[k]);
                gBoxTriangles[i].make(corners, kBoxNormals[i]);
            }
            shape = {12, gBoxTriangles};
        }
    }
}

// 0x0043283C
void numberWallCorners() {
    for (int32_t i = 0; i < 0x100; ++i)
        gWallCorners[i] = i;
}

// 0x001E8E70
void WallMemory::create() {
    sInstance = game_new<WallMemory>();
    if (sInstance) {
        for (auto& t : sInstance->things)
            t.allocBuffer(kMost);
    } else if (sead::allocFromHeap(kMost * (Thing::k3dsSize + 4), nullptr, 4, 1)) {   // FIX (A): docs/fixes.md
        originalFaults(0x001E8F60, "no room for the walls' memory: its first part written through null");
    }
}

}  // namespace albw
