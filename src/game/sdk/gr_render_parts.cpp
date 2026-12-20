// The SDK's unit set and combiner (gr_render_parts.h), decompiled by hand.
#include "game/sdk/gr_render_parts.h"

namespace nn {
namespace gr {

// 0x003CD3DC. The units' first values are their members' (0x003CD388).
UnitSet::UnitSet() {
    first.owner = this;
    second.owner = this;
    others[0].owner = this;
    others[1].owner = this;
}

// 0x003CD45C
void CombinerStage::clearSettings() {
    m00 = 0;
    for (uint8_t& b : m01)
        b = 0;
    for (uint8_t& b : m04)
        b = 0;
    m07 = 0;
    m08 = 0;
    m09 = 0;
    for (uint8_t& b : m0A)
        b = 0;
    for (uint8_t& b : m0D)
        b = 0;
    m10 = 0;
    m11 = 0;
}

// 0x003CD4B4
void CombinerStage::defaultSettings() {
    clearSettings();
    m00 = 1;
    m04[1] = 3;
    m04[2] = 0xF;
    m09 = 1;
    m0D[1] = 3;
    m0D[2] = 0xF;
}

// 0x003CD588. The registers come from a jump table on the stage's number (0x003CD6A4).
Combiner::Combiner() {
    static const uint16_t kRegisters[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};
    for (uint32_t i = 0; i < 6; ++i) {
        const uint8_t source = i == 0 ? 0xE : 0xF;
        CombinerStage s;
        s.clearSettings();
        for (uint8_t& b : s.m04)
            b = source;
        for (uint8_t& b : s.m0D)
            b = source;
        for (uint8_t& b : s.m12)
            b = 0;
        s.reg = kRegisters[i];
        stages[i] = s;
    }
}

}  // namespace gr
}  // namespace nn
