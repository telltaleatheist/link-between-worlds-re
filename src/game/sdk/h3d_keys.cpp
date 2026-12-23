// The keys of NintendoWare's h3d animation curves (h3d_keys.h), decompiled by hand.
#include "game/sdk/h3d_keys.h"

#include <cfloat>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/crt/runtime_leaves.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le16;
using albw_ctr::le32;

// Where the original reads the keys (for FIX (A), where it would read past the file).
struct H3dKeyReads {
    // 0x00714C10's function: the keys' pointer; the last key's frame, the first key's value, the last key held; the key
    // the search starts at, a step back and a step on going forward, the same going backward, and the key before.
    uint32_t find, last, first, held, near, down, up, backDown, backUp, before;
    // 0x00714C34's function: the keys' pointer, the last key held; the two keys of the next span, forward and backward.
    uint32_t next, nextHeld, from, until, backFrom, backUntil;
};

struct H3dKeyForm {
    uint32_t size;         // a key's bytes
    uint32_t frameBytes;   // of them, those read for its frame
    bool numbered;         // its frame is a whole number, times the curve's frame scale, and compared as one
    float slopeUnit;       // a slope's whole number times this
    H3dKeyReads at;
};

// 0  frame, value, the slope before it and the slope after it, a float each
// 1  12 bits of frame and 20 of value, then the two slopes, 16 bits each
// 2  8 bits of frame, 16 of value, two slopes of 12
// 3  frame, value and one slope, a float each
// 4  16 bits of frame (in 32nds), 16 of value, one slope of 16
// 5  8 bits of frame, 12 of value, one slope of 12
// 6  frame and value, a float each
// 7  12 bits of frame and 20 of value
const H3dKeyForm kForms[kH3dKeyForms] = {
    {16, 4, false, 0.0f,   // 0x0067EF3C; 0x0067A334, 0x0067C4C0, 0x0067939C
     {0x0067EF5C, 0x0067EF84, 0x0067EFE0, 0x0067F014, 0x0067F0FC, 0x0067F27C, 0x0067F294, 0x0067F118, 0x0067F134, 0x0067F154,
      0x0067A33C, 0x0067A3CC, 0x0067C4C0, 0x0067C4C8, 0x0067939C, 0x006793A4}},
    {8, 4, true, 0.00390625f,   // 0x0067E914; 0x0067A120, 0x0067C2C8, 0x006791A4
     {0x0067E93C, 0x0067E968, 0x0067E9C8, 0x0067EA14, 0x0067EB24, 0x0067ED50, 0x0067ED68, 0x0067EB4C, 0x0067EB68, 0x0067EB98,
      0x0067A128, 0x0067A1AC, 0x0067C2C8, 0x0067C2E4, 0x006791A4, 0x006791C0}},
    {6, 1, true, 0.03125f,   // 0x0067E1FC; 0x00679EFC, 0x0067C0A8, 0x00678F84
     {0x0067E224, 0x0067E250, 0x0067E2A8, 0x0067E2FC, 0x0067E410, 0x0067E650, 0x0067E660, 0x0067E430, 0x0067E444, 0x0067E460,
      0x00679F08, 0x00679F94, 0x0067C0AC, 0x0067C0BC, 0x00678F88, 0x00678F98}},
    {12, 4, false, 0.0f,   // 0x0067DCE0; 0x00679D10, 0x0067BF6C, 0x00678E40
     {0x0067DD04, 0x0067DD2C, 0x0067DD88, 0x0067DDBC, 0x0067DEA8, 0x0067E024, 0x0067E03C, 0x0067DEC4, 0x0067DEE0, 0x0067DEF8,
      0x00679D1C, 0x00679DB0, 0x0067BF6C, 0x0067BF74, 0x00678E40, 0x00678E48}},
    {6, 2, true, 0.00390625f,   // 0x0067D700; 0x00679AEC, 0x0067BD88, 0x00678C5C
     {0x0067D728, 0x0067D760, 0x0067D7B8, 0x0067D804, 0x0067D918, 0x0067DB24, 0x0067DB34, 0x0067D938, 0x0067D94C, 0x0067D968,
      0x00679AF8, 0x00679B80, 0x0067BD88, 0x0067BD98, 0x00678C5C, 0x00678C6C}},
    {4, 1, true, 0.03125f,   // 0x0067CFE0; 0x006798D0, 0x0067BB60, 0x00678A34
     {0x0067D004, 0x0067D030, 0x0067D088, 0x0067D0E0, 0x0067D1F4, 0x0067D444, 0x0067D454, 0x0067D214, 0x0067D228, 0x0067D244,
      0x006798D8, 0x00679960, 0x0067BB64, 0x0067BB74, 0x00678A38, 0x00678A48}},
    {8, 4, false, 0.0f,   // 0x0067CBE0; 0x006796F4, 0x0067BA30, 0x006788F8
     {0x0067CC00, 0x0067CC28, 0x0067CC84, 0x0067CCB8, 0x0067CDA0, 0x0067CF14, 0x0067CF2C, 0x0067CDBC, 0x0067CDD8, 0x0067CDF0,
      0x006796FC, 0x0067978C, 0x0067BA30, 0x0067BA38, 0x006788F8, 0x00678900}},
    {4, 4, true, 0.0f,   // 0x0067C5FC; 0x006794E0, 0x0067B868, 0x00678718
     {0x0067C624, 0x0067C650, 0x0067C6B0, 0x0067C6FC, 0x0067C80C, 0x0067CA1C, 0x0067CA34, 0x0067C834, 0x0067C850, 0x0067C880,
      0x006794E8, 0x0067956C, 0x0067B868, 0x0067B884, 0x00678718, 0x00678734}},
};

float floatAt(const uint8_t* p) { return albw_f32_from_bits(le32(p)); }

int32_t signedBits(uint32_t v, uint32_t bits) {
    const uint32_t top = 1u << (bits - 1);
    return int32_t(((v & (2 * top - 1)) ^ top) - top);
}

// One curve and its keys. A key is named by its place in the part of the file the keys are in.
class Keys {
public:
    Keys(const H3dResource& h, BchRef curve, uint32_t form, uint32_t pointerPc)
        : h_(h), form_(form), f(kForms[form]), c(bchBytes(h, curve, 0x20, pointerPc)),
          start(floatAt(c)), end(floatAt(c + 4)) {
        const BchRef keys = bchTarget(h, {curve.section, curve.offset + 0x20}, pointerPc).ref;
        section_ = keys.section;
        first = keys.offset;
        bytes_ = le16(c + 0xE) * f.size;
        last = first + bytes_ - f.size;
    }

    // Its first `n` bytes. The search can leave the keys and go on in what the file has around them, where a pointer
    // reads as the address the relocation made of it.
    const uint8_t* read(uint32_t key, uint32_t n, uint32_t pc) {
        const uint8_t* const p = bchBytes(h_, {section_, key}, n, pc);
        if (key - first < bytes_)
            return p;
        uint8_t* const out = around_[turn_ ^= 1];
        for (uint32_t i = 0; i < n; ++i) {
            const uint32_t at = key + i;
            out[i] = uint8_t(bchWordAsRead(h_, {section_, at & ~3u}, pc) >> (8 * (at & 3)));
        }
        return out;
    }

    // A numbered key's frame as it is stored.
    uint32_t number(const uint8_t* k) const {
        switch (form_) {
        case 1: case 7: return le32(k) & 0xFFF;
        case 4: return le16(k);
        default: return k[0];
        }
    }

    // A frame counted from the curve's first, as a numbered key would store it.
    uint32_t numberOf(float frame) const {
        const float n = frame / floatAt(c + 0x18);
        return form_ == 4 ? uint32_t(albw_f32_to_s32(n * 32.0f)) : albw_f32_to_u32(n);
    }

    float frame(const uint8_t* k) const {
        if (!f.numbered)
            return floatAt(k);
        const float n = form_ == 4 ? float(number(k)) * 0.03125f : float(number(k));
        return n * floatAt(c + 0x18);
    }

    float value(const uint8_t* k) const {
        uint32_t v = 0;
        switch (form_) {
        case 0: case 3: case 6: return floatAt(k + 4);
        case 1: case 7: v = le32(k) >> 12; break;
        case 2: v = le16(k + 1); break;
        case 4: v = le16(k + 2); break;
        case 5: v = le16(k + 1) & 0xFFF; break;
        }
        return albw_vfp_mla(floatAt(c + 0x14), float(v), floatAt(c + 0x10));
    }

    // Its slope, a frame: `after` the key or before it, where the two are kept apart. Backward it is the other way round.
    float slope(const uint8_t* k, bool after, bool back) const {
        int32_t v = 0;
        switch (form_) {
        case 0: case 3: {
            const float s = floatAt(k + (form_ == 0 && after ? 12 : 8));
            return back ? -s : s;
        }
        case 1: v = signedBits(le16(k + (after ? 6 : 4)), 16); break;
        case 2: v = signedBits(after ? le16(k + 4) >> 4 : le16(k + 3), 12); break;
        case 4: v = signedBits(le16(k + 4), 16); break;
        case 5: v = signedBits(le16(k + 2) >> 4, 12); break;
        default: return back ? -0.0f : 0.0f;   // 6 and 7 have none
        }
        return float(v) * (back ? -f.slopeUnit : f.slopeUnit);
    }

    // The frame a key falls on, `base` the frames of the rounds before. The order of the sums is each form's own.
    float falls(const uint8_t* k, float base, bool back) const {
        if (back)
            return (start - frame(k)) + base;
        return f.numbered ? (frame(k) + base) + start : (frame(k) + start) + base;
    }

private:
    const H3dResource& h_;
    uint32_t form_;
    uint8_t section_ = 0;
    uint32_t bytes_ = 0;
    uint8_t around_[2][16];
    uint32_t turn_ = 0;

public:
    const H3dKeyForm& f;
    const uint8_t* const c;       // the curve
    const float start, end;       // its first and last frame
    uint32_t first = 0, last = 0;   // its first and last key
};

void still(H3dFrame& slot, float value) {
    slot.part[0] = value;
    slot.part[1] = slot.part[2] = slot.part[3] = 0.0f;
}

// The last key's value from its frame on, for good.
void holdLast(Keys& keys, H3dFrame& slot, uint32_t pc) {
    const uint8_t* const k = keys.read(keys.last, keys.f.size, pc);
    const float from = keys.frame(k) + keys.start;
    slot.key = 0;
    slot.rounds = 1;
    slot.from = albw_fcmp_lt(keys.end, from) ? keys.end : from;
    slot.until = FLT_MAX;
    still(slot, keys.value(k));
}

// The way from key `a` to key `b`, by the curve's +0x0C: 0 a's value, 1 a straight line, 2 a cubic through both keys with
// their slopes. The slot goes on from `next`. Any other byte leaves the rest of the slot as it was.
void writeSpan(const Keys& keys, H3dFrame& slot, uint32_t next, const uint8_t* a, const uint8_t* b, float from, float until,
               bool back) {
    slot.key = next + 1;
    const uint8_t how = keys.c[0xC];
    if (how > 2)
        return;
    slot.from = from;
    slot.until = until;
    still(slot, keys.value(a));
    if (how == 0)
        return;
    const float length = until - from;
    const float valueB = keys.value(b);
    if (how == 1) {
        slot.part[1] = (valueB - slot.part[0]) / length;
        return;
    }
    // Going backward the original still takes the slope after `a` and the one before `b`.
    const float slopeA = keys.slope(a, true, back);
    const float slopeB = keys.slope(b, false, back);
    const float fall = slot.part[0] - valueB;
    const float over = 1.0f / length;
    const float over2 = over * over;
    const float square = albw_vfp_mls(albw_vfp_mls((length * -2.0f) * slopeA, fall, 3.0f), length, slopeB);
    const float cube = albw_vfp_mla(albw_vfp_mla(fall * 2.0f, length, slopeA), length, slopeB);
    slot.part[1] = slopeA;
    slot.part[2] = square * over2;
    slot.part[3] = cube * (over2 * over);
}

// The frames of the rounds before round `rounds`, or, backward, of those up to its end.
float roundsLong(const Keys& keys, int32_t rounds, bool back) {
    return (keys.end - keys.start) * float(back ? albw_s32_add(rounds, 1) : rounds);
}

// How a key's frame compares with the one looked for. A frame that is no number is neither before, at nor past another.
enum Order { kBefore, kAt, kPast, kNoOrder };

}  // namespace

bool h3dNextSpan(const H3dResource& h, BchRef curve, uint32_t form, H3dFrame& slot, float frame) {
    const H3dKeyReads& at = kForms[form].at;
    Keys keys(h, curve, form, at.next);
    const uint32_t size = keys.f.size;
    uint32_t a = slot.key - 1;
    const bool ended = a == keys.last || a == keys.first;
    if (ended)
        slot.rounds = albw_s32_add(slot.rounds, 1);
    const int32_t rounds = slot.rounds;
    const uint8_t how = rounds > 0 ? keys.c[9] : keys.c[8];
    if (ended && rounds != 0 && how == 0) {
        holdLast(keys, slot, at.nextHeld);
        return true;
    }
    const bool back = how == 2 && (rounds & 1);
    if (ended)
        a = back ? keys.last : keys.first;
    const uint32_t b = back ? a - size : a + size;
    const float base = rounds == 0 ? 0.0f : roundsLong(keys, rounds, back);
    const float from = keys.falls(keys.read(a, keys.f.frameBytes, back ? at.backFrom : at.from), base, back);
    const float until = keys.falls(keys.read(b, keys.f.frameBytes, back ? at.backUntil : at.until), base, back);
    if (albw_fcmp_lo(frame, from) || albw_fcmp_ls(until, frame))
        return false;
    const uint8_t* const ka = keys.read(a, size, back ? at.backFrom : at.from);
    const uint8_t* const kb = keys.read(b, size, back ? at.backUntil : at.until);
    writeSpan(keys, slot, b, ka, kb, from, until, back);
    return true;
}

void h3dFindSpan(const H3dResource& h, BchRef curve, uint32_t form, H3dFrame& slot, float frame) {
    const H3dKeyReads& at = kForms[form].at;
    Keys keys(h, curve, form, at.find);
    const uint32_t size = keys.f.size;
    const auto keyFrame = [&](uint32_t key, uint32_t pc) { return keys.read(key, keys.f.frameBytes, pc); };
    const bool early = albw_fcmp_lo(frame, 0.0f);
    uint32_t number = keys.f.numbered ? keys.numberOf(frame) : 0;
    bool back = false;
    float base = 0.0f;
    const auto lastIsPast = [&] {
        const uint8_t* const k = keyFrame(keys.last, at.last);
        return keys.f.numbered ? keys.number(k) > number : albw_fcmp_hi(keys.frame(k), frame) != 0;
    };
    if (!early && lastIsPast()) {
        slot.rounds = 0;
    } else {
        const uint8_t how = keys.c[early ? 8 : 9];
        if (how == 0 && early) {   // the first key's value up to the curve's start; from there the first key is next
            slot.key = keys.first + 1;
            slot.rounds = -1;
            slot.from = -FLT_MAX;
            slot.until = keys.start;
            still(slot, keys.value(keys.read(keys.first, size, at.first)));
            return;
        }
        if (how == 0) {
            holdLast(keys, slot, at.held);
            return;
        }
        slot.rounds = albw_f32_to_s32(game_floorf(floatAt(keys.c + 0x1C) * frame));   // 0x00590D4C
        back = how == 2 && (slot.rounds & 1);
        base = roundsLong(keys, slot.rounds, back);
        frame = back ? base - frame : frame - base;
        if (keys.f.numbered)
            number = keys.numberOf(frame);
    }

    uint32_t key = slot.key - 1;
    if (slot.key == 0)
        key = keys.first +
              size * albw_f32_to_u32(floatAt(keys.c + 0x1C) * (float(int32_t(le16(keys.c + 0xE)) - 1) * frame));
    const auto order = [&](uint32_t pc) {
        const uint8_t* const k = keyFrame(key, pc);
        if (keys.f.numbered) {
            const uint32_t n = keys.number(k);
            return n < number ? kBefore : n == number ? kAt : kPast;
        }
        const float f = keys.frame(k);
        return f < frame ? kBefore : f == frame ? kAt : f > frame ? kPast : kNoOrder;
    };
    Order o = order(at.near);
    uint32_t b;
    if (!back) {   // the last key at or before the frame, and the one after it
        if (o == kPast) {
            do {
                key -= size;
            } while (order(at.down) == kPast);
        } else {
            do {
                key += size;
                o = order(at.up);
            } while (o == kBefore || o == kAt);
            key -= size;
        }
        b = key + size;
    } else {   // the first key at or past the frame, and the one before it
        if (o == kAt || o == kPast) {
            do {
                key -= size;
                o = order(at.backDown);
            } while (o == kAt || o == kPast);
            key += size;
        } else {
            do {
                key += size;
            } while (order(at.backUp) == kBefore);
        }
        b = key - size;
    }
    const uint32_t bPc = back ? at.before : at.near;
    const uint8_t* const ka = keys.read(key, size, at.near);
    const uint8_t* const kb = keys.read(b, size, bPc);
    writeSpan(keys, slot, b, ka, kb, keys.falls(ka, base, back), keys.falls(kb, base, back), back);
}

}  // namespace display
}  // namespace albw
