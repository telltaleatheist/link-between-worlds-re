// The post-effect filters' step of the game's frame (asset_singleton.h), decompiled by hand (docs/render-task.md, "The
// filter's step").
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_mathf.h"
#include "game/app/engine_singleton.h"
#include "game/common/game_view.h"
#include "game/common/not_ported.h"
#include "game/common/world_objects.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/bch_file.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/render_singleton.h"

namespace albw {
namespace display {

FilterScroll gFilterScroll = {{{-0.034f, 0.053f}, {-0.034f, 0.053f}}, {{0.0015f, 0.0003f}, {-0.0001f, 0.0005f}}};

namespace {

// Word `i` from +0x94 on of the projection the set uses: the perspective's near distance (0), field of view (2) and
// aspect (6). A direct projection has its matrix there, and the original reads that as if it were a perspective.
float projectionWord(const CameraSet& set, int i) {
    if (set.m2C8 & 2)
        return set.directProjection.matrix[i];
    const PerspectiveProjection& p = set.perspective;
    return i == 0 ? p.nearZ : i == 2 ? p.fovy : p.aspect;
}

StereoCameraSet& mainCameras() { return *RenderSingleton::sInstance->stereoSets[0]; }   // 0x001329B4

float clampToOne(float v) { return v < -1.0f ? -1.0f : v > 1.0f ? 1.0f : v; }   // a NaN is kept

// A texture's place kept from -5 to 5, by the bits as the original compares them.
float wrapped(float v) {
    if (albw_f32_bits_s(v) > 0x40A00000)
        return v - 5.0f;
    if (albw_f32_bits(v) > 0xC0A00000u)
        return v + 5.0f;
    return v;
}

// Whether the scene has a camera of its own kind on and no exception to it: picks the second pair of rates.
bool secondRates() {
    const Object00708998* const play = Object00708998::instance();
    if (!play)
        return false;
    if (!play->m18)
        originalFaults(0x0016D750, "no part at +0x18 of the object at 0x00708998: read through null");
    if (play->m18->m10C < 0)
        return false;
    const Object0070B728* const game = Object0070B728::sInstance;
    return !(game && dynamic_cast<const Object006F650C*>(game->m44));
}

}  // namespace

// 0x0016D37C
void placeBeforeCamera(ModelInstance& instance, float scale) {
    const StereoCameraSet& set = mainCameras();
    float distance = set.m7F8 * scale;
    const float angle = projectionWord(set, 2) * albw_f32_from_bits(0x3F828F5C);   // 1.02
    const float nearZ = projectionWord(set, 0);
    if (nearZ > distance)
        distance = nearZ + 0.1f;
    const float size = projectionWord(set, 6) * (albw_crt::tanf(angle) * distance * 10.0f);
    for (float& s : instance.scale)
        s = size;
    instance.flags |= 0x40000000;
    const float back[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, -distance};
    mtx34_multiply(instance.matrix80, set.inverseView, back);   // 0x001157FC
}

// 0x0016D47C
void PostEffectFilter::calc() {
    uint32_t& word = task->entries[0].word;
    if (m18 < m1C) {
        ++m18;
        const float share = fadeShare(m18, m1C, m20);
        uint32_t next = 0;
        for (int i = 0; i < 4; ++i) {
            const int32_t now = uint8_t(word >> (8 * i));
            const int32_t target = uint8_t(uint32_t(m10) >> (8 * i));
            const float v = albw_vfp_mla(float(now), float(target - now), share);
            next |= uint32_t(uint8_t(albw_f32_to_s32(v))) << (8 * i);
        }
        word = next;
    }
    m35 = (word >> 24) != 0 && m34 != 0;
    instance->setShown(m35);                                                              // 0x004CF478
    instance->drawList2(EngineSingleton::sInstance->m25 != 0 ? 0 : m35, -1);   // 0x004CF864
    if (!m35)
        return;
    float larger = 1.0f;
    if (morningFog) {
        const StereoCameraSet& set = mainCameras();
        const float height = albw_crt::tanf(projectionWord(set, 2)) * set.m7F8;
        larger = (height - 5.5f) * albw_f32_from_bits(0xBF333334) / albw_f32_from_bits(0x40466668) + albw_f32_from_bits(0x3FD9999A);
        if (larger < 1.0f)   // a NaN is kept
            larger = 1.0f;
    }
    placeBeforeCamera(*instance, scroll ? 1.5f : 1.0f);   // 0x0016D37C
    vec3_scale(instance->scale, instance->scale, larger);   // 0x00115D70
    instance->flags |= 0x40000000;
    const float place[3] = {instance->matrix80[3], instance->matrix80[7], instance->matrix80[11]};
    float moved[3];
    vec3_sub(moved, place, m28);               // 0x00115C70
    gCalcParts.placeInstance(instance);   // 0x004CEAF0
    std::memcpy(m28, place, sizeof m28);
    if (scroll) {
        const float* const rate = gFilterScroll.rates[secondRates()];
        const float k = 1.0f / (larger * 0.5f);
        const float step[2] = {clampToOne(moved[0] * k) * rate[0], clampToOne(moved[2] * k) * rate[1]};
        BchMaterialState& state = instance->states->states[0];
        for (int i = 0; i < 2; ++i) {
            for (int axis = 0; axis < 2; ++axis) {
                float& at = state.coordinators[i][4 + axis];
                at = wrapped(step[axis] + at + gFilterScroll.drifts[i][axis]);
            }
            state.flags |= 0x3000;
        }
    }
    if (!animator)
        return;
    gCalcParts.stepAnimator(animator);   // 0x00169A80
    markAnimated(animator->plays0.ptr[0].m04, *instance);
    gCalcParts.applyAnimator(animator, instance, 0);   // 0x00168E9C
}

// 0x0051E940
void markAnimated(BchAnimation* animation, ModelInstance& instance) {
    if (!animation || !animation->hasRecord)
        originalFaults(animation ? 0x0051E944 : 0x0051E940, "no animation playing: its record read through null");
    const H3dResource& h = *animation->h3d;
    if (bchBytes(h, animation->record, 0x20, 0x0051E944)[5] == 1)
        h3dMarkStates(h, animation->record, *instance.states, animation->targets);   // 0x005675BC
}

// 0x00270954
void PostEffectHolder::fadeOut() {
    if (!filter->m35 || filter->m1C > filter->m18)
        return;
    const auto start = [](PostEffectFilter& f) {
        f.m1C = 0x1E;
        f.m20 = albw_f32_from_bits(0x3D088889);   // 1/30
        f.m18 = 0;
        f.m34 = 1;
    };
    filter->m10 = int32_t(uint32_t(filter->m10) & 0x00FFFFFFu);   // its alpha
    start(*filter);
    if (PostEffectFilter* const other = m1C) {
        const uint8_t* const c = other->color;
        other->m10 = int32_t(c[0] | uint32_t(c[1]) << 8 | uint32_t(c[2]) << 16 | uint32_t(c[3]) << 24);
        start(*other);
    }
}

// 0x002709CC. FIX (A): with no holder the original reads through null.
void PostEffectHolder::calc(PostEffectHolder* self) {
    if (!self)
        originalFaults(0x002709D4, "no post-effect filters' holder: read through null");
    if (self->m5C)
        self->fadeOut();
    self->filter->calc();
    for (PostEffectFilter* const f : {self->m14, self->m18})
        if (f)
            f->calc();
}

}  // namespace display
}  // namespace albw
