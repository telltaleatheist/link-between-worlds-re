// NintendoWare's h3d animation elements as the game's camera reads them (h3d_element.h), decompiled by hand.
#include "game/sdk/h3d_element.h"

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

// --- a frame brought into a curve's own ---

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

// 0x00566F70: the curve's first and last frame, then what is done before the first and from the last on, a byte each: 0
// held at that end, 1 round again from the other end, 2 there and back, anything else left as it is.
float wrapFrame(const uint8_t* range, float frame) {
    const float first = floatAt(range), last = floatAt(range + 4);
    if (albw_fcmp_gt(first, frame))
        return pastEnd(range[8], first, last, first, frame);
    if (albw_fcmp_hi(last, frame))
        return frame;
    return pastEnd(range[9], first, last, last, frame);
}

// --- the keys ---

// The eight ways keys are packed. In 0, 3 and 6 a key's frame and value are floats; in the others both are whole numbers
// the curve's record scales. The slopes are only in those a cubic uses (0 to 5).
constexpr uint32_t kForms = 8;
constexpr uint32_t kKeySize[kForms] = {16, 8, 6, 12, 6, 4, 8, 4};
constexpr bool isFloats(uint8_t form) { return form == 0 || form == 3 || form == 6; }

enum Between : uint8_t { kStep, kLine, kCubic, kBetweens };
// Each way's function, for what lies between two keys. The two empty places are 0 in the original's table too.
constexpr uint32_t kReaders[kBetweens][kForms] = {
    {0x0067A894, 0x0067A868, 0x0067A838, 0x0067A784, 0x0067A75C, 0x0067A69C, 0x0067A5F0, 0x0067A510},
    {0x0067B0DC, 0x0067B000, 0x0067AF10, 0x0067AE04, 0x0067AD1C, 0x0067ABB4, 0x0067AAB8, 0x0067A940},
    {0x0067B770, 0x0067B678, 0x0067B558, 0x0067B458, 0x0067B35C, 0x0067B1D8, 0, 0},
};

int32_t signed12(uint32_t v) { return int32_t((v & 0xFFF) ^ 0x800) - 0x800; }

// A curve's keys and the numbers of its record that read them.
struct Keys {
    Keys(const H3dResource& h, BchRef curve, const uint8_t* c, uint32_t reader_)
        : form(c[0xD]), count(le16(c + 0xE)), scale(floatAt(c + 0x10)), offset(floatAt(c + 0x14)),
          frameScale(floatAt(c + 0x18)), perFrame(floatAt(c + 0x1C)), reader(reader_), at(bchTarget(h, plus(curve, 0x20), reader_)) {}

    // FIX (A): a key past the file's part is read by the original from whatever follows it.
    const uint8_t* key(uint32_t i) const {
        const uint64_t end = (uint64_t(i) + 1) * kKeySize[form];
        if (end > at.room)
            originalFaults(reader, "a curve's key past the end of the file's part");
        return at.host + kKeySize[form] * i;
    }
    uint32_t number(const uint8_t* k) const {   // a key's frame as it is packed
        return form == 4 ? le16(k) : form == 2 || form == 5 ? k[0] : le32(k) & 0xFFF;
    }
    float frameOf(const uint8_t* k) const {
        if (isFloats(form))
            return floatAt(k);
        const float n = float(number(k));
        return form == 4 ? (n * 0.03125f) * frameScale : n * frameScale;
    }
    float valueOf(const uint8_t* k) const {
        if (isFloats(form))
            return floatAt(k + 4);
        const uint32_t packed = form == 1 || form == 7 ? le32(k) >> 12 : form == 2 ? le16(k + 1) : form == 4 ? le16(k + 2) : le16(k + 1) & 0xFFF;
        return albw_vfp_mla(offset, float(packed), scale);
    }
    // The slope a cubic leaves a key with, and the one it comes in with; one number for both in 3, 4 and 5.
    float slopeOut(const uint8_t* k) const {
        switch (form) {
        case 0: return floatAt(k + 0xC);
        case 1: return float(int16_t(le16(k + 6))) * 0.00390625f;
        case 2: return float(signed12(le16(k + 4) >> 4)) * 0.03125f;
        case 3: return floatAt(k + 8);
        case 4: return float(int16_t(le16(k + 4))) * 0.00390625f;
        default: return float(signed12(le16(k + 2) >> 4)) * 0.03125f;
        }
    }
    float slopeIn(const uint8_t* k) const {
        switch (form) {
        case 0: return floatAt(k + 8);
        case 1: return float(int16_t(le16(k + 4))) * 0.00390625f;
        case 2: return float(signed12(le16(k + 3))) * 0.03125f;
        default: return slopeOut(k);
        }
    }

    // The key `frame` is at or after: guessed as if the keys were evenly apart, then looked for from there. In each of the
    // 22 functions; 0x0067E848, 0x0067E150 and 0x0067D648 for the ways 1, 2 and 4.
    uint32_t find(float frame) const {
        const uint32_t end = count - 1;
        uint32_t i = 0;
        const auto guess = [&] { return albw_f32_to_u32(perFrame * (float(int32_t(end)) * frame)); };
        if (isFloats(form)) {
            if (albw_fcmp_gt(floatAt(key(0)), frame))
                return 0;
            if (albw_fcmp_ls(floatAt(key(end)), frame))
                return end;
            i = guess();
            if (!albw_fcmp_le(floatAt(key(i)), frame)) {
                do
                    --i;
                while (albw_fcmp_gt(floatAt(key(i)), frame));
                return i;
            }
            do
                ++i;
            while (albw_fcmp_ls(floatAt(key(i)), frame));
            return i - 1;
        }
        const float at_ = frame / frameScale;
        const uint32_t n = form == 4 ? uint32_t(albw_f32_to_s32(at_ * 32.0f)) : albw_f32_to_u32(at_);
        if (number(key(0)) > n)
            return 0;
        if (n >= number(key(end)))
            return end;
        i = guess();
        if (n < number(key(i))) {
            do
                --i;
            while (n < number(key(i)));
            return i;
        }
        do
            ++i;
        while (n >= number(key(i)));
        return i - 1;
    }

    uint8_t form;
    uint32_t count;
    float scale, offset;           // +0x10, +0x14: a packed value's
    float frameScale;              // +0x18: a packed frame's
    float perFrame;                // +0x1C: one over the curve's length
    uint32_t reader;               // the original's function
    BchTarget at;                  // +0x20
};

// 0x003E1A24: the cubic from `a` to `b`, `gone` frames of `length` on, with the slope it leaves `a` with and the one it
// comes into `b` with.
float cubic(float a, float out, float b, float in, float gone, float length) {
    const float t = gone / length;
    const float turn = albw_vfp_nmls(3.0f, t, 2.0f);
    const float left = t - 1.0f;
    const float slopes = left * out + t * in;
    return albw_vfp_mla(albw_vfp_mla(a, (a - b) * turn, t * t), gone * left, slopes);
}

// A number of an element: a curve's value, or with `constant` the number itself. `at` is the element's word for it.
float numberAt(const H3dResource& h, BchRef at, bool constant, float frame, uint32_t constantPc, uint32_t curvePc) {
    if (constant)
        return floatAt(bchBytes(h, at, 4, constantPc));
    bchBytes(h, at, 4, curvePc);
    const BchTarget curve = bchTarget(h, at, 0x00566F78);
    return h3dCurveAt(*curve.file, curve.ref, frame);
}

uint32_t flagsOf(const H3dResource& h, BchRef element, uint32_t pc) { return le32(bchBytes(h, plus(element, 8), 4, pc)); }

}  // namespace

// 0x005670A0
float h3dCurveAt(const H3dResource& h, BchRef curve, float frame) {
    const uint8_t* const c = bchBytes(h, curve, 0x24, 0x00566F78);
    const float t = wrapFrame(c, frame) - floatAt(c);
    const uint8_t between = c[0xC], form = c[0xD];
    if (between >= kBetweens || form >= kForms || !kReaders[between][form])   // FIX (A): the original calls what its table has there
        originalFaults(0x005670D0, "a curve of no kind the game has");
    const Keys keys(h, curve, c, kReaders[between][form]);
    const uint32_t i = keys.find(t);
    const uint8_t* const key = keys.key(i);
    if (between == kStep)
        return keys.valueOf(key);
    const float from = keys.frameOf(key);
    if (albw_fcmp_eq(from, t) || i == keys.count - 1)
        return keys.valueOf(key);
    const uint8_t* const next = keys.key(i + 1);
    const float gone = t - from, length = keys.frameOf(next) - from;
    const float a = keys.valueOf(key), b = keys.valueOf(next);
    if (between == kCubic)
        return cubic(a, keys.slopeOut(key), b, keys.slopeIn(next), gone, length);
    const float share = gone / length;
    return albw_vfp_mla(a * (1.0f - share), b, share);
}

// 0x006911F4
void h3dReadOne(float* out, const H3dResource& h, BchRef element, float frame) {
    const uint32_t flags = flagsOf(h, element, 0x006911FC);
    if (!(flags & 0x100))
        *out = numberAt(h, plus(element, 0xC), flags & 1, frame, 0x00691214, 0x00691210);
}

// 0x00691234
void h3dReadThree(float out[3], const H3dResource& h, BchRef element, float frame) {
    const uint32_t flags = flagsOf(h, element, 0x00691254);
    for (uint32_t i = 0; i < 3; ++i)
        if (!(flags & 0x100u << i))
            out[i] = numberAt(h, plus(element, 0xC + 4 * i), flags & 1u << i, frame, 0x00691268, 0x00691274);
}

// 0x00690C88
void h3dReadNine(float out[9], const H3dResource& h, BchRef element, float frame) {
    static constexpr uint32_t kConstant[9] = {0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x2000, 0x4000, 0x8000};
    const uint32_t flags = flagsOf(h, element, 0x00690C9C);
    for (uint32_t i = 0; i < 9; ++i)
        if (!(flags & 0x10000u << i))
            out[i] = numberAt(h, plus(element, 0xC + 4 * i), flags & kConstant[i], frame, 0x00690CAC + 40 * i, 0x00690CB8 + 40 * i);
}

}  // namespace display
}  // namespace albw
