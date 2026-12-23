// What a material's state gives the shader for itself (mesh_draw.h; docs/bch.md, "What a material gives the shader"): its colors, its
// texture matrices and its lights' colors. Decompiled by hand.
#include <cstring>
#include <initializer_list>

#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b800.h"
#include "game/engine/camera_math.h"
#include "game/engine/mtx_math.h"
#include "game/engine/texcoord_math.h"
#include "game/graphics/drawer_told.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/light_block.h"
#include "game/graphics/mesh_draw.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::f32;
using albw_ctr::floats;
using albw_ctr::le32;
using drawer_told::colorOf;
using drawer_told::tellRows;
namespace record = albw_gfx::record;

// The shader's names 0x003FC8DC looked up for its record (BchShaderObject).
enum Slot { kTexMtx0 = 0, kTexTran = 3, kMatAmbi = 5, kMatDiff = 6 };

constexpr uint32_t kFourFloats = 0x804F02C0;   // four floats after the register they go to, the last one first

void give(gpu::CommandCursor& cursor, std::initializer_list<uint32_t> words, uint32_t pc) {
    std::memcpy(gpu::commandSpace(cursor.at, uint32_t(words.size()), pc), words.begin(), 4 * words.size());
    cursor.at += uint32_t(4 * words.size());
}

const uint8_t* parameterBytes(const MaterialPlace& m, uint32_t off, uint32_t n, uint32_t pc) {
    const BchTarget p = bchTarget(m.file, m.at, pc);
    return bchBytes(*p.file, {p.ref.section, p.ref.offset + off}, n, pc);
}

// The register the material's shader keeps one of its names in, as the word that starts a list of floats for it.
uint32_t registerOf(const MaterialPlace& m, Slot slot, uint32_t pc) {
    const BchTarget p = bchTarget(m.file, m.at, pc);
    const BchTarget record = bchTarget(*p.file, {p.ref.section, p.ref.offset + 8}, pc);
    for (const BchShaderSetUp& s : record.file->shaders)
        if (s.record.section == record.ref.section && s.record.offset == record.ref.offset)
            return s.object->slots[slot].first | 0x80000000u;
    originalFaults(pc, "a material's shader that was not set up: its names read through null");
}

// The row of the lights' block (0x278 bytes) a lit material's state names.
uint8_t* rowOf(const LightBuffers& lights, const BchMaterialState& state, uint32_t pc) {
    const LightBlock b = LightBlock::of(lights);
    return b.host(b.base3ds + uint32_t(lights.lights - lights.block) + 0x278 * uint32_t(state.m20), 0x278, pc);
}

// The view of the lights' block (0x6C bytes) a texture's camera number names, from -1 on. FIX (A): with no lights' buffers the
// original reads through null (docs/fixes.md).
const uint8_t* viewOf(const LightBuffers* lights, const uint8_t* unit, uint32_t nullAt, uint32_t pc) {
    if (!lights)
        originalFaults(nullAt, "a texture placed by a camera with no lights' buffers: read through null");
    const LightBlock b = LightBlock::of(*lights);
    return b.host(b.base3ds + uint32_t(lights->views - lights->block) + 0x6C * uint32_t(int8_t(unit[3]) + 1), 0x6C, pc);
}

uint8_t times(uint8_t a, uint8_t b) { return uint8_t(a * b >> 8); }

// `m` times the 3x4 matrix at `at`.
void multiplyBy(float m[16], const uint8_t* at) {
    float by[12];
    floats(by, at, 12);
    mtx34_multiply(m, m, by);   // 0x00114E74
}

}  // namespace

// 0x00565204
void giveUniforms(const MaterialPlace& material, gpu::CommandCursor& cursor, BchMaterialState& state, LightBuffers* lights) {
    if (state.flags & 0x400) {
        static const uint32_t kStages[6] = {0xC3, 0xCB, 0xD3, 0xDB, 0xF3, 0xFB};
        for (uint32_t i = 0; i < 6; ++i) {   // each stage's constant color, one of the state's from +0x24 on
            const uint32_t which = (state.m08 >> (4 * i)) & 0xF;
            const uint32_t color = which < 11 ? state.m24[which] : which == 11 ? state.m50 : albw_f32_bits(state.texMtx[0][which - 12]);
            give(cursor, {color, 0x000F0000 | kStages[i]}, 0x00565248);
            record::tell(record::CombinerConstant{uint8_t(i), colorOf(color)});
        }
    }
    if (state.flags & 0x800) {
        give(cursor, {state.m50, 0x000F0103}, 0x00565340);
        record::tell(record::BlendColor{colorOf(state.m50)});
    }

    if (makeTextureMatrices(state, lights)) {
        const uint32_t first = registerOf(material, kTexMtx0, 0x00565384);
        uint32_t* const out = gpu::commandSpace(cursor.at, 36, 0x003CBE94);
        cursor.at += uint32_t(4 * (rowCommands(out, uint8_t(first), state.texMtx[0], 8) - out));
        if (state.mE4) {
            const float* const t = state.texTran;
            give(cursor, {registerOf(material, kTexTran, 0x005653A8), kFourFloats, albw_f32_bits(t[3]), albw_f32_bits(t[2]), albw_f32_bits(t[1]),
                          albw_f32_bits(t[0])}, 0x005653B0);
            tellRows(registerOf(material, kTexTran, 0x005653A8), t, 1);
        }
    }

    if (state.flags & 0x8000) {   // the three textures' border colors
        give(cursor, {state.borders[0], 0x000F0081}, 0x005653FC);
        give(cursor, {state.borders[1], 0x000F0091}, 0x00565418);
        give(cursor, {state.borders[2], 0x000F0099}, 0x00565434);
        for (uint8_t i = 0; i < 3; ++i)
            record::tell(record::TextureBorder{i, colorOf(state.borders[i])});
    }
    if (state.flags & 0x200) {
        const auto part = [&](int color, int k) { return albw_f32_bits(float(state.m24[color] >> (8 * k) & 0xFF) * albw_f32_from_bits(0x3B808081)); };
        const uint32_t scale = le32(parameterBytes(material, 0x88, 4, 0x005654A8));
        give(cursor, {registerOf(material, kMatAmbi, 0x005654E0), kFourFloats, scale, part(7, 2), part(7, 1), part(7, 0)}, 0x005654E8);
        give(cursor, {registerOf(material, kMatDiff, 0x00565514), kFourFloats, part(8, 3), part(8, 2), part(8, 1), part(8, 0)}, 0x0056551C);
        const auto value = [&](int color, int k) { return albw_f32_from_bits(part(color, k)); };
        const float around[4] = {value(7, 0), value(7, 1), value(7, 2), albw_f32_from_bits(scale)};
        const float shone[4] = {value(8, 0), value(8, 1), value(8, 2), value(8, 3)};
        tellRows(registerOf(material, kMatAmbi, 0x005654E0), around, 1);
        tellRows(registerOf(material, kMatDiff, 0x00565514), shone, 1);
    }
    if (!(state.flags & 1))
        return;
    if (!lights)
        originalFaults(0x00565544, "a lit material with no lights' buffers: read through null");
    const uint8_t* const row = rowOf(*lights, state, 0x00565558);
    if (!(row[0] & 1) && !(state.flags & 0x200))
        return;
    giveLightColors(material, cursor, *lights, state);
    const uint8_t* const light = row + 4;
    give(cursor, {uint32_t(light[2] | light[1] << 10 | light[0] << 20), 0x000F01C0}, 0x00565598);
    record::tell(record::LightAround{{light[0], light[1], light[2]}});
}

// 0x003CBE84
uint32_t* rowCommands(uint32_t* out, uint8_t first, const float* values, uint32_t rows) {
    *out++ = first | 0x80000000u;
    *out++ = 0x000F02C0;
    *out++ = albw_f32_bits(values[3]);
    *out++ = 0x000F02C1 | ((rows << 22) - 0x00100000);
    for (int k = 2; k >= 0; --k)
        *out++ = albw_f32_bits(values[k]);
    for (int32_t i = 1; i < int32_t(rows); ++i)
        for (int k = 3; k >= 0; --k)
            *out++ = albw_f32_bits(values[4 * i + k]);
    *out++ = 0;
    tellRows(first, values, int32_t(rows) > 1 ? rows : 1);
    return out;
}

// 0x00565D80
void giveLightColors(const MaterialPlace& material, gpu::CommandCursor& cursor, LightBuffers& lights, const BchMaterialState& state) {
    uint8_t* const row = rowOf(lights, state, 0x00565DC4);
    uint8_t* const light = row + 4;
    uint8_t own[5][4];   // the material's: what it gives off, then what it does with the light around it, a light's, and its two shines
    for (int k = 0; k < 5; ++k)
        albw_ctr::putLe32(own[k], state.m24[6 + k]);
    const uint8_t bits = *parameterBytes(material, 6, 1, 0x00565DB4);
    for (uint32_t i = 0; i < 8; ++i) {
        if (!light[0x164 + i])
            continue;
        uint8_t* const part = light + 4 + 0x2C * i;
        const uint8_t* const colors = row + 0x1B4 + 0x10 * i;   // the light's own four
        for (int k = 0; k < 3; ++k) {
            part[7 + k] = times(colors[k], own[1][k]);
            part[4 + k] = times(colors[4 + k], own[2][k]);
            part[10 + k] = times(colors[8 + k], own[3][k]);
            part[13 + k] = bits & 0x10 ? colors[12 + k] : times(colors[12 + k], own[4][k]);
        }
        part[2] = bits >> 5 & 1;
        part[3] = bits >> 6 & 1;
        uint32_t* const out = gpu::commandSpace(cursor.at, 6, 0x00562AB4);
        cursor.at += uint32_t(4 * (lightColorCommands(part, out) - out));
    }
    for (int k = 0; k < 3; ++k) {
        const int sum = own[0][k] + times(row[0x234 + k], own[1][k]);
        light[k] = uint8_t(sum > 0xFF ? 0xFF : sum);
    }
}

// 0x00562A88
uint32_t* lightColorCommands(const uint8_t* part, uint32_t* out) {
    const auto color = [&](int at) { return uint32_t(part[at] << 20 | part[at + 1] << 10 | part[at + 2]); };
    *out++ = color(10);
    *out++ = (0x140 + 0x10u * part[0]) | 0x803F0000u;
    *out++ = color(13);
    *out++ = color(4);
    *out++ = color(7);
    *out++ = 0;
    const auto told = [&](int at) { return albw_gfx::Color10{part[at], part[at + 1], part[at + 2]}; };
    record::tell(record::LightColors{part[0], told(10), told(13), told(4), told(7)});
    return out;
}

// 0x003FA8AC
bool makeTextureMatrices(BchMaterialState& state, const LightBuffers* lights) {
    // Which of the shader's three matrices each texture's goes to, a digit a texture, its bits the three (0x006A854E). The binary has six;
    // the state's kind is four bits wide (0x00566508), and a larger one is read from what follows them.
    static const uint16_t kPlaces[16] = {0x0429, 0x0069, 0x00E1, 0x0861, 0x04A1, 0x0C21, 0x0303, 0x0002,
                                         0x0603, 0x4153, 0x4352, 0x0000, 0x0000, 0x4653, 0x5441, 0x0000};
    static const uint8_t kRows[3] = {3, 3, 2};    // 0x006A855A: the third has two rows
    static const uint8_t kFirst[3] = {0, 3, 6};   // 0x006A855D
    bool any = false;
    for (uint32_t i = 0; i < 3; ++i) {
        uint8_t* const unit = reinterpret_cast<uint8_t*>(state.coordinators[i]);
        const uint8_t mapping = unit[2];
        const bool byCamera = mapping == 1 || (mapping >= 3 && mapping <= 5);
        if (!(unit[0] & 1) && !(byCamera && viewOf(lights, unit, 0x003FA920, 0x003FA930)[0] & 1) && !(state.flags & 0x1000u << i))
            continue;
        unit[0] &= 0xFE;
        float m[16];
        if (unit[1] > 2)
            std::memcpy(m, identityMatrix44(), sizeof m);   // 0x001150B8
        else
            texcoord_matrix(unit, m);

        if (mapping == 1) {   // a picture of what is around it
            if (!lights)
                originalFaults(0x003FAE34, "a texture placed by a camera with no lights' buffers: read through null");
            std::memcpy(m, lights->mtx, sizeof lights->mtx);
        } else if (mapping == 3) {   // where the camera shows it on the screen
            const uint8_t* const view = viewOf(lights, unit, 0x003FAC34, 0x00114E84);
            float* const move = state.texTran + (i ? 2 : 0);
            move[0] = m[3];
            move[1] = m[7];
            m[3] = m[7] = 0.0f;
            multiplyBy(m, view + 4);
            multiplyBy(m, view + 0x34);
            state.mE4 = 1;
        } else if (mapping == 4) {   // the same from a light's view, its depth from 0 to 1. Its move is kept as the first texture's, whichever it is
            const uint8_t* const view = viewOf(lights, unit, 0x003FACA4, 0x001119FC);
            state.texTran[0] = m[3];
            state.texTran[1] = m[7];
            m[3] = m[7] = 0.0f;
            float projection[12];
            floats(projection, view + 4, 12);
            const float nearZ = f32(view + 0x64), farZ = f32(view + 0x68);
            if (view[1] == 0 || view[1] == 2) {
                const float s = 1.0f / (farZ - nearZ);
                float scale[12];
                mtx34_copy(scale, identityMatrix());   // 0x001119F4
                scale[0] = scale[5] = scale[10] = s;
                mtx34_multiply(m, m, scale);
            } else if (view[1] == 1) {
                projection[10] = -1.0f / (farZ - nearZ);
                projection[11] = nearZ * projection[10];
            }
            mtx34_multiply(m, m, projection);
            multiplyBy(m, view + 0x34);
            state.mE4 = 1;
        }

        const uint32_t places = kPlaces[state.m03 & 0xF] >> (4 * i) & 7;
        for (uint32_t k = 0; k < 3; ++k)
            if (places >> k & 1)
                std::memcpy(state.texMtx[kFirst[k]], m, 16 * size_t(kRows[k]));
        any = any || places;
    }
    return any;
}

}  // namespace display
}  // namespace albw
