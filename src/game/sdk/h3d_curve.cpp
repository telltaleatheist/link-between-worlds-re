// NintendoWare's h3d animation curves (h3d_curve.h), decompiled by hand.
#include "game/sdk/h3d_curve.h"

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/crt/runtime_leaves.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le16;
using albw_ctr::le32;

BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

float floatAt(const uint8_t* p) { return albw_f32_from_bits(le32(p)); }

template <uint32_t kAddress>
void noFind(const H3dResource&, BchRef, H3dFrame&, float) {
    notPorted(kAddress);
}
template <uint32_t kAddress>
uint32_t noGoOn(const H3dResource&, BchRef, H3dFrame&, float) {
    notPorted(kAddress);
}

// A frame past one end of a range, as the end's byte says; `held` is that end.
float pastEnd(uint8_t how, float first, float last, float held, float frame) {
    if (how == 0)
        return held;
    if (how != 1 && how != 2)
        return frame;
    const float length = last - first;
    const int32_t rounds = albw_f32_to_s32(game_floorf((frame - first) / length));   // 0x00590D4C
    const float inside = albw_vfp_mls(frame, float(rounds), length);
    return how == 2 && (rounds & 1) ? (first + last) - inside : inside;
}

// The two baked readers, the same code but for how many floats a value is and where each reads.
struct BakedPlaces {
    uint32_t range, whole, end, between;
};

void readBaked(float* out, uint32_t n, const H3dResource& h, BchRef range, float frame, const BakedPlaces& at) {
    const uint8_t* const r = bchBytes(h, range, 0x10, at.range);
    const float inside = h3dWrapFrame(r, frame) - floatAt(r);
    const uint32_t i = albw_f32_to_u32(inside);
    const float part = inside - float(i);
    const BchTarget values = bchTarget(h, plus(range, 0xC), at.whole);
    const auto value = [&](uint32_t k, uint32_t pc) {
        return bchBytes(*values.file, plus(values.ref, 4 * n * k), 4 * n, pc);
    };
    // The last frame is compared with a frame counted from the first one, so only a range that starts at 0 has its end
    // read here; another reads its last value and the one after it.
    if (albw_fcmp_eq(part, 0.0f) || albw_fcmp_eq(floatAt(r + 4), inside)) {
        const uint8_t* const v = albw_fcmp_eq(part, 0.0f) ? value(i, at.whole) : value(i + 1, at.end);
        for (uint32_t k = 0; k < n; ++k)
            out[k] = floatAt(v + 4 * k);
        return;
    }
    const uint8_t* const b = value(i + 1, at.between);
    const uint8_t* const a = value(i, at.between);
    for (uint32_t k = 0; k < n; ++k)
        out[k] = albw_vfp_mla(floatAt(a + 4 * k), part, floatAt(b + 4 * k) - floatAt(a + 4 * k));
}

}  // namespace

H3dCurveParts gH3dCurveParts = {
    {noFind<0x0067EF3C>, noFind<0x0067E914>, noFind<0x0067E1FC>, noFind<0x0067DCE0>, noFind<0x0067D700>,
     noFind<0x0067CFE0>, noFind<0x0067CBE0>, noFind<0x0067C5FC>},
    {noGoOn<0x0067A334>, noGoOn<0x0067A120>, noGoOn<0x00679EFC>, noGoOn<0x00679D10>, noGoOn<0x00679AEC>,
     noGoOn<0x006798D0>, noGoOn<0x006796F4>, noGoOn<0x006794E0>},
};

// 0x00566F70
float h3dWrapFrame(const uint8_t* range, float frame) {
    const float first = floatAt(range);
    const float last = floatAt(range + 4);
    if (albw_fcmp_gt(first, frame))
        return pastEnd(range[8], first, last, first, frame);
    if (albw_fcmp_hi(last, frame))
        return frame;
    return pastEnd(range[9], first, last, last, frame);
}

// 0x005670D8
float h3dReadCurve(const H3dResource& h, BchRef curve, const H3dFrames& slots, float frame) {
    const uint8_t* const c = bchBytes(h, curve, 0x10, 0x005670E8);
    const uint32_t number = le16(c + 0xA);
    if (number >= slots.size)   // FIX (A): the original reads past the slots
        originalFaults(0x005670F0, "a curve whose slot is past the animation's slots");
    H3dFrame& slot = slots.data[number];
    const auto kind = [&](uint32_t pc) {
        if (c[0xD] >= 8)   // FIX (A): the original calls what follows its tables
            originalFaults(pc, "a curve whose keys are of no kind the game has");
        return c[0xD];
    };
    const bool past = !albw_fcmp_hi(slot.until, frame);
    const bool lost = past && (slot.key == 0 || gH3dCurveParts.goOn[kind(0x00567124)](h, curve, slot, frame) == 0);
    if (lost || !albw_fcmp_le(slot.from, frame))
        gH3dCurveParts.find[kind(0x0056715C)](h, curve, slot, frame - floatAt(c));
    const float t = frame - slot.from;
    const float high = albw_vfp_mla(slot.part[2], slot.part[3], t);
    const float low = albw_vfp_mla(slot.part[0], slot.part[1], t);
    return albw_vfp_mla(low, high * t, t);
}

// 0x0068FD18
void h3dReadBaked3(float out[3], const H3dResource& h, BchRef range, float frame) {
    readBaked(out, 3, h, range, frame, {0x00566F78, 0x0068FD60, 0x0068FD98, 0x0068FDBC});
}

// 0x0068FC18
void h3dReadBaked4(float out[4], const H3dResource& h, BchRef range, float frame) {
    readBaked(out, 4, h, range, frame, {0x00566F78, 0x0068FC5C, 0x0068FC94, 0x0068FCC0});
}

}  // namespace display
}  // namespace albw
