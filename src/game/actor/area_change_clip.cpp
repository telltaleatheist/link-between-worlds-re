// The clips (area_change_clip.h), decompiled by hand.
#include "game/actor/area_change_clip.h"

#include "crt/arm_arith.h"
#include "game/collision/collision_mgr.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/room_exit.h"
#include "game/common/stage_lookups.h"
#include "game/common/stage_object.h"
#include "game/engine/vec_math.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

constexpr int8_t kSecondColliderRooms = 0x10;
constexpr uint32_t kLooksFor = 0x4100;   // the collision lists 8 and 14

}  // namespace

// 0x001515F8
ActorClip::ActorClip(const Placement& record_) : Actor006F64F4(record_) {
    shape = makeActorShape(*profile, record, 0);   // 0x0054D964
    collider = game_new<Collider>();
    if (!collider)   // FIX (A): docs/fixes.md
        originalFaults(0x00151680, "no room for a clip's collider: written through null");
    collider->shape = shape;
    collider->setActor(m2CC);
    collider->update();
    collider->room = Collider::kRoomNow;
    if (!shape)   // FIX (A): docs/fixes.md
        originalFaults(0x001516C0, "a clip with no shape: its flags written through null");
    shape->flags = flags;
    CollisionMgr::add(CollisionMgr::sInstance, *collider, 5);

    if (Object00709DF8::sInstance->room.kind != kSecondColliderRooms)
        return;
    Shape* const other = makeActorShape(*profile, record, 1);
    if (!other)
        return;
    second = game_new<Collider>();
    if (!second)   // FIX (A): docs/fixes.md
        originalFaults(0x0015170C, "no room for a clip's second collider: written through null");
    second->shape = other;
    second->setActor(m2CC);
    second->update();
    second->room = Collider::kRoomNow;
    other->flags = 0x224;
    CollisionMgr::add(CollisionMgr::sInstance, *second, 2);
    second->on = 0;
}

// 0x00151558
void ActorClip::calc() {
    if (collider->on == 0 || looks == 0)
        return;
    shape->flags = 7;
    if (touches(shape, nullptr, kLooksFor, 0.0f, nullptr))
        inside();
    else if (second)
        second->on = 0;
    shape->flags = flags;
}

// 0x001514FC
bool ActorClip::inView() {
    const bool seen = Actor006F64F4::inView();
    collider->on = seen ? 1 : 0;
    return seen;
}

// 0x001514C8
bool ActorClip::held() {
    if (!heldBy)
        return false;
    const bool holds = heldBy->test(*this);
    if (second)
        second->on = holds ? 1 : 0;
    return holds;
}

// 0x00605758
Actor* AreaChangeClip::make(const Placement& record) { return game_new<AreaChangeClip>(record); }

// 0x002611BC. Two ways: from Link to the clip, and from the clip on to the entrance; that is where he is going when they are
// no more than a right angle apart.
void AreaChangeClip::inside() {
    if (held())
        return;
    const Object0070FB60* const link = Object0070FB60::sInstance;
    if (!link)   // FIX (A): docs/fixes.md
        originalFaults(0x00261220, "no object at 0x0070FB60");
    if (!link->m1C)   // FIX (A): docs/fixes.md
        originalFaults(0x00115C74, "Link with no place: read through null");
    const float place[3] = {link->m1C->m00, link->m1C->m04, link->m1C->m08};
    float toClip[3];
    vec3_sub(toClip, m3D0, place);
    StageEntrance entrance;
    for (const Placement::Link& to : record.links) {
        if (to.v[0] <= 0 || !findEntrance(Object0070C8E0::sInstance, &entrance, to.v[0]))
            continue;
        float way[3];
        vec3_sub(way, entrance.position, m3D0);
        const float same = albw_vfp_mla(albw_vfp_mla(toClip[0] * way[0], toClip[1], way[1]), toClip[2], way[2]);
        if (albw_fcmp_hi(0.0f, same))   // also when they do not compare
            continue;
        notPorted(0x00291CF0);   // Link sent to the entrance
    }
}

// 0x0060A600
Actor* AreaLoad::make(const Placement& record) { return game_new<AreaLoad>(record); }

AreaLoad::AreaLoad(const Placement& record_) : ActorClip(record_) {
    CollisionMgr::remove(*collider);
    exitRoom(&to, record);
}

// 0x004C5D28
void AreaLoad::inside() {
    if (!Object0070FB60::check53FD24(Object0070FB60::sInstance) || to.kind == -1)
        return;
    if (!Object00709DF8::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x004EF654, "no world: its +0x80 is read through null");
    Object00709DF8::sInstance->readAhead(to);
}

}  // namespace albw
