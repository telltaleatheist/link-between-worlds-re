#include "combiner.h"

#include <algorithm>

namespace albw_gfx {

unsigned scale_multiplier(uint8_t code) { return code < 3 ? 1u << code : 1u; }

namespace {

int clamp255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

uint8_t channel(const Rgba& v, int i) { return i == 0 ? v.r : i == 1 ? v.g : i == 2 ? v.b : v.a; }

Rgba source_value(uint8_t code, const TevStage& s, const CombinerInputs& in, Rgba previous, Rgba buffer) {
    switch (code) {
        case kSrcPrimaryColor: return in.primary;
        case kSrcFragmentPrimary: return in.fragment_primary;
        case kSrcFragmentSecondary: return in.fragment_secondary;
        case kSrcTexture0: return in.texture[0];
        case kSrcTexture1: return in.texture[1];
        case kSrcTexture2: return in.texture[2];
        case kSrcTexture3: return in.texture[3];
        case kSrcPreviousBuffer: return buffer;
        case kSrcConstant: return s.constant;
        case kSrcPrevious: return previous;
        default: return Rgba();
    }
}

void color_operand(uint8_t op, const Rgba& v, uint8_t out[3]) {
    int ch;            // 0..2 one channel to all three, 3 alpha, -1 all three channels
    bool inv;
    switch (op) {
        case kColorOneMinusSrc: ch = -1; inv = true; break;
        case kColorAlpha: ch = 3; inv = false; break;
        case kColorOneMinusAlpha: ch = 3; inv = true; break;
        case kColorRed: ch = 0; inv = false; break;
        case kColorOneMinusRed: ch = 0; inv = true; break;
        case kColorGreen: ch = 1; inv = false; break;
        case kColorOneMinusGreen: ch = 1; inv = true; break;
        case kColorBlue: ch = 2; inv = false; break;
        case kColorOneMinusBlue: ch = 2; inv = true; break;
        default: ch = -1; inv = false; break;       // kColorSrc and the undefined codes
    }
    for (int i = 0; i < 3; i++) {
        uint8_t x = channel(v, ch < 0 ? i : ch);
        out[i] = inv ? (uint8_t)(255 - x) : x;
    }
}

uint8_t alpha_operand(uint8_t op, const Rgba& v) {
    static const int ch[8] = {3, 3, 0, 0, 1, 1, 2, 2};
    uint8_t x = channel(v, ch[op & 7]);
    return (op & 1) ? (uint8_t)(255 - x) : x;
}

}  // namespace

void combine_color(uint8_t op, const uint8_t a[3], const uint8_t b[3], const uint8_t c[3], uint8_t out[3]) {
    if (op == kOpDot3Rgb || op == kOpDot3Rgba) {
        // Each channel pair is taken as signed (x * 2 - 255, so 128 is a hair above zero), multiplied, and shifted down by 8 bits with
        // a round-half-up bias; the three are summed and clamped. C++ division truncates toward zero, as the rule is written.
        int sum = 0;
        for (int i = 0; i < 3; i++) sum += ((a[i] * 2 - 255) * (b[i] * 2 - 255) + 128) / 256;
        uint8_t v = (uint8_t)clamp255(sum);
        out[0] = out[1] = out[2] = v;
        return;
    }
    for (int i = 0; i < 3; i++) {
        int x = a[i], y = b[i], z = c[i], r;
        switch (op) {
            case kOpModulate: r = x * y / 255; break;
            case kOpAdd: r = std::min(255, x + y); break;
            case kOpAddSigned: r = clamp255(x + y - 128); break;
            case kOpInterpolate: r = (x * z + y * (255 - z)) / 255; break;
            case kOpSubtract: r = std::max(0, x - y); break;
            case kOpMultiplyAdd: r = std::min(255, (x * y + 255 * z) / 255); break;
            case kOpAddMultiply: r = std::min(255, x + y) * z / 255; break;
            default: r = x; break;               // kOpReplace and the undefined codes
        }
        out[i] = (uint8_t)r;
    }
}

uint8_t combine_alpha(uint8_t op, uint8_t a, uint8_t b, uint8_t c) {
    int x = a, y = b, z = c, r;
    switch (op) {
        case kOpModulate: r = x * y / 255; break;
        case kOpAdd: r = std::min(255, x + y); break;
        case kOpAddSigned: r = clamp255(x + y - 128); break;
        case kOpInterpolate: r = (x * z + y * (255 - z)) / 255; break;
        case kOpSubtract: r = std::max(0, x - y); break;
        case kOpMultiplyAdd: r = std::min(255, (x * y + 255 * z) / 255); break;
        case kOpAddMultiply: r = std::min(255, x + y) * z / 255; break;
        default: r = x; break;                   // kOpReplace, Dot3 and the undefined codes
    }
    return (uint8_t)r;
}

Rgba combine_stage(const TevStage& s, const CombinerInputs& in, Rgba previous, Rgba buffer) {
    uint8_t v[3][3];
    for (int k = 0; k < 3; k++) color_operand(s.color_operand[k], source_value(s.color_source[k] & 15, s, in, previous, buffer), v[k]);
    uint8_t rgb[3];
    combine_color(s.color_op, v[0], v[1], v[2], rgb);
    uint8_t alpha;
    if (s.color_op == kOpDot3Rgba) {
        alpha = rgb[0];       // the dot product itself, before the color scale; the alpha scale then applies to it
    } else {
        uint8_t av[3];
        for (int k = 0; k < 3; k++) av[k] = alpha_operand(s.alpha_operand[k], source_value(s.alpha_source[k] & 15, s, in, previous, buffer));
        alpha = combine_alpha(s.alpha_op, av[0], av[1], av[2]);
    }
    const unsigned cm = scale_multiplier(s.color_scale & 3), am = scale_multiplier(s.alpha_scale & 3);
    Rgba out;
    out.r = (uint8_t)std::min(255u, rgb[0] * cm);
    out.g = (uint8_t)std::min(255u, rgb[1] * cm);
    out.b = (uint8_t)std::min(255u, rgb[2] * cm);
    out.a = (uint8_t)std::min(255u, alpha * am);
    return out;
}

Rgba combine(const CombinerConfig& cfg, const CombinerInputs& in) {
    Rgba prev;                       // stage 0 reads zero as "previous"
    Rgba buffer = cfg.buffer_color;  // what the next stage reads
    Rgba pending = cfg.buffer_color; // the buffer including every update so far; the stage after next reads it
    for (int i = 0; i < 6; i++) {
        prev = combine_stage(cfg.stage[i], in, prev, buffer);
        buffer = pending;
        if (i < 4 && (cfg.buffer_update_color >> i & 1)) { pending.r = prev.r; pending.g = prev.g; pending.b = prev.b; }
        if (i < 4 && (cfg.buffer_update_alpha >> i & 1)) pending.a = prev.a;
    }
    return prev;
}

TevStage TevStage::from_words(const uint32_t w[5]) {
    TevStage s;
    for (int k = 0; k < 3; k++) {
        s.color_source[k] = (uint8_t)(w[0] >> (4 * k) & 15);
        s.alpha_source[k] = (uint8_t)(w[0] >> (16 + 4 * k) & 15);
        s.color_operand[k] = (uint8_t)(w[1] >> (4 * k) & 15);
    }
    s.alpha_operand[0] = (uint8_t)(w[1] >> 12 & 7);
    s.alpha_operand[1] = (uint8_t)(w[1] >> 16 & 7);
    s.alpha_operand[2] = (uint8_t)(w[1] >> 20 & 7);
    s.color_op = (uint8_t)(w[2] & 15);
    s.alpha_op = (uint8_t)(w[2] >> 16 & 15);
    s.constant.r = (uint8_t)w[3]; s.constant.g = (uint8_t)(w[3] >> 8); s.constant.b = (uint8_t)(w[3] >> 16); s.constant.a = (uint8_t)(w[3] >> 24);
    s.color_scale = (uint8_t)(w[4] & 3);
    s.alpha_scale = (uint8_t)(w[4] >> 16 & 3);
    return s;
}

void TevStage::to_words(uint32_t w[5]) const {
    w[0] = w[1] = 0;
    for (int k = 0; k < 3; k++) {
        w[0] |= (uint32_t)(color_source[k] & 15) << (4 * k) | (uint32_t)(alpha_source[k] & 15) << (16 + 4 * k);
        w[1] |= (uint32_t)(color_operand[k] & 15) << (4 * k);
    }
    w[1] |= (uint32_t)(alpha_operand[0] & 7) << 12 | (uint32_t)(alpha_operand[1] & 7) << 16 | (uint32_t)(alpha_operand[2] & 7) << 20;
    w[2] = (uint32_t)(color_op & 15) | (uint32_t)(alpha_op & 15) << 16;
    w[3] = (uint32_t)constant.r | (uint32_t)constant.g << 8 | (uint32_t)constant.b << 16 | (uint32_t)constant.a << 24;
    w[4] = (uint32_t)(color_scale & 3) | (uint32_t)(alpha_scale & 3) << 16;
}

CombinerConfig CombinerConfig::from_registers(const uint32_t words[6][5], uint32_t reg_e0, uint32_t reg_fd) {
    CombinerConfig c;
    for (int i = 0; i < 6; i++) c.stage[i] = TevStage::from_words(words[i]);
    c.buffer_update_color = (uint8_t)(reg_e0 >> 8 & 15);
    c.buffer_update_alpha = (uint8_t)(reg_e0 >> 12 & 15);
    c.buffer_color.r = (uint8_t)reg_fd; c.buffer_color.g = (uint8_t)(reg_fd >> 8); c.buffer_color.b = (uint8_t)(reg_fd >> 16); c.buffer_color.a = (uint8_t)(reg_fd >> 24);
    return c;
}

}  // namespace albw_gfx
