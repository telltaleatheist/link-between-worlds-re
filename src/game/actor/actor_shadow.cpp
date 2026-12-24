// An actor's shadow (actor_shadow.h), decompiled by hand.
#include "game/actor/actor_shadow.h"

#include <cstring>
#include <new>

#include "game/actor/actor_profile.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/engine/vec_math.h"
#include "game/graphics/shadow_shapes.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

template <class T>
display::Shadow* made(uint32_t shape) {
    void* const block = sead::allocFromCurrentHeap(T::k3dsSize, sizeof(T));   // 0x0010BAB4
    return block ? new (block) T(sead::Heap::address3ds(block), uint8_t(shape)) : nullptr;
}

}  // namespace

// 0x0015137C
ActorShadow::ActorShadow(Actor* actor_, uint32_t shape) : actor(actor_) {
    if (shape < 5)
        shadow = made<display::Shadow>(shape);
    else if (shape < 8)
        shadow = made<display::ShadowAC>(shape);
}

// 0x0054D8B0
ActorShadow* ActorShadow::make(const ActorProfile& profile, Actor* actor, uint32_t i) {
    if (i >= 4)
        return nullptr;
    const ActorShadowRow& row = profile.shadows[i];
    if (row.shape < 0)
        return nullptr;
    ActorShadow* const made = game_new<ActorShadow>(actor, uint32_t(uint8_t(row.shape)));
    if (!made)
        originalFaults(0x0054D914, "no room for an actor's shadow: written through null");
    for (int k = 0; k < 3; ++k)
        made->scale[k] = row.scale[k];
    made->giveSize();
    for (int k = 0; k < 3; ++k)
        made->offset[k] = row.offset[k];
    if (row.kind != 0)
        made->setKind(1);
    return made;
}

// 0x00151358
void ActorShadow::giveSize() {
    if (!shadow)
        originalFaults(0x00151364, "an actor's shadow with nothing to draw: written through null");
    shadow->moved = 1;
    vec3_mul(shadow->scale, actor->record.scale, scale);   // 0x00115C8C
}

// 0x002C3524
void ActorShadow::setKind(int32_t kind) {
    if (!shadow)
        originalFaults(0x002C3538, "an actor's shadow with nothing to draw: read through null");
    shadow->setKind(kind);
}

// 0x0015133C
void ActorShadow::turn(const float to[9]) {
    if (!shadow)   // FIX (A): docs/fixes.md
        originalFaults(0x001151D0, "a shadow that is not there: turned through null");
    std::memcpy(shadow->rotation, to, sizeof shadow->rotation);
    shadow->moved = 1;
}

}  // namespace albw
