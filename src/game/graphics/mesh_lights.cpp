// A material's lights written for the GPU (mesh_draw.h; docs/lighting-setup.md, "A material's lights, step by step"): a row of the
// lights' buffers, its lights' colors times the material's, as commands kept in the material's state and called from there.
// Decompiled by hand.
#include "game/graphics/mesh_draw.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/light_block.h"
#include "game/graphics/state_commands.h"
#include "game/graphics/viewport.h"
#include "platform/ctr/le_bytes.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le32;
namespace record = albw_gfx::record;

constexpr uint32_t kLights = 8;          // the lights a row has room for
constexpr uint32_t kLightBytes = 0x2C;   // one of them in the row's lighting state, from +0x04 on

BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

// The material's parameters (its +0x00).
struct Parameters {
    Parameters(const MaterialPlace& material, uint32_t pc) {
        const BchTarget t = bchTarget(material.file, material.at, pc);
        file = t.file;
        at = t.ref;
        bytes = bchBytes(*file, at, 0xD0, pc);
    }
    const H3dResource* file;
    BchRef at;
    const uint8_t* bytes;
};

// The row of the lights' buffers the state names (+0x20): 0x278 bytes. FIX (A): a row past the lights' block isn't there.
uint8_t* rowOf(const LightBuffers& lights, const BchMaterialState& state, uint32_t pc) {
    if (!lights.block)
        originalFaults(pc, "no block for the lights: a row read through null");
    const LightBlock b = LightBlock::of(lights);
    return b.host(b.base3ds + uint32_t(lights.lights - lights.block) + 0x278 * uint32_t(state.m20), 0x278, pc);
}

bool isOn(const uint8_t* light, uint32_t i) { return light[0x164 + i] != 0; }
const uint8_t* partOf(const uint8_t* light, uint32_t i) { return light + 4 + kLightBytes * i; }

// Three bytes as the lights' registers have a color: ten bits each, the first the highest.
uint32_t color(const uint8_t* c) { return uint32_t(c[0]) << 20 | uint32_t(c[1]) << 10 | c[2]; }

// The same for our renderer.
albw_gfx::Color10 color10(const uint8_t* c) { return {c[0], c[1], c[2]}; }
record::LightPosition positionOf(const uint8_t* part) {
    const uint32_t xy = le32(part + 0x10);
    return {part[0], {uint16_t(xy), uint16_t(xy >> 16), uint16_t(le32(part + 0x14))}};
}
record::LightSpot spotOf(const uint8_t* part) {
    const auto signed13 = [](uint32_t v) { return int16_t(int32_t((v & 0x1FFF) ^ 0x1000) - 0x1000); };
    const uint32_t xy = le32(part + 0x24);
    return {part[0], {signed13(xy), signed13(xy >> 16), signed13(le32(part + 0x28))}};
}

const uint8_t* bytesOf(const uint32_t& word) { return reinterpret_cast<const uint8_t*>(&word); }

uint32_t* put(uint32_t* out, uint32_t value, uint32_t header) {
    out[0] = value;
    out[1] = header;
    return out + 2;
}

// 0x003CBE20: a float as the GPU's 24-bit one: a sign, 7 bits of exponent less 64 and 16 of mantissa. An exponent under 64 is a
// signed zero; one over 191 runs into the sign bit, as the original's OR does.
uint32_t float24(uint32_t bits) {
    const uint32_t sign = bits >> 31;
    uint32_t e = 0;
    if (bits & 0x7FFFFFFF) {
        e = ((bits << 1) >> 24) - 0x40;
        if (int32_t(e) < 0)
            return sign << 23;
    }
    return ((bits << 9) >> 16) | e << 16 | sign << 23;
}

// The number such a one stands for.
float fromFloat24(uint32_t bits) {
    return albw_f32_from_bits(bits & 0x7FFFFF ? (bits >> 23 & 1) << 31 | ((bits >> 16 & 0x7F) + 0x40) << 23 | (bits & 0xFFFF) << 7 : bits << 8);
}

// The depth's part of a list: the material's own offset with bit 5 of its state's flags, else none.
uint32_t* depthPart(const MaterialPlace& material, const LightBuffers& lights, const BchMaterialState& state, uint32_t* out,
                    uint32_t pc) {
    if (state.flags & 0x20)
        return depthOffsetCommands(lights, out, albw_f32_from_bits(le32(Parameters(material, pc).bytes + 0xC4)));
    record::tell(record::DepthOffset{0});
    return put(out, 0, 0x000F004E);
}

// No light at all, straight into the list being written.
void giveNoLights(const MaterialPlace& material, gpu::CommandCursor& cursor, const BchMaterialState& state,
                  const LightBuffers& lights, uint32_t paramsAt, uint32_t pc) {
    uint32_t* const out = gpu::commandSpace(cursor.at, 12, pc);
    const uint32_t* const end = depthPart(material, lights, state, lightingEnableCommands(out, true), paramsAt);   // 0x003CBC1C
    cursor.at += 4 * uint32_t(end - out);
}

// The list the state keeps, called (0x003CC090). FIX (A): one that didn't fit is written there and then, but for the two words that
// end a list.
void callOwn(gpu::CommandCursor& cursor, const BchMaterialState& state, uint32_t pc) {
    if (state.longWords) {
        const uint32_t words = state.longWords - 2;
        std::memcpy(gpu::commandSpace(cursor.at, words, pc), state.longLights, 4 * words);
        cursor.at += 4 * words;
        record::tell_call(state.longLights);
    } else if (state.m0C) {
        cursor.call(state.m0C, 4 * state.m10);
    }
}

// The same, then where each light in use is now and which way it looks: those may change while the rest of the list still holds.
void callKept(gpu::CommandCursor& cursor, const BchMaterialState& state, const uint8_t* light, uint32_t pc) {
    callOwn(cursor, state, pc);
    for (uint32_t i = 0; i < kLights; ++i) {
        if (!isOn(light, i))
            continue;
        const uint8_t* const part = partOf(light, i);
        uint32_t* const out = gpu::commandSpace(cursor.at, 6, pc);
        out[0] = le32(part + 0x10);
        out[1] = (0x144 + (uint32_t(part[0]) << 4)) | 0x803F0000u;
        out[2] = le32(part + 0x14);
        out[3] = le32(part + 0x24);
        out[4] = le32(part + 0x28);
        out[5] = 0;
        cursor.at += 24;
        record::tell(positionOf(part));
        record::tell(spotOf(part));
    }
}

// What both ways end with: the lists the file has for the material (its parameters' +0xC8, its own +0x10) and for each of its three
// textures.
void callLists(const MaterialPlace& material, gpu::CommandCursor& cursor, const BchMaterialState& state, uint32_t paramsAt,
               uint32_t ownAt) {
    const Parameters p(material, paramsAt);
    callListAt(*p.file, plus(p.at, 0xC8), cursor, paramsAt);
    callListAt(material.file, plus(material.at, 0x10), cursor, ownAt);
    for (int k = 0; k < 3; ++k)
        callTextureList(state, k, cursor, ownAt);
}

}  // namespace

// 0x00564DA0. A color is a byte times a byte, its low eight bits dropped, so white times white is 254. The light's own fourth color
// is left as it is with bit 4 of the parameters' +0x06.
void colorLights(const MaterialPlace& material, LightBuffers& lights, const BchMaterialState& state) {
    const uint8_t switches = Parameters(material, 0x00564DC4).bytes[6];
    uint8_t* const row = rowOf(lights, state, switches & 0x10 ? 0x00564DD4 : 0x00564F14);
    uint8_t* const light = row + 4;
    const auto times = [](uint8_t a, uint8_t b) { return uint8_t(a * b >> 8); };
    // The state's five colors from +0x3C: what the material gives off by itself, then what it makes of each of a light's four.
    const uint8_t* const own = bytesOf(state.m24[6]);
    for (uint32_t i = 0; i < kLights; ++i) {
        if (!isOn(light, i))
            continue;
        uint8_t* const part = light + 4 + kLightBytes * i;
        const uint8_t* const from = row + 0x1B4 + 0x10 * i;
        for (uint32_t k = 0; k < 3; ++k) {
            part[0x07 + k] = times(from[k], bytesOf(state.m24[7])[k]);
            part[0x04 + k] = times(from[4 + k], bytesOf(state.m24[8])[k]);
            part[0x0A + k] = times(from[8 + k], bytesOf(state.m24[9])[k]);
            part[0x0D + k] = switches & 0x10 ? from[12 + k] : times(from[12 + k], bytesOf(state.m24[10])[k]);
        }
        part[2] = switches >> 5 & 1;
        part[3] = switches >> 6 & 1;
    }
    for (uint32_t k = 0; k < 3; ++k) {   // what is there with no light: the row's own color
        const uint32_t sum = own[k] + (uint32_t(bytesOf(state.m24[7])[k]) * row[0x234 + k] >> 8);
        light[k] = uint8_t(sum > 0xFF ? 0xFF : sum);
    }
}

// 0x005626C0
uint32_t* lightingCommands(const uint8_t* light, uint32_t* out, bool head) {
    const auto on = [&](uint32_t at) { return uint32_t(light[at] != 0); };
    const auto off = [&](uint32_t at) { return uint32_t(light[at] == 0); };
    uint32_t without = 0xFF04FFFFu | off(0x18F) << 16 | off(0x190) << 17 | off(0x185) << 19 | (7 * off(0x191)) << 20;
    uint32_t count = 0, numbers = 0;   // the lights in use, and each one's number, four bits each
    for (uint32_t i = 0; i < kLights; ++i) {
        if (!isOn(light, i))
            continue;
        without &= ~(on(0x17C + i) << i | on(0x16C + i) << (i + 8) | on(0x174 + i) << (i + 24));
        numbers |= i << (4 * count++);
    }
    if (head) {
        out = put(out, 0, 0x00200080);
        *out++ = 0;
        *out++ = 0;
    }
    out = put(out, count != 0, 0x000F008F);
    out = put(out, color(light), 0x000F01C0);
    out = put(out, count > 1 ? count - 1 : 0, 0x000F01C2);
    const uint32_t bump = light[0x187];
    uint32_t with = (on(0x189) | on(0x18A) | on(0x18B)) | uint32_t(light[0x185]) << 2 | uint32_t(light[0x184]) << 4;
    with |= on(0x189) << 16 | on(0x18A) << 17 | on(0x18C) << 18 | on(0x18B) << 19;
    with |= uint32_t(light[0x188]) << 22 | uint32_t(light[0x186]) << 24 | on(0x18E) << 27 | bump << 28;
    with |= uint32_t(bump && !light[0x18D]) << 30;
    out = put(out, with | 0x80000400u, 0x000F01C3);
    out = put(out, without, 0x000F01C4);
    out = put(out, count == 0, 0x000F01C6);
    if (record::told) {
        record::tell(record::LightingOn{count != 0});
        record::tell(record::LightAround{color10(light)});
        record::tell(record::LightCount{uint8_t(count ? count : 1)});
        record::LightingRule rule;
        albw_gfx::LightingConfig& c = rule.config;
        c.enable_shadow = on(0x189) || on(0x18A) || on(0x18B);
        c.enable_primary_alpha = light[0x185] & 1;
        c.enable_secondary_alpha = light[0x185] >> 1 & 1;
        c.config = light[0x184] & 0xF;
        c.shadow_primary = on(0x189);
        c.shadow_secondary = on(0x18A);
        c.shadow_invert = on(0x18C);
        c.shadow_alpha = on(0x18B);
        c.bump_selector = light[0x188] & 3;
        c.shadow_selector = light[0x186] & 3;
        c.clamp_highlights = on(0x18E);
        c.bump_mode = bump & 3;
        c.disable_bump_renorm = bump && !light[0x18D];
        c.disable_shadow = uint8_t(without);
        c.disable_spot_atten = uint8_t(without >> 8);
        c.disable_dist_atten = uint8_t(without >> 24);
        c.disable_lut_d0 = off(0x18F);
        c.disable_lut_d1 = off(0x190);
        c.disable_lut_fr = off(0x185);
        c.disable_lut_rr = c.disable_lut_rg = c.disable_lut_rb = off(0x191);
        record::tell(rule);
        record::LightOrder order;
        for (uint32_t i = 0; i < kLights; ++i)
            order.light[i] = numbers >> (4 * i) & 7;
        record::tell(order);
    }
    return put(out, numbers, 0x000F01D9);
}

// 0x00562930
uint32_t* lightsCommands(const uint8_t* light, uint32_t* out) {
    for (uint32_t i = 0; i < kLights; ++i)
        if (isOn(light, i))
            out = lightCommands(partOf(light, i), out);
    return out;
}

// 0x00562978
uint32_t* lightCommands(const uint8_t* part, uint32_t* out) {
    out = put(out, color(part + 0x0A), (0x140 + (uint32_t(part[0]) << 4)) | 0x80BF0000u);
    for (const uint32_t at : {0x0Du, 0x04u, 0x07u})
        *out++ = color(part + at);
    for (const uint32_t at : {0x10u, 0x14u, 0x24u, 0x28u})   // where it is, and which way it looks
        *out++ = le32(part + at);
    *out++ = 0;
    *out++ = part[0x18] | uint32_t(part[1] != 0) << 1 | uint32_t(part[2] != 0) << 2 | uint32_t(part[3] != 0) << 3;
    *out++ = le32(part + 0x1C);   // how it fades with distance
    *out++ = le32(part + 0x20);
    *out++ = 0;
    albw_gfx::LightSource s;
    s.specular0 = color10(part + 0x0A);
    s.specular1 = color10(part + 0x0D);
    s.diffuse = color10(part + 0x04);
    s.ambient = color10(part + 0x07);
    const record::LightPosition position = positionOf(part);
    const record::LightSpot spot = spotOf(part);
    std::memcpy(s.position, position.position, sizeof s.position);
    std::memcpy(s.spot, spot.spot, sizeof s.spot);
    s.directional = part[0x18] & 1;
    s.two_sided_diffuse = part[1] != 0;
    s.geometric_factor0 = part[2] != 0;
    s.geometric_factor1 = part[3] != 0;
    s.dist_atten_bias = le32(part + 0x1C);
    s.dist_atten_scale = le32(part + 0x20);
    record::tell(record::Light{part[0], s});
    return out;
}

// 0x0056497C. The format's word has the depth's bits in bits 24 to 30; with bit 31 the depth is the distance itself.
uint32_t* depthOffsetCommands(const LightBuffers& lights, uint32_t* out, float offset) {
    const uint32_t format = lights.m50, bits = format >> 24 & 0x7F;
    const float most = float(int32_t(albw_lsl(1, bits) - 1));   // the farthest depth the buffer can hold
    float moved;
    if (offset == 0.0f) {   // a NaN isn't
        record::tell(record::DepthOffset{format & 0x80000000u ? 0 : fromFloat24(format & 0x00FFFFFF)});
        return put(out, format & 0x80000000u ? 0 : format & 0x00FFFFFF, 0x000F004E);
    }
    if (!(format & 0x80000000u))
        moved = lights.m58 - (lights.m58 - lights.m5C) * offset * 128.0f / most;
    else if (bits == 0x18)
        moved = offset * 128.0f / 16777215.0f;
    else
        moved = offset / most;
    moved = albw_f32_canon(moved);
    record::tell(record::DepthOffset{moved});
    return put(out, float24(albw_f32_bits(moved)), 0x000F004E);
}

// 0x005655D0. With bit 7 of the state's flags its list holds. FIX (A): each of the two lists has room for 76 words, three lights'
// worth. A longer one runs on into the next list, here too; past the block they are in it would be over whatever comes next, so
// there the state keeps it whole.
void giveLights(const MaterialPlace& material, gpu::CommandCursor& cursor, BchMaterialState& state, LightBuffers& lights) {
    if (!(state.flags & 1)) {
        giveNoLights(material, cursor, state, lights, 0x00565870, 0x00565858);
        callLists(material, cursor, state, 0x00565898, 0x005658AC);
        return;
    }
    uint8_t* const light = rowOf(lights, state, 0x0056564C) + 4;
    giveLightTables(material, cursor, light);   // 0x00565A10
    if (state.flags & 0x80) {
        callKept(cursor, state, light, 0x0056567C);
        callLists(material, cursor, state, 0x00565898, 0x005658AC);
        return;
    }
    colorLights(material, lights, state);
    const uint8_t* const p = Parameters(material, 0x005656C4).bytes;
    for (uint32_t i = 0; i < 5; ++i)
        light[0x18D + i] = p[6] >> i & 1;
    light[0x184] = p[0xA4] & 0xF;
    light[0x185] = p[0xA5];
    light[0x187] = p[0xA6];
    light[0x188] = p[0xA7];

    uint32_t words[BchMaterialState::kLongestLights];
    record::tell_list_begins();
    uint32_t* out = lightsCommands(light, lightingCommands(light, words, true));
    out = depthPart(material, lights, state, out, 0x00565788);
    out = endCommands(padCommands(out, words), true);   // 0x003CC030
    const uint32_t which = state.m1C, count = uint32_t(out - words);
    if (which > 1 || !state.work[which])
        originalFaults(0x005627BC, "a material's state with no room for its lights: written near address 0");
    const bool fits = count <= state.workRoom[which];
    std::memcpy(fits ? state.work[which] : state.longLights, words, 4 * count);
    state.longWords = fits ? 0 : count;
    state.m10 = count;
    state.m0C = state.workAt[which];
    state.flags = uint16_t((state.flags & ~0x100u) | 0x80);
    record::tell_list_ends(fits ? record::Place(state.m0C) : record::Place(state.longLights));
    callOwn(cursor, state, 0x003CC244);
    callLists(material, cursor, state, 0x00565898, 0x005658AC);
}

// 0x00564C14
void giveKeptLights(const MaterialPlace& material, gpu::CommandCursor& cursor, const BchMaterialState& state,
                    const LightBuffers& lights) {
    if (state.flags & 1) {
        const uint8_t* const light = rowOf(lights, state, 0x00564C80) + 4;
        giveLightTables(material, cursor, light);   // 0x00565A10
        callKept(cursor, state, light, 0x00564CA8);
    } else {
        giveNoLights(material, cursor, state, lights, 0x00564D04, 0x00564CF0);
    }
    callLists(material, cursor, state, 0x00564D34, 0x00564D48);
}

}  // namespace display
}  // namespace albw
