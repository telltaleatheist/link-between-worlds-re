// The faces near a place (near_faces.h), decompiled by hand.
#include "game/collision/near_faces.h"

#include <cfloat>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/collision/collider.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/file_shape.h"
#include "game/collision/file_tree.h"
#include "game/collision/shape.h"
#include "game/collision/shape_pair.h"
#include "game/collision/wall_shapes.h"
#include "game/common/not_ported.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"

namespace albw {

CollisionMgr::CellLists gPlaceCells;
CollisionMgr::CellLists gShapeCells;

namespace {

// Whether the shape's box meets the one about the place, `radius` to each side; not when a number of theirs does not compare.
bool near(const Shape& shape, const float place[3], float radius) {
    for (int i = 0; i < 3; ++i)
        if (arm_fcmp(shape.boxMin[i], place[i] + radius).hi())
            return false;
    return !arm_fcmp(shape.boxMax[0], place[0] - radius).lt() && !arm_fcmp(shape.boxMax[2], place[2] - radius).lt()
        && !arm_fcmp(place[1] - radius, shape.boxMax[1]).hi();
}

// The box about the place, `reach` to each side, as flat as the place is.
struct FlatBox {
    float low[3] = {FLT_MAX, FLT_MAX, FLT_MAX};
    float high[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};

    FlatBox(const float place[3], float reach) {
        for (const int i : {0, 2}) {
            float corner[3];
            std::memcpy(corner, place, sizeof corner);
            corner[i] = corner[i] + reach;
            grow(corner);
            corner[i] = albw_vfp_mls(corner[i], reach, 2.0f);
            grow(corner);
        }
    }

private:
    void grow(const float corner[3]) { grow_bounds(reinterpret_cast<uint8_t*>(this), reinterpret_cast<const uint8_t*>(corner)); }
};

// Each collider in the lists `layers` has a bit for, from 0 up: of the squares that a box about the place, `radius` to each side, reaches, then of
// the rooms that are asked. `nullAt`: where a list of `cells` is read that is not there. FIX (A): docs/fixes.md
template <class Ask>
void askNear(CollisionMgr* mgr, const float place[3], float radius, uint32_t layers, CollisionMgr::CellLists& cells, uint32_t nullAt, const Ask& ask) {
    const float wide[3] = {radius, radius, radius};
    float low[3], high[3];
    vec3_sub(low, place, wide);
    vec3_add(high, place, wide);
    const auto askAll = [&](const sead::ListImpl& list) {
        for (const sead::ListNode* node = list.front(); node != list.end(); node = node->next)
            ask(*static_cast<const sead::TListMember<Collider>*>(node)->data);
    };
    for (uint32_t layer = 0; layer < CollisionMgr::kLayers; ++layer) {
        if ((layers >> layer & 1) == 0)
            continue;
        if (!mgr)
            originalFaults(nullAt, "no object at 0x00709D28: a list of its read through null");
        cells.count = 0;
        CollisionMgr::gatherCells(mgr, low, high, cells, layer);
        const int32_t count = cells.count;
        for (int32_t i = 0; i < count; ++i) {
            if (i >= cells.count)
                originalFaults(nullAt, "faces or shapes asked for within another asking left fewer squares: a list read through null");
            askAll(*cells.lists[i]);
        }
        for (const sead::ListNode* node = mgr->mBF3C.front(); node != mgr->mBF3C.end(); node = node->next)
            askAll(static_cast<const sead::TListNode<sead::ListImpl>*>(node)->data[layer]);
    }
}

}  // namespace

// 0x0042E8C8
bool facesGathered(FileShape& shape, FaceVisitor& visitor, uint32_t mask) {
    FileQuestion& question = FileQuestion::sNow;
    question.answered = 0;
    question.met = 0;
    question.enough = 0;
    question.m60 = FLT_MAX;
    visitGathered(shape, mask, visitor, {0x0042E914, 0x0042E920, 0x0042E970});
    return question.answered != 0;
}

// 0x004A9178
void facesOfCollider(Collider& collider, const float place[3], FaceVisitor& visitor, uint32_t mask, float reach, float radius, bool gathered) {
    if (collider.on == 0 || !collider.fileShape || !near(*collider.fileShape, place, radius))
        return;
    FileShape& shape = *collider.fileShape;
    CollisionMgr::sAsked = &collider;
    if (gathered) {
        if (shape.nearFaces[0] != 0)
            facesGathered(shape, visitor, mask);
    } else if (collider.transform) {
        auto& moved = static_cast<MovedFileShape&>(shape);
        const float inFile = moved.lengthIntoFile(reach);
        const bool oneCube = arm_fcmp(moved.mostAtPlace(), inFile).gt();
        float there[3];
        moved.intoFile(there, place);
        if (oneCube) {
            visitCubeAt(shape, there, mask, visitor);
        } else {
            const FlatBox box(there, reach);
            visitBox(shape, box.low, box.high, mask, visitor);
        }
    } else if (arm_fcmp(shape.mostAtPlace(), reach).gt()) {
        float there[3];
        vec3_sub(there, place, shape.position);
        visitCubeAt(shape, there, mask, visitor);
    } else {
        const FlatBox box(place, reach);
        float low[3], high[3];
        vec3_sub(low, box.low, shape.position);
        vec3_sub(high, box.high, shape.position);
        visitBox(shape, low, high, mask, visitor);
    }
    CollisionMgr::sAsked = nullptr;
}

// 0x004A9B88
bool askedFace(WallTriangle& out) {
    const Collider* const collider = CollisionMgr::sAsked;
    if (!collider || !collider->fileShape || !collider->fileShape->face)
        return false;
    out.take(*collider->fileShape, collider->transform);
    return true;
}

// 0x004AAD4C
void facesNear(CollisionMgr* mgr, const float place[3], FaceVisitor& visitor, uint32_t mask, float reach, float radius, uint32_t layers, bool gathered) {
    askNear(mgr, place, radius, layers, gPlaceCells, 0x004AAE5C, [&](Collider& collider) { facesOfCollider(collider, place, visitor, mask, reach, radius, gathered); });
}

// 0x004AAF44
void shapesNear(CollisionMgr* mgr, const float place[3], ShapeVisitor& visitor, uint32_t mask, float radius, uint32_t layers) {
    BallShape ball;
    std::memcpy(ball.position, place, sizeof ball.position);
    ball.half = radius;
    askNear(mgr, place, radius, layers, gShapeCells, 0x004AB088, [&](Collider& collider) {
        const Shape* const shape = collider.shape;
        if (collider.on == 0 || !shape || (mask >> (shape->flags & 0x1F) & 1) == 0 || !near(*shape, place, radius))
            return;
        CollisionMgr::sAsked = &collider;
        if (shapesTouch(ball, *shape, nullptr))
            visitor.visit(*shape, collider.actor);
        CollisionMgr::sAsked = nullptr;
    });
}

}  // namespace albw
