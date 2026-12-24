// The shapes the actors touch things with (shape.h), decompiled by hand.
#include "game/collision/shape.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/actor/actor_profile.h"
#include "game/common/not_ported.h"
#include "game/common/stage_file.h"
#include "game/engine/geometry_leaves.h"
#include "game/engine/mtx_math.h"
#include "game/engine/sin_cos_table.h"
#include "game/engine/vec_math.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

constexpr uint16_t kSmallEntryFlags = 0x224;
const float kUp[3] = {0.0f, 1.0f, 0.0f};   // 0x007A923C

void copy3(float out[3], const float in[3]) { std::memcpy(out, in, 12); }

}  // namespace

// 0x004356B4
void Shape::update() {
    if (updated == 0) {
        updated = 1;
        copy3(last, position);
    }
    copy3(from, last);
    updateBox();
    copy3(last, position);
}

// 0x006824D4
void Shape::place(const float size[3], const float* matrix, const float at[3]) {
    const auto turnedBy = [matrix](uint32_t address) {
        if (!matrix)   // FIX (A): docs/fixes.md
            originalFaults(address, "a shape turned as a model that is not there");
        return matrix;
    };
    switch (type) {
    case Point:
        copy3(position, at);
        break;
    case Plane: {
        const float* const m = turnedBy(0x00682544);
        const float up[3] = {m[1], m[5], m[9]};
        copy3(static_cast<PlaneShape*>(this)->normal, up);
        break;
    }
    case Ball:
        copy3(position, at);
        static_cast<BallShape*>(this)->half = size[0] * 0.5f;
        break;
    case Cylinder:
        copy3(position, at);
        copy3(static_cast<CylinderShape*>(this)->size, size);
        break;
    case Box: {
        auto& box = *static_cast<BoxShape*>(this);
        copy3(position, at);
        mtx33_from_mtx34(box.matrix, turnedBy(0x001151D8));
        copy3(box.size, size);
        break;
    }
    case Capsule: {
        auto& capsule = *static_cast<CapsuleShape*>(this);
        const float* const m = turnedBy(0x006825F4);
        const float up[3] = {m[1], m[5], m[9]};
        float along[3];
        vec3_scale(along, up, size[1]);
        vec3_add(capsule.ends[0], at, along);
        vec3_sub(capsule.ends[1], at, along);
        capsule.radius = size[0] * 0.5f;
        break;
    }
    default:
        break;
    }
    update();
}

// 0x0043244C. A small square about it, and all heights.
void PointShape::updateBox() {
    constexpr float kAside = 0.01f, kHeight = 1000.0f;
    for (int i = 0; i < 3; ++i) {
        boxMin[i] = i == 1 ? -kHeight : position[i] - kAside;
        boxMax[i] = i == 1 ? kHeight : position[i] + kAside;
    }
}

// 0x00432374. The original's slip: the empty box instead of an endless one, so whoever asks a plane's box first never gets to the plane.
void PlaneShape::updateBox() {
    for (int i = 0; i < 3; ++i) {
        boxMin[i] = FLT_MAX;
        boxMax[i] = -FLT_MAX;
    }
}

// 0x00433020
void CapsuleShape::updateBox() {
    for (int i = 0; i < 3; ++i) {
        float low = FLT_MAX, high = -FLT_MAX;
        for (const float (&end)[3] : ends) {
            low = arm_fcmp(low, end[i]).gt() ? end[i] : low;
            high = arm_fcmp(high, end[i]).gt() ? high : end[i];   // the end also when the two do not compare
        }
        boxMin[i] = low - radius;
        boxMax[i] = high + radius;
    }
}

// 0x00432F48
void BallShape::updateBox() {
    const float size = half * 2.0f;
    box_from_center_size(boxMin, position, size, size, size);
}

// 0x00433694. The box of a cylinder that stands upright: as deep as it is wide.
void CylinderShape::updateBox() {
    m64 = size[0] * 0.5f;
    m68 = size[1] * 0.5f;
    box_from_center_size(boxMin, position, size[0], size[1], size[0]);
}

// The corners' order counts: which NaN or which zero stays depends on it.
void boxOfTurned(float boxMin[3], float boxMax[3], const float low[3], const float high[3], const float matrix[9]) {
    static constexpr bool kHigh[8][3] = {{false, false, false}, {true, false, false}, {true, false, true},
                                         {false, false, true},  {false, true, false}, {true, true, false},
                                         {true, true, true},    {false, true, true}};
    for (int i = 0; i < 3; ++i) {
        boxMin[i] = FLT_MAX;
        boxMax[i] = -FLT_MAX;
    }
    for (const bool (&high3)[3] : kHigh) {
        float corner[3];
        for (int i = 0; i < 3; ++i)
            corner[i] = high3[i] ? high[i] : low[i];
        mtx33_transform_vector(corner, matrix, corner);
        for (int i = 0; i < 3; ++i) {
            if (albw_fcmp_gt(boxMin[i], corner[i]))
                boxMin[i] = corner[i];
            if (albw_fcmp_le(boxMax[i], corner[i]))   // also when the two do not compare
                boxMax[i] = corner[i];
        }
    }
}

// 0x004364B0
void BoxShape::updateBox() {
    float high[3], low[3];
    vec3_scale(high, size, 0.5f);
    for (int i = 0; i < 3; ++i)
        low[i] = -size[i];
    vec3_scale(low, low, 0.5f);
    boxOfTurned(boxMin, boxMax, low, high, matrix);
    vec3_add(boxMin, boxMin, position);
    vec3_add(boxMax, boxMax, position);
}

// 0x00435714
Shape* makeShape(int32_t type) {
    switch (type) {
    case Shape::Point: return game_new<PointShape>();
    case Shape::Plane: return game_new<PlaneShape>();
    case Shape::Ball: return game_new<BallShape>();
    case Shape::Cylinder: return game_new<CylinderShape>();
    case Shape::Box: return game_new<BoxShape>();
    case Shape::Capsule: return game_new<CapsuleShape>();
    default: return nullptr;
    }
}

// 0x0054D884
const ActorShape& actorShape(const ActorProfile& profile, uint32_t index) {
    static const ActorShape kNone{Shape::Ball, 0, {0.0f, 0.0f, 0.0f}};   // 0x0072AA58
    return index < 4 ? profile.shapes[index] : kNone;
}

// 0x0054DE54
float halfSize(const ActorProfile& profile, const Placement& record, uint32_t index, int32_t way) {
    const ActorShape& shape = actorShape(profile, index);
    if (shape.type != Shape::Ball && shape.type != Shape::Cylinder && shape.type != Shape::Box)
        return 0.0f;
    const int i = way == 0 ? 0 : way == 1 ? 1 : 2;
    return record.scale[i] * shape.scale[i] * 0.5f;
}

// 0x004D7E0C
void turnMatrix(float out[9], uint32_t x, uint32_t y) {
    float sinX = 0.0f, cosX = 1.0f, sinY, cosY;
    angle_table_pair(sinCosTable(), &sinY, &cosY, y);
    if (x != 0)
        angle_table_pair(sinCosTable(), &sinX, &cosX, x);
    out[0] = cosY;
    out[1] = sinX * sinY;
    out[2] = cosX * sinY;
    out[3] = 0.0f;
    out[4] = cosX;
    out[5] = -sinX;
    out[6] = -sinY;
    out[7] = sinX * cosY;
    out[8] = cosX * cosY;
}

// 0x004D8240
void turnVector(float out[3], uint32_t x, uint32_t y, float length) {
    float sinX = 0.0f, cosX = 1.0f, sinY, cosY;
    angle_table_pair(sinCosTable(), &sinY, &cosY, y);
    if (x != 0)
        angle_table_pair(sinCosTable(), &sinX, &cosX, x);
    const float across = length * cosX;
    out[0] = across * sinY;
    out[1] = -(length * sinX);
    out[2] = across * cosY;
}

// 0x004D8054
void moveAlong(float place[3], uint32_t angle, float length) {
    float x, z;
    angle_table_pair(sinCosTable(), &x, &z, angle);
    place[0] = albw_vfp_mla(place[0], x, length);
    place[2] = albw_vfp_mla(place[2], z, length);
}

// 0x0054D978
Shape* makeActorShape(const ActorProfile& profile, const Placement& record, uint32_t index) {
    const ActorShape& own = actorShape(profile, index);
    Shape* const shape = makeShape(own.type);
    if (!shape)
        return nullptr;
    if (record.type == 5 || record.type == 6)
        shape->flags = kSmallEntryFlags;

    // Its place raised by half its height, along its own up.
    auto standOn = [&](const float matrix[9]) {
        float up[3];
        vec3_scale(up, kUp, halfSize(profile, record, index, 1));
        mtx33_transform_vector(shape->position, matrix, up);
        vec3_add(shape->position, shape->position, record.position);
    };
    auto setSize = [&](float size[3]) {
        for (int i = 0; i < 3; ++i)
            size[i] = record.scale[i] * own.scale[i];
    };
    switch (shape->type) {
    case Shape::Point: copy3(shape->position, record.position); break;
    case Shape::Plane: {
        auto& plane = static_cast<PlaneShape&>(*shape);
        turnVector(plane.normal, record.angles[0], record.angles[1], 1.0f);
        const float* const p = record.position;
        plane.distance = std::sqrt(albw_vfp_mla(albw_vfp_mla(p[0] * p[0], p[1], p[1]), p[2], p[2]));
        break;
    }
    case Shape::Ball: {
        const float half = halfSize(profile, record, index, 1);
        copy3(shape->position, record.position);
        shape->position[1] = record.position[1] + half;
        static_cast<BallShape&>(*shape).half = half;
        break;
    }
    case Shape::Cylinder: {
        float matrix[9];
        turnMatrix(matrix, record.angles[0], record.angles[1]);
        standOn(matrix);
        setSize(static_cast<CylinderShape&>(*shape).size);
        break;
    }
    case Shape::Box: {
        auto& box = static_cast<BoxShape&>(*shape);
        turnMatrix(box.matrix, record.angles[0], record.angles[1]);
        standOn(box.matrix);
        setSize(box.size);
        break;
    }
    case Shape::Capsule: {
        auto& capsule = static_cast<CapsuleShape&>(*shape);
        float up[3], middle[3];
        vec3_scale(up, kUp, own.scale[1] * record.scale[1]);
        vec3_add(middle, record.position, up);
        vec3_sub(capsule.ends[0], middle, up);
        vec3_add(capsule.ends[1], middle, up);
        capsule.radius = own.scale[0] * record.scale[0];
        break;
    }
    default: break;
    }
    copy3(shape->last, shape->position);
    copy3(shape->from, shape->position);
    return shape;
}

}  // namespace albw
