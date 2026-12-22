// How a light gets its place in the picture (docs/render-task.md): the light's copy written into a row of the GPU's
// buffers. Decompiled by hand.
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/common/numeric_leaves.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/light_block.h"
#include "game/graphics/light_ctrl.h"

namespace albw {
namespace display {

namespace {

// Where the parts of light `number` of row `row` are, at their 3DS addresses. A number is not held to the eight a row
// has room for: past them the original writes on over the row's other fields and the next rows, and so does this.
struct RowPlace {
    LightBlock block;
    uint32_t light;   // the row's 0x278 bytes
    uint32_t state;   // its lighting state (+0x04), whose flags for each light start at +0x164
    uint32_t part;    // the light's 0x2C bytes of that state
};
RowPlace placeOf(LightBuffers& to, uint16_t row, uint32_t number) {
    const LightBlock b = LightBlock::of(to);
    const uint32_t light = b.base3ds + uint32_t(to.lights - to.block) + 0x278 * uint32_t(row);
    return {b, light, light + 4, light + 8 + 0x2C * number};
}
// The light's 0x20 bytes of the table's row.
uint32_t entryOf(const LightBuffers& to, uint16_t row, uint32_t number) {
    if (!to.table)   // FIX (A): the original reads through null
        originalFaults(0x00567B30, "lights with no table: its rows read through null");
    return albw_ctr::le32(to.table) + (uint32_t(row) << 8) + (number << 5);
}

// A float as the GPU's 20-bit one (inline at 0x005679A0 and 0x005679E0): a sign, 7 bits of exponent less 64 and 12 of
// mantissa. An exponent under 64 is a signed zero; one over 191 runs into the sign bit, as the original's OR does.
uint32_t float20(uint32_t bits) {
    const uint32_t sign = bits >> 31;
    uint32_t e = 0;
    if (bits & 0x7FFFFFFF) {
        e = ((bits << 1) >> 24) - 0x40;
        if (int32_t(e) < 0)
            return sign << 19;
    }
    return ((bits << 9) >> 20) | e << 12 | sign << 19;
}

// 0x003CBDDC: the same as a 16-bit float: 5 bits of exponent less 112 and 10 of mantissa.
uint32_t float16(uint32_t bits) {
    const uint32_t sign = bits >> 31;
    uint32_t e = 0;
    if (bits & 0x7FFFFFFF) {
        e = ((bits << 1) >> 24) - 0x70;
        if (int32_t(e) < 0)
            return sign << 15;
    }
    return ((bits & ~0x1F800000u) >> 13 | e << 10 | sign << 15) & 0xFFFF;
}

// A place or a direction as an eye sees it, a NaN the 3DS's own (its sign is written).
struct Seen {
    float v[3];
    void canon() {
        for (float& f : v)
            f = albw_f32_canon(f);
    }
    uint32_t half(int i) const { return float16(albw_f32_bits(v[i])); }
    uint32_t fixed(int i) const { return float_to_fixed12(v[i]); }   // 0x003CC140
};
Seen placeSeen(const LightInstance& l, const float view[12]) {
    const float place[3] = {l.floatAt(0x1C), l.floatAt(0x20), l.floatAt(0x24)};
    Seen s;
    mtx34_transform_point(s.v, view, place);   // 0x00115074
    s.canon();
    return s;
}
// The way back to the light: its direction turned round.
Seen wayBackSeen(const LightInstance& l, const float view[12]) {
    const float direction[3] = {l.floatAt(0x40), l.floatAt(0x44), l.floatAt(0x48)};
    Seen s;
    mtx34_transform_vector(s.v, view, direction);
    s.canon();
    for (float& f : s.v)
        f = -f;
    return s;
}

}  // namespace

// 0x00567904
void LightInstance::writeState(LightBuffers& to, uint16_t row, uint32_t number) const {
    const RowPlace p = placeOf(to, row, number);
    const LightBlock& b = p.block;
    const uint32_t flags = p.state + number;
    const uint32_t luts = p.light + 4 * number;
    const auto keep = [&](uint32_t first, const BchWordFrom& w) {
        const size_t at = 16 * size_t(row) + first + number;
        if (first + number < 16 && at < to.tables.size())   // past its row's sixteen, no table's word
            to.tables[at] = w;
    };
    if (!bytes[0x29]) {
        b.put8(flags + 0x164, 0, 0x00567930);
        return;
    }
    b.put8(flags + 0x164, 1, 0x00567940);
    if (bytes[0x28] == 0xB) {   // a spot light: the LUT of how it fades to its edge
        b.put8(flags + 0x16C, 1, 0x00567A34);
        b.put32(luts + 0x238, word(0x50), 0x00567A48);
        keep(0, from[0x50 / 4]);
        b.put8(p.state + 0x19C, bytes[0x2B] & 0xF, 0x00567A54);
        b.put8(p.state + 0x19E, bytes[0x2B] >> 4, 0x00567A60);
        const BchWordFrom& lut = from[0x50 / 4];
        if (!lut.file || !word(0x50))   // FIX (A): the original reads wherever the word points
            originalFaults(0x00567A68, "a spot light with no LUT: its first byte read through the word");
        b.put8(p.state + 0x19D, bchTarget(*lut.file, lut.at, 0x00567A68).host[0] & 1, 0x00567A70);
    } else {
        b.put8(flags + 0x16C, 0, 0x00567950);
        b.put32(luts + 0x238, 0, 0x00567960);
        keep(0, BchWordFrom{});
    }
    if (bytes[0x2A] & 2) {   // it fades with distance: the LUT, and the distances +0x54 to +0x58 brought to 0 to 1
        b.put8(flags + 0x174, 1, 0x00567978);
        const float start = floatAt(0x54);
        const float scale = albw_f32_canon(1.0f / (floatAt(0x58) - start));
        const float bias = -albw_f32_canon(start * scale);
        b.put32(p.part + 0x20, float20(albw_f32_bits(scale)), 0x005679DC);
        b.put32(p.part + 0x1C, float20(albw_f32_bits(bias)), 0x00567A18);
        b.put32(luts + 0x258, word(0x4C), 0x00567A2C);
        keep(8, from[0x4C / 4]);
    } else {
        b.put8(flags + 0x174, 0, 0x00567A78);
        b.put32(luts + 0x258, 0, 0x00567A88);
        keep(8, BchWordFrom{});
    }
    const bool bit0 = bytes[0x2A] & 1;
    b.put8(p.part + 1, bit0, bit0 ? 0x00567A98 : 0x00567A9C);
    static const uint32_t kColorsAt[4] = {0x00567AB0, 0x00567AC4, 0x00567AD8, 0x00567AEC};
    for (uint32_t i = 0; i < 4; ++i)
        b.put32(p.light + 0x10 * number + 0x1B4 + 4 * i, word(0x30 + 4 * i), kColorsAt[i]);
}

// 0x00567AFC
void LightInstance::writePlace(LightBuffers& to, uint16_t row, uint32_t number, const float left[12],
                               const float right[12]) const {
    const RowPlace p = placeOf(to, row, number);
    const LightBlock& b = p.block;
    const uint32_t entry = entryOf(to, row, number);
    if (!bytes[0x29]) {
        b.put8(entry + 0x1C, 0, 0x00567B48);
        return;
    }
    b.put8(entry + 0x1C, 1, 0x00567B54);
    const uint8_t kind = bytes[0x28];
    if (kind == 0xB) {   // a spot light: the way it looks too
        b.put8(entry + 0x1D, 1, 0x00567C84);
        const Seen l = wayBackSeen(*this, left), r = wayBackSeen(*this, right);
        b.put32(entry + 0x0C, l.fixed(0) | l.fixed(1) << 16, 0x00567D50);
        b.put32(entry + 0x10, r.fixed(0) | r.fixed(1) << 16, 0x00567D6C);
        b.put32(entry + 0x14, l.fixed(2), 0x00567D78);
        b.put32(entry + 0x18, r.fixed(2), 0x00567D80);
        b.put32(p.part + 0x24, l.fixed(0) | l.fixed(1) << 16, 0x00567DAC);
        b.put32(p.part + 0x28, l.fixed(2), 0x00567DB4);
    } else {
        b.put8(entry + 0x1D, 0, 0x00567B90);
    }
    // The first number: the instruction for a place, the second for a light that only has a direction.
    const bool direction = kind == 9;
    const auto pc = [&](uint32_t ofPlace, uint32_t ofDirection) { return direction ? ofDirection : ofPlace; };
    const Seen l = direction ? wayBackSeen(*this, left) : placeSeen(*this, left);
    const Seen r = direction ? wayBackSeen(*this, right) : placeSeen(*this, right);
    b.put32(entry + 0, l.half(0) | l.half(1) << 16, pc(0x00567BF4, 0x00567E9C));
    b.put32(entry + 4, r.half(0) | r.half(1) << 16, pc(0x00567C10, 0x00567EB8));
    b.put16(entry + 8, uint16_t(l.half(2)), pc(0x00567C1C, 0x00567EC4));
    b.put16(entry + 0xA, uint16_t(r.half(2)), pc(0x00567C24, 0x00567ED4));
    b.put32(p.part + 0x10, l.half(0) | l.half(1) << 16, pc(0x00567C50, 0x00567F10));
    b.put32(p.part + 0x14, l.half(2), pc(0x00567C5C, 0x00567F1C));
    b.put8(p.part + 0x18, direction, pc(0x00567C60, 0x00567F20));
}

// 0x00567734
void LightInstance::writePlaceFor(LightBuffers& to, uint16_t row, uint32_t number, const float view[12]) const {
    if (!bytes[0x29])
        return;
    const RowPlace p = placeOf(to, row, number);
    const LightBlock& b = p.block;
    const uint8_t kind = bytes[0x28];
    if (kind == 0xB) {   // a spot light: the way it looks too
        const Seen s = wayBackSeen(*this, view);
        b.put32(p.part + 0x24, s.fixed(0) | s.fixed(1) << 16, 0x005677F4);
        b.put32(p.part + 0x28, s.fixed(2), 0x005677FC);
    }
    const bool direction = kind == 9;
    Seen s = direction ? wayBackSeen(*this, view) : placeSeen(*this, view);
    s.canon();   // a direction's three are negated as they are summed (vnmla), so a NaN keeps its own sign
    b.put32(p.part + 0x10, s.half(0) | s.half(1) << 16, direction ? 0x005678E4 : 0x00567840);
    b.put32(p.part + 0x14, s.half(2), direction ? 0x005678F0 : 0x0056784C);
    b.put8(p.part + 0x18, direction, direction ? 0x005678F4 : 0x00567850);
}

// 0x002FEB78
void LightInstance::give(LightBuffers& to, uint16_t row, uint32_t number, const float position[3], const float left[12],
                         const float right[12], bool on) {
    const bool was = bytes[0x29] != 0;
    setByte(0x29, on && was);
    for (uint32_t i = 0; i < 3; ++i)
        setWord(0x1C + 4 * i, albw_f32_bits(position[i]));
    writeState(to, row, number);
    writePlace(to, row, number, left, right);
    setByte(0x29, was);
}

// 0x00270D04 (0x002FEB78's code inline)
void LightList::give(LightBuffers& to, int32_t row, uint32_t number, const float center[3], const float left[12],
                     const float right[12], bool ownColor) {
    for (int32_t i = 0; i < items.ptrNum; ++i) {
        LightInstance* const l = at(i);
        if (!l)   // FIX (A): the original reads through null
            originalFaults(0x00270D78, "a color set's light that is null: whether it is on read through null");
        l->give(to, uint16_t(row), uint16_t(number + uint32_t(i)), center, left, right, ownColor && (flags & 1));
    }
}

// 0x00270A78
void LightList::giveFor(LightBuffers& to, int32_t row, uint32_t number, const float center[3], const float view[12],
                        bool ownColor) {
    for (int32_t i = 0; i < items.ptrNum; ++i) {
        LightInstance* const l = at(i);
        if (!l)   // FIX (A): the original reads through null
            originalFaults(0x00270AE8, "a color set's light that is null: whether it is on read through null");
        const uint32_t n = uint16_t(number + uint32_t(i));
        const bool was = l->bytes[0x29] != 0;
        l->setByte(0x29, ownColor && (flags & 1) && was);
        for (uint32_t k = 0; k < 3; ++k)
            l->setWord(0x1C + 4 * k, albw_f32_bits(center[k]));
        l->writeState(to, uint16_t(row), n);
        l->writePlaceFor(to, uint16_t(row), n, view);
        l->setByte(0x29, was);
    }
}

// 0x0026FB60
bool LightCtrl::give(LightBuffers& to, uint16_t row, uint32_t number, const float left[12], const float right[12]) {
    if (!m70)
        return false;
    if (m71 || state.current != 0) {
        const LightBlock b = LightBlock::of(to);
        *b.host(b.base3ds + uint32_t(to.lights - to.block) + 0x278 * uint32_t(row), 1, 0x0026FBB0) |= 1;
        copy(0x0026FBC0, 0x002FEB94).give(to, row, number, m44, left, right, true);
        m73 = 1;
    }
    return copy(0x0026FBF8, 0x0026FC0C).bytes[0x29] != 0;
}

}  // namespace display
}  // namespace albw
