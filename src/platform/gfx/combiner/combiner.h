// The PICA200's texture combiner (the "TEV"), as exact integer math on one pixel: a CPU reference that every shader we write is
// checked against. No GPU code and no game wiring. The rules, their sources and where the sources disagree are in docs/combiner.md.
//
// The hardware runs six stages in order. Each stage picks three color and three alpha sources, turns each into a value with an
// operand (the value, one minus it, or one channel), combines the three with an operation, multiplies by 1, 2 or 4 and clamps to 255.
// A combiner buffer carries values past a stage: stages 0 to 3 may write their output to it, and a stage reads what earlier stages
// wrote, except the one stage just before it (see `combine`). All channels are 8 bits; there is no floating point anywhere.
//
// The structs mirror the GPU registers' fields so one config can later drive shader generation: per stage the registers at
// 0xC0 + 8 * n (stages 0 to 3: 0xC0, 0xC8, 0xD0, 0xD8) and 0xF0, 0xF8 (stages 4 and 5), five words each (sources, operands,
// operations, constant color, scales), plus 0xE0 (buffer update masks, bits 8-11 color and 12-15 alpha) and 0xFD (buffer color).
//
// The source and operand numbering and the buffer rule were taken from albw-native's native/render/render.c (GPL-2.0-or-later,
// credit spacestate1), which runs this stage chain in GLSL on floats; the integer arithmetic is worked out here and checked against
// the Azahar/Citra software rasterizer, read only.
#pragma once
#include <cstdint>

namespace albw_gfx {

struct Rgba {
    uint8_t r = 0, g = 0, b = 0, a = 0;
    bool operator==(const Rgba& o) const { return r == o.r && g == o.g && b == o.b && a == o.a; }
};

// Source codes (4 bits). 7 to 12 are not defined; they read as zero.
enum TevSource : uint8_t {
    kSrcPrimaryColor = 0,      // the interpolated vertex color
    kSrcFragmentPrimary = 1,   // fragment lighting's primary color
    kSrcFragmentSecondary = 2,
    kSrcTexture0 = 3, kSrcTexture1 = 4, kSrcTexture2 = 5, kSrcTexture3 = 6,
    kSrcPreviousBuffer = 13,   // the combiner buffer
    kSrcConstant = 14,         // this stage's own constant color
    kSrcPrevious = 15,         // the previous stage's output (zero for stage 0)
};

// Color operand codes (4 bits): the source's rgb, one minus rgb, or one channel to all three. 6, 7, 10, 11, 14 and 15 are not defined;
// they act as kColorSrc.
enum TevColorOperand : uint8_t {
    kColorSrc = 0, kColorOneMinusSrc = 1, kColorAlpha = 2, kColorOneMinusAlpha = 3,
    kColorRed = 4, kColorOneMinusRed = 5, kColorGreen = 8, kColorOneMinusGreen = 9, kColorBlue = 12, kColorOneMinusBlue = 13,
};

// Alpha operand codes (3 bits): alpha, red, green or blue of the source, or one minus it.
enum TevAlphaOperand : uint8_t {
    kAlphaSrc = 0, kAlphaOneMinusSrc = 1, kAlphaRed = 2, kAlphaOneMinusRed = 3,
    kAlphaGreen = 4, kAlphaOneMinusGreen = 5, kAlphaBlue = 6, kAlphaOneMinusBlue = 7,
};

// Operations (4 bits). 10 to 15 are not defined; they act as kOpReplace. In an alpha operation, Dot3 (6, 7) is not defined either and
// also acts as Replace; the alpha of a Dot3 comes from the color operation (kOpDot3Rgba).
enum TevOp : uint8_t {
    kOpReplace = 0,        // a
    kOpModulate = 1,       // a * b / 255
    kOpAdd = 2,            // min(a + b, 255)
    kOpAddSigned = 3,      // clamp(a + b - 128, 0, 255)
    kOpInterpolate = 4,    // (a * c + b * (255 - c)) / 255
    kOpSubtract = 5,       // max(a - b, 0)
    kOpDot3Rgb = 6,        // a scalar from the three channels, written to rgb
    kOpDot3Rgba = 7,       // the same scalar, written to rgb and to alpha
    kOpMultiplyAdd = 8,    // min((a * b + 255 * c) / 255, 255)
    kOpAddMultiply = 9,    // min(a + b, 255) * c / 255
};

struct TevStage {
    uint8_t color_source[3] = {kSrcPrevious, 0, 0};   // registers: word 0 bits 0-3, 4-7, 8-11
    uint8_t alpha_source[3] = {kSrcPrevious, 0, 0};   // word 0 bits 16-19, 20-23, 24-27
    uint8_t color_operand[3] = {0, 0, 0};             // word 1 bits 0-3, 4-7, 8-11
    uint8_t alpha_operand[3] = {0, 0, 0};             // word 1 bits 12-14, 16-18, 20-22
    uint8_t color_op = kOpReplace;                    // word 2 bits 0-3
    uint8_t alpha_op = kOpReplace;                    // word 2 bits 16-19
    Rgba constant;                                    // word 3: r bits 0-7, g 8-15, b 16-23, a 24-31
    uint8_t color_scale = 0;                          // word 4 bits 0-1: the multiplier is 1 << scale (0, 1, 2); 3 acts as 1
    uint8_t alpha_scale = 0;                          // word 4 bits 16-17

    // The five register words of this stage (sources, operands, operations, constant, scales). Fields the registers do not carry
    // (bits above those listed) are zero.
    static TevStage from_words(const uint32_t w[5]);
    void to_words(uint32_t w[5]) const;
};

struct CombinerConfig {
    TevStage stage[6];
    uint8_t buffer_update_color = 0;   // bit n (0 to 3): stage n writes its rgb to the buffer (register 0xE0 bits 8-11)
    uint8_t buffer_update_alpha = 0;   // bit n: stage n writes its alpha to the buffer (0xE0 bits 12-15)
    Rgba buffer_color;                 // the buffer's initial color (register 0xFD: r bits 0-7, g, b, a bits 24-31)

    // From the raw registers: words[n] is stage n's five words (stage 4 is 0xF0, stage 5 is 0xF8), reg_e0 and reg_fd as written.
    static CombinerConfig from_registers(const uint32_t words[6][5], uint32_t reg_e0, uint32_t reg_fd);
};

struct CombinerInputs {
    Rgba primary;              // the vertex color
    Rgba fragment_primary;     // fragment lighting
    Rgba fragment_secondary;
    Rgba texture[4];
};

// One stage on its own. `previous` is the previous stage's output, `buffer` what the stage reads from the combiner buffer. The color
// path and the alpha path are separate except for Dot3 with alpha (kOpDot3Rgba), whose alpha is the dot product.
Rgba combine_stage(const TevStage& s, const CombinerInputs& in, Rgba previous, Rgba buffer);

// The whole chain: the output of stage 5, as the framebuffer receives it before blending. The buffer a stage reads is the one as
// it stood before the previous stage updated it, so a stage's update is first seen two stages later; stage 0 and stage 1 both read
// the initial buffer color. Stage 0's `previous` is zero.
Rgba combine(const CombinerConfig& cfg, const CombinerInputs& in);

// The pieces, exposed so a test can work each rule on its own.
void combine_color(uint8_t op, const uint8_t a[3], const uint8_t b[3], const uint8_t c[3], uint8_t out[3]);
uint8_t combine_alpha(uint8_t op, uint8_t a, uint8_t b, uint8_t c);
unsigned scale_multiplier(uint8_t scale_code);

}  // namespace albw_gfx
