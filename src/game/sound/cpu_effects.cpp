// The processor-side reverb and delay (game/sound/cpu_effects.h). Never called; preserved.
#include "game/sound/cpu_effects.h"

#include <cstring>

#include "../../crt/arm_arith.h"
#include "../../crt/arm_mathf.h"
#include "game/common/not_ported.h"
#include "game/sound/sound_effects.h"

namespace albw {
namespace sound {

// 0x005B9764 and 0x005B9780
const uint32_t kFilterSizes007A0694[3] = {0xBE0, 0xE60, 0x820};
const uint32_t kFilterSizes007A3A98[3] = {0xBE0, 0xE60, 0x820};

namespace {

float F(uint32_t bits) { return albw_f32_from_bits(bits); }

// A level parameter outside 0 to 1, as the original tests it: below 0 by a float compare (a NaN passes it), above 1 by
// the bit pattern as a signed word (a NaN with the sign clear, or +infinity, fails; with the sign set it passes).
bool outsideUnit(float x) {
    return albw_fcmp_lo(x, 0.0f) || albw_f32_bits_s(x) > 0x3F800000;
}

// A damping above 0.95 (as a signed bit pattern) is taken as 0.95.
float clampDamping(float d) {
    return albw_f32_bits_s(d) > 0x3F733333 ? F(0x3F733333) : d;
}

// Milliseconds to samples in whole frames of 160: at least 4.888 ms (one frame), times 0.2045826 (the frames in a
// millisecond), cut to an integer.
uint32_t lineLength(uint32_t ms) {
    const float floor = F(0x409C6A7F);
    float t = float(ms);
    if (!(albw_f32_bits_s(t) > albw_f32_bits_s(floor)))
        t = floor;
    return albw_f32_to_u32(t * F(0x3E517E1D)) * 160u;
}

}  // namespace

// 0x0040CE44 and 0x003E0500
void CpuReverbCore::update(uint8_t highPass) {
    early.length = lineLength(param.earlyMs);
    early.position = 0;
    preDelay.length = lineLength(param.preDelayMs);
    preDelay.position = 0;
    combLength[0] = sizes[0];
    combLength[1] = sizes[1];
    // each comb's feedback for a 60 dB fall over the fused time at 32728 samples a second
    const float fusedSamples = (float(param.fusedMs) * F(0x3A83126F)) * F(0x46FFB000);
    for (int i = 0; i < 2; ++i) {
        combPosition[i] = 0;
        const float exponent = (float(int32_t(combLength[i])) * -3.0f) / fusedSamples;
        combGain[i] = albw_f32_to_s32(albw_crt::powf(10.0f, exponent) * 128.0f);
    }
    allPass.length = sizes[2];
    allPass.position = 0;
    const float d = clampDamping(param.damping);
    earlyGain = albw_f32_to_s32(param.earlyGain * 128.0f);
    fusedGain = albw_f32_to_s32(param.fusedGain * 128.0f);
    coloration = albw_f32_to_s32(param.coloration * 128.0f);
    if (highPass == 1) {
        dampingIn = albw_f32_to_s32((d - 1.0f) * 128.0f);
        dampingBack = albw_f32_to_s32(d * -128.0f);
    } else {
        dampingIn = albw_f32_to_s32((1.0f - d) * 128.0f);
        dampingBack = albw_f32_to_s32(d * 128.0f);
    }
    if (bufferSize != 0) {   // 0x001164F4, the C library's clear
        if (!buffer)
            originalFaults(0x001164F4, "a processor-side reverb's work buffer with no memory");
        std::memset(buffer, 0, bufferSize);
    }
}

bool CpuReverbCore::accepts(const CpuReverbParameter& p, bool holdsBuffer) const {
    if (outsideUnit(p.coloration) || outsideUnit(p.damping) || outsideUnit(p.earlyGain) || outsideUnit(p.fusedGain))
        return false;
    const uint32_t* s = p.filterSizes;
    if (s && (s[0] == 0 || s[1] == 0 || s[2] == 0))
        return false;
    if (holdsBuffer) {
        if (p.earlyMs > earlyMax || p.preDelayMs > preDelayMax)
            return false;
        if (s && (s[0] > sizeMax[0] || s[1] > sizeMax[1] || s[2] > sizeMax[2]))
            return false;
    }
    return true;
}

// 0x003E099C
SndFxReverb::SndFxReverb() {
    core.param.filterSizes = kFilterSizes007A0694;
    for (int i = 0; i < 3; ++i)
        core.sizes[i] = kFilterSizes007A0694[i];
}

// 0x003E0828: the whole parameter word at +0x20 is taken, its padding with it.
bool SndFxReverb::setParameter(const CpuReverbParameter& p) {
    const bool holds = holdsBuffer == 1;
    if (!core.accepts(p, holds))
        return false;
    core.param = p;
    if (p.filterSizes) {
        for (int i = 0; i < 3; ++i)
            core.sizes[i] = p.filterSizes[i];
        core.param.filterSizes = core.sizes;
    }
    if (holds)
        update();
    return true;
}

// 0x0040D2DC
NwFxReverb::NwFxReverb() {
    core.param.filterSizes = kFilterSizes007A3A98;
    for (int i = 0; i < 3; ++i)
        core.sizes[i] = kFilterSizes007A3A98[i];
}

// 0x0040D150: the parameters' first 0x22 bytes are taken (through +0x21), the padding after them not.
bool NwFxReverb::setParameter(const CpuReverbParameter& p) {
    const bool holds = holdsBuffer == 1;
    if (!core.accepts(p, holds))
        return false;
    if (holds && fourAllowed == 0 && p.m20 == 1)
        return false;
    channels = p.m20 ? 4 : 2;
    const uint8_t m22 = core.param.m22, m23 = core.param.m23;
    core.param = p;
    core.param.m22 = m22;
    core.param.m23 = m23;
    if (core.param.filterSizes) {
        for (int i = 0; i < 3; ++i)
            core.sizes[i] = core.param.filterSizes[i];
        core.param.filterSizes = core.sizes;
    }
    if (holdsBuffer == 1)
        update();
    return true;
}

void CpuDelayCore::clearChannels() {
    for (uint32_t i = 0; i < channels; ++i)
        m18[i] = nullptr;
    for (uint32_t i = 0; i < channels; ++i)
        m28[i] = nullptr;
}

bool CpuDelayCore::take(const CpuDelayParameter& p) {
    if (outsideUnit(p.damping) || outsideUnit(p.feedback))
        return false;
    if (holdsBuffer == 1) {
        if (p.delayMs > delayMax)
            return false;
        if (fourAllowed == 0 && p.four == 1)
            return false;
    }
    frames = dspFrames(p.delayMs);
    if (frames == 0)
        frames = 1;
    channels = p.four ? 4 : 2;
    feedback = albw_f32_to_s32(p.feedback * 128.0f);
    const float d = clampDamping(p.damping);
    dampingIn = albw_f32_to_s32((1.0f - d) * 128.0f);
    dampingBack = albw_f32_to_s32(d * 128.0f);
    return true;
}

// 0x003E00A8
SndFxDelay::SndFxDelay() {
    core.clearChannels();
}

// 0x003DFF78: all 16 bytes of the parameters are taken, the padding after the flag with them.
bool SndFxDelay::setParameter(const CpuDelayParameter& p) {
    if (!core.take(p))
        return false;
    core.param = p;
    return true;
}

// 0x0040CA14
NwFxDelay::NwFxDelay() {
    core.clearChannels();
}

// 0x0040C8EC: the parameters' first 0x0D bytes are taken (through the flag).
bool NwFxDelay::setParameter(const CpuDelayParameter& p) {
    if (!core.take(p))
        return false;
    const uint8_t m0D = core.param.m0D, m0E = core.param.m0E, m0F = core.param.m0F;
    core.param = p;
    core.param.m0D = m0D;
    core.param.m0E = m0E;
    core.param.m0F = m0F;
    return true;
}

}  // namespace sound
}  // namespace albw
