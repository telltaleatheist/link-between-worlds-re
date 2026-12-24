// Who is hit (docs/collision.md, "Who is hit"), decompiled by hand: what a target makes of a shape that is tried, and who is told.
#include "crt/arm_arith.h"
#include "game/actor/actor_profile.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/shape_line.h"
#include "game/collision/shape_pair.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"

namespace albw {

namespace {

void tellOf(LineAnswer& answer, const Shape& shape) {
    answer.kind = shape.flags;
    answer.m24 = shape.m2C;
    for (int i = 0; i < 3; ++i)
        answer.at[i] = shape.position[i];
}

}  // namespace

// 0x004EDD4C
bool CollisionTarget::touchedBy(float push[6], CollisionQuery& query) {
    if (!shape || !query.shape)   // FIX (A): docs/fixes.md
        originalFaults(shape ? 0x004EDD6C : 0x004EDD68, "a target or a query with no shape: its box read through null");
    for (int i = 0; i < 3; ++i)
        if (arm_fcmp(shape->boxMin[i], query.shape->boxMax[i]).hi() || arm_fcmp(query.shape->boxMin[i], shape->boxMax[i]).hi())
            return false;
    if (!takes(query))
        return false;
    LineAnswer room;
    LineAnswer* const answer = listener || push || query.listener ? &room : nullptr;
    return meets(answer, query) && tell(push, answer, query);
}

// 0x004EDEDC
bool CollisionTarget::meets(LineAnswer* answer, const CollisionQuery& query) const {
    return shape && shapesTouch(*shape, *query.shape, answer);
}

// 0x00589DFC. What an asker without a reaction finds in its actor it keeps for the next target.
bool CollisionTarget::takes(CollisionQuery& query) const {
    if (!query.reaction) {
        // sead's type check against the object at 0x006F64F4
        const auto* const actor = dynamic_cast<const Actor006F64F4*>(Object00706E20::find(Object00706E20::sInstance, query.number));
        if (!actor || !actor->m3A0)
            return true;
        query.reaction = actor->m3A0;
    }
    const ActorReaction& reaction = *query.reaction;
    // A quirk: 0x12, past the eighteen, is taken as the first of them.
    if (hit.m1 <= kHitWeapons && (reaction.taken[hit.m1 < kHitWeapons ? hit.m1 : 0] & 0xFF) == 0)
        return false;
    return (hit.groups & albw_lsl(1, uint16_t(reaction.targetList))) != 0;
}

// 0x004EDEFC. In this order: `first` of the asker, the target's own, `listener` of the asker. The asker is told of the target, with the way out for
// the asker; the target of the asker, with the way out for itself. Without an answer to tell, nobody is told and it is touched.
bool CollisionTarget::tell(float push[6], LineAnswer* answer, const CollisionQuery& query) {
    if (!answer)
        return true;
    answer->part = albw_f32_bits(m38);
    answer->m38 = push != nullptr;
    const auto ofThis = [&] {
        tellOf(*answer, *shape);
        answer->number = number;
        answer->hit = &hit;
        answer->reaction = nullptr;
    };
    const auto pushOut = [&] {
        if (!push)
            return;
        float way[3];
        vec3_scale(way, answer->normal, answer->m1C);
        if (query.m20)
            vec3_scale(way, way, m3C);
        grow_bounds(reinterpret_cast<uint8_t*>(push), reinterpret_cast<const uint8_t*>(way));
    };
    if (query.first) {
        ofThis();
        turnAnswer(*answer);
        const bool counts = query.first->met(*answer);
        turnAnswer(*answer);
        if (!counts) {   // a quirk: it is pushed all the same, and into the target
            pushOut();
            return false;
        }
    }
    if (listener) {
        tellOf(*answer, *query.shape);
        answer->number = query.number;
        answer->hit = nullptr;
        answer->reaction = query.reaction;
        if (!listener->met(*answer))
            return false;
    }
    if (query.listener) {
        ofThis();
        turnAnswer(*answer);
        if (!query.listener->met(*answer))
            return true;   // touched, and not pushed
    } else {
        for (float& v : answer->normal)
            v = -v;
    }
    pushOut();
    return true;
}

}  // namespace albw
