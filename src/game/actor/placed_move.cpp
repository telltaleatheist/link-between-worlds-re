// Actor006F64F4 (actors.h): how an actor placed in a room goes against the ground, the walls and other things. Decompiled by hand.
#include "crt/arm_float.h"
#include "game/collision/collision_mgr.h"
#include "game/common/actors.h"

namespace albw {

bool Actor006F64F4::moveBall(float radius, float push[3], const float middle[3], uint32_t mask) {
    const float before[3] = {m368[0], m368[1], m368[2]};
    LineQuery query;
    query.place = push;
    query.listener = m3EC;
    query.number = m2CC;
    query.m10 = uint16_t(record.room);
    query.mask = mask;
    query.m18 = m3A0;
    query.to = m3D0;
    query.from = before;
    query.m2C = radius;
    for (int i = 0; i < 3; ++i)
        query.m30[i] = middle[i];
    const bool met = CollisionMgr::ballInRoom(CollisionMgr::sInstance, query, m3B8, 2.0f, 4.0f);
    tellGround();
    return met;
}

// 0x0014EEC8
bool Actor006F64F4::moveBall14EEC8(float radius, float push[3], const float middle[3], uint32_t mask) {
    clearGround();
    return moveBall(radius, push, middle, mask);
}

// 0x0014F5A8
bool Actor006F64F4::moveBall14F5A8(float radius, float push[3], const float middle[3], uint32_t mask) {
    clearGround();
    return moveBall(radius, push, middle, mask);
}

// 0x0014FFEC
bool Actor006F64F4::moveBall14FFEC(float radius, float push[3], const float middle[3], uint32_t mask) {
    return moveBall(radius, push, middle, mask);
}

// 0x001503F4
bool Actor006F64F4::moveBall1503F4(float radius, float push[3], const float middle[3], uint32_t mask) {
    return moveBall(radius, push, middle, mask);
}

// 0x0014FA44
bool Actor006F64F4::pushOut(float* place, Shape* shape, LineListener* listener, uint32_t mask, LineListener* first,
                            const ActorReaction* reaction) {
    CollisionQuery query;
    query.place = place;
    query.listener = listener;
    query.first = first;
    query.number = m2CC;
    query.room = record.room;
    query.reaction = reaction ? reaction : m3A0;
    query.shape = shape;
    return CollisionMgr::query(CollisionMgr::sInstance, query, mask);
}

// 0x005211A0: compared as words, so of what is no number one with its sign set counts too.
bool Actor006F64F4::isBelowWorld() const { return albw_f32_bits(m3D0[1]) > albw_f32_bits(-75.0f); }

}  // namespace albw
