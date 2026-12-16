// The PICA200's per-pixel fragment lighting as a CPU reference: up to eight lights, the lookup tables with their inputs, signed and
// absolute indexing and interpolation, spotlight and distance attenuation, two-sided lighting, clamped highlights, shadows and the
// bump modes. No GPU code and no game wiring: a pure function from the registers' contents and one fragment to the two colors
// (primary and secondary) the texture combiner takes as "fragment lighting" sources. docs/lighting.md has every rule, its source and
// the places the sources disagree.
//
// The structs mirror the registers (the block at 0x140 to 0x1FF, `LightingConfig::from_registers`) so a config can later drive shader
// generation. The arithmetic is in 32-bit floats, as the sources it was checked against do it; where the console works in fixed
// point is not known (docs/lighting.md, hardware question 1).
//
// The rules were checked against albw-native's native/render/fraglight.c (GPL-2.0-or-later, credit spacestate1), which runs the same
// light loop in GLSL, and written from the Azahar/Citra software rasterizer's lighting code, read only.
#pragma once
#include <cstdint>

#include "../combiner/combiner.h"

namespace albw_gfx {

struct Vec3f {
    float x = 0, y = 0, z = 0;
};

// Lookup tables, by the id the hardware gives them (register 0x1C5 bits 8-12). Distribution 0 and 1, fresnel, reflect blue, green
// and red, then the spotlight tables 8 + light and the distance attenuation tables 16 + light.
enum LutId : uint8_t {
    kLutD0 = 0, kLutD1 = 1, kLutFresnel = 3, kLutReflectB = 4, kLutReflectG = 5, kLutReflectR = 6, kLutSpot = 8, kLutDistance = 16,
};
// The seven tables a light's inputs, scales and absolute bits are set for, in register order.
enum LutSlot : uint8_t { kSlotD0 = 0, kSlotD1 = 1, kSlotSpot = 2, kSlotFresnel = 3, kSlotReflectB = 4, kSlotReflectG = 5, kSlotReflectR = 6 };

// What a table is indexed by (3 bits).
enum LutInput : uint8_t {
    kInNH = 0,   // normal . half vector
    kInVH = 1,   // view . half vector
    kInNV = 2,   // normal . view
    kInLN = 3,   // light . normal
    kInSP = 4,   // light . (inverse) spotlight direction
    kInCP = 5,   // half vector's part across the normal . tangent (only in configuration 8)
};

enum BumpMode : uint8_t { kBumpNone = 0, kBumpNormalMap = 1, kBumpTangentMap = 2 };

// The configuration number (register 0x1C3 bits 4-7) says which tables exist; the others are ignored. 7 is not a valid number.
enum LightingConfigId : uint8_t { kLightConfig0 = 0, kLightConfig1, kLightConfig2, kLightConfig3, kLightConfig4, kLightConfig5, kLightConfig6, kLightConfig8 = 8 };

struct Color10 {   // a light color word: three 10-bit fields, 255 meaning 1.0 (so up to 1023 / 255)
    uint16_t r = 0, g = 0, b = 0;
    static Color10 from_word(uint32_t w) { Color10 c; c.r = (uint16_t)(w >> 20 & 0x3FF); c.g = (uint16_t)(w >> 10 & 0x3FF); c.b = (uint16_t)(w & 0x3FF); return c; }
    uint32_t to_word() const { return (uint32_t)(r & 0x3FF) << 20 | (uint32_t)(g & 0x3FF) << 10 | (uint32_t)(b & 0x3FF); }
};

struct LightSource {          // the sixteen words at 0x140 + 0x10 * n
    Color10 specular0, specular1, diffuse, ambient;     // words 0 to 3
    uint16_t position[3] = {0, 0, 0};                   // words 4, 5: 16-bit floats (1 sign, 5 exponent, 10 mantissa bits)
    int16_t spot[3] = {0, 0, 0};                        // words 6, 7: the inverse spotlight direction, 13-bit signed, 2047 = 1.0
    bool directional = false;                           // word 9 bit 0: the position is a direction
    bool two_sided_diffuse = false;                     // bit 1: use |L.N| instead of max(L.N, 0)
    bool geometric_factor0 = false, geometric_factor1 = false;   // bits 2, 3
    uint32_t dist_atten_bias = 0, dist_atten_scale = 0; // words 10, 11: 20-bit floats (1 sign, 7 exponent, 12 mantissa bits)
};

struct LightingConfig {
    LightSource light[8];
    Color10 global_ambient;           // 0x1C0
    uint8_t max_light_index = 0;      // 0x1C2: the number of lights minus one (0 to 7)
    // 0x1C3
    bool enable_shadow = false, enable_primary_alpha = false, enable_secondary_alpha = false;
    uint8_t config = kLightConfig0;
    bool shadow_primary = false, shadow_secondary = false, shadow_invert = false, shadow_alpha = false;
    uint8_t bump_selector = 0, shadow_selector = 0;     // which texture (0 to 3)
    bool clamp_highlights = false;
    uint8_t bump_mode = kBumpNone;
    bool disable_bump_renorm = false;
    // 0x1C4
    uint8_t disable_shadow = 0, disable_spot_atten = 0, disable_dist_atten = 0;   // one bit per light
    bool disable_lut_d0 = false, disable_lut_d1 = false, disable_lut_fr = false, disable_lut_rr = false, disable_lut_rg = false, disable_lut_rb = false;
    // 0x1D0 to 0x1D2, by LutSlot
    bool absolute_input[7] = {true, true, true, true, true, true, true};   // the register holds the opposite bit ("disable")
    uint8_t input[7] = {0, 0, 0, 0, 0, 0, 0};
    uint8_t scale[7] = {0, 0, 0, 0, 0, 0, 0};          // 0 x1, 1 x2, 2 x4, 3 x8, 6 x1/4, 7 x1/2; 4 and 5 give 0
    uint8_t light_enable[8] = {0, 1, 2, 3, 4, 5, 6, 7};   // 0x1D9: slot n uses light light_enable[n]

    // From the registers 0x140 to 0x1FF: regs[0] is register 0x140 (0xC0 words).
    static LightingConfig from_registers(const uint32_t regs[0xC0]);
};

// The 24 tables of 256 entries, as the registers carry them: bits 0-11 the value (0 to 4095 = 0.0 to 1.0), bits 12-22 the size of the
// step to the next entry (0 to 2047 = 0.0 to 1.0) and bit 23 its sign.
struct LightingLuts {
    uint32_t entry[24][256] = {};
    // The effect of writing `count` words to the data registers 0x1C8 to 0x1CF after setting 0x1C5 (index in bits 0-7, table in 8-12).
    void write(uint32_t config_word, const uint32_t* words, unsigned count);
};

struct Fragment {
    float quaternion[4] = {0, 0, 0, 1};   // x, y, z, w: rotates the surface's own frame into view space; unit length
    Vec3f view;                           // from the fragment to the eye, view space, not normalized
    Rgba texture[4];                      // the texels bump and shadow read
};

struct LightingResult { Rgba primary, secondary; };

LightingResult light(const LightingConfig& cfg, const LightingLuts& luts, const Fragment& frag);

// The pieces, exposed so a test can work each rule on its own.
float f16_to_float(uint32_t raw);            // 1 sign, 5 exponent, 10 mantissa bits
float f20_to_float(uint32_t raw);            // 1 sign, 7 exponent, 12 mantissa bits
float lut_scale_value(uint8_t code);
// A table entry's value and step.
float lut_entry_value(uint32_t entry);
float lut_entry_step(uint32_t entry);
// x (a dot product) to a table position: absolute tables take |x| (or max(x, 0) when the light is not two-sided) times 256; signed
// tables take x times 128, floor, clamped to -128..127, stored as two's complement.
void lut_position(bool absolute, bool two_sided, float x, uint8_t* index, float* fraction);
// value + step * fraction at that position (the scale is applied by the caller).
float lut_sample(const uint32_t entries[256], bool absolute, bool two_sided, float x);

}  // namespace albw_gfx
