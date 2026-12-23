// A picture drawn (docs/startup-world.md, "Pictures"): its material's shader settings, textures and texture coordinates
// as GPU commands, and its matrix, size and colors in the drawer's constants, which wait until a setting changes.
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/game_sine.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b800.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/drawer_told.h"
#include "game/layout/draw.h"
#include "game/layout/layout.h"
#include "game/layout/material.h"

namespace nw {
namespace lyt {

namespace {

const float kDegreesToUnits = albw_f32_from_bits(0x3F360B61);   // 256 units a turn

float floatAt(const uint8_t* p) {
    float v;
    std::memcpy(&v, p, 4);
    return v;
}
uint32_t half(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8; }

// 0x0040659C: a texture transform (translate, degrees, scale) about the texture's middle, its second row turned over.
void textureTransform(float out[6], const uint8_t* srt) {
    float sn, cs;
    albw_crt::game_sin_cos(floatAt(srt + 8) * kDegreesToUnits, &sn, &cs);
    const float sx = floatAt(srt + 0xC), sy = floatAt(srt + 0x10);
    out[0] = sx * cs;
    out[1] = -(sn * sy);
    out[2] = albw_vfp_mla(albw_vfp_mla(floatAt(srt) + 0.5f, -out[0], 0.5f), -out[1], 0.5f);
    const float c = sx * sn, d = sy * cs;
    const float f = albw_vfp_mla(albw_vfp_mla(floatAt(srt + 4) + 0.5f, -c, 0.5f), -d, 0.5f);
    out[3] = -c;
    out[4] = -d;
    out[5] = 1.0f - f;
}

}  // namespace

// 0x003FF2A8
void Material::projectTexture(float out[2][4], const albw::Object70B800Matrices& info, uint32_t map, uint8_t kind,
                              uint32_t projection) const {
    if (projection >= cap.projTexGen())
        albw::originalFaults(0x003FF340, "a projected generator with no projection map: what follows them read");
    const uint8_t* const texMap = mem + map * texmap::kSize;
    const uint8_t* const gen = mem + cap.projTexGenAt() + projection * 0x14;
    float width, height;
    if (gen[0x10] & 1) {   // the layout's size
        width = albw_f32_from_bits(info.mB0->layoutSize[0]);
        height = albw_f32_from_bits(info.mB0->layoutSize[1]);
    } else {
        if (map >= cap.texMap())
            albw::originalFaults(0x003FF360, "a generator past the material's textures: what follows them read");
        width = float(half(texMap + 4));
        height = float(half(texMap + 6));
    }
    const float right = width * 0.5f, top = height * 0.5f;
    float tx = floatAt(gen), ty = floatAt(gen + 4);
    const float sx = floatAt(gen + 8), sy = floatAt(gen + 0xC);
    if (kind == 4) {   // from the pane's middle
        tx = tx + info.m74[3];
        ty = ty + info.m74[7];
    }
    const float perWidth = 1.0f / (right + right), perHeight = 1.0f / (-top - top);
    const float perScaleX = 0.5f / sx, perScaleY = 0.5f / sy;
    float m[12] = {
        perWidth * 2.0f * perScaleX, 0.0f, 0.0f,
        albw_vfp_mla(0.5f - tx / sx / width, -((right - right) * perWidth), perScaleX),
        0.0f, perHeight * 2.0f * perScaleY, 0.0f,
        albw_vfp_mla(ty / sy / height + 0.5f, -((top - top) * perHeight), perScaleY),
        0.0f, 0.0f, 0.0f, 1.0f,
    };
    albw::mtx34_multiply(m, m, info.m74);   // 0x00114E74
    if (map >= cap.texSRT())
        albw::originalFaults(0x004065B4, "a generator past the material's transforms: what follows them read");
    float t[6];
    textureTransform(t, mem + cap.texSRTAt() + map * 0x14);
    const float transform[12] = {t[0], t[1], 0.0f, t[2], t[3], t[4], 0.0f, t[5], 0.0f, 0.0f, 1.0f, 0.0f};
    albw::mtx34_multiply(m, transform, m);
    std::memcpy(out, m, 8 * sizeof(float));
}

// 0x00568BD8. `coords`: the picture's sets of texture coordinates, null for a window's frame. FIX (A): a generator past
// the material's textures or transforms, or asking for a set the picture doesn't have, reads what follows them.
void Material::makeTexCoords(const albw::Object70B800Matrices& info, const TexCoordAry* coords) {
    const uint32_t generators = used.texCoordGen();
    const uint8_t* const gen = mem + cap.texCoordGenAt();
    if (m9E & 4) {   // made before: only the projections, which follow the pane
        uint32_t projection = 0;
        for (uint32_t i = 0; i < generators; ++i) {
            const uint8_t kind = gen[8 * i + 1];
            if (kind != 3 && kind != 4)
                continue;
            if (!(texRow[i] >> 7))
                projectTexture(&texRows[texRow[i]], info, i, kind, projection);
            ++projection;
        }
        return;
    }
    uint32_t row = 0, projections = 0;
    uint8_t rowBits = 0;
    for (uint32_t i = 0; i < generators; ++i) {
        const uint8_t kind = gen[8 * i + 1];
        if (kind >= 5)
            continue;
        float* const out = texRows[row];
        if (kind >= 3) {
            projectTexture(&texRows[row], info, i, kind, projections);
            texRow[i] = uint8_t(row);
            rowBits |= uint8_t(0x30 >> 2 * i);
            row += 2;
            ++projections;
            continue;
        }
        texRow[i] = 0x80;
        const bool corners = coords && coords->coords;
        if (corners && i >= cap.texMap())
            albw::originalFaults(0x00568D24, "a generator past the material's textures: what follows them read");
        if (i >= cap.texSRT())
            albw::originalFaults(corners ? 0x00568D70 : 0x00568FF0,
                                 "a generator past the material's transforms: what follows them read");
        const uint8_t* const srt = mem + cap.texSRTAt() + i * 0x14;
        const float tx = floatAt(srt), ty = floatAt(srt + 4), turn = floatAt(srt + 8);
        const float sx = floatAt(srt + 0xC), sy = floatAt(srt + 0x10);
        bool oneRow;
        if (corners) {
            const bool plain = turn == 0.0f && albw_f32_bits(sx) == 0x3F800000 && albw_f32_bits(sy) == 0x3F800000;
            if (kind >= coords->num)
                albw::originalFaults(plain ? 0x00568EE0 : 0x00568DD8, "a set of coordinates the picture doesn't have");
            const uint32_t* const uv = coords->coords[kind];
            // the four corners: a texture's middle turned and scaled, then its picture's share of the padded texture
            auto at = [&](uint32_t k) { return albw_f32_from_bits(uv[k]); };
            const uint8_t* const map = mem + i * texmap::kSize;
            const float shareX = float(half(map + 4)) / float(half(map + 0x10));
            const float shareY = float(half(map + 6)) / float(half(map + 0x12));
            static const uint8_t kCorner[4] = {0, 6, 4, 2};
            if (plain) {
                for (uint32_t k = 0; k < 4; ++k) {
                    out[2 * k] = (at(kCorner[k]) + tx) * shareX;
                    out[2 * k + 1] = albw_vfp_mla(1.0f, -(at(kCorner[k] + 1) + ty), shareY);
                }
            } else {
                float sn, cs;
                albw_crt::game_sin_cos(turn * kDegreesToUnits, &sn, &cs);
                const float a = cs * sx * shareX, b = -(sn * sy) * shareX, c = sn * sx * shareY, d = cs * sy * shareY;
                const float x0 = (0.5f + tx) * shareX, y0 = (0.5f + ty) * shareY;   // the middle: 0x00714C78
                for (uint32_t k = 0; k < 4; ++k) {
                    const float u = at(kCorner[k]) - 0.5f, v = at(kCorner[k] + 1) - 0.5f;
                    out[2 * k] = albw_vfp_mla(a * u, b, v) + x0;
                    out[2 * k + 1] = 1.0f - (albw_vfp_mla(c * u, d, v) + y0);
                }
            }
            oneRow = out[0] == out[4] && out[2] == out[6] && out[1] == out[7] && out[3] == out[5];
        } else if (turn == 0.0f) {
            out[0] = sx;
            out[1] = sy;
            out[2] = albw_vfp_mla(tx, -sx, 0.5f) + 0.5f;
            out[3] = albw_vfp_mla(ty, -sy, 0.5f) + 0.5f;
            oneRow = true;
        } else {
            float sn, cs;
            albw_crt::game_sin_cos(turn * kDegreesToUnits, &sn, &cs);
            out[0] = cs * sx;
            out[1] = -(sn * sy);
            out[2] = 0.0f;
            out[3] = albw_vfp_mla(tx + 0.5f, albw_vfp_mla(sn * sy, -cs, sx), 0.5f);
            out[4] = sn * sx;
            out[5] = cs * sy;
            out[6] = 0.0f;
            out[7] = albw_vfp_mla(ty + 0.5f, -albw_vfp_mla(out[4], cs, sy), 0.5f);
            oneRow = false;
        }
        rowBits |= uint8_t((oneRow ? 0x10 : 0x20) >> 2 * i);
        row += oneRow ? 1 : 2;
    }
    texRowCount = uint8_t(row);
    texRowBits = rowBits;
    texProjected = projections != 0;
    m9E |= 4;
}

// 0x0043729C
bool DrawVisitor::picture(Picture& p) {
    if (p.globalAlpha != 0)
        commands = drawer->picture(commands, p, *info);   // slot +0x2C
    return !(p.flags & 2) || p.alpha != 0;
}

}  // namespace lyt
}  // namespace nw

namespace albw {

using nw::lyt::Material;
using namespace drawer_told;

namespace {

constexpr uint32_t kStages = 0x000200E0;   // the register after the combiner stages' own

uint32_t* put(uint32_t* to, uint32_t a, uint32_t b) {
    to[0] = a;
    to[1] = b;
    return to + 2;
}
template <uint32_t N>
uint32_t* put(uint32_t* to, const uint32_t (&words)[N]) {
    std::memcpy(to, words, sizeof words);
    return to + N;
}
uint32_t wordAt(const uint8_t* p) {
    uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

// Whether a texture map's format (bits 8 to 15 of its word at +8) has alpha alone.
bool alphaOnly(const uint8_t* map) { return map[9] == 1 || map[9] == 0x13; }

}  // namespace

// 0x004030E4
uint32_t* FontDrawer::reserve(uint32_t* commands, uint32_t quads, uint32_t matrices, uint32_t textures, bool again) {
    if (vertexCount() + quads <= kVertices && colorRow + matrices <= kTexRows && texRow + textures <= kTexRows)
        return commands;
    if (vertexCount())
        commands = drawWaiting(commands);
    if (again)
        colorRow = colorRowFlushed = 0;
    return commands;
}

// 0x00401D90, with 0x0041F6CC, 0x0041F5A8, 0x0041F6F8, 0x0041F54C and 0x0056F468
uint32_t* FontDrawer::drawWaiting(uint32_t* commands) {
    const uint32_t quads = vertexCount();
    commands = loadUniforms(commands, vertices, 9, quads);
    vertexCount() = 0;
    if (colorRow > colorRowFlushed) {
        commands = loadUniforms(commands, uniforms + colorRowFlushed, 0x20u + colorRowFlushed, uint32_t(colorRow) - colorRowFlushed);
        colorRowFlushed = colorRow;
    }
    if (texRow > texRowFlushed) {
        commands = loadUniforms(commands, uniforms + kTexRows + texRowFlushed, 0x40u + texRowFlushed, uint32_t(texRow) - texRowFlushed);
        texRow = texRowFlushed = 0;
    }
    commands = put(commands, m61C[2], 0x000F02B1);
    tell(Loop{Stage::Vertex, 0, uint8_t(m61C[2]), uint8_t(m61C[2] >> 8), uint8_t(m61C[2] >> 16)});
    // the indices: six a rectangle, from where in the block their last 16 are when there are more
    const uint32_t indices = 6 * quads;
    const uint32_t from = (rect.vertexAddress + (indices > 0x10 ? 2 * indices - 0x20 : 0)) & 0xFFF;
    commands = put(commands, 0x80000000u | (from >= 0xFE0 ? 0x20 : 0), 0x000F0227);
    commands = put(commands, indices, 0x000F0228);
    tellDraw(quads);
    static const uint32_t kDraw[16] = {1, 0x00010253, 0, 0x00010245, 1, 0x000F022E, 1, 0x00010245,
                                       1, 0x000F0231, 0, 0x0008025E, 0, 0x0008025E, 0, 0x00010253};   // 0x006A8164
    return put(commands, kDraw);
}

// 0x004010C8
uint32_t* FontDrawer::drawIfWaiting(uint32_t* commands) { return vertexCount() ? drawWaiting(commands) : commands; }

// 0x004032F0
uint32_t* FontDrawer::sendColors(uint32_t* commands, uint32_t white, uint32_t black, bool always) {
    if (always || m62C[0] != white) {
        commands = put(commands, white, 0x000F00DB);
        m62C[0] = white;
        tell(CombinerConstant{3, colorOf(white)});
    }
    if (always || m62C[1] != black) {
        commands = put(commands, black, 0x000F00F3);
        m62C[1] = black;
        tell(CombinerConstant{4, colorOf(black)});
    }
    return commands;
}

// 0x004016FC
uint32_t* FontDrawer::blending(uint32_t* commands, const Material& material) {
    constexpr uint32_t kAlphaTest = 0x000F0104, kUpdate = 0x000F0111;
    const nw::lyt::MaterialCounts& cap = material.cap;
    bool updated = false;
    if (cap.alphaCompare()) {
        commands = drawIfWaiting(commands);
        m629 = 0;
        const uint8_t* const test = material.mem + cap.alphaCompareAt();
        float reference;
        std::memcpy(&reference, test + 4, 4);
        static const uint8_t kFunction[8] = {0, 4, 5, 2, 3, 7, 6, 1};   // 0x006A8818
        if (test[0] >= 8)
            originalFaults(0x004017A4, "an alpha test function past the table: the stack's words read");
        const uint32_t level = albw_f32_to_u32(albw_vfp_mla(0.5f, reference, 255.0f)) & 0xFF;
        commands = put(commands, 1, kUpdate);
        commands = put(commands, uint32_t(kFunction[test[0]]) << 4 | level << 8 | 1, kAlphaTest);
        tell(AlphaTest{true, Compare(kFunction[test[0]])});
        tell(AlphaReference{uint8_t(level)});
        updated = true;
    } else if (m629 == 0) {
        commands = drawIfWaiting(commands);
        m629 = 1;
        commands = put(commands, 1, kUpdate);
        commands = put(commands, 0, kAlphaTest);
        tell(AlphaTest{false, Compare::Never});
        tell(AlphaReference{0});
        updated = true;
    }
    if (cap.blendMode()) {
        commands = drawIfWaiting(commands);
        m628 = 0;
        if (!updated)
            commands = put(commands, 1, kUpdate);
        return blendMode(commands, material);
    }
    if (m628 == 0) {
        commands = drawIfWaiting(commands);
        m628 = 1;
        if (!updated)
            commands = put(commands, 1, kUpdate);
        static const uint32_t kAlphaBlend[4] = {0x00E40100, 0x000F0100, 0x76760000, 0x000F0101};   // 0x006A872C
        commands = put(commands, kAlphaBlend);
        tellAlphaBlend();
    }
    return commands;
}

// 0x00401A98
uint32_t* FontDrawer::blendMode(uint32_t* commands, const Material& material) {
    tell(ShadowOutput{false});
    const uint8_t* const color = material.mem + material.cap.blendModeAt();
    if (color[0] == 0) {
        if (color[3] == 0) {
            static const uint32_t kReplace[4] = {0x00E40100, 0x000F0100, 0x01010000, 0x000F0101};   // 0x006A873C
            tell(Mixing::Blend);
            tell(BlendRule());
            return put(commands, kReplace);
        }
        static const uint8_t kLogic[17] = {0, 6, 0, 4, 3, 5, 7, 1, 8, 9, 0xA, 0xB, 0xC, 2, 0xD, 0xE, 0xF};   // 0x006A87C4
        if (color[3] >= 17)
            originalFaults(0x00401BEC, "a logic operation past the table: the stack's words read");
        const uint32_t words[4] = {0x00E40000, 0x000F0100, kLogic[color[3]], 0x000F0102};
        tell(Mixing::Logic);
        tell(LogicOp(kLogic[color[3]]));
        return put(commands, words);
    }
    // The three tables as they lie on the original's stack, so an index past one reads the next: the source factors
    // (0x006A8764), the destination's (0x006A8784), the equations (0x006A874C), then the command's own words.
    static const uint32_t kTables[26] = {0, 1, 4, 5, 6, 7, 8, 9, 0, 1, 2, 3, 6, 7, 8, 9, 0, 0, 1, 2, 3, 4,
                                         0x00E40100, 0x000F0100, 0, 0x000F0101};
    auto table = [](uint32_t first, uint8_t index) {
        if (first + index >= 26)
            originalFaults(0x00401B60, "a blend factor past the tables: the stack's words read");
        return kTables[first + index];
    };
    const uint8_t* const alpha = material.cap.blendMode() == 2 ? color + 4 : color;
    const uint32_t word = table(16, color[0]) | table(16, alpha[0]) << 8 | table(0, color[1]) << 16 |
                          table(8, color[2]) << 20 | table(0, alpha[1]) << 24 | table(8, alpha[2]) << 28;
    const uint32_t words[4] = {0x00E40100, 0x000F0100, word, 0x000F0101};
    tell(Mixing::Blend);
    tell(BlendRule{BlendOp(table(16, color[0])), BlendOp(table(16, alpha[0])), Factor(table(0, color[1])), Factor(table(8, color[2])),
                   Factor(table(0, alpha[1])), Factor(table(8, alpha[2]))});
    return put(commands, words);
}

// 0x00401160
uint32_t* FontDrawer::combiner(uint32_t* commands, const Material& material) {
    if (material.m9E & 2)   // textures only: what is there is kept
        return m62A <= 2 ? commands : drawIfWaiting(commands);
    commands = blending(commands, material);
    const uint32_t white = material.colors[1], black = material.colors[0];
    if (m62A > 4)
        commands = sendColors(drawIfWaiting(commands), white, black, true);
    auto colorsKept = [&](uint32_t* to) {
        return m62C[0] == white && m62C[1] == black ? to : sendColors(drawIfWaiting(to), white, black, false);
    };
    switch (material.used.texMap()) {
    case 0: {
        if (m62A == 0)
            return colorsKept(commands);
        static const uint32_t kNoTexture[8] = {0x0EEE0EEE, 0x804F00C0, 0, 0, 0xFFFFFFFF, 0, 0x1100, kStages};   // 0x006A860C
        commands = put(drawIfWaiting(commands), kNoTexture);
        tellStage(0, {{kSrcConstant, kSrcConstant, kSrcConstant}, {kSrcConstant, kSrcConstant, kSrcConstant}});
        tell(CombinerBuffer{1, 1});
        commands = sendColors(commands, white, black, false);
        m62A = 0;
        return commands;
    }
    case 1: {
        const bool alpha = alphaOnly(material.mem);
        if (m62A == 1 || m62A == 2) {
            if (m62A != (alpha ? 2 : 1)) {
                commands = put(drawIfWaiting(commands), alpha ? 0x0EE30E3E : 0x0EE30E33, 0x000F00C0);
                tell(CombinerSources{0, {alpha ? kSrcConstant : kSrcTexture0, kSrcTexture0, kSrcConstant}, {kSrcTexture0, kSrcConstant, kSrcConstant}});
                m62A = alpha ? 2 : 1;
            }
            return colorsKept(commands);
        }
        const uint32_t oneTexture[8] = {alpha ? 0x0EE30E3Eu : 0x0EE30E33u, 0x804F00C0, 0, 0, 0xFFFFFFFF, 0, 0x1100,
                                        kStages};   // 0x006A8624
        commands = put(drawIfWaiting(commands), oneTexture);
        tellStage(0, {{alpha ? kSrcConstant : kSrcTexture0, kSrcTexture0, kSrcConstant}, {kSrcTexture0, kSrcConstant, kSrcConstant}});
        tell(CombinerBuffer{1, 1});
        commands = sendColors(commands, white, black, false);
        m62A = alpha ? 2 : 1;
        return commands;
    }
    case 2:
        return sendColors(twoTextures(commands, material), white, black, false);
    default:
        notPorted(0x00402110);   // three textures
    }
}

// 0x00401E44
uint32_t* FontDrawer::twoTextures(uint32_t* commands, const Material& material) {
    commands = drawIfWaiting(commands);
    uint32_t mode = 0;
    bool alphaMode = false;
    if (material.used.tevStage()) {
        const uint8_t* const stage = material.mem + material.cap.tevStageAt();
        mode = stage[0] == 1 || stage[0] == 2 ? stage[0] : stage[0] == 3 ? 4 : stage[0] == 5 ? 3 : 0;
        alphaMode = stage[1] == 1;
    }
    static const uint32_t kOne[6] = {0x0EE30E33, 0x804F00C0, 0, 0, 0xFFFFFFFF, 0};          // 0x006A8624
    static const uint32_t kOneKept[6] = {0x0EE30E33, 0x804F00C0, 0x20, 1, 0xFFFFFFFF, 0};   // 0x006A863C
    static const uint32_t kSecond[5][6] = {
        {0x04F404F4, 0x804F00C8, 0x200, 4, 0xFFFFFFFF, 0},   // 0x006A8654
        {0x04F404F4, 0x804F00C8, 0x200, 1, 0xFFFFFFFF, 0},   // 0x006A866C
        {0x04F40F44, 0x804F00C8, 0x20, 8, 0xFFFFFFFF, 0},    // 0x006A8684
        {0x04F40F44, 0x804F00C8, 0x20, 1, 0xFFFFFFFF, 0},    // 0x006A869C
        {0x04F40F44, 0x804F00C8, 0x20, 1, 0xFFFFFFFF, 0},
    };
    static const uint32_t kThird[2][6] = {
        {0x05F50FFD, 0x804F00D0, 0, 5, 0xFFFFFFFF, 0},   // 0x006A86FC
        {0x05F50FDD, 0x804F00D0, 1, 4, 0xFFFFFFFF, 0},   // 0x006A8714
    };
    uint32_t* const first = commands;
    uint32_t* const second = commands + 6;
    commands = put(commands, mode < 2 ? kOne : kOneKept);
    commands = put(commands, kSecond[mode]);
    if (mode >= 3)
        commands = put(commands, kThird[mode - 3]);
    commands = put(commands, mode >= 3 ? 0x2500 : 0x2200, kStages);
    if (alphaOnly(material.mem))
        first[0] = (first[0] & ~0xFu) | 0xE;
    if (alphaOnly(material.mem + nw::lyt::texmap::kSize))
        second[0] = (second[0] & ~0xFu) | 0xE;
    second[3] |= alphaMode ? 0x10000 : 0x20000;

    // The first texture; the second mixed with it; then, for the last two ways, what of the first the second's result covers.
    constexpr uint8_t kT0 = kSrcTexture0, kT1 = kSrcTexture1, kT2 = kSrcTexture2, kC = kSrcConstant, kP = kSrcPrevious, kB = kSrcPreviousBuffer;
    CombinerStage one = {{kT0, kT0, kC}, {kT0, kC, kC}}, two = {{kT1, kP, kT1}, {kT1, kP, kT1}, kOpInterpolate};
    two.alpha_op = alphaMode ? kOpModulate : kOpAdd;
    if (mode >= 2) {
        one.color_op = kOpModulate;
        one.operand[1] = kColorAlpha;
        two.color[1] = kT1;
        two.color[2] = kP;
        two.operand[1] = kColorAlpha;
    } else {
        two.operand[2] = kColorAlpha;
    }
    if (mode)
        two.color_op = mode == 2 ? kOpMultiplyAdd : kOpModulate;
    if (alphaOnly(material.mem))
        one.color[0] = kC;
    if (alphaOnly(material.mem + nw::lyt::texmap::kSize))
        two.color[0] = kC;
    tellStage(0, one);
    tellStage(1, two);
    if (mode == 3)
        tellStage(2, {{kB, kP, kP}, {kT2, kP, kT2}, kOpSubtract});
    else if (mode == 4)
        tellStage(2, {{kB, kB, kP}, {kT2, kP, kT2}, kOpInterpolate, kOpReplace, kWhite, {kColorOneMinusSrc}});
    tell(mode >= 3 ? CombinerBuffer{5, 2} : CombinerBuffer{2, 2});
    m62A = 3;
    return commands;
}

// 0x004018A8
uint32_t* FontDrawer::textures(uint32_t* commands, Material& material) {
    const bool noneWaiting = vertexCount() == 0;
    const uint32_t maps = material.used.texMap();
    if (!(material.m9E & 4)) {
        uint32_t kinds = 0;
        for (uint32_t i = 0; i < maps; ++i)
            kinds |= (wordAt(material.mem + 0x20 * i + 8) >> 16 & 3) << 2 * i;
        material.textureKinds = uint16_t(kinds << 1);
    }
    bool changed = false;
    uint32_t units = 0;
    for (uint32_t i = 0; i < maps; ++i) {
        const uint8_t* const map = material.mem + 0x20 * i;
        uint32_t* const unit = m634 + 8 * i;
        units |= 1u << i;
        if (unit[2] != wordAt(map + 0xC) >> 3 || unit[6] != wordAt(map + 0x14)) {
            changed = true;
            unit[0] = wordAt(map + 0x18);
            unit[2] = wordAt(map + 0xC) >> 3;
            unit[4] = wordAt(map + 0x1C);
            unit[6] = wordAt(map + 0x14);
        }
    }
    if (noneWaiting || changed) {
        commands = put(drawIfWaiting(commands), 0, 0x00200080);
        commands = put(commands, 0, 0);
    }
    if (noneWaiting) {
        commands = put(commands, units << 8, 0x0002006F);
        commands = put(commands, units | 0x11000, 0x000B0080);
        tell(TextureUse{{maps > 0, maps > 1, maps > 2}, false});
    }
    if (noneWaiting || changed)
        commands = put(commands, units | 0x11000, 0x00040080);
    if (changed) {
        std::memcpy(commands, m634, 0x20 * maps);
        commands = put(commands + 8 * maps, material.textureKinds | 0x7FFF0000u, 0x000F02B0);
        for (uint32_t i = 0; i < maps && initialized; ++i) {   // before that the words name no register, and set nothing
            const uint32_t* const unit = m634 + 8 * i;
            const uint8_t u = uint8_t(i);
            tell(TextureSize{u, uint16_t(unit[0] >> 16), uint16_t(unit[0])});
            tell(TextureImage{u, {unit[2] << 3}});
            tell(TextureFormat{u, TexFormat(unit[4] & 0xF)});
            tell(samplingOf(u, unit[6]));
        }
        tell(Switches{Stage::Vertex, material.textureKinds});
    }
    return commands;
}

// 0x00401C98
uint32_t* FontDrawer::texCoords(uint32_t* commands, const Object70B800Matrices& info, Material& material,
                                const nw::lyt::TexCoordAry* coords) {
    if (!(material.m9E & 4) || material.texProjected)
        material.makeTexCoords(info, coords);   // 0x00568BD8
    const uint32_t rows = material.texRowCount;
    if (m61C[2] != rows) {
        commands = drawIfWaiting(commands);
        m61C[2] = rows;
    }
    if (rows) {
        if (rows >= 2)
            commands = drawIfWaiting(commands);
        m5FC[2] = float(texRow + 0x20u);
        std::memcpy(uniforms[kTexRows + texRow], material.texRows, 16 * rows);
        texRow = uint8_t(texRow + rows);
    }
    deltas[2] = material.texRowBits;
    return commands;
}

// 0x00401498
void FontDrawer::cornerColors(const uint32_t* colors, uint8_t alpha) {
    const float per255 = albw_f32_from_bits(0x3B808081);   // 1/255
    const float a = float(alpha) * per255;
    float rows[4][4];
    bool white = true;
    for (uint32_t i = 0; i < 4; ++i) {
        rows[i][0] = rows[i][1] = rows[i][2] = 1.0f;
        rows[i][3] = a;
        if (!colors || colors[i] == 0xFFFFFFFF)
            continue;
        white = false;
        const uint8_t* const bytes = reinterpret_cast<const uint8_t*>(&colors[i]);
        for (uint32_t k = 0; k < 4; ++k)
            rows[i][k] = float(bytes[k]) * per255;
        rows[i][3] = rows[i][3] * a;
    }
    if (white) {
        m5FC[3] = a;
        return;
    }
    m5FC[3] = float(colorRow);
    std::memcpy(uniforms[colorRow], rows, sizeof rows);
    colorRow = uint8_t(colorRow + 4);
}

// 0x00403EA0 (inlined in 0x00400AB4): the next rectangle's matrix.
void FontDrawer::addMatrix(const float mtx[12]) {
    std::memcpy(uniforms[colorRow], mtx, 12 * sizeof(float));
    m5FC[0] = float(colorRow);
    colorRow = uint8_t(colorRow + 3);
}

// 0x00403F40 (the same): its size and upper left corner.
void FontDrawer::addSize(const float size[2], const float corner[2]) {
    const float row[4] = {size[0], size[1], corner[0], corner[1]};
    m5FC[1] = float(texRow + 0x20u);
    std::memcpy(uniforms[kTexRows + texRow], row, sizeof row);
    texRow = uint8_t(texRow + 1);
}

// 0x00400AB4 (slot +0x2C)
uint32_t* FontDrawer::picture(uint32_t* commands, nw::lyt::Picture& p, Object70B800Matrices& info) {
    if (told)
        from = {Source::Pane, told->object(&p), 0};
    return addPicture(commands, p, info);
}

// The same code twice, in 0x00400AB4 and 0x00503388. FIX (A): a picture with no material reads through null in the original.
uint32_t* FontDrawer::addPicture(uint32_t* commands, nw::lyt::Picture& p, Object70B800Matrices& info) {
    commands = reserve(commands, 1, 8, 7, true);
    Material* const material = p.getMaterialNum() ? p.getMaterial(0) : nullptr;   // 0x00568A68
    std::memcpy(info.m74, p.mtx, sizeof info.m74);
    info.mBA = 0;
    deltas[0] = 0;   // 0x00401434 with no flags
    deltas[1] = 0;
    if (!material)
        originalFaults(0x00401174, "a picture's material read through null");
    commands = combiner(commands, *material);
    commands = textures(commands, *material);
    commands = texCoords(commands, info, *material, &p.texCoords);
    addMatrix(info.m74);
    float corner[2];
    p.cornerFromOrigin(corner);   // 0x00568B68
    addSize(p.size, corner);
    cornerColors(p.vtxColors, p.globalAlpha);
    appendVertex();   // 0x0041F5E4
    return commands;
}

}  // namespace albw
