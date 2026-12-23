// The 3DS SDK's vertex attribute object (gr_vertex.h), decompiled by hand.
#include "game/sdk/gr_vertex.h"

#include <cstring>

#include "game/common/not_ported.h"
#include "game/graphics/display.h"
#include "game/sdk/gx.h"

namespace nn {
namespace gr {

namespace {

// 0x00112D90: each type's size in bytes.
constexpr uint32_t kTypeBytes[16] = {1, 1, 2, 4, 2, 2, 4, 8, 3, 3, 6, 12, 4, 4, 8, 16};

// The byte at +0x154 + `reg`: the enabled flag of a register below 12, and a byte further into the object for any other.
uint8_t& enabledFlag(Vertex& v, uint8_t reg) { return reinterpret_cast<uint8_t*>(&v)[0x154 + reg]; }

// An ARM shift left by a register: 0 for an amount of 32 or more (its low byte).
uint32_t lslReg(uint32_t v, uint32_t amount) {
    amount &= 0xFF;
    return amount >= 32 ? 0 : v << amount;
}

// The 24-bit float 0x00113388 makes of a float (inlined for each value): a sign, 7 bits of exponent less 64 and 16
// of mantissa. Zero (either sign) keeps its sign with exponent 0 and the mantissa's top bits; an exponent under 64 is
// a signed zero. One over 191 runs into the sign bit, as the original's OR does.
uint32_t float24(const float* f) {
    uint32_t b;
    std::memcpy(&b, f, 4);
    const uint32_t sign = b >> 31;
    uint32_t e = 0;
    if (b & 0x7FFFFFFF) {
        e = ((b << 1) >> 24) - 0x40;
        if (int32_t(e) < 0)
            return sign << 23;
    }
    return ((b << 9) >> 16) | (e << 16) | (sign << 23);
}

}  // namespace

// 0x00112D70
void Vertex::enableArray(const AttributeSymbol& symbol, uint32_t address, uint32_t type) {
    const uint8_t reg = symbol.reg;
    const uint32_t bytes = type < 16 ? kTypeBytes[type] : 0;
    disable(reg);
    LoadArray* a = nullptr;
    for (LoadArray& candidate : arrays) {
        if (candidate.address == 0) {
            a = &candidate;
            break;
        }
    }
    enabledFlag(*this, reg) = 1;
    if (!a)
        albw::originalFaults(0x00112E50, "no free load array: the address is written through null");
    a->address = address;
    a->types[0] = uint8_t(type);
    a->regs[0] = reg;
    a->bytes[0] = bytes;
    for (int k = 1; k < 12; ++k) {
        a->bytes[k] = 0;
        a->regs[k] = -1;
    }
    m000 = 0;
}

// 0x00112EA0. The defaults are at 0x006A6D38.
void Vertex::setConstant(const AttributeSymbol& symbol, uint8_t count, const float* values) {
    const uint8_t reg = symbol.reg;
    disable(reg);
    enabledFlag(*this, reg) = 1;
    // FIX (A): a register past the twelve stops ours; the original writes its constant past the object.
    if (reg >= 12)
        albw::originalFaults(0x00112ED4, "a register past the twelve: its constant past the object");
    ConstAttribute& c = consts[reg];
    c.set = count;
    for (uint32_t i = 0; i < 4; ++i)
        c.values[i] = count > i ? values[i] : i == 3 ? 1.0f : 0.0f;
    m000 = 0;
}

// 0x001138EC
void Vertex::disable(uint8_t reg) {
    uint8_t& flag = enabledFlag(*this, reg);
    if (flag == 0)
        return;
    m000 = 0;
    // FIX (A): a register past the twelve stops ours; the original reads its constant past the object.
    if (reg >= 12)
        albw::originalFaults(0x00113910, "a register past the twelve: its constant past the object");
    if (consts[reg].set) {
        consts[reg].set = 0;
        flag = 0;
        return;
    }
    for (LoadArray& a : arrays) {
        if (a.address == 0)
            continue;
        for (int32_t& r : a.regs) {
            if (r != int32_t(reg))
                continue;
            r = -1;
            flag = 0;
            if (a.address == 0)
                return;
            for (int k = 0; k < 12; ++k)
                if (a.regs[k] != -1)
                    return;
            a.address = 0;
            for (uint32_t& b : a.bytes)
                b = 0;
            return;
        }
    }
}

// 0x00113388. The original keeps its places in the output as byte offsets: the permutation word of attribute n is
// out[4 + 2 * (n / 8)] and its format word out[10 + n / 8], for any n (past eight attributes these are words of the
// list after the first two).
uint32_t* Vertex::makeEnableCommands(uint32_t* out) const {
    const uint32_t base = attributeBase();   // 0x007149BC
    out[1] = 0x000B02B9;
    out[3] = 0x00010242;
    out[4] = 0;
    out[5] = 0x000F02BB;
    out[6] = 0;
    out[7] = 0x000F02BC;
    out[8] = base;
    out[10] = 0;   // out[11] is only added to: it keeps what the buffer held
    uint32_t* w = out + 12;
    using namespace albw_gfx::record;
    Inputs inputs{std::vector<Input>(12)};   // ours
    uint32_t n = 0;        // attributes so far
    uint32_t used = 0;     // load arrays with an address
    for (const LoadArray& a : arrays) {
        if (a.address == 0)
            continue;
        ++used;
        uint32_t cfg[2] = {0, 0};
        uint32_t bytes = 0, align = 1, elements = 0;
        std::vector<uint32_t> read;   // ours: the inputs this array has
        for (uint32_t k = 0; k < 12; ++k) {
            switch (uint32_t(a.types[k]) - 2) {
            case 0: case 4: case 8: case 12:   // types 2, 6, 10, 14: halfwords
                bytes = (bytes + 1) & ~1u;
                if (int32_t(align) < 2)
                    align = 2;
                break;
            case 1: case 5: case 9: case 13:   // types 3, 7, 11, 15: words
                bytes = (bytes + 3) & ~3u;
                if (int32_t(align) < 4)
                    align = 4;
                break;
            default:
                break;
            }
            const uint32_t size = a.bytes[k];
            if (size == 0)
                break;
            bytes += size;
            const uint32_t shift = 4 * (k % 8);
            if (a.regs[k] < 0) {   // padding: 0xB + its words
                cfg[k / 8] |= (0xB + (size >> 2)) << shift;
            } else {
                cfg[k / 8] |= n << shift;
                const uint32_t at = 4 * (n % 8);
                out[10 + n / 8] |= uint32_t(a.types[k]) << at;
                uint32_t& perm = out[4 + 2 * (n / 8)];
                perm &= ~(0xFu << at);
                perm |= uint32_t(a.regs[k]) << at;
                ++n;
                if (a.regs[k] < 12) {
                    inputs.input[a.regs[k]] = {Input::Array, Input::Type(a.types[k] & 3), uint8_t((a.types[k] >> 2 & 3) + 1), a.address + bytes - size, 0};
                    read.push_back(uint32_t(a.regs[k]));
                }
            }
            ++elements;
        }
        bytes += align;
        const uint32_t stride = (bytes - 1) & ~(align - 1);
        for (const uint32_t r : read)
            inputs.input[r].stride = stride;
        *w++ = a.address - (base << 3);
        *w++ = cfg[0];
        *w++ = (stride << 16) | (elements << 28) | cfg[1];
    }
    out[9] = (((3 * used) << 20) + 0x200000) | 0x800F0200;
    if (used & 1)
        *w++ = 0;
    for (int32_t r = 11; r >= 0; --r) {
        const ConstAttribute& c = consts[r];
        if (!c.set)
            continue;
        *w++ = n;
        *w++ = 0x803F0232;
        const uint32_t x = float24(&c.values[0]), y = float24(&c.values[1]);
        const uint32_t z = float24(&c.values[2]), v = float24(&c.values[3]);
        *w++ = (v << 8) | ((z << 8) >> 24);
        *w++ = ((z << 16) & 0xFFFF0000u) | ((y >> 8) & 0xFFFF);
        *w++ = (x & 0x00FFFFFF) | (y << 24);
        *w++ = 0;
        const uint32_t at = 4 * (n % 8);
        uint32_t& perm = out[4 + 2 * (n / 8)];
        perm = (perm & ~(0xFu << at)) | (uint32_t(r) << at);
        out[11] |= lslReg(1, n + 16);
        ++n;
        inputs.input[r].from = Input::Same;
        tell(InputValue{uint8_t(r), {{c.values[0], c.values[1], c.values[2], c.values[3]}}});
    }
    tell(inputs);
    out[0] = (n - 1) | 0xA0000000;
    out[2] = n - 1;
    out[11] |= (n - 1) << 28;
    return w;
}

// 0x005A3960, computed where 0x007149BC is read.
uint32_t attributeBase() {
    return nn::gx::virtualToPhysical(albw::display::bankStartWithFlag(nn::gx::kAreaVramA, 0)) >> 3;   // 0x001139F8
}

// 0x005630C8
uint32_t* Vertex::makeDisableCommands(uint32_t* out) const {
    // What our renderer is told: the inputs with a constant keep one. The zeros go to the constants by the order makeEnableCommands wrote
    // them in, the arrays' first and then these from the last down, and not by their inputs' numbers (docs/draw-record.md, "The settings").
    using namespace albw_gfx::record;
    Inputs inputs{std::vector<Input>(12)};
    std::vector<int> order;
    for (const LoadArray& a : arrays)
        for (int k = 0; k < 12 && a.address != 0 && a.bytes[k] != 0; ++k)
            if (a.regs[k] >= 0)
                order.push_back(-1);
    for (int r = 11; r >= 0; --r)
        if (consts[r].set) {
            order.push_back(r);
            inputs.input[r].from = Input::Same;
        }
    tell(inputs);
    for (size_t i = 0; i < 12 && i < order.size(); ++i)
        if (consts[i].set && order[i] >= 0)
            tell(InputValue{uint8_t(order[i]), {}});
    for (uint32_t i = 0; i < 12; ++i) {
        if (arrays[i].address != 0) {
            *out++ = 0;
            *out++ = 0x802F0203 + 3 * i;
            *out++ = 0;
            *out++ = 0;
        } else {
            *out++ = 0;
            *out++ = 0x000F0205 + 3 * i;
        }
        if (consts[i].set != 0) {
            *out++ = i;
            *out++ = 0x803F0232;
            for (int k = 0; k < 4; ++k)
                *out++ = 0;
        }
    }
    return out;
}

// 0x001132E8
uint32_t* makeDrawCommands(uint32_t* out, const IndexStream& s, const albw_gfx::record::Piece& from) {
    const uint32_t words[18] = {1,       0x000F025F, (s.bytes ? 0 : 0x80000000u) | (s.address - (attributeBase() << 3)),
                                0x000F0227, s.count, 0x000F0228, 0, 0x00010245, 1, 0x000F022F, 1, 0x00010245,
                                1,       0x000F0231, 0, 0x0008025E, 0, 0x0008025E};
    for (int i = 0; i < 18; ++i)
        out[i] = words[i];
    using namespace albw_gfx::record;
    if (told) {
        Piece whole = from;
        whole.count = s.count;
        told->draw({s.bytes ? Draw::Bytes : Draw::Halves, s.address, s.count, {whole}});
    }
    return out + 18;
}

}  // namespace gr
}  // namespace nn
