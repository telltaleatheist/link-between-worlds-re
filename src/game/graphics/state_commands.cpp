#include "game/graphics/state_commands.h"

#include <cstring>

#include "crt/arm_mul_fz.h"
#include "game/engine/viewport_math.h"
#include "game/sdk/gr_render_parts.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {
namespace display {

namespace {

using namespace albw_gfx::record;   // what our renderer is told beside the words (docs/draw-record.md)

constexpr uint32_t kFiller = 0xEAD0FEAD;

uint32_t* fill(uint32_t* out, int words) {
    for (int i = 0; i < words; ++i)
        *out++ = kFiller;
    return out;
}

// The 24-bit float of `f` (the conversion 0x00562060 inlines, as 0x00563A5C's).
uint32_t f24(float f) {
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return viewport_f24(b);
}

// 2^`shift` less 1 as a signed word, the shift taken as ARM's by a register: 32 and more give 0, so -1.
float lowBits(uint8_t shift) {
    const uint32_t n = shift >= 32 ? 0u : 1u << shift;
    return float(int32_t(n - 1));
}

}  // namespace

// 0x003CD000
uint32_t* fixedCommands(uint32_t* out, uint32_t useFlag, uint32_t value) {
    *out++ = useFlag ? 0x300u : value << 8;
    *out++ = 0x0002025E;
    *out++ = 0;
    *out++ = 0x00900251;
    out = fill(out, 10);
    *out++ = 0;
    *out++ = 0x01D00200;
    out = fill(out, 30);
    *out++ = useFlag ? 2u : 0u;
    *out++ = 0x00010229;
    *out++ = 0;
    *out++ = 0x01D00200;
    out = fill(out, 30);
    *out++ = useFlag;
    *out++ = 0x00010244;
    tell(useFlag ? Shape::ForGeometry : Shape(value & 3));
    return out;
}

// 0x00561EB4
uint32_t* blendCommands(const StateBlock& b, uint32_t* out, bool more) {
    *out++ = 0x00E40100;
    *out++ = 0x00030100;
    if (b.m00 == 0) {
        *out++ = 0x01010000;
        *out++ = 0x000F0101;
        tell(BlendRule());
    } else {
        *out++ = uint32_t(b.m01) | uint32_t(b.m02) << 8 | uint32_t(b.m03) << 16 | uint32_t(b.m05) << 20 |
                 uint32_t(b.m04) << 24 | uint32_t(b.m06) << 28;
        *out++ = 0x000F0101;
        *out++ = 6;
        *out++ = 0x000F0102;
        // One unaligned word load of the bytes +7 to +0x0A.
        *out++ = uint32_t(b.m07) | uint32_t(b.m08) << 8 | uint32_t(b.m09) << 16 | uint32_t(b.m0A) << 24;
        *out++ = 0x000F0103;
        tell(BlendRule{BlendOp(b.m01), BlendOp(b.m02), Factor(b.m03), Factor(b.m05), Factor(b.m04), Factor(b.m06)});
        tell(LogicOp::Keep);
        tell(BlendColor{{b.m07, b.m08, b.m09, b.m0A}});
    }
    tell(ShadowOutput{false});
    tell(Mixing::Blend);
    if (!more)
        return out;
    return writeMaskCommands(*b.m0C->m7C, out, true);
}

// 0x00562280
uint32_t* writeMaskCommands(const StateBlock& s, uint32_t* out, bool head) {
    if (head) {
        *out++ = 1;
        *out++ = 0x000F0111;
        *out++ = 1;
        *out++ = 0x000F0110;
    }
    if (s.m18 != 0) {
        const uint32_t words[8] = {0xF, 0x00010112, 0xF, 0x00010113, 0, 0x00010114, 0, 0x00010115};
        for (uint32_t w : words)
            *out++ = w;
        tell(ReadColor{true});
        tell(WriteColor{true});
        tell(ReadDepth{false, false});
        tell(WriteDepth{false, false});
        return out;
    }
    uint32_t color;
    if (s.m50 == 0) {
        color = 0;
    } else if (s.m50 != 0xF) {
        color = 0xF;
    } else {
        bool full = false;
        if (s.m00 != 0) {
            const uint8_t a = s.m03, c = s.m04;
            full = s.m05 != 0 || s.m06 != 0 || a == 4 || a == 5 || a == 8 || a == 9 || a == 0xE || c == 4 || c == 5 ||
                   c == 8 || c == 9 || c == 0xE;
        }
        if (full)
            color = 0xF;
        else if (s.m10 == 0)
            color = 0;
        else
            color = s.m11 == 0 || s.m11 == 3 || s.m11 == 4 || s.m11 == 5 ? 0 : 0xF;
    }
    *out++ = color;
    *out++ = 0x00010112;
    *out++ = s.m50 != 0 ? 0xFu : 0u;
    *out++ = 0x00010113;
    uint32_t read = 0, write = 0;
    if (s.m54 != 0) {
        if (s.m55 != 0)
            read = write = 2;
        else if (s.m50 != 0)
            read = 2;
    }
    if (s.m38 != 0) {
        if (s.m39 != 0) {
            read |= 1;
            write |= 1;
        } else if (s.m50 != 0) {
            read |= 1;
        }
    }
    *out++ = read;
    *out++ = 0x00010114;
    *out++ = write;
    *out++ = 0x00010115;
    tell(ReadColor{color != 0});
    tell(WriteColor{s.m50 != 0});
    tell(ReadDepth{(read & 2) != 0, (read & 1) != 0});
    tell(WriteDepth{(write & 2) != 0, (write & 1) != 0});
    return out;
}

// 0x00562488
uint32_t* depthCommands(const StateBlock& b, uint32_t* out, bool more) {
    const uint8_t mask = b.m58->m50;
    uint32_t v = (b.m54 != 0 ? 1u : 0u) | uint32_t(b.m56) << 4;
    v |= (mask & 1) ? 0x100u : 0u;
    v |= (mask & 2) ? 0x200u : 0u;
    v |= (mask & 4) ? 0x400u : 0u;
    v |= (mask & 8) ? 0x800u : 0u;
    v |= b.m55 != 0 ? 0x1000u : 0u;
    *out++ = v;
    *out++ = 0x000F0107;
    tell(DepthTest{b.m54 != 0, Compare(b.m56), b.m55 != 0, {(mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0, (mask & 8) != 0}});
    if (!more)
        return out;
    return writeMaskCommands(*b.m58->m7C, out, true);
}

// 0x00561F74
uint32_t* cullCommands(const StateBlock& b, uint32_t* out, bool more) {
    uint32_t v = 0;
    if (b.m5C != 0) {
        v = 1;
        if ((b.m5D == 0 && b.m5E == 0) || (b.m5D == 1 && b.m5E == 1))
            v = 2;
    }
    *out++ = v;
    *out++ = 0x000F0040;
    tell(Cull(v));
    if (!more)
        return out;
    return writeMaskCommands(*b.m60->m7C, out, true);
}

// 0x00561FF0
uint32_t* logicOpCommands(const StateBlock& b, uint32_t* out, bool more) {
    if (b.m10 != 0) {
        tell(ShadowOutput{false});
        tell(Mixing::Logic);
        tell(BlendRule());
        tell(LogicOp(b.m11));
        *out++ = 0x00E40000;
        *out++ = 0x00030100;
        *out++ = 0x01010000;
        *out++ = 0x000F0101;
        *out++ = b.m11;
        *out++ = 0x000F0102;
    }
    if (!more)
        return out;
    return writeMaskCommands(*b.m14->m7C, out, true);
}

uint16_t pica16(float f) {
    uint32_t x;
    std::memcpy(&x, &f, 4);
    const uint32_t sign = x >> 31;
    uint32_t exponent = 0;
    if (x & 0x7FFFFFFFu) {
        exponent = ((x << 1) >> 24) - 0x70;
        if (int32_t(exponent) < 0)
            return uint16_t(sign << 15);
    }
    return uint16_t(((x & ~0x1F800000u) >> 13) | exponent << 10 | sign << 15);
}

// 0x00562530
uint32_t* depthRangeCommands(const StateBlock& b, uint32_t* out, bool more, bool head) {
    if (b.m18 != 0) {
        *out++ = 0x00E40103;
        *out++ = 0x00010100;
        if (head) {
            *out++ = 0;
            *out++ = 0x00200080;
            *out++ = 0;
            *out++ = 0;
        }
        uint32_t scaled = 0;
        uint32_t bits;
        std::memcpy(&bits, &b.m1C, 4);
        // vcmpe and bls: a NaN or a value not above 0 leaves 0, as does an infinity (exponent 0xFF)
        if (b.m1C > 0.0f && ((bits << 1) >> 24) != 0xFF) {
            const float s = b.m1C * 16777216.0f;
            uint32_t sb;
            std::memcpy(&sb, &s, 4);
            scaled = int32_t(sb) < 0x4B800000 ? uint32_t(s) : 0x00FFFFFFu;   // the bits compared as signed words
        }
        *out++ = (b.m19 == 0 ? 1u : 0u) | (scaled >> 1) << 1;
        *out++ = 0x000F008B;
        *out++ = uint32_t(pica16(b.m24 + b.m28)) | uint32_t(pica16(-b.m24)) << 16;
        *out++ = 0x000F0130;
        tell(ShadowOutput{true});
        tell(ShadowLookup{float(scaled >> 1 << 1) / 16777216.0f, b.m19 != 0});
        tell(ShadowFade{-b.m24, b.m24 + b.m28});
    }
    if (!more)
        return out;
    return writeMaskCommands(*b.m2C->m7C, out, true);
}

// 0x00562430
uint32_t* alphaTestCommands(const StateBlock& b, uint32_t* out, bool more) {
    *out++ = (b.m30 != 0 ? 1u : 0u) | uint32_t(b.m32) << 4 | uint32_t(b.m31) << 8;
    *out++ = 0x00030104;
    tell(AlphaTest{b.m30 != 0, Compare(b.m32)});
    tell(AlphaReference{b.m31});
    if (!more)
        return out;
    return writeMaskCommands(*b.m34->m7C, out, true);
}

// 0x00561E28
uint32_t* stencilCommands(const StateBlock& b, uint32_t* out, bool more) {
    *out++ = (b.m38 != 0 ? 1u : 0u) | uint32_t(b.m3C) << 4 | uint32_t(b.m39) << 8 | b.m40 << 16 | b.m44 << 24;
    *out++ = 0x000F0105;
    *out++ = uint32_t(b.m48) | uint32_t(b.m49) << 4 | uint32_t(b.m4A) << 8;
    *out++ = 0x000F0106;
    tell(StencilTest{b.m38 != 0, Compare(b.m3C)});
    tell(StencilValues{uint8_t(b.m40), uint8_t(b.m44), b.m39});
    tell(StencilOps{StencilOp(b.m48), StencilOp(b.m49), StencilOp(b.m4A)});
    if (!more)
        return out;
    return writeMaskCommands(*b.m4C->m7C, out, true);
}

// 0x00562060
uint32_t* depthMapCommands(const StateBlock& b, uint32_t* out) {
    if (b.m64 == 0.0f) {
        *out++ = 1;
        *out++ = 0x000F006D;
        *out++ = f24(b.m70 - b.m74);
        *out++ = 0x000F004D;
        float offset = b.m70;
        if (b.m68 != 0)
            offset = b.m70 - albw_f32_mul_fz(albw_f32_mul_fz(b.m70 - b.m74, 128.0f), b.m6C) / lowBits(b.m78);
        *out++ = f24(offset);
        tell(DepthScale{b.m70 - b.m74, false});
        tell(DepthOffset{offset});
    } else {   // NaN as well: vcmp's not-equal
        *out++ = 0;
        *out++ = 0x000F006D;
        *out++ = f24(-b.m64);
        *out++ = 0x000F004D;
        float offset = 0.0f;
        // The word goes through vcvt.f32.u32 and back, exact below 2^24, which a 24-bit float always is.
        if (b.m68 != 0)
            offset = b.m78 == 0x18 ? albw_f32_mul_fz(b.m6C, 128.0f) / 16777215.0f : b.m6C / lowBits(b.m78);
        *out++ = f24(offset);
        tell(DepthScale{-b.m64, true});
        tell(DepthOffset{offset});
    }
    *out++ = 0x000F004E;
    return out;
}

// 0x00561C34
uint32_t* stateBlockCommands(const StateBlock& b, uint32_t* out, bool head) {
    out = cullCommands(b, out, false);
    out = blendCommands(b, out, false);
    out = logicOpCommands(b, out, false);
    out = depthRangeCommands(b, out, false, true);
    out = alphaTestCommands(b, out, false);
    out = stencilCommands(b, out, false);
    out = depthCommands(b, out, false);
    out = depthMapCommands(b, out);
    return writeMaskCommands(*b.m7C, out, head);
}

// 0x00563918
uint32_t* combinerCommands(const nn::gr::Combiner& c, uint32_t* out) {
    for (const nn::gr::CombinerStage& s : c.stages) {
        *out++ = uint32_t(s.m04[0]) | uint32_t(s.m04[1]) << 4 | uint32_t(s.m04[2]) << 8 | uint32_t(s.m0D[0]) << 16 |
                 uint32_t(s.m0D[1]) << 20 | uint32_t(s.m0D[2]) << 24;
        *out++ = uint32_t(s.reg) | 0x804F0000u;
        *out++ = uint32_t(s.m01[0]) | uint32_t(s.m01[1]) << 4 | uint32_t(s.m01[2]) << 8 | uint32_t(s.m0A[0]) << 12 |
                 uint32_t(s.m0A[1]) << 16 | uint32_t(s.m0A[2]) << 20;
        *out++ = uint32_t(s.m00) | uint32_t(s.m09) << 16;
        *out++ = uint32_t(s.m12[0]) | uint32_t(s.m12[1]) << 8 | uint32_t(s.m12[2]) << 16 | uint32_t(s.m12[3]) << 24;
        *out++ = uint32_t(s.m07) | uint32_t(s.m10) << 16;
        const uint8_t stage = uint8_t(&s - c.stages);
        tell(CombinerSources{stage, {s.m04[0], s.m04[1], s.m04[2]}, {s.m0D[0], s.m0D[1], s.m0D[2]}});
        tell(CombinerMath{stage, {s.m01[0], s.m01[1], s.m01[2]}, {s.m0A[0], s.m0A[1], s.m0A[2]}, s.m00, s.m09, s.m07, s.m10});
        tell(CombinerConstant{stage, {s.m12[0], s.m12[1], s.m12[2], s.m12[3]}});
    }
    uint32_t v = 0;
    CombinerBuffer buffer;
    for (uint32_t i = 1; i <= 4; ++i) {
        v |= uint32_t(c.stages[i].m08) << (7 + i) | uint32_t(c.stages[i].m11) << (11 + i);
        buffer.color_from |= uint8_t(c.stages[i].m08 << (i - 1));
        buffer.alpha_from |= uint8_t(c.stages[i].m11 << (i - 1));
    }
    tell(buffer);
    tell(CombinerBufferColor{{c.m90[0], c.m90[1], c.m90[2], c.m90[3]}});
    *out++ = v;
    *out++ = 0x000200E0;
    *out++ = uint32_t(c.m90[0]) | uint32_t(c.m90[1]) << 8 | uint32_t(c.m90[2]) << 16 | uint32_t(c.m90[3]) << 24;
    *out++ = 0x000F00FD;
    return out;
}

// 0x003CD350
uint32_t* lightingHeadCommands(uint32_t* out, bool head) {
    if (head) {
        *out++ = 0;
        *out++ = 0x00200080;
        *out++ = 0;
        *out++ = 0;
    }
    *out++ = 0x13000;
    *out++ = 0x000F0080;
    tell(TextureUse{{false, false, false}, true});
    return out;
}

// 0x003CBC1C
uint32_t* lightingEnableCommands(uint32_t* out, bool head) {
    if (head) {
        *out++ = 0;
        *out++ = 0x00200080;
        *out++ = 0;
        *out++ = 0;
    }
    *out++ = 0;
    *out++ = 0x000F008F;
    *out++ = 1;
    *out++ = 0x000F01C6;
    *out++ = 0;
    *out++ = 0x000F01C2;
    tell(LightingOn{false});
    tell(LightCount{1});
    return out;
}

uint32_t* padList(const uint32_t* start, uint32_t* end, uint32_t extra) {
    const uint32_t bytes = (uint32_t(end - start) * 4u & ~3u) + extra;
    if ((bytes & 0xF) == 0)
        return end;
    const uint32_t n = 4 - ((bytes << 28) >> 30);
    for (uint32_t i = 0; i < n; ++i)
        *end++ = 0;
    return end;
}

// 0x003CBA44
uint32_t* stateDefaultCommands(uint32_t* out, bool head) {
    *out++ = 0;
    *out++ = 0x00010040;
    *out++ = 0x00E40100;
    *out++ = 0x00030100;
    *out++ = 0x01010000;
    *out++ = 0x000F0101;
    *out++ = 0;
    *out++ = 0x00010104;
    *out++ = 0;
    *out++ = 0x00010105;
    *out++ = 0xF40;
    *out++ = 0x000F0107;
    if (head) {
        *out++ = 1;
        *out++ = 0x000F0111;
        *out++ = 1;
        *out++ = 0x000F0110;
    }
    *out++ = 0xF;
    *out++ = 0x80310112;
    *out++ = 0xF;
    *out++ = 0;
    *out++ = 0;
    *out++ = 0;
    tell(Cull::None);
    tell(ShadowOutput{false});
    tell(Mixing::Blend);
    tell(BlendRule());
    tell(AlphaTest{false, Compare::Never});
    tell(StencilTest{false, Compare::Never});
    tell(DepthTest{false, Compare::Less, false, {true, true, true, true}});
    tell(ReadColor{true});
    tell(WriteColor{true});
    tell(ReadDepth{false, false});
    tell(WriteDepth{false, false});
    return out;
}

void tellNoInputs() {
    tell(Inputs());
    for (uint8_t i = 0; i < 12; ++i)
        tell(InputValue{i, {}});
}

// 0x003CBF44
uint32_t* shaderStateCommands(uint32_t* out) {
    out = fixedCommands(out, 0, 3);   // 0x003CCFF4
    out[0] = 0;
    out[1] = 0x000F0201;
    out[2] = 0;
    out[3] = 0x000F0202;
    uint32_t* const block = out + 4;
    std::memset(block, 0, 0x98);   // 0x00110490
    block[1] = 0x823F0203;
    uint32_t* entry = block + 0x98 / 4;
    for (uint32_t i = 0; i < 12; ++i) {
        entry[0] = i;
        entry[1] = 0x803F0232;
        entry[2] = entry[3] = entry[4] = entry[5] = 0;
        entry += 6;
    }
    out = entry;
    tellNoInputs();
    *out++ = 0;
    *out++ = 0x000100E0;
    tell(FogOn{false});
    out = lightingEnableCommands(out, true);   // 0x003CBC1C
    out = lightingHeadCommands(out, true);     // 0x003CD350
    *out++ = 0;
    *out++ = 0x00010062;
    *out++ = 0;
    *out++ = 0x00010118;
    *out++ = 0;
    *out++ = 0x00010047;
    out = stateDefaultCommands(out, true);   // 0x003CBA44
    *out++ = 0;
    *out++ = 0x000F011B;
    return out;
}

}  // namespace display
}  // namespace albw
