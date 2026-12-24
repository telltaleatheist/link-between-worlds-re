// An enemy made, set up and shown (enemy.h), and what the class does itself where a kind can do otherwise. Decompiled by hand.
#include "game/enemies/enemy.h"

#include "crt/arm_arith.h"
#include "game/actor/actor_shadow.h"
#include "game/collision/shape.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/enemies/reactions.h"
#include "game/engine/vec_math.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_mgr.h"
#include "game/sead/heap.h"

namespace albw {
namespace enemies {

EnemyMakes gEnemyMakes = {[](Enemy& enemy) { return game_new<Reactions>(enemy); }};

Color Enemy::sModelColor = {0xFF, 0, 0, 0};
Color Enemy::sModelColors[2] = {{0xA0, 0xFF, 0xFF, 0xFF}, {0xA0, 0xFF, 0xFF, 0xFF}};
Color Enemy::sFlashColor = {0xFF, 0x50, 0x46, 0x96};

namespace {

CollisionTarget* newTarget() {
    void* const block = sead::allocFromCurrentHeap(CollisionTarget::k3dsSize, sizeof(CollisionTarget));
    return block ? new (block) CollisionTarget(sead::Heap::address3ds(block)) : nullptr;
}

// Each thing once, and no more than there is room for.
template <class T>
bool putOnce(T* (&list)[EnemyParts::kMost], uint8_t& count, T* thing) {
    if (!thing || count >= EnemyParts::kMost)
        return false;
    for (uint32_t i = 0; i < count; ++i)
        if (list[i] == thing)
            return true;
    list[count++] = thing;
    return true;
}

template <class T>
T& there(T* thing, uint32_t at, const char* what) {
    if (!thing)   // FIX (A): docs/fixes.md
        originalFaults(at, what);
    return *thing;
}

}  // namespace

// 0x004FC798
bool EnemyParts::addModel(display::ModelInstance* model, uint8_t how, float lean) {
    if (!model || modelCount >= kMost)
        return false;
    for (uint32_t i = 0; i < modelCount; ++i)
        if (models[i].model == model)
            return true;
    if (albw_fcmp_ge(lean, 0.0f))
        model->m134 = albw_f32_bits(lean);
    display::BchStateSet* const states = model->states;
    if (!states)   // FIX (A): docs/fixes.md
        originalFaults(0x004FC838, "a model with no material states: their number read through null");
    for (int32_t i = 0; i < int32_t(states->count); ++i) {
        if (states->states)
            states->states[i].flags |= 0x400;
        else if (i != 0)   // the first is passed over
            originalFaults(0x004FC860, "a model's material states that are not there: written through null");
    }
    models[modelCount].model = model;
    models[modelCount].how = how;
    models[modelCount].lean = lean;
    ++modelCount;
    return true;
}

// 0x004FC8D8
bool EnemyParts::addShadow(ActorShadow* shadow) { return putOnce(shadows, shadowCount, shadow); }

bool EnemyParts::addTarget(CollisionTarget* target) { return putOnce(targets, targetCount, target); }

// 0x004FCD5C
void EnemyParts::showModels(uint32_t shown) {
    for (uint32_t i = 0; i < modelCount; ++i)
        if (models[i].how & Model::kShown)
            models[i].model->setShown(int32_t(shown));
}

// 0x004FCDF4
void EnemyParts::showShadows(uint32_t shown) {
    for (uint32_t i = 0; i < shadowCount; ++i)
        shadows[i]->setShown(int32_t(shown));
}

// 0x004FD038
void EnemyParts::turnTargets(uint8_t on) {
    for (uint32_t i = 0; i < targetCount; ++i)
        targets[i]->on = on;
}

// 0x004FD238
void EnemyParts::turnTargets2(uint8_t on) {
    for (uint32_t i = 0; i < targetCount2; ++i)
        targets2[i]->on = on;
}

// 0x004FD464
Enemy::Enemy(const Placement& record_, const EnemySpec& spec) : Actor006F64F4(record_) {
    body = newTarget();
    sight = game_new<SightRecord>();
    hit = game_new<HitRecord>();
    reactions = gEnemyMakes.reactions(*this);
    flashColor = sFlashColor;
    m884.offset = 0x28;
    m851 = modelColor(0).a;
    m3CC = 1;

    if (!(spec.flags & EnemySpec::kNoModel)) {
        auto* const file = uint32_t(spec.file) < 0x20 ? static_cast<display::BchResource*>(profile->models[spec.file]) : nullptr;
        const int32_t index = spec.model >= 0
                                  ? spec.model
                                  : display::findModelNumber(there(file, 0x005330CC, "a model file that is not loaded: its models read through null"),
                                                             sead::SafeString(spec.modelName.cstr()));
        modelFile = file;
        model = makeModel(spec.modelFlags | 1, spec.file, uint32_t(index), 1, 0, 0);
        parts.addModel(model, uint8_t(spec.how) | EnemyParts::Model::kLeans, -1.0f);
        m59C |= 0x400;
    }
    if (!(spec.flags & EnemySpec::kNoShapes))
        makeShapes(spec.shapes);
    onGround = LineDelegate<Enemy>(this, &Enemy::metGround);
    m3EC = &onGround;
    if (!(spec.flags & EnemySpec::kNoShadow) && profile->hasShadow(0)) {
        shadow = ActorShadow::make(*profile, this, 0);   // 0x0054D89C
        parts.addShadow(shadow);
    }
    if (m3A4)
        life = lifeMost = m3A4->life;
    if (const Object00709DF8* const world = Object00709DF8::sInstance) {
        if (world->room.kind == 0x14)
            m8B5 = 1;
        else if (world->room.kind == 0xB)
            m8B8 = 1;
    }
}

// 0x004FA000
const Color& Enemy::modelColor(int32_t second) {
    sModelColor = sModelColors[second ? 1 : 0];
    return sModelColor;
}

// 0x004F93D8
void Enemy::shapeSize(float out[3], int32_t index) const {
    vec3_mul(out, record.scale, actorShape(*profile, uint32_t(index)).scale);
}

// 0x004F9A2C. FIX (A): docs/fixes.md.
void Enemy::makeShapes(const EnemySpec::Shapes& which) {
    const auto middleOf = [this](float out[3], int32_t index) {
        const float up = halfSize(*profile, record, uint32_t(index), 1);   // 0x0054DE3C
        out[0] = 0.0f;
        out[1] = up;
        out[2] = 0.0f;
    };
    const auto copy = [](float to[3], const float from[3]) {
        for (int i = 0; i < 3; ++i)
            to[i] = from[i];
    };
    middleOf(bodyMiddle, which.body);
    shapeSize(bodySize, which.body);
    if (which.body2 >= 0) {
        middleOf(bodyMiddle2, which.body2);
        shapeSize(bodySize2, which.body2);
    }
    if (which.hitting2 >= 0) {
        middleOf(hittingMiddle2, which.hitting2);
        shapeSize(hittingSize2, which.hitting2);
    }
    float wall[3];
    if (which.body == which.hitting && which.body == which.wall) {
        copy(wallMiddle, bodyMiddle);
        copy(hittingMiddle, wallMiddle);
        copy(hittingSize, bodySize);
        copy(wall, bodySize);
    } else {
        middleOf(hittingMiddle, which.hitting);
        shapeSize(hittingSize, which.hitting);
        middleOf(wallMiddle, which.wall);
        shapeSize(wall, which.wall);
    }
    wallRadius = wallRadiusWanted = wallMiddle[1] = wall[0] * 0.5f;

    const auto shapeOf = [this](int32_t index) { return makeActorShape(*profile, record, uint32_t(index)); };   // 0x0054D964
    if (which.body >= 0)
        bodyShape = shapeOf(which.body);
    if (which.hitting >= 0)
        hittingShape = shapeOf(which.hitting);
    if (which.body2 >= 0) {
        body2 = newTarget();
        bodyShape2 = shapeOf(which.body2);
    }
    if (which.hitting2 >= 0)
        hittingShape2 = shapeOf(which.hitting2);
    for (Shape* const shape : {hittingShape, hittingShape2})
        if (shape) {
            shape->flags = 0;
            shape->m2C &= ~0x1F00u;
        }
    for (Shape* const shape : {bodyShape, bodyShape2, hittingShape, hittingShape2})
        if (shape)
            shape->update();

    onTouched = Found(this, &Enemy::touchedBody);
    onFound = Found(this, &Enemy::foundLink);
    onWeapon = Found(this, &Enemy::foundWeapon);
    onOther = Found(this, &Enemy::foundOther);
    const auto join = [this](CollisionTarget* target, Shape* shape) {
        if (!shape)
            return;
        startTarget(target, shape, m3A0, m2CC, record.room, &onTouched, -1);
        shape->m2C |= 8;
        parts.addTarget(target);
    };
    join(body, bodyShape);
    join(body2, bodyShape2);
    m59C |= 0xBC;
}

// 0x004F500C. FIX (A): docs/fixes.md.
void Enemy::setUp() {
    isSetUp = 1;
    scaleAttack(body);
    scaleAttack(body2);
    if (const Object00709DF8* const world = Object00709DF8::sInstance; world && uint32_t(world->room.kind) - 0x18 <= 2) {
        if (mode == 0 || mode == 5)
            m59C |= 0x8000;
        else if (mode == 1)
            m59C &= ~0x8000u;
    }
    lifeBefore = lifeMost = life;
    const Object0070ADB0& camera = there(Object0070ADB0::sInstance, 0x004F50A8, "no object at 0x0070ADB0: how the camera is pitched read through null");
    height = albw_vfp_mla(1.0f, camera.pitch, heightFromAbove - 1.0f);
    if (m804)
        m804->invoke();
    else
        poseModel(nullptr, 0);
    show(1);
    const Object00709DF8& world = there(Object00709DF8::sInstance, 0x004F50F8, "no world: the kind of its room read through null");
    const uint32_t kind = uint32_t(world.room.kind);
    m8B6 = kind <= 5 || kind - 0x16 <= 4 ? 1 : 0;
    if (model && profile && profile->m23 != 2)
        lookAtGround(model);
}

// 0x004F5174
void Enemy::show(uint32_t on) {
    const bool may = on != 0 && (m5A0 & 0x1000) != 0;
    parts.showModels(may && (m59C & 1) ? 1 : 0);
    parts.showShadows(may && (m59C & 2) ? 1 : 0);
    parts.turnTargets(may && (m59C & 4) ? 1 : 0);
    parts.turnTargets2(may && (m5A0 & 0x2000) && (m59C & 8) ? 1 : 0);
}

// 0x0058A6B0
void Enemy::scaleAttack(CollisionTarget* target) {
    if (!isSetUp || !target)
        return;
    uint16_t attack = target->hit.m10;
    const float scale = attackScale(target == body);
    if (scale == 0.0f) {
        attack = 0;
    } else if (albw_f32_bits(scale) != 0x3F800000 && attack != 0) {
        attack = uint16_t(uint32_t(albw_f32_to_s32(float(attack) * scale)));
        if (attack == 0)
            attack = 1;
    }
    target->hit.m10 = attack;
}

// 0x004F88A0
void Enemy::hitAs(const ActorReaction* reaction) {
    if (m5A0 & 0x20000) {
        changeReaction(body, reaction);
        if (body2)
            changeReaction(body2, reaction);
        stopHurting();
        return;
    }
    changeReaction(body, reaction);
    scaleAttack(body);
    if (body2) {
        changeReaction(body2, reaction);
        scaleAttack(body2);
    }
}

float Enemy::attackScale(bool) { return 1.0f; }

float Enemy::damageScale() { return 1.0f; }

void Enemy::blowWay(float out[3], uint32_t, const Blow& blow) {
    for (int i = 0; i < 3; ++i)
        out[i] = blow.way[i];
}

uint32_t Enemy::reactionFor(uint32_t reaction, const Blow&) {
    m5A0 |= 0x80;
    return reaction;
}

void Enemy::slot60(uint32_t, const Blow&) {}
void Enemy::slot64(uint32_t, const Blow&) {}
float Enemy::slot68(uint32_t, const Blow&, uint32_t*) { return 1.0f; }
void Enemy::slot6C() {}
void Enemy::slot70() {}
void Enemy::slot74() {}

}  // namespace enemies
}  // namespace albw
