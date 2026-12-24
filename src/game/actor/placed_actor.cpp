// What an actor placed in a room does for the classes built on it (actors.h, Actor006F64F4): its models, its targets and what it stands on.
// Decompiled by hand.
#include "crt/arm_arith.h"
#include "game/collision/collision_mgr.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_mgr.h"

#include <cfloat>

namespace albw {

float Actor006F64F4::s706E38[2];

// 0x0014DF18. FIX (A): docs/fixes.md.
display::ModelInstance* Actor006F64F4::makeModel(ActorProfile* profile, uint32_t flags, int32_t file, uint32_t index, uint8_t mode,
                                                 uint8_t type) {
    if (!profile)
        originalFaults(0x0014DF28, "no profile: its model files read through null");
    if (uint32_t(file) >= 0x20)
        originalFaults(0x0014DF38, "a model file past the profile's 32");
    const auto* const resource = static_cast<const display::BchResource*>(profile->models[file]);
    if (!resource)
        originalFaults(0x0014DF38, "a model file that is not loaded: its models read through null");
    display::ModelInstanceArg arg(
        index < uint32_t(resource->models.ptrNum) ? static_cast<display::BchModel*>(resource->models.ptrs[index]) : nullptr);
    arg.flags = flags;
    arg.type = type;
    arg.mode = mode;
    display::ModelInstance* const instance = display::createModelInstance(arg);
    for (uint32_t i = 0; i < 4; ++i)
        if (profile->hasShadow(i) && profile->shadow(i)->kind != 0) {
            instance->flags |= 0x100000;
            break;
        }
    return instance;
}

// 0x0014E428
display::ModelInstance* Actor006F64F4::makeModel(uint32_t flags, int32_t file, uint32_t index, int32_t forEffects, uint8_t mode, uint8_t type) {
    display::ModelInstance* const instance = makeModel(profile, flags, file, index, mode, type);
    if (forEffects)
        effects.model = instance;
    return instance;
}

// 0x0014EB8C
bool Actor006F64F4::startTarget(CollisionTarget* target, Shape* shape, const ActorReaction* reaction, uint32_t number, int16_t room,
                                TouchListener* listener, uint16_t groups) {
    if (!target)   // FIX (A): docs/fixes.md
        originalFaults(0x0014EBA8, "no room for a target: written through null");
    target->shape = shape;
    target->setActor(number);
    target->listener = listener;
    target->hit.groups = groups;
    target->room = uint16_t(room);
    if (!reaction)
        return false;
    target->takeReaction(*reaction);
    CollisionMgr::addTargetToRoom(CollisionMgr::sInstance, *target, uint8_t(reaction->targetList));
    return true;
}

// 0x0014EE44
void Actor006F64F4::changeReaction(CollisionTarget* target, const ActorReaction* reaction) {
    if (!reaction)
        return;
    m3A0 = reaction;
    if (!target || !target->node.list)
        return;
    const uint8_t before = target->hit.m0;
    target->takeReaction(*reaction);
    const uint8_t list = uint8_t(reaction->targetList);
    if (before == list)
        return;
    target->hit.m0 = list;
    CollisionMgr::removeTarget(*target);
    CollisionMgr::addTargetToRoom(CollisionMgr::sInstance, *target, list);
}

// 0x0014F0B0
void Actor006F64F4::clearGround() {
    s706E38[0] = s706E38[1] = -FLT_MAX;
    m390[2] = m390[3] = m390[4] = 0;
    m398 = 0;
    m39C = 0;
    m390[0] = 0;
    for (uint8_t& b : m38C)
        b = 0;
}

// 0x0014D9D8
void Actor006F64F4::noteGround(uint32_t& seen, const LineAnswer& answer) {
    const uint32_t type = answer.type(), surface = answer.surface(), bit = 1u << type;
    const int32_t up = albw_f32_bits_s(answer.normal[1]);
    bool ground = false, wall = false;
    if (type != 0) {
        seen |= bit;
        const bool stands = answer.isGround(false);
        if (stands)
            seen |= 2;
        ground = stands || (bit & 7);
        wall = bit & 0x78;
    } else if (up < albw_f32_bits_s(0.1f)) {
        seen |= 8;
        wall = true;
    } else if (up > albw_f32_bits_s(0.707f)) {
        seen |= 2;
        ground = true;
    }
    if (ground) {
        if (albw_fcmp_gt(answer.m1C, s706E38[0])) {
            m390[2] = uint8_t(surface);
            const uint32_t color = (answer.kind & 0xB000u) >> 12;
            m390[4] = uint8_t(color < 4 ? color : 0);
        }
    } else if (wall && albw_fcmp_gt(answer.m1C, s706E38[1])) {
        m390[3] = uint8_t(surface);
    }

    if (type == 0xA || type == 0xB || surface == 0x10)
        m38C[0] = 1;
    if (surface == 0xC) {
        m38C[1] = 1;
        if (type == 7 && (m3CE == 0 || up > albw_f32_bits_s(0.9f)))
            m38C[3] = 1;
    }
    if ((type == 4 && surface == 0x12) || (type == 6 && surface == 0x18))
        m390[0] = 1;
    if (type == 7 && surface == 0xB)
        m38C[2] = 1;
    m398 |= bit;
}

// 0x001507A8
int32_t Actor006F64F4::metGround(const LineAnswer* answer) {
    noteGround(m39C, *answer);
    return (1u << answer->type() & 0x5F) != 0;
}

// 0x001501C8
void Actor006F64F4::lookAtGround(display::ModelInstance* model) {
    if (!model || !(model->flags & 0x4000000))
        return;
    float middle[3], radius;
    model->sphere(middle, radius);
    const float above[3] = {middle[0], middle[1] + 0.1f, middle[2]};
    LineQuery query;
    query.listener = m3EC;
    query.m10 = uint16_t(record.room);
    query.mask = 7;
    query.to = middle;
    query.from = above;
    query.m2C = radius;
    clearGround();
    CollisionMgr::ballInRoom(CollisionMgr::sInstance, query, 0xF, 2.0f, 4.0f);
    tellGround();
    model->askFirstColor(m390[2]);
    model->askSecondColor(m390[4]);
}

void Actor006F64F4::tellGround() {
    if ((m390[7] & 1) && (m398 & 0x80)) {
        if (m38C[1])
            playWaterFall();
        else if (m38C[2])
            playLavaFall();
        m390[7] &= uint8_t(~1u);
    }
    if (!(m390[7] & 2))
        effects.setGround(m390[7] & 4 ? m390[3] : m390[2]);
    if (profile && profile->m23 == 0 && effects.model) {
        effects.model->askFirstColor(m390[2]);
        effects.model->askSecondColor(m390[4]);
    }
}

// 0x002C4338, 0x002C4308, both falling into 0x00352198
void Actor006F64F4::playWaterFall() { effects.play(sead::SafeString("ac_WaterFall"), 0.0f, ActorEffects::kNow); }
void Actor006F64F4::playLavaFall() { effects.play(sead::SafeString("ac_LavaFall"), 0.0f, ActorEffects::kNow); }

}  // namespace albw
