// A ball moved through the world (moved_ball.h), decompiled by hand.
#include "game/collision/moved_ball.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/collision/ball.h"
#include "game/collision/collider.h"
#include "game/collision/collision_file.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/shape.h"
#include "game/collision/shape_pair.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/stage_lookups.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"

namespace albw {

NearSquares gBallSquares[2][2];

BallParts gBallParts = {
    [](FileShape& shape, float* push, const LineQuery& query) {
        BallQuery ball;   // the same object on the 3DS
        ball.listener = query.listener;
        ball.mask = query.mask;
        ball.to = query.to;
        ball.from = query.from;
        ball.length = query.m24;
        ball.gathered = query.gathered;
        ball.steep = query.m29;
        ball.radius = query.m2C;
        std::memcpy(ball.offset, query.m30, sizeof ball.offset);
        return shape.ball(push, ball);
    },
};

namespace {

void copy3(float out[3], const float in[3]) { std::memcpy(out, in, 12); }

// Whether the shape's box meets the ball's own, larger by how far it goes; not when a number of theirs does not compare.
bool near(const Shape& shape, const BallShape& ball, float length) {
    const float reach = ball.half + length;
    for (int i = 0; i < 3; ++i)
        if (arm_fcmp(shape.boxMin[i], ball.position[i] + reach).hi() || arm_fcmp(shape.boxMax[i], ball.position[i] - reach).lt())
            return false;
    return true;
}

// One of the two ways through the world, and where the original reads what may not be there.
struct Way {
    CollisionMgr* mgr;
    int32_t room;            // below 0: the lists of every room that is asked, else its own, then those of every room
    NearSquares& squares;
    uint32_t atFirst;        // the first list
    uint32_t atSquare;
};

class Asked {
public:
    Asked(const Way& way_, const LineQuery& query_, float push_[6]) : way(way_), query(query_), push(push_) {
        vec3_add(ball.position, query.m30, query.to);
        vec3_add(ball.last, query.m30, query.from);
        copy3(ball.from, ball.last);
        ball.half = query.m2C;
    }

    // Each layer from the last to the first; whether anything was met.
    bool layers(uint32_t wanted) {
        for (int32_t layer = CollisionMgr::kLayers - 1; layer >= 0; --layer) {
            if ((wanted >> layer & 1) == 0)
                continue;
            layerOf(uint32_t(layer));
            // What pushed it so far has it elsewhere for the next. Its first update takes where it is for where it came from too.
            if (query.place && (layer == 2 || layer == 1)) {
                vec3_add(ball.position, query.m30, query.to);
                vec3_add(ball.position, ball.position, push);
                vec3_add(ball.position, ball.position, push + 3);
                ball.update();
            }
        }
        return any;
    }

private:
    void list(const sead::ListImpl& of) {
        for (const sead::ListNode* node = of.front(); node != of.end(); node = node->next) {
            Collider& collider = *static_cast<const sead::TListMember<Collider>*>(node)->data;
            CollisionMgr::sAsked = &collider;
            if (query.number != collider.actor && collider.on != 0 && collider.ball(query.place ? push : nullptr, query, ball))
                any = true;
            CollisionMgr::sAsked = nullptr;
        }
    }

    void layerOf(uint32_t layer) {
        CollisionMgr* const mgr = way.mgr;
        const auto check = [mgr](uint32_t at) {   // FIX (A): docs/fixes.md
            if (!mgr)
                originalFaults(at, "no object at 0x00709D28: a list of its read through null");
        };
        if (way.room < 0) {
            check(way.atFirst);
            for (const sead::ListNode* node = mgr->mBF3C.front(); node != mgr->mBF3C.end(); node = node->next)
                list(static_cast<const sead::TListNode<sead::ListImpl>*>(node)->data[layer]);
        } else {
            list(stageRoom(Object0070C8E0::sInstance, way.room, 0, way.atFirst, way.atFirst).m4B4[layer]);
            check(way.atSquare);
        }
        way.squares.count = 0;
        if (query.to)
            gatherSquares(*mgr, query.to, way.squares, layer);
        const int32_t count = way.squares.count;
        for (int32_t i = 0; i < count; ++i) {
            if (i >= way.squares.count)   // FIX (A): docs/fixes.md
                originalFaults(way.atSquare, "a ball asked within another left fewer squares: a list read through null");
            list(*way.squares.lists[i]);
        }
        if (way.room >= 0)
            list(mgr->everywhere[layer]);
    }

    const Way& way;
    const LineQuery& query;
    float* const push;
    BallShape ball;
    bool any = false;
};

// What 0x004A7620 and 0x004A9F98 do alike.
bool moveBall(CollisionMgr* mgr, LineQuery& query, uint32_t layers, float least, float most, int32_t room) {
    if (!query.to || !query.from)   // FIX (A): docs/fixes.md
        originalFaults(query.to ? 0x00115C74 : 0x00115C70, "a ball without one of its ends: read through null");
    const bool inRoom = room >= 0;
    float way[3], push[6] = {};   // 0x0068B2DC on zeros
    vec3_sub(way, query.to, query.from);
    const float length = albw_f32_canon(std::sqrt(albw_vfp_mla(albw_vfp_mla(way[0] * way[0], way[1], way[1]), way[2], way[2])));
    query.m24 = length;

    // Only what is longer than `least` of its radii and no longer than `most` goes in steps: longer still, it is asked in one go.
    if (arm_fcmp(length, query.m2C * least).le() || arm_fcmp(length, query.m2C * most).hi()) {
        const Way once = {mgr, room, gBallSquares[inRoom][1], inRoom ? 0x004AA764u : 0x004A7CA8u, inRoom ? 0x004AA834u : 0x004A7DD0u};
        const bool any = Asked(once, query, push).layers(layers);
        if (any && query.place) {
            vec3_add(query.place, query.place, push);
            vec3_add(query.place, query.place, push + 3);
        }
        return any;
    }

    const Way steps = {mgr, room, gBallSquares[inRoom][0], inRoom ? 0x004AA3BCu : 0x004A7924u, inRoom ? 0x004AA490u : 0x004A7A60u};
    for (float& v : way)
        v = v / length;
    LineQuery now = query;
    const float shallow = CollisionFile::sSmallest.depth - 0.1f;
    float step = now.m2C;
    if (inRoom) {
        step = step * 2.0f;
        if (arm_fcmp(step, shallow).gt())
            step = shallow;
    } else if (arm_fcmp(shallow, step).lo()) {
        step = shallow;
    }
    vec3_scale(way, way, step);
    float end[3], start[3], at[3];
    copy3(end, now.to);
    copy3(start, now.from);
    copy3(at, start);
    now.to = at;
    now.from = start;   // of each step: the start of the whole way
    float gone = 0.0f;
    do {
        gone = gone + step;
        if (arm_fcmp(now.m24, gone).hi())
            vec3_add(at, at, way);
        else
            copy3(at, end);
        if (Asked(steps, now, push).layers(layers)) {
            if (now.place) {   // there, pushed, and not on to the end
                float back[3];
                vec3_sub(back, at, end);
                vec3_add(now.place, now.place, push);
                vec3_add(now.place, now.place, push + 3);
                vec3_add(now.place, now.place, back);
            }
            return true;
        }
    } while (arm_fcmp(now.m24, gone).hi());
    return false;
}

}  // namespace

// 0x005896AC
bool Collider::ball(float push[6], const LineQuery& query, const BallShape& ball) {
    bool met = false, touched = false;
    if (shape && (query.mask >> (shape->flags & 0x1F) & 1) != 0 && near(*shape, ball, query.m24)) {
        LineAnswer answer;
        if (shapesTouch(ball, *shape, push || query.listener ? &answer : nullptr)) {
            answer.number = actor;
            answer.kind = shape->flags;
            answer.m24 = shape->m2C;
            answer.part = m24;
            touched = true;
            met = !query.listener || query.listener->met(answer);
            if (met && push) {
                float way[3];
                vec3_scale(way, answer.normal, answer.m1C);
                grow_bounds(reinterpret_cast<uint8_t*>(push), reinterpret_cast<const uint8_t*>(way));
            }
        }
    }
    // Near enough to be asked, the shape from a file has the last word, whatever the plain one said; its push stays.
    if (fileShape && !(query.gathered && fileShape->nearFaces[0] == 0) && near(*fileShape, ball, query.m24)) {
        LineQuery now = query;
        float place[3];
        vec3_sub(place, ball.position, now.m30);
        now.to = place;
        met = gBallParts.faces(*fileShape, push, now);
        touched = touched || met;
    }
    // Told of a plain shape that is touched even when the listener does not take it.
    if (touched && watcher)
        watcher->touched(query.number, true);
    return met;
}

// 0x004A7620
bool CollisionMgr::ball(CollisionMgr* mgr, LineQuery& query, uint32_t layers, float least, float most) {
    return moveBall(mgr, query, layers, least, most, -1);
}

// 0x004A9F98
bool CollisionMgr::ballInRoom(CollisionMgr* mgr, LineQuery& query, uint32_t layers, float least, float most) {
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    int32_t room = int16_t(query.m10);
    if (room == 0xFF) {
        const Actor* const actor = Object00706E20::find(Object00706E20::sInstance, query.number);
        room = actor ? actor->record.room : -1;
        if (room < 0) {
            if (!map)   // FIX (A): docs/fixes.md
                originalFaults(0x004AA028, "no object at 0x0070C8E0");
            if (!map->stage)   // FIX (A): docs/fixes.md
                originalFaults(0x004AA034, "no stage");
            room = map->stage->room;
        }
    }
    if (room < 0)
        return ball(mgr, query, layers, 2.0f, 4.0f);   // whatever it was asked with
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x004AA048, "no object at 0x0070C8E0");
    return moveBall(mgr, query, layers, least, most, room);
}

}  // namespace albw
