// Effects and the light (effect_lit.h), decompiled by hand.
#include "game/effect/effect_lit.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_0070bb18.h"
#include "game/effect/effect_links.h"
#include "game/effect/effect_resource.h"
#include "game/effect/effect_system.h"
#include "game/engine/vec_math.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/render_singleton.h"

namespace albw {
namespace effect {

namespace {

// What a set's word in its file says of it and the light. The low byte is how much of a mix's color there is, of 255.
enum LitFlag : uint32_t {
    kNotByArea = 0x10000,      // the area's light leaves it alone
    kLitAgain = 0x20000,       // it is lit anew each frame
    kGivesLight1 = 0x80000,    // it shines with the first of the two effect lights
    kGivesLight2 = 0x100000,   // or with the second
    kFourthSet = 0x200000,     // the area's fourth color set lights it, not the first
    kFacing = 0x400000,        // by which way the camera looks now, not as the frame's start had it
    kBright = 0x800000,        // half again as bright in a dark area
    kMixes = 0x20000000,       // in the dark it goes toward the third color below (then the second's bit, and the first's)
};

// 0x0074F688, 0x0074F678 and 0x0074F668, as the static initializer 0x005AB038 leaves them.
constexpr float kDarkColors[3][4] = {{0.37f, 0.22f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.37f, 0.22f, 1.0f, 1.0f}};

uint32_t litFlags(const Slot288& set) { return set.system->resources[size_t(set.resource)]->sets[set.record].m0C; }

const LightColorSet& colorSet(const Object70BB18& lights, uint32_t number) { return lights.colors284[number < 0x33 ? number : 0]; }

// A color set's first light. The original reads through null with no lights in it.
const display::LightInstance& firstLight(const LightColorSet& colors, uint32_t listAt, uint32_t lightAt) {
    if (!colors.m00)
        originalFaults(listAt, "a color set with no lights: their count read through null");
    const display::LightInstance* const light = colors.m00->at(0);
    if (!light)
        originalFaults(lightAt, "a color set's list with no light: read through null");
    return *light;
}

// What shines in a dark area; null in one that isn't, or with no color set put at a place.
const Object006E757C* darkness(const Object70BB18& lights) {
    const Object006E757C* const dark = lights.mF74 ? lights.mF74->m20 : nullptr;
    return dark && dark->count != 0 ? dark : nullptr;
}

void positionOf(const Slot288& set, float out[3]) {
    for (int k = 0; k < 3; ++k)
        out[k] = set.matrixScaled[4 * k + 3];
}

// The groups that a dark area darkens.
bool darkens(uint32_t group) {
    group &= 0xFF;
    return group == 0 || group == 1 || group == 9;
}

// How much `v` goes the way the camera looks.
float alongCamera(const float v[3]) {
    const float* const view = display::RenderSingleton::sInstance->stereoSets[0]->usedCamera().view;   // 0x0051E6AC
    return albw_vfp_mla(albw_vfp_mla(view[2] * v[0], view[6], v[1]), view[10], v[2]);
}

// Held to 0 to 1; a NaN stays.
float held(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }

}  // namespace

void lightByArea(const Object70BB18* lights, float color[3], const float position[3], const Slot288& set) {
    const uint32_t flags = litFlags(set);
    if (!lights)
        originalFaults(flags & kFourthSet ? 0x0016BD20 : 0x00522E00, "an effect lit with no lights: read through null");
    const LightColorSet& colors = colorSet(*lights, flags & kFourthSet ? lights->stateNumber() : Object70BB18::colorSetNumber(lights));
    const display::LightInstance& light = firstLight(colors, 0x0016BD70, 0x0016BDB0);
    float along = 0.0f;
    switch (light.bytes[0x28]) {
    case 9:
        if (flags & kFacing) {
            const float way[3] = {light.floatAt(0x40), light.floatAt(0x44), light.floatAt(0x48)};
            along = alongCamera(way);
        } else {
            along = lights->mF88;
        }
        break;
    case 0xA:
    case 0xB: {
        const float from[3] = {light.floatAt(0x1C), light.floatAt(0x20), light.floatAt(0x24)};
        float way[3];
        vec3_sub(way, position, from);
        vec3_normalize(way);
        along = alongCamera(way);
        break;
    }
    }
    // From 0 against the light to 1 along with it. A NaN stays one.
    float share = along <= -1.0f ? 0.0f : along >= 1.0f ? 1.0f : (along - -1.0f) / 2.0f;
    const bool dark = darkness(*lights) != nullptr;
    float strength = dark ? 1.0f : lights->mF7C;
    if (dark && flags & kBright) {
        share = 0.5f;
        strength = 1.5f;
    }
    for (uint32_t k = 0; k < 3; ++k) {
        const float shone = albw_vfp_mla(float(light.bytes[0x34 + k]), float(light.bytes[0x38 + k]), dark ? 0.3f : lights->mF80) * share;
        color[k] = albw_vfp_mla(colors.colors[0][k], shone, 1.0f / 255.0f) * strength * color[k];
    }
}

bool darkenByDistance(const Object70BB18* lights, float color[3], const float position[3], const Slot288& set) {
    if (!lights)
        originalFaults(0x0016C110, "an effect in the dark with no lights: read through null");
    const Object006E757C* const dark = darkness(*lights);
    if (!dark)
        return false;
    const float x = dark->places[0][0] - position[0], z = dark->places[0][2] - position[2];
    const float far2 = albw_vfp_mla(x * x, z, z);
    const LightColorSet& colors = colorSet(*lights, Object70BB18::colorSetNumber(lights));
    const display::LightInstance& light = firstLight(colors, 0x0016C178, 0x0016C190);
    const float all = light.floatAt(0x54) * 0.8f, none = light.floatAt(0x58) * 0.5f;   // as dark as it gets, and not at all
    if (none * none >= far2)
        return false;
    const uint32_t flags = litFlags(set);
    float mixed[4];
    std::memcpy(mixed, colors.colors[0], sizeof mixed);
    for (int i = 2; i >= 0; --i)
        if (flags & uint32_t(kMixes) << i) {
            display::mixColors(mixed, colors.colors[0], kDarkColors[i], float(flags & 0xFF) * (1.0f / 255.0f));
            break;
        }
    if (all * all < far2) {
        for (int k = 0; k < 3; ++k)
            color[k] = color[k] * mixed[k];
        return true;
    }
    if (albw_fcmp_hs(none * none, far2))   // a NaN
        return false;
    const float between = none - all;
    float share = 0.0f;
    if (between != 0.0f)   // a NaN too
        share = (std::sqrt(far2) - all) / between + 0.0f;
    for (int k = 0; k < 3; ++k)
        color[k] = albw_vfp_mla(mixed[k], 1.0f - mixed[k], share) * color[k];
    return true;
}

void lightSet(Slot288& set) {
    float at[3];
    positionOf(set, at);
    if (!(litFlags(set) & kNotByArea))
        lightByArea(Object70BB18::sInstance, set.color, at, set);   // 0x0016C004
    if (darkens(set.group))
        darkenByDistance(Object70BB18::sInstance, set.color, at, set);   // 0x0016C3C8
}

void lightSetAgain(Slot288& set, const float color[3]) {
    float lit[3] = {1.0f, 1.0f, 1.0f}, at[3];
    positionOf(set, at);
    if (!(litFlags(set) & kNotByArea))
        lightByArea(Object70BB18::sInstance, lit, at, set);
    if (darkens(set.group))
        darkenByDistance(Object70BB18::sInstance, lit, at, set);
    for (int k = 0; k < 3; ++k)
        set.color[k] = color[k] * lit[k];
}

void lightStarted(PoolEntry40& entry) {
    Slot288& set = *entry.set;
    ActorEffects* const effects = entry.link->effects;
    const float color[4] = {set.color[0], set.color[1], set.color[2], set.alpha};
    lightSet(set);
    if (set.liveEmitters <= 0 || !darkens(set.group) || !(litFlags(set) & kLitAgain))
        return;
    Object70A500* const links = Object70A500::sInstance;
    if (!links)
        originalFaults(0x00200324, "no singleton at 0x0070A500: its effects lit anew read through null");
    links->addLit(effects, set, color);
}

void giveLight(PoolEntry40& entry) {
    Slot288& set = *entry.set;
    const uint32_t flags = litFlags(set);
    if (!(flags & (kGivesLight1 | kGivesLight2)) || set.liveEmitters == 0)
        return;
    const EmitterSlot* const emitter = set.aliveEmitter(0);
    const ParticleSlot* const particle = emitter ? emitter->headA : nullptr;
    if (!particle)
        return;
    Object70BB18* const lights = Object70BB18::sInstance;
    if (!lights)
        originalFaults(0x001FFEAC, "an effect that gives light with no lights: read through null");
    display::LightInstance* const light = lights->lights[flags & kGivesLight2 ? 1 : 0]->hold(particle->worldPosition);
    if (!light)
        originalFaults(0x001FFF50, "no effect light to hold: written through null");
    float color[4];
    colorOf(*particle, color);
    const float alpha = held(color[3]);
    // Its four colors from the data's: the first two rows are what falls on things, then what is there without it; the last two what shines back.
    static constexpr uint32_t kTo[4] = {0x34, 0x30, 0x38, 0x3C};
    for (uint32_t row = 0; row < 4; ++row)
        for (uint32_t k = 0; k < 3; ++k) {
            const float part = held(albw_vfp_mla(0.0f, albw_f32_from_bits(emitter->data->colors[row / 3][row % 3].words[k]), alpha));
            light->setByte(kTo[row] + k, uint8_t(albw_f32_to_u32(part * 255.0f)));
        }
    light->setWord(0x54, albw_f32_bits(particle->scale[0]));
    light->setWord(0x58, albw_f32_bits(particle->scale[1]));
}

void colorOf(const ParticleSlot& particle, float out[4]) {
    const EmitterSlot& emitter = *particle.emitter;
    const Slot288& set = *emitter.set;
    for (int k = 0; k < 3; ++k)
        out[k] = albw_f32_from_bits(particle.colors[0][k]) * (set.color[k] * emitter.data->colorScale) * emitter.animated[11 + k];
    out[3] = particle.alpha * set.alpha * (emitter.fade * emitter.animated[14]) * particle.mA8;
}

}  // namespace effect
}  // namespace albw
