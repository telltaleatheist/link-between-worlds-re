#include "game/sdk/gr_texture.h"

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "platform/gfx/record/draw_record.h"

namespace nn {
namespace gr {

namespace {

using namespace albw_gfx::record;

// +0x16 to +0x19 (read as one word, unaligned).
uint32_t border(const Unit& t) {
    return uint32_t(t.m14[2]) | uint32_t(t.m14[3]) << 8 | uint32_t(t.m14[4]) << 16 | uint32_t(t.m14[5]) << 24;
}

// The parameters' bits every unit has: the filters, the format's bit and the wrap modes.
uint32_t parameters(const Unit& t) {
    const uint32_t min = t.m0C;
    return uint32_t(t.m0B) << 1 | uint32_t(min == 3 || min == 4 || min == 5) << 2 | (t.m08 == 0xC ? 2u : 0u) << 4 |
           uint32_t(t.m09) << 8 | uint32_t(t.m0A) << 12 | uint32_t(min == 2 || min == 5) << 24;
}

// The LOD word: the bias as a signed 13-bit fixed-point number (8 fraction bits), the minimum and maximum LOD; 0 with
// the minification filters 0 and 3. A bias of 0, infinite or NaN is 0; one below -16 is -16 (4096 here), one at 16 or
// more 4095.
uint32_t lod(const Unit& t) {
    if (t.m0C == 3 || t.m0C == 0)
        return 0;
    uint32_t bias = 0;
    const float f = t.m10;
    if (!albw_fcmp_eq(f, 0.0f) && (albw_f32_bits(f) << 1 >> 24) != 0xFF) {
        float v = (f + 16.0f) * 256.0f;
        if (albw_fcmp_gt(0.0f, v)) {
            bias = albw_f32_to_u32(0.0f + 4096.0f);
        } else if (albw_f32_bits_s(v) >= 0x46000000) {
            bias = albw_f32_to_u32(8191.0f - 4096.0f);
        } else if (albw_f32_bits_s(v) < 0x45800000) {
            bias = albw_f32_to_u32(v + 4096.0f);
        } else {
            bias = albw_f32_to_u32(v - 4096.0f);
        }
    }
    return bias | uint32_t(t.m14[1]) << 16 | uint32_t(t.m14[0]) << 24;
}

// What the registers of unit `u` come to, but for its picture's address, which is another's to tell.
void tellUnit(uint8_t u, const Unit& t, TextureSampling::Kind kind) {
    const uint32_t min = t.m0C, levels = lod(t);
    const TextureSampling::Mips mips = min == 0 || min == 3   ? TextureSampling::NoMips
                                       : min == 2 || min == 5 ? TextureSampling::LinearMip
                                                              : TextureSampling::NearestMip;
    tell(TextureBorder{u, {t.m14[2], t.m14[3], t.m14[4], t.m14[5]}});
    tell(TextureSize{u, t.m04, t.m06});
    tell(TextureFormat{u, albw_gfx::TexFormat(t.m08)});
    tell(TextureSampling{u, kind, TextureSampling::Wrap(t.m0A), TextureSampling::Wrap(t.m09), t.m0B != 0, min >= 3 && min <= 5, mips});
    tell(TextureLevels{u, float(int32_t(levels << 19) >> 19) / 256.0f, uint8_t(levels >> 24), uint8_t(levels >> 16)});
}

// The registers the second and third units share the form of, from `base` (0x91 or 0x99).
uint32_t* writeOther(const Unit& t, uint32_t* out, uint32_t base) {
    *out++ = border(t);
    *out++ = 0x000F0000 | base;
    *out++ = uint32_t(t.m04) << 16 | t.m06;
    *out++ = 0x000F0000 | (base + 1);
    *out++ = parameters(t);
    *out++ = 0x000F0000 | (base + 2);
    *out++ = lod(t);
    *out++ = 0x000F0000 | (base + 3);
    *out++ = t.m00 >> 3;
    *out++ = 0x000F0000 | (base + 4);
    *out++ = t.m08;
    *out++ = 0x000F0000 | (base + 5);
    const uint8_t unit = base == 0x91 ? 1 : 2;
    tellUnit(unit, t, TextureSampling::Flat);
    tell(TextureImage{unit, {t.m00}});
    return out;
}

}  // namespace

// 0x00563220
uint32_t* writeTextureConfig(const UnitSet& set, uint32_t* out, bool clear) {
    if (clear) {
        *out++ = 0;
        *out++ = 0x00200080;
        *out++ = 0;
        *out++ = 0;
    }
    const uint32_t v = uint32_t(set.first.kind != 5) | uint32_t(set.second.kind != 0) << 1 |
                       uint32_t(set.others[0].kind != 0) << 2 | uint32_t(set.others[1].m1D) << 8 |
                       uint32_t(set.others[1].kind != 0) << 10 | uint32_t(set.others[0].m1D != 0) << 13 | 0x11000;
    *out++ = v;
    *out++ = 0x000F0080;
    tell(TextureUse{{set.first.kind != 5, set.second.kind != 0, set.others[0].kind != 0}, set.others[0].m1D != 0});
    return out;
}

// 0x005632B0
uint32_t* writeTexture0(const UnitSet::First& u, uint32_t* out, bool config) {
    if (config)
        out = writeTextureConfig(*u.owner, out, true);
    const Unit& t = u.unit;
    *out++ = border(t);
    *out++ = 0x000F0081;
    *out++ = uint32_t(t.m04) << 16 | t.m06;
    *out++ = 0x000F0082;
    *out++ = parameters(t) | uint32_t(u.kind == 2 || u.kind == 4) << 20 | uint32_t(u.kind) << 28;
    *out++ = 0x000F0083;
    *out++ = lod(t);
    *out++ = 0x000F0084;
    switch (u.kind) {
    case 0:
    case 2:
    case 3:
        *out++ = t.m00 >> 3;
        *out++ = 0x000F0085;
        tell(TextureImage{0, {t.m00}});
        break;
    case 1:
    case 4: {   // a cube map: its six faces, all but the first keeping the address bits the GPU has
        const uint32_t faces[6] = {u.m20[0], u.m20[1], u.m20[2], u.m20[3], u.m20[4], u.m34};
        for (uint32_t i = 0; i < 6; ++i) {
            *out++ = i == 0 ? faces[i] >> 3 : (faces[i] >> 3) & 0xE03FFFFF;
            *out++ = 0x000F0085 + i;
        }
        tell(TextureImage{0, {faces[0], faces[1], faces[2], faces[3], faces[4], faces[5]}});
        break;
    }
    default:
        break;
    }
    *out++ = t.m08;
    *out++ = 0x000F008E;
    tellUnit(0, t, u.kind <= 4 ? TextureSampling::Kind(u.kind) : TextureSampling::Flat);   // 5: the unit is off
    return out;
}

// 0x00563548
uint32_t* writeTexture1(const UnitSet::Second& u, uint32_t* out, bool config) {
    if (config)
        out = writeTextureConfig(*u.owner, out, true);
    return writeOther(u.unit, out, 0x91);
}

// 0x00563750
uint32_t* writeTexture2(const UnitSet::Other& u, uint32_t* out, bool config) {
    if (config)
        out = writeTextureConfig(*u.owner, out, true);
    return writeOther(u.unit, out, 0x99);
}

// 0x00563710
uint32_t* writeTextureCommands(const UnitSet& set, uint32_t* out, bool clear) {
    out = writeTextureConfig(set, out, clear);
    out = writeTexture0(set.first, out, false);
    out = writeTexture1(set.second, out, false);
    return writeTexture2(set.others[0], out, false);
}

}  // namespace gr
}  // namespace nn
