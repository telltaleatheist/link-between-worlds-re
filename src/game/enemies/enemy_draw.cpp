// An enemy (enemy.h): it is drawn, and its frame ends (docs/enemies.md, "Where it is drawn"). Decompiled by hand.
#include <cstring>

#include "crt/arm_arith.h"
#include "game/actor/actor_profile.h"
#include "game/actor/actor_shadow.h"
#include "game/app/engine_singleton.h"
#include "game/collision/shape.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/way_math.h"
#include "game/common/world_objects.h"
#include "game/enemies/enemy.h"
#include "game/enemies/extra_model.h"
#include "game/enemies/reactions.h"
#include "game/engine/euler_angles.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/shadow_shapes.h"
#include "game/player/effect_slots.h"
#include "game/player/player.h"

namespace albw {
namespace enemies {

namespace {

constexpr float kZero[3] = {0.0f, 0.0f, 0.0f};   // 0x007A9260
constexpr uint32_t kPlaced = 0x40000000;         // of a model's flags: where it is or how big changed

template <class T>
T& there(T* thing, uint32_t at, const char* what) {
    if (!thing)   // FIX (A): docs/fixes.md
        originalFaults(at, what);
    return *thing;
}

// A color as a material's word holds it, red first.
uint32_t wordOf(const Color& c) { return uint32_t(c.r) | uint32_t(c.g) << 8 | uint32_t(c.b) << 16 | uint32_t(c.a) << 24; }

void count(Counter& counter, uint32_t frames) {
    counter.limit = frames;
    counter.step = frames == 0 ? 0.0f : 1.0f / float(frames);
    counter.now = 0;
}

// Which of its two colors it has this frame: while nothing can hit it the second, all the time or for a frame in six.
int32_t colorNow(const Enemy& enemy) {
    if (enemy.m5A0 & 0x4000000) {
        const uint32_t frame = there(EngineSingleton::sInstance, 0x004F5D40, "no engine object: the frames counted read through null").m10;
        return frame % 6 != 0 || enemy.m77C == 0;
    }
    return !(enemy.m5A0 & 0x8000000);
}

// Its models go from the color they had to `flashColor` and back, as long as the first two numbers of `m87C` (`m859` 1) or `m87F` say, and
// not again before the third is over too.
void flash(Enemy& enemy) {
    Counter& runs = enemy.m868;
    Counter& waits = enemy.m85C;
    if (enemy.m859 == 0 && runs.now >= runs.limit)
        return;
    const uint8_t kind = enemy.life <= 0 ? 0 : enemy.m859;
    if (kind != 0 && waits.limit <= waits.now) {
        const uint8_t* const frames = kind == 1 ? enemy.m87C : enemy.m87F;
        count(runs, uint32_t(frames[0]) + frames[1]);
        count(waits, uint32_t(frames[0]) + frames[1] + frames[2]);
        enemy.m85A = kind == 1 ? 1 : 2;
    }

    float share = 1.0f;
    bool on = false;
    if (runs.limit != 0) {
        if (runs.now == 0) {
            share = 0.0f;
            on = true;
        } else if (runs.limit > runs.now) {
            share = albw_f32_canon(float(runs.now) * runs.step);
            on = albw_f32_bits_s(share) < 0x3F800000;
        }
    }
    if (enemy.m85B == 0) {
        const Color had = enemy.parts.firstColor(1);
        std::memcpy(enemy.m874, &had, sizeof enemy.m874);
    }
    enemy.m85B = on;
    if (on) {
        const float top = float(int32_t(enemy.m85A == 1 ? enemy.m87C[0] : enemy.m87F[0])) / float(runs.limit);
        const float amount = albw_fcmp_hs(share, top) ? 1.0f - (share - top) / (1.0f - top) : share / top;
        const float rest = 1.0f - amount;
        const auto between = [&](uint8_t from, uint8_t to) { return albw_f32_to_u8(albw_vfp_mla(float(from) * rest, float(to), amount)); };
        const Color& to = enemy.flashColor;
        enemy.parts.color({0xFF, between(enemy.m874[1], to.b), between(enemy.m874[2], to.g), between(enemy.m874[3], to.r)}, 1);
    } else {
        enemy.parts.uncolor(1);
    }
    if (runs.now >= runs.limit)
        enemy.m85A = 0;
}

void setMatrix(display::ModelInstance& model, const float matrix[12]) {
    model.flags |= kPlaced;
    std::memcpy(model.matrix80, matrix, sizeof model.matrix80);
}

// How it stands at `place`, turned by `turn` and, with bit 11 of `m59C`, tipped by `m500`.
void standing(const Enemy& enemy, float out[12], uint32_t turn, const float place[3]) {
    if (enemy.m59C & 0x800) {
        mtx34_standing(out, uint32_t(enemy.m500), turn, place);
    } else {
        player::Mtx34 m;
        player::mtx34_rotate_y_at(gameTables().sinCos, &m, turn, place);
        std::memcpy(out, m.m, sizeof m.m);
    }
}

// Its model where it is, as its reaction moves, turns, stretches and shakes it. `turn` is the angle it has with that.
void placeModel(Enemy& enemy, float size, float up, uint32_t& turn) {
    const SinCosTable& table = gameTables().sinCos;
    const float high = enemy.height * size;
    const float x = (enemy.record.scale[0] * enemy.m4E4[0]) * high;
    const float y = (enemy.record.scale[1] * enemy.m4E4[1]) * high;
    const float z = (enemy.record.scale[2] * enemy.m4E4[2]) * high;
    float place[3] = {enemy.m3D0[0] + enemy.m570[0], enemy.m3D0[1] + up, enemy.m3D0[2] + enemy.m570[2]};
    const Reactions& reactions = *enemy.reactions;
    if (reactions.state.current != 0) {
        vec3_add(place, place, reactions.m70);
        turn += uint32_t(reactions.m68);
    }
    const auto stretched = [&reactions] {
        for (const float s : reactions.m58)
            if (albw_fcmp_ne(s, 1.0f))
                return true;
        return false;
    };
    if (enemy.m808 && reactions.state.current == 0) {
        enemy.m808->invoke(place);
    } else if (reactions.m64 != 0 && stretched()) {
        // Stretched along its own axes, tipped back a fifth of the way.
        const uint32_t tipped = uint32_t(albw_f32_to_s32(0.2f * float(int32_t(reactions.m54))));   // 0x002B04E8
        const float moved[12] = {1.0f, 0.0f, 0.0f, place[0], 0.0f, 1.0f, 0.0f, place[1], 0.0f, 0.0f, 1.0f, place[2]};
        const float* const s = reactions.m58;
        const float scaled[12] = {s[0], 0.0f, 0.0f, 0.0f, 0.0f, s[1], 0.0f, 0.0f, 0.0f, 0.0f, s[2], 0.0f};
        float turned[12], stands[12], out[12];
        mtx34_from_euler_pitch_y(table, turned, tipped, 0, 0);
        standing(enemy, stands, turn, kZero);
        mtx34_multiply(turned, turned, stands);
        mtx34_multiply(out, scaled, turned);
        mtx34_multiply(out, moved, out);
        setMatrix(*enemy.model, out);
    } else {
        float stands[12];
        standing(enemy, stands, turn, place);
        setMatrix(*enemy.model, stands);
        if (reactions.m268.now < reactions.m268.limit) {   // 0x00542AB4: it shakes
            const uint32_t yaw = uint32_t(reactions.m278);
            const uint32_t angles[3] = {albw_f32_bits(reactions.m27C), yaw, 0};
            float back[12], shaken[12];
            mtx34_from_euler_pitch_y(table, back, 0, 0u - yaw, 0);
            mtx34_from_euler_pitch_x_translation(table, shaken, angles, kZero);
            mtx34_multiply(shaken, shaken, back);
            enemy.model->flags |= kPlaced;
            mtx34_multiply(enemy.model->matrix80, enemy.model->matrix80, shaken);
        }
    }
    enemy.model->flags |= kPlaced;
    enemy.model->scale[0] = albw_f32_canon(x * reactions.m48[0]);
    enemy.model->scale[1] = albw_f32_canon(y * reactions.m48[1]);
    enemy.model->scale[2] = albw_f32_canon(z * reactions.m48[2]);
}

void animate(display::ModelAnimator* animator, display::ModelInstance* model) {
    if (animator) {
        animator->step();
        animator->apply(there(model, 0x00169228, "an animation with no model to play it on: read through null"), 0);
    }
}

// Each of its shapes that is in use put where it is, by the kind's own function where it has one.
void placeShapes(Enemy& enemy) {
    const float* const matrix = enemy.model ? enemy.model->matrix80 : nullptr;
    const auto put = [&](sead::IDelegate* own, Shape& shape, const float middle[3], const float size[3]) {
        if (own) {
            own->invoke();
            return;
        }
        std::memcpy(shape.position, enemy.m3D0, sizeof shape.position);
        float place[3];
        vec3_add(place, enemy.m3D0, middle);
        shape.place(size, matrix, place);
    };
    if (enemy.bodyShape && enemy.body && enemy.body->on)
        put(enemy.m814, *enemy.bodyShape, enemy.bodyMiddle, enemy.bodySize);
    if (enemy.bodyShape2 && enemy.body2 && enemy.body2->on)
        put(enemy.m818, *enemy.bodyShape2, enemy.bodyMiddle2, enemy.bodySize2);
    float size[3], size2[3];   // as they are before the kind's own functions run
    std::memcpy(size, enemy.hittingSize, sizeof size);
    std::memcpy(size2, enemy.hittingSize2, sizeof size2);
    if (enemy.hittingShape)
        put(enemy.m80C, *enemy.hittingShape, enemy.hittingMiddle, size);
    if (enemy.hittingShape2)
        put(enemy.m810, *enemy.hittingShape2, enemy.hittingMiddle2, size2);
}

// Its shadow under it, up with it only when bit 21 of `m59C` says so, and as wide as its model.
void placeShadow(Enemy& enemy, float size, float up, uint32_t turn) {
    ActorShadow& shadow = *enemy.shadow;
    float place[3];
    vec3_add(place, enemy.m3D0, enemy.m564);
    if (enemy.reactions->state.current != 0)
        vec3_add(place, place, enemy.reactions->m70);
    if (albw_fcmp_gt(up, 0.0f) && (enemy.m59C & 0x200000)) {
        place[0] += enemy.m570[0];
        place[1] += up;
        place[2] += enemy.m570[2];
    }
    shadow.moveTo(place);
    if (!enemy.model)
        return;
    const float wide = 1.0f / (enemy.heightFromAbove * size) * enemy.m4F8;
    const float* const scale = enemy.model->scale;
    const float big[3] = {scale[0] * wide, 1.0f, scale[2] * wide};
    shadow.giveSize(big);
    if (enemy.m89F != 0 || albw_fcmp_ne(shadow.scale[0], shadow.scale[2])) {
        float m[9];
        mtx33_from_euler_pitch_y(gameTables().sinCos, m, 0, turn, 0);
        shadow.turn(m);
    }
}

// 0x00520FC0: where Link is.
const float* linkPlace() {
    return there(Object0070FB60::sInstance, 0x00520FC8, "no object at 0x0070FB60: where Link is read through null").m1C;
}

}  // namespace

// 0x0058ADE0. FIX (A): docs/fixes.md.
Color EnemyParts::firstColor(int32_t word) const {
    for (uint32_t i = 0; i < modelCount; ++i) {
        display::ModelInstance* const model = models[i].model;
        if (!model)
            continue;
        const display::BchStateSet& states = there(model->states, 0x0058AE58, "a model with no material states: their number read through null");
        if (int32_t(states.count) <= 0)
            continue;
        there(states.states, 0x0058AE74, "a model's material states that are not there: read through null");
        const uint32_t color = *model->stateWord(0, word);
        return {uint8_t(color >> 24), uint8_t(color >> 16), uint8_t(color >> 8), uint8_t(color)};
    }
    return {0x80, 0x80, 0x80, 0x80};
}

// 0x004F68AC. FIX (A): docs/fixes.md.
void Enemy::afterCalc(int32_t how) {
    if (sight) {
        sight->number = 0;
        sight->m04 = -FLT_MAX;
    }
    m5A0 &= ~0x2000000u;
    const auto heightNow = [this](uint32_t at) {
        const float pitch = there(Object0070ADB0::sInstance, at, "no object at 0x0070ADB0: how the camera is pitched read through null").pitch;
        return albw_f32_canon(albw_vfp_mla(1.0f, pitch, heightFromAbove - 1.0f));
    };
    if (how == 2) {
        height = heightNow(0x004F6910);
        if (albw_fcmp_gt(m84C, 0.0f)) {
            const float* const link = &there(linkPlace(), 0x004F693C, "no Link: where he is read through null");
            const float x = link[0] - m3D0[0], z = link[2] - m3D0[2];
            if (!albw_fcmp_hi(albw_vfp_mla(x * x, z, z), m84C)) {
                // 0x001DDDE8, which runs on into 0x001DDDF0
                Object0070FB60& his = there(Object0070FB60::sInstance, 0x001DDDE8, "no object at 0x0070FB60: Link read through null");
                there(his.m10, 0x001DDE30, "no Link: his state machine read through null").offerLook(m3D0, m850, 0.07f);
            }
        }
    } else if (how == 0) {
        const float before = height;
        height = heightNow(0x004F69A0);
        const bool changed = albw_fcmp_ne(height, before);
        const bool stands = (m59C & 0x4000000) &&
                            there(Object0070B728::sInstance, 0x004F69CC, "no object at 0x0070B728: whether an event runs read through null").m44 &&
                            m8B6 == 0;
        if (stands) {
            if (m848 == 0 && mode == 0)
                m3D0[1] = albw_f32_canon(m3D0[1] + -1e-05f);
            if (m800)
                m800->invoke();
            else
                standOnGround();
        }
        if (stands || changed) {
            // Its animations are held meanwhile.
            const uint32_t kept = m59C & 0x300;
            m59C &= ~0x300u;
            if (m804)
                m804->invoke();
            else
                poseModel(nullptr, 0);
            m59C = (m59C & ~0x300u) | kept;
            for (sead::ListNode* node = m884.front(); node != m884.end(); node = node->next)
                static_cast<sead::TListNode<ExtraModel>*>(node)->data->pose(nullptr, nullptr, nullptr);
        }
    }
    Actor006F64F4::afterCalc(how);
}

// 0x004F5BD8. FIX (A): docs/fixes.md.
void Enemy::poseModel(const uint32_t* yaw, int32_t always) {
    uint32_t turn = yaw ? *yaw : m3E8;
    float size = there(there(profile, 0x004F5C04, "no profile: how big its model is read through null").modelSize, 0x004F5C0C,
                        "a profile with no size for its model");
    if (albw_fcmp_eq(size, 0.0f))
        size = 1.0f;
    const float up = albw_f32_canon(m570[1] + m57C);
    const uint8_t reaction = there(reactions, 0x004F5C2C, "no reactions: the state they are in read through null").state.current;
    if (reaction == 0x12 || reaction == 0x13)
        m5A0 |= 0x200000;

    if (model) {
        for (uint32_t i = 0; i < parts.modelCount; ++i) {   // the others lit as it is
            display::ModelInstance* const other = parts.models[i].model;
            if (other == model)
                continue;
            const int32_t first = model->firstColor();
            there(other, 0x004D01C0, "a model that is not there: its colors read through null").askFirstColor(first);
            other->askSecondColor(model->secondColor());
        }
        if (always != 0 || model->bits.filled != 0) {
            if (!(m5A0 & 0x200000) && reaction != 0x12) {
                const int32_t which = colorNow(*this);
                if (int8_t(m77C) != which || m828 != 0) {
                    colorModels(which);
                    m828 = 0;
                }
                flash(*this);
            }
            if (m59C & 0x400)
                placeModel(*this, size, up, turn);
            if ((m59C & 0x300) && !(reactions->m38 & 1)) {
                if (m59C & 0x100)
                    animate(motions, model);
                if (m59C & 0x200)
                    animate(materials, model);
            }
            if (m820)
                m820->invoke();
            model->placeJoints();
        }
    }
    if (!(m59C & 0x40))
        placeShapes(*this);
    if (shadow && (always != 0 || shadow->isShown() != 0))
        placeShadow(*this, size, up, turn);
    ++m414;
}

// 0x004F95A0. FIX (A): docs/fixes.md.
void Enemy::colorModels(int32_t which) {
    m77C = uint8_t(which);
    Color color = m824;
    if (which == 0) {
        color = modelColor(int8_t(m848));
        if (m848 == 0)
            color.a = m851;
    }
    for (uint32_t i = 0; i < parts.modelCount; ++i) {
        const EnemyParts::Model& part = parts.models[i];
        if (!part.model)
            continue;
        const display::BchStateSet& states = there(part.model->states, 0x004F96A4, "a model with no material states: their number read through null");
        const uint32_t word = wordOf(part.how & EnemyParts::Model::kColored ? color : m824);
        for (int32_t k = 0; k < int32_t(states.count); ++k) {
            there(states.states, 0x004CF5F8, "a model's material states that are not there: written through null");
            *part.model->stateWord(k, 2) = word;
        }
    }
}

// 0x0026171C
void ExtraModel::pose(const float* place, const uint32_t* yaw, const uint32_t* pitch) {
    const auto of = [this](uint32_t at) -> Enemy& { return there(enemy, at, "a model with no enemy: read through null"); };
    if (model && place) {
        float m[12];
        mtx34_standing(m, yaw ? there(pitch, 0x00261740, "a yaw with no pitch: read through null") : 0, yaw ? *yaw : 0, place);
        setMatrix(*model, m);
    } else if (model && joint >= 0) {
        if (const display::ModelInstance* const its = of(0x00261778).model) {
            const auto& skeleton = there(its->skeleton, 0x0026179C, "a model with no skeleton: its joints read through null");
            if (!skeleton.inverses || uint32_t(joint) >= skeleton.inverseCount)
                originalFaults(0x001151EC, "a joint the enemy's model doesn't have: read from what lies there");
            setMatrix(*model, skeleton.inverses[joint]);
        }
    }
    if (moves == 0)
        return;
    if (!(there(of(0x002617C0).reactions, 0x002617C4, "no reactions: whether they hold it read through null").m38 & 1)) {
        animate(motions, model);
        animate(materials, model);
    }
    if (!model)
        return;
    if (asBig != 0) {
        if (const display::ModelInstance* const its = of(0x0026182C).model) {
            model->flags |= kPlaced;
            std::memcpy(model->scale, its->scale, sizeof model->scale);
        }
    }
    model->placeJoints();
}

}  // namespace enemies
}  // namespace albw
