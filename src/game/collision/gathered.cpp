// The faces gathered around someone (gathered.h), decompiled by hand.
#include "game/collision/gathered.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "game/collision/ball.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/file_tree.h"
#include "game/common/not_ported.h"
#include "game/common/stage_lookups.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/engine/vec_math.h"

namespace albw {

// 0x004A8930
void gatherSquares(CollisionMgr& mgr, const float place[3], NearSquares& out, uint32_t layer) {
    constexpr int32_t kRow = 26, kCells = CollisionMgr::kCells;
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x004A894C, "no object at 0x0070C8E0");
    if (!map->stage)   // FIX (A): docs/fixes.md
        originalFaults(0x004A8950, "no stage");
    const int32_t cell = int32_t(CollisionMgr::cellOf(place, map->stage->room));
    // In the original's order. It checks each for the grid's two ends, and not for the ends of a row.
    for (const int32_t step : {0, -kRow, -kRow - 1, -kRow + 1, -1, 1, kRow, kRow + 1, kRow - 1}) {
        const int32_t at = cell + step;
        if (at >= 0 && at < kCells && out.count < NearSquares::kMost)
            out.lists[out.count++] = &mgr.cells[at][layer < CollisionMgr::kLayers ? layer : 0];
    }
}

// 0x0042E7F4
bool gatherFaces(FileShape& shape, const BallQuery* queries, int32_t count) {
    FileQuestion::sNow.gathering = 1;
    shape.nearEnd = shape.nearFaces;
    if (count == 1) {
        shape.nearSeveral = 0;
        if (!queries->to)   // FIX (A): docs/fixes.md
            originalFaults(0x00115C54, "a ball without an end: read through null");
        vec3_add(shape.nearPlace, queries->to, queries->offset);
        shape.nearRadius = queries->radius;
        shape.ball(nullptr, *queries);
    } else {
        shape.nearSeveral = 1;
        for (int32_t i = 0; i < count; ++i)
            shape.ball(nullptr, queries[i]);
    }
    FileQuestion::sNow.gathering = 0;
    *shape.nearEnd = 0;
    return shape.nearFaces[0] != 0;
}

// 0x004ED9F4
void gatherFromCollider(Collider& collider, const BallQuery* queries, int32_t count, const BallShape& ball) {
    FileShape* const shape = collider.fileShape;
    if (!shape)
        return;
    const float reach = ball.half + queries->length;
    const float* const at = ball.position;
    // A number that does not compare leaves the shape out.
    for (const int i : {0, 2, 1})
        if (arm_fcmp(shape->boxMin[i], at[i] + reach).hi() || arm_fcmp(shape->boxMax[i], at[i] - reach).lt())
            return;
    gatherFaces(*shape, queries, count);
}

namespace {

// What 0x004A8334 and 0x004AA9FC do alike.
struct Gathering {
    const BallQuery* queries;
    int32_t count;
    uint32_t number;
    const BallShape& ball;

    void list(const sead::ListImpl& of) const {
        for (const sead::ListNode* node = of.front(); node != of.end(); node = node->next) {
            Collider& collider = *static_cast<const sead::TListMember<Collider>*>(node)->data;
            CollisionMgr::sAsked = &collider;
            if (number != collider.actor && collider.on != 0 && collider.fileShape)
                gatherFromCollider(collider, queries, count, ball);
            CollisionMgr::sAsked = nullptr;
        }
    }

    // The squares about the ball; the original's are static (0x0073426C, 0x0073423C), but nobody gathers within another's gathering.
    void squares(CollisionMgr& mgr, uint32_t layer) const {
        NearSquares near;
        gatherSquares(mgr, ball.position, near, layer);
        for (int32_t i = 0; i < near.count; ++i)
            list(*near.lists[i]);
    }
};

// What 0x004A8564 and 0x004AACA0 begin with: the ball where it is, from where it was.
void ballOf(BallShape& ball, const BallQuery& query) {
    if (!query.to || !query.from)   // FIX (A): docs/fixes.md
        originalFaults(0x00115C58, "a ball without one of its ends: read through null");
    vec3_add(ball.position, query.offset, query.to);
    vec3_add(ball.from, query.offset, query.from);
    std::memcpy(ball.last, ball.from, 12);
    ball.half = query.radius;
}

}  // namespace

// 0x004A8334
void gatherColliders(CollisionMgr* mgr, const BallQuery* queries, int32_t count, uint32_t number, const BallShape& ball, uint32_t layers) {
    const Gathering gathering{queries, count, number, ball};
    for (int32_t layer = CollisionMgr::kLayers - 1; layer >= 0; --layer) {
        if ((layers >> layer & 1) == 0)
            continue;
        if (!mgr)   // FIX (A): docs/fixes.md
            originalFaults(0x004A83C0, "no object at 0x00709D28");
        for (const sead::ListNode* node = mgr->mBF3C.front(); node != mgr->mBF3C.end(); node = node->next)
            gathering.list(static_cast<const sead::TListNode<sead::ListImpl>*>(node)->data[layer]);
        gathering.squares(*mgr, uint32_t(layer));
    }
}

// 0x004AA9FC
void gatherInRoom(CollisionMgr* mgr, const BallQuery* queries, int32_t count, uint32_t number, int16_t room, const BallShape& ball, uint32_t layers) {
    const int32_t in = room == 0xFF ? CollisionMgr::roomOf(number, 0x004AAA5C, 0x004AAA68) : room;
    if (in < 0)
        return gatherColliders(mgr, queries, count, number, ball, layers);
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x004AAA7C, "no object at 0x0070C8E0");
    const Gathering gathering{queries, count, number, ball};
    for (int32_t layer = CollisionMgr::kLayers - 1; layer >= 0; --layer) {
        if ((layers >> layer & 1) == 0)
            continue;
        gathering.list(stageRoom(map, in, 0x004AAA7C, 0x004AAB58, 0x004AAB58).m4B4[layer]);
        if (!mgr)   // FIX (A): docs/fixes.md
            originalFaults(0x004AAC10, "no object at 0x00709D28: a list of its read through null");
        gathering.squares(*mgr, uint32_t(layer));
    }
}

// 0x004A8564
void gatherAround(CollisionMgr* mgr, const BallQuery& query, uint32_t number, uint32_t layers) {
    BallShape ball;   // 0x00432F74
    ballOf(ball, query);
    gatherColliders(mgr, &query, 1, number, ball, layers);
}

// 0x004AACA0
void gatherAroundInRoom(CollisionMgr* mgr, const BallQuery& query, uint32_t number, int16_t room, uint32_t layers) {
    BallShape ball;   // 0x00432F74
    ballOf(ball, query);
    gatherInRoom(mgr, &query, 1, number, room, ball, layers);
}

}  // namespace albw
