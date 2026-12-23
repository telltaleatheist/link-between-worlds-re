// A place's fog (fog.h), decompiled by hand.
#include "game/graphics/fog.h"

#include <memory>
#include <vector>

#include "crt/arm_arith.h"
#include "crt/arm_mathf.h"
#include "game/common/not_ported.h"
#include "game/graphics/holder_50450c.h"
#include "game/graphics/light_buffers.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::putLe32;

bool infiniteOrNan(float v) { return ((albw_f32_bits(v) >> 23) & 0xFF) == 0xFF; }

// Inline twice in 0x003CC288: 11 bits, a whole one just under it. An infinite value or a NaN is 0.
uint32_t valueBits(float v) {
    if (v <= 0.0f || infiniteOrNan(v))
        return 0;
    const float scaled = v * 2048.0f;
    return scaled < 2048.0f ? albw_f32_to_u32(scaled) : 0x7FF;
}

// Inline three times there: a signed 13 bits, in 2048ths, held to -2 and just under 2.
uint32_t stepBits(float d) {
    if (d == 0.0f || infiniteOrNan(d))
        return 0;
    float up = (d + 2.0f) * 2048.0f;
    if (0.0f > up)
        up = 0.0f;
    else if (up >= 8192.0f)
        up = 8191.0f;
    return albw_f32_to_u32(up < 4096.0f ? up + 4096.0f : up - 4096.0f);
}

}  // namespace

// 0x003FBEE8. The original has the loop once for each shape. FIX (A): a shape past the five leaves the original's array as its stack
// had it; ours is all 0.
float fogCurve(float out[kFogSteps], uint8_t shape, const float inverse[16], const FogRange& range, float from, float to) {
    if (shape > uint8_t(FogShape::CurveSquaredNoEnd)) {
        for (int i = 0; i < kFogSteps; ++i)
            out[i] = 0.0f;
        return 0.0f;
    }
    const FogShape kind = FogShape(shape);
    const bool ends = kind != FogShape::CurveNoEnd && kind != FogShape::CurveSquaredNoEnd;
    const float share = 1.0f / (to - from), length = range.end - range.start;
    const auto left = [&](int i) {
        float depth = (from + float(i) * -0.0078125f) * share;
        if (depth > 0.0f)
            depth = 0.0f;
        else if (depth < -1.0f)
            depth = -1.0f;
        const float distance = (-inverse[11] - inverse[10] * depth) / albw_vfp_mla(inverse[15], inverse[14], depth);
        if (distance <= range.start)
            return 1.0f;
        if (ends && distance > range.end)
            return 0.0f;
        if (kind == FogShape::Straight)
            return (range.end - distance) / length;
        const float thick = (distance - range.start) * range.density / length;
        const bool squared = kind == FogShape::CurveSquared || kind == FogShape::CurveSquaredNoEnd;
        return albw_crt::expf(squared ? -(thick * thick) : -thick);   // 0x00590B1C
    };
    for (int i = 0; i < kFogSteps; ++i)
        out[i] = left(i);
    return left(kFogSteps) - out[kFogSteps - 1];
}

// 0x003CC288
void writeFogTable(uint8_t* env, const float curve[kFogSteps], float last) {
    const auto word = [&](int i) {
        return stepBits(i + 1 < kFogSteps ? curve[i + 1] - curve[i] : last) | valueBits(curve[i]) << 13;
    };
    putLe32(env + 0x08, 0);
    putLe32(env + 0x0C, 0x000F00E6);
    putLe32(env + 0x10, word(0));
    putLe32(env + 0x14, 0x07FF00E8);
    for (int i = 1; i < kFogSteps; ++i)
        putLe32(env + 0x14 + 4 * i, word(i));
    putLe32(env + 0x214, 0);
}

// 0x00564B90
void writeEnvironment(const EnvironmentSource* source, LightBuffers& buffers, uint32_t number, const float inverse[16]) {
    if (!source)
        originalFaults(0x00564BC4, "an environment written from no fog: read through null");
    uint8_t* const env = buffers.envs + 0x218 * uint32_t(uint16_t(number));
    float curve[kFogSteps];
    const FogRange range{source->floatAt(0x30), source->floatAt(0x34), source->floatAt(0x38)};
    const float last = fogCurve(curve, source->bytes[0x28], inverse, range, buffers.m58, buffers.m5C);
    writeFogTable(env, curve, last);
    for (int k = 0; k < 3; ++k)
        env[2 + k] = source->bytes[0x2C + k];
    env[0] = 1;
    env[1] = source->bytes[0x29] & 1;

    auto steps = std::make_shared<std::vector<albw_gfx::record::Step>>();
    steps->reserve(kFogSteps);
    for (int i = 0; i < kFogSteps; ++i) {
        const uint32_t w = albw_ctr::le32(env + (i ? 0x14 + 4 * i : 0x10));
        steps->push_back({int16_t(w >> 13), int16_t(int32_t(w << 19) >> 19)});
    }
    buffers.fogs[uint16_t(number)] = std::move(steps);
}

}  // namespace display
}  // namespace albw
