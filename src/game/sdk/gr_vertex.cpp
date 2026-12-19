// The 3DS SDK's vertex attribute object (gr_vertex.h), decompiled by hand.
#include "game/sdk/gr_vertex.h"

#include "game/common/not_ported.h"

namespace nn {
namespace gr {

namespace {

// 0x00112D90: each type's size in bytes.
constexpr uint32_t kTypeBytes[16] = {1, 1, 2, 4, 2, 2, 4, 8, 3, 3, 6, 12, 4, 4, 8, 16};

// The byte at +0x154 + `reg`: the enabled flag of a register below 12, and a byte further into the object for any other.
uint8_t& enabledFlag(Vertex& v, uint8_t reg) { return reinterpret_cast<uint8_t*>(&v)[0x154 + reg]; }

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

}  // namespace gr
}  // namespace nn
