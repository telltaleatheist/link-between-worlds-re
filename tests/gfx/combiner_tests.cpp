// Tests of the texture combiner reference (src/platform/gfx/combiner). Every expected value is worked out by hand in the comments
// from the rules in combiner.h and docs/combiner.md (integer division truncates; "x / 255" means floor). No game bytes.
#include <cstdio>
#include <cstring>

#include "../../src/platform/gfx/combiner/combiner.h"
#include "../native/quiet_faults.h"

using namespace albw_gfx;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

static Rgba px(int r, int g, int b, int a) { Rgba p; p.r = (uint8_t)r; p.g = (uint8_t)g; p.b = (uint8_t)b; p.a = (uint8_t)a; return p; }

// A chain whose stage 0 is `s` and whose stages 1 to 5 pass the previous result on.
static CombinerConfig chain(const TevStage& s) {
    CombinerConfig c;
    c.stage[0] = s;
    return c;
}

// Stage 0 with the three color sources and the three alpha sources set to textures 0, 1 and 2.
static TevStage three_textures(uint8_t color_op, uint8_t alpha_op) {
    TevStage s;
    for (int k = 0; k < 3; k++) { s.color_source[k] = (uint8_t)(kSrcTexture0 + k); s.alpha_source[k] = (uint8_t)(kSrcTexture0 + k); }
    s.color_op = color_op;
    s.alpha_op = alpha_op;
    return s;
}

static CombinerInputs tex(Rgba t0, Rgba t1, Rgba t2) {
    CombinerInputs in;
    in.texture[0] = t0; in.texture[1] = t1; in.texture[2] = t2;
    return in;
}

// One color-op result for the rgb of three textures (alpha untouched: alpha_op replace of texture 0's alpha).
static Rgba color_run(uint8_t op, Rgba a, Rgba b, Rgba c) {
    return combine(chain(three_textures(op, kOpReplace)), tex(a, b, c));
}
// One alpha-op result for the alphas of three textures.
static uint8_t alpha_run(uint8_t op, int a, int b, int c) {
    return combine(chain(three_textures(kOpReplace, op)), tex(px(0, 0, 0, a), px(0, 0, 0, b), px(0, 0, 0, c))).a;
}

// Replace is a; Modulate is a * b / 255: 128 * 128 = 16384, / 255 = 64.25 -> 64; 255 * 255 / 255 = 255; 1 * 1 / 255 = 0 (truncated, not
// rounded); 255 * 254 / 255 = 254; 200 * 100 = 20000 / 255 = 78.4 -> 78. Each channel on its own.
static void test_cb_replace_modulate() {
    Rgba z = px(0, 0, 0, 0);
    CHECK(color_run(kOpReplace, px(11, 22, 33, 44), px(99, 99, 99, 99), px(77, 77, 77, 77)) == px(11, 22, 33, 44), "replace gives the first (alpha from texture 0)");
    CHECK(color_run(kOpModulate, px(128, 255, 1, 0), px(128, 255, 1, 0), z).r == 64, "128 * 128 / 255 = 64");
    CHECK(color_run(kOpModulate, px(128, 255, 1, 0), px(128, 255, 1, 0), z).g == 255, "255 * 255 / 255 = 255");
    CHECK(color_run(kOpModulate, px(128, 255, 1, 0), px(128, 255, 1, 0), z).b == 0, "1 * 1 / 255 = 0: truncated");
    CHECK(color_run(kOpModulate, px(255, 200, 0, 0), px(254, 100, 255, 0), z) == px(254, 78, 0, 0), "255 * 254 -> 254; 200 * 100 -> 78; 0 * 255 -> 0");
    CHECK(color_run(kOpModulate, px(200, 0, 0, 0), px(200, 0, 0, 0), z).r == 156, "200 * 200 = 40000 / 255 = 156.9: truncated to 156, not rounded to 157");
    CHECK(alpha_run(kOpModulate, 200, 200, 0) == 156, "alpha: the same, 156");
    CHECK(alpha_run(kOpModulate, 128, 128, 0) == 64 && alpha_run(kOpModulate, 255, 255, 0) == 255 && alpha_run(kOpModulate, 1, 1, 0) == 0, "alpha: the same three edges");
    CHECK(alpha_run(kOpReplace, 77, 5, 5) == 77, "alpha replace");
}

// Add clamps at 255: 200 + 100 = 300 -> 255; 100 + 100 = 200; 255 + 0 = 255; 0 + 0 = 0. AddSigned is a + b - 128 clamped to 0..255:
// 128 + 128 - 128 = 128; 10 + 10 - 128 < 0 -> 0; 255 + 255 - 128 = 382 -> 255; 200 + 1 - 128 = 73; 128 + 127 = 255 - 128 = 127.
// Subtract is max(a - b, 0): 100 - 30 = 70; 30 - 100 -> 0; 255 - 255 = 0.
static void test_cb_add_signed_subtract() {
    Rgba z = px(0, 0, 0, 0);
    CHECK(color_run(kOpAdd, px(200, 100, 255, 0), px(100, 100, 0, 0), z) == px(255, 200, 255, 0), "add clamps at 255");
    CHECK(color_run(kOpAddSigned, px(128, 10, 255, 0), px(128, 10, 255, 0), z) == px(128, 0, 255, 0), "add-signed: 128, below zero, above 255");
    CHECK(color_run(kOpAddSigned, px(200, 128, 0, 0), px(1, 127, 0, 0), z) == px(73, 127, 0, 0), "add-signed: 73 and 127");
    CHECK(color_run(kOpSubtract, px(100, 30, 255, 0), px(30, 100, 255, 0), z) == px(70, 0, 0, 0), "subtract clamps at 0");
    CHECK(alpha_run(kOpAdd, 200, 100, 0) == 255 && alpha_run(kOpAdd, 100, 100, 0) == 200, "alpha add");
    CHECK(alpha_run(kOpAddSigned, 128, 128, 0) == 128 && alpha_run(kOpAddSigned, 10, 10, 0) == 0 && alpha_run(kOpAddSigned, 255, 255, 0) == 255, "alpha add-signed");
    CHECK(alpha_run(kOpSubtract, 100, 30, 0) == 70 && alpha_run(kOpSubtract, 30, 100, 0) == 0, "alpha subtract");
}

// Interpolate is (a * c + b * (255 - c)) / 255. a = 200, b = 100, c = 128: (25600 + 100 * 127 = 12700) = 38300 / 255 = 150.2 -> 150.
// c = 0: 100 * 255 / 255 = 100 (b exactly); c = 255: a exactly. c = 1: (200 + 100 * 254) = 25600 / 255 = 100.4 -> 100.
// a = 255, b = 0, c = 128: 255 * 128 / 255 = 128.
// MultiplyAdd is min((a * b + 255 * c) / 255, 255): a = b = 128, c = 100: (16384 + 25500) = 41884 / 255 = 164.25 -> 164;
// 255, 255, 255: (65025 + 65025) / 255 = 510 -> 255; a = b = 0, c = 1: 255 / 255 = 1; a = b = 1, c = 0: 1 / 255 = 0.
// AddMultiply is min(a + b, 255) * c / 255: 100, 100, 128: 200 * 128 = 25600 / 255 = 100.4 -> 100; 200, 200, 255: 255 * 255 / 255 = 255;
// 1, 0, 255: 255 / 255 = 1; 255, 255, 1: 255 / 255 = 1; 255, 255, 0: 0.
static void test_cb_interpolate_madd_addmul() {
    CHECK(color_run(kOpInterpolate, px(200, 200, 200, 0), px(100, 100, 100, 0), px(128, 0, 255, 0)) == px(150, 100, 200, 0), "interpolate: 150, b at c = 0, a at c = 255");
    CHECK(color_run(kOpInterpolate, px(200, 255, 0, 0), px(100, 0, 0, 0), px(1, 128, 0, 0)) == px(100, 128, 0, 0), "interpolate: c = 1 gives 100; 255 at 128 gives 128; 0 and 0");
    CHECK(color_run(kOpMultiplyAdd, px(128, 255, 0, 0), px(128, 255, 0, 0), px(100, 255, 1, 0)) == px(164, 255, 1, 0), "multiply-add: 164, clamped 255, 1");
    CHECK(color_run(kOpMultiplyAdd, px(1, 0, 0, 0), px(1, 0, 0, 0), px(0, 0, 0, 0)).r == 0, "multiply-add: 1 * 1 + 0 = 1 / 255 = 0");
    CHECK(color_run(kOpAddMultiply, px(100, 200, 1, 255), px(100, 200, 0, 255), px(128, 255, 255, 1)) == px(100, 255, 1, 255), "add-multiply: 100, 255, 1 (alpha is texture 0's)");
    CHECK(color_run(kOpAddMultiply, px(255, 255, 0, 0), px(255, 0, 0, 0), px(1, 0, 255, 0)) == px(1, 0, 0, 0), "add-multiply: 255 * 1 / 255 = 1; 255 * 0; 0 * 255");
    // a = 200, b = 0, c = 200: 40000 / 255 = 156.9 -> 156 (truncated); a = 127, b = 1, c = 128 for multiply-add: 127 + 255 * 128 = 32767 / 255 = 128.5 -> 128.
    CHECK(color_run(kOpInterpolate, px(200, 0, 0, 0), px(0, 0, 0, 0), px(200, 0, 0, 0)).r == 156 && alpha_run(kOpInterpolate, 200, 0, 200) == 156, "interpolate truncates: 156");
    CHECK(color_run(kOpMultiplyAdd, px(127, 0, 0, 0), px(1, 0, 0, 0), px(128, 0, 0, 0)).r == 128 && alpha_run(kOpMultiplyAdd, 127, 1, 128) == 128, "multiply-add: 32767 / 255 = 128");
    CHECK(alpha_run(kOpInterpolate, 200, 100, 128) == 150 && alpha_run(kOpInterpolate, 200, 100, 0) == 100 && alpha_run(kOpInterpolate, 200, 100, 255) == 200, "alpha interpolate");
    CHECK(alpha_run(kOpMultiplyAdd, 128, 128, 100) == 164 && alpha_run(kOpMultiplyAdd, 255, 255, 255) == 255, "alpha multiply-add");
    CHECK(alpha_run(kOpAddMultiply, 100, 100, 128) == 100 && alpha_run(kOpAddMultiply, 200, 200, 255) == 255, "alpha add-multiply");
}

// Dot3: each channel pair is (2a - 255) * (2b - 255), + 128, / 256 (truncated toward zero), the three summed, clamped 0..255.
// (255,255,255) . (255,255,255): (255 * 255 + 128) / 256 = 65153 / 256 = 254 each, 762 -> 255. (128,128,128) . same: (1 + 128) / 256 = 0.
// (200,128,128) . (200,128,128): 145 * 145 = 21025 + 128 = 21153 / 256 = 82; the others 0 -> 82.
// (255,128,128) . (0,128,128): -255 * 255 = -65025 + 128 = -64897 / 256 = -253 (toward zero); +0 +0 -> -253 -> 0.
// (255,100,128) . (255,128,128): 254; (-55 * 1 + 128) = 73 / 256 = 0; 0 -> 254.
static void test_cb_dot3() {
    Rgba z = px(0, 0, 0, 0);
    Rgba r = color_run(kOpDot3Rgb, px(255, 255, 255, 9), px(255, 255, 255, 9), z);
    CHECK(r == px(255, 255, 255, 9), "dot3 of white with white is 255 in all three; alpha comes from the alpha path");
    CHECK(color_run(kOpDot3Rgb, px(128, 128, 128, 0), px(128, 128, 128, 0), z) == px(0, 0, 0, 0), "dot3 of mid-grey is 0");
    CHECK(color_run(kOpDot3Rgb, px(200, 128, 128, 0), px(200, 128, 128, 0), z) == px(82, 82, 82, 0), "dot3 = 82");
    CHECK(color_run(kOpDot3Rgb, px(255, 128, 128, 0), px(0, 128, 128, 0), z) == px(0, 0, 0, 0), "negative sums clamp to 0");
    CHECK(color_run(kOpDot3Rgb, px(255, 100, 128, 0), px(255, 128, 128, 0), z) == px(254, 254, 254, 0), "a small positive term truncates to 0, not 1");
    // (130,128,128) . (255,128,128): 5 * 255 = 1275 + 128 = 1403 / 256 = 5 (without the bias it would be 4); the others (1 + 128) / 256 = 0.
    CHECK(color_run(kOpDot3Rgb, px(130, 128, 128, 0), px(255, 128, 128, 0), z) == px(5, 5, 5, 0), "the +128 bias rounds the product: 5, not 4");
    // Dot3Rgba writes the scalar to alpha too, ignoring the alpha path; the alpha scale applies to the unscaled scalar.
    TevStage s = three_textures(kOpDot3Rgba, kOpReplace);
    s.alpha_source[0] = kSrcConstant; s.constant = px(0, 0, 0, 77);
    s.color_scale = 2; s.alpha_scale = 1;           // color x4, alpha x2
    Rgba out = combine(chain(s), tex(px(200, 128, 128, 0), px(200, 128, 128, 0), z));
    CHECK(out == px(255, 255, 255, 164), "dot3 rgba: 82 x 4 clamps to 255; alpha is 82 x 2 = 164 (the scalar, not the constant 77)");
    s.color_op = kOpDot3Rgb;
    out = combine(chain(s), tex(px(200, 128, 128, 0), px(200, 128, 128, 0), z));
    CHECK(out == px(255, 255, 255, 154), "dot3 rgb leaves alpha to the alpha path: 77 x 2 = 154");
    CHECK(combine_alpha(kOpDot3Rgb, 10, 20, 30) == 10 && combine_alpha(kOpDot3Rgba, 10, 20, 30) == 10, "dot3 in an alpha operation acts as replace");
}

// Operands, on texture 0 = (10,20,30,40): rgb, 1 - rgb = (245,235,225), alpha 40 x3, 1 - alpha 215 x3, red 10, 1 - red 245,
// green 20, 1 - green 235, blue 30, 1 - blue 225. The undefined codes (6, 7, 10, 11, 14, 15) act as plain rgb.
static void test_cb_operands() {
    const Rgba t = px(10, 20, 30, 40);
    struct { int op; Rgba want; } cases[] = {
        {kColorSrc, px(10, 20, 30, 40)}, {kColorOneMinusSrc, px(245, 235, 225, 40)}, {kColorAlpha, px(40, 40, 40, 40)},
        {kColorOneMinusAlpha, px(215, 215, 215, 40)}, {kColorRed, px(10, 10, 10, 40)}, {kColorOneMinusRed, px(245, 245, 245, 40)},
        {kColorGreen, px(20, 20, 20, 40)}, {kColorOneMinusGreen, px(235, 235, 235, 40)}, {kColorBlue, px(30, 30, 30, 40)},
        {kColorOneMinusBlue, px(225, 225, 225, 40)}, {6, px(10, 20, 30, 40)}, {7, px(10, 20, 30, 40)}, {10, px(10, 20, 30, 40)},
        {11, px(10, 20, 30, 40)}, {14, px(10, 20, 30, 40)}, {15, px(10, 20, 30, 40)},
    };
    for (auto& c : cases) {
        TevStage s;
        s.color_source[0] = kSrcTexture0; s.color_operand[0] = (uint8_t)c.op;
        s.alpha_source[0] = kSrcTexture0;
        char what[64]; snprintf(what, sizeof what, "color operand %d", c.op);
        CHECK(combine(chain(s), tex(t, t, t)) == c.want, what);
    }
    const uint8_t want_a[8] = {40, 215, 10, 245, 20, 235, 30, 225};
    for (int op = 0; op < 8; op++) {
        TevStage s;
        s.alpha_source[0] = kSrcTexture0; s.alpha_operand[0] = (uint8_t)op;
        char what[64]; snprintf(what, sizeof what, "alpha operand %d", op);
        CHECK(combine(chain(s), tex(t, t, t)).a == want_a[op], what);
    }
}

// Sources: each one picks its own input. Stage 0's previous is zero; stage 1's previous is stage 0's output; an undefined code reads zero.
static void test_cb_sources() {
    CombinerInputs in;
    in.primary = px(1, 1, 1, 1); in.fragment_primary = px(2, 2, 2, 2); in.fragment_secondary = px(3, 3, 3, 3);
    in.texture[0] = px(4, 4, 4, 4); in.texture[1] = px(5, 5, 5, 5); in.texture[2] = px(6, 6, 6, 6); in.texture[3] = px(7, 7, 7, 7);
    struct { int src; int want; } cases[] = {
        {kSrcPrimaryColor, 1}, {kSrcFragmentPrimary, 2}, {kSrcFragmentSecondary, 3}, {kSrcTexture0, 4}, {kSrcTexture1, 5},
        {kSrcTexture2, 6}, {kSrcTexture3, 7}, {kSrcPreviousBuffer, 8}, {kSrcConstant, 9}, {kSrcPrevious, 0}, {7, 0}, {9, 0}, {12, 0},
    };
    for (auto& c : cases) {
        CombinerConfig cfg;
        cfg.buffer_color = px(8, 8, 8, 8);
        cfg.stage[0].color_source[0] = cfg.stage[0].alpha_source[0] = (uint8_t)c.src;
        cfg.stage[0].constant = px(9, 9, 9, 9);
        char what[64]; snprintf(what, sizeof what, "source %d", c.src);
        CHECK(combine(cfg, in) == px(c.want, c.want, c.want, c.want), what);
    }
    // Stage 1 sees stage 0's output as previous; stages 2 to 5 pass it on.
    CombinerConfig cfg;
    cfg.stage[0].color_source[0] = cfg.stage[0].alpha_source[0] = kSrcTexture1;
    cfg.stage[1].color_op = kOpAdd; cfg.stage[1].alpha_op = kOpAdd;
    cfg.stage[1].color_source[0] = cfg.stage[1].alpha_source[0] = kSrcPrevious;
    cfg.stage[1].color_source[1] = cfg.stage[1].alpha_source[1] = kSrcTexture3;
    CHECK(combine(cfg, in) == px(12, 12, 12, 12), "stage 1: previous (5) + texture 3 (7)");
    // Each stage's constant is its own: stage 1 reads its constant, not stage 0's.
    CombinerConfig k;
    k.stage[0].constant = px(50, 50, 50, 50);
    k.stage[1].constant = px(60, 70, 80, 90);
    k.stage[1].color_source[0] = k.stage[1].alpha_source[0] = kSrcConstant;
    CHECK(combine(k, in) == px(60, 70, 80, 90), "a stage's constant is its own");
}

// Scales: 1 << code for codes 0..2, clamped to 255 after the combine; code 3 is x1. 100 x2 = 200; 200 x2 = 400 -> 255; 60 x4 = 240;
// 64 x4 = 256 -> 255; 100 x4 -> 255; 0 stays 0. The alpha scale is separate from the color scale.
static void test_cb_scales() {
    struct { int code; int in; int want; } cases[] = {
        {0, 100, 100}, {1, 100, 200}, {1, 200, 255}, {1, 127, 254}, {1, 128, 255}, {2, 60, 240}, {2, 63, 252}, {2, 64, 255}, {2, 100, 255}, {2, 0, 0}, {3, 100, 100},
    };
    for (auto& c : cases) {
        TevStage s;
        s.color_source[0] = s.alpha_source[0] = kSrcConstant;
        s.constant = px(c.in, c.in, c.in, 7);
        s.color_scale = (uint8_t)c.code;
        char what[64]; snprintf(what, sizeof what, "color scale code %d of %d", c.code, c.in);
        Rgba out = combine(chain(s), CombinerInputs());
        CHECK(out == px(c.want, c.want, c.want, 7), what);
        TevStage a = s;
        a.color_scale = 0; a.alpha_scale = (uint8_t)c.code; a.constant = px(7, 7, 7, c.in);
        snprintf(what, sizeof what, "alpha scale code %d of %d", c.code, c.in);
        out = combine(chain(a), CombinerInputs());
        CHECK(out == px(7, 7, 7, c.want), what);
    }
    CHECK(scale_multiplier(0) == 1 && scale_multiplier(1) == 2 && scale_multiplier(2) == 4 && scale_multiplier(3) == 1, "multipliers");
    // The scale applies after the combine: modulate 128 * 128 / 255 = 64, x4 = 256 -> 255; add 100 + 100 = 200, x2 = 400 -> 255; subtract 30 - 20 = 10, x4 = 40.
    TevStage m = three_textures(kOpModulate, kOpReplace); m.color_scale = 2;
    CHECK(combine(chain(m), tex(px(128, 0, 0, 0), px(128, 0, 0, 0), px(0, 0, 0, 0))).r == 255, "scaled after the multiply");
    TevStage sb = three_textures(kOpSubtract, kOpReplace); sb.color_scale = 2;
    CHECK(combine(chain(sb), tex(px(30, 0, 0, 0), px(20, 0, 0, 0), px(0, 0, 0, 0))).r == 40, "subtract then x4");
}

// The buffer. All stages replace by default; a stage reading kSrcPreviousBuffer sees the buffer as it stood two stages back: stage 0 and
// stage 1 both see the initial color; stage 2 sees stage 0's update; stage 5 sees stage 3's. Stages 4 and 5 cannot update it.
static CombinerConfig const_stage(CombinerConfig c, int i, Rgba k) {
    c.stage[i].color_source[0] = c.stage[i].alpha_source[0] = kSrcConstant;
    c.stage[i].constant = k;
    return c;
}
static CombinerConfig reads_buffer(CombinerConfig c, int i) {
    c.stage[i].color_source[0] = c.stage[i].alpha_source[0] = kSrcPreviousBuffer;
    return c;
}
static void test_cb_buffer() {
    const Rgba init = px(10, 20, 30, 40), A = px(100, 101, 102, 103), B = px(110, 111, 112, 113), C = px(120, 121, 122, 123), E = px(130, 131, 132, 133);
    CombinerConfig c;
    c.buffer_color = init;
    // Stage 0 reads the initial buffer.
    CHECK(combine(reads_buffer(c, 0), CombinerInputs()) == init, "stage 0 reads the initial buffer color");
    // Stage 0 updates the color only; stage 1 still sees the initial color (the update shows two stages later).
    CombinerConfig u = const_stage(c, 0, A);
    u.buffer_update_color = 1;
    CHECK(combine(reads_buffer(u, 1), CombinerInputs()) == init, "stage 1 does not see stage 0's update");
    CHECK(combine(reads_buffer(u, 2), CombinerInputs()) == px(100, 101, 102, 40), "stage 2 sees stage 0's rgb, with the initial alpha");
    u.buffer_update_alpha = 1;
    CHECK(combine(reads_buffer(u, 2), CombinerInputs()) == A, "alpha update bit: stage 2 sees the whole color");
    u.buffer_update_color = 0;
    CHECK(combine(reads_buffer(u, 2), CombinerInputs()) == px(10, 20, 30, 103), "alpha only");
    // Six stages: 0, 1, 2 write A, B, C; stage 3 writes E; stage 4 reads, stage 5 passes it on.
    CombinerConfig six = const_stage(const_stage(const_stage(const_stage(c, 0, A), 1, B), 2, C), 3, E);
    six.buffer_update_color = six.buffer_update_alpha = 0xF;
    CHECK(combine(reads_buffer(six, 4), CombinerInputs()) == C, "stage 4 sees stage 2's update");
    CHECK(combine(reads_buffer(six, 3), CombinerInputs()) == B, "stage 3 sees stage 1's update");
    CHECK(combine(reads_buffer(six, 5), CombinerInputs()) == E, "stage 5 sees stage 3's update");
    // Stage 4 cannot update the buffer (bit 4 and above are ignored), so stage 5 reads stage 3's.
    CombinerConfig no4 = const_stage(const_stage(c, 3, E), 4, A);
    no4.buffer_update_color = no4.buffer_update_alpha = 0xF0 | 8;
    CHECK(combine(reads_buffer(no4, 5), CombinerInputs()) == E, "a stage 4 update bit does nothing");
    // The buffer's alpha and color may be fed from different stages.
    CombinerConfig mix = const_stage(const_stage(c, 0, A), 1, B);
    mix.buffer_update_color = 1; mix.buffer_update_alpha = 2;
    CHECK(combine(reads_buffer(mix, 3), CombinerInputs()) == px(100, 101, 102, 113), "rgb from stage 0, alpha from stage 1");
    // A buffer feeding an interpolate (the font's trick): lerp(white, black, buffer red 128): (255 * 128 + 0) / 255 = 128.
    CombinerConfig lerp;
    lerp.buffer_color = px(128, 128, 128, 255);
    lerp.stage[0].color_source[0] = kSrcConstant; lerp.stage[0].color_source[1] = kSrcPrevious; lerp.stage[0].color_source[2] = kSrcPreviousBuffer;
    lerp.stage[0].color_op = kOpInterpolate; lerp.stage[0].constant = px(255, 255, 255, 255);
    CHECK(combine(lerp, CombinerInputs()).r == 128, "interpolate by the buffer: 255 * 128 / 255 = 128");
}

// A configuration whose color and alpha paths differ: color = tex0 * tex1 (modulate, x2), alpha = 1 - tex2.a + const.a (add after the
// operands), different sources, operations and scales. Hand-worked: r = 100 * 150 / 255 = 58.8 -> 58, x2 = 116; g = 200 * 200 / 255
// = 156.8 -> 156, x2 = 312 -> 255; b = 0. Alpha: (255 - 200) = 55 + 30 = 85, x4 = 340 -> 255... use scale 2 (x2): 170.
static void test_cb_paths_differ() {
    TevStage s;
    s.color_source[0] = kSrcTexture0; s.color_source[1] = kSrcTexture1; s.color_op = kOpModulate; s.color_scale = 1;
    s.alpha_source[0] = kSrcTexture2; s.alpha_operand[0] = kAlphaOneMinusSrc;
    s.alpha_source[1] = kSrcConstant; s.alpha_op = kOpAdd; s.alpha_scale = 1;
    s.constant = px(0, 0, 0, 30);
    CombinerInputs in = tex(px(100, 200, 0, 11), px(150, 200, 77, 22), px(1, 2, 3, 200));
    CHECK(combine(chain(s), in) == px(116, 255, 0, 170), "color path and alpha path use their own sources, operations and scales");
    // Operand sets are also separate: color operand 1 - red on source 0 does not touch the alpha path.
    s.color_operand[0] = kColorOneMinusRed;
    // (255 - 100) = 155 for all three channels: 155 * 150 / 255 = 91.1 -> 91; x 200 -> 155 * 200 / 255 = 121.5 -> 121; x 77 -> 46.8 -> 46; b: 155 * 77 / 255 = 46.
    // The second source is untouched (tex1 rgb = 150, 200, 77), so r = 155 * 150 / 255 = 91, g = 155 * 200 / 255 = 121, b = 155 * 77 / 255 = 46; x2: 182, 242, 92.
    CHECK(combine(chain(s), in) == px(182, 242, 92, 170), "a color operand leaves the alpha path alone");
}

// The registers: a stage's five words go to fields and back. sources 0x0D'E'F bits: color 0x0F0E0D? Here color sources 3, 14, 15 and alpha 4, 13, 0.
static void test_cb_registers() {
    uint32_t w[5] = {0, 0, 0, 0, 0};
    w[0] = 3u | 14u << 4 | 15u << 8 | 4u << 16 | 13u << 20 | 0u << 24;
    w[1] = 5u | 9u << 4 | 13u << 8 | 3u << 12 | 5u << 16 | 7u << 20;
    w[2] = 4u | 8u << 16;
    w[3] = 0xDDCCBBAAu;
    w[4] = 2u | 1u << 16;
    TevStage s = TevStage::from_words(w);
    CHECK(s.color_source[0] == 3 && s.color_source[1] == 14 && s.color_source[2] == 15, "color sources");
    CHECK(s.alpha_source[0] == 4 && s.alpha_source[1] == 13 && s.alpha_source[2] == 0, "alpha sources");
    CHECK(s.color_operand[0] == 5 && s.color_operand[1] == 9 && s.color_operand[2] == 13, "color operands");
    CHECK(s.alpha_operand[0] == 3 && s.alpha_operand[1] == 5 && s.alpha_operand[2] == 7, "alpha operands");
    CHECK(s.color_op == 4 && s.alpha_op == 8, "operations");
    CHECK(s.constant == px(0xAA, 0xBB, 0xCC, 0xDD), "constant: red in the low byte");
    CHECK(s.color_scale == 2 && s.alpha_scale == 1, "scales");
    uint32_t back[5];
    s.to_words(back);
    CHECK(!memcmp(w, back, sizeof w), "to_words undoes from_words");
    // Bits the fields do not carry are dropped: the unused bits of word 0 (12-15, 28-31), word 2 (4-15, 20-31), word 4 (2-15, 18-31).
    uint32_t junk[5] = {w[0] | 0xF000F000u, w[1] | 0xFF800000u, w[2] | 0xFFF0FFF0u, w[3], w[4] | 0xFFFCFFFCu};
    TevStage j = TevStage::from_words(junk);
    j.to_words(back);
    CHECK(!memcmp(w, back, sizeof w), "unused bits are dropped");
    // The buffer registers: 0xE0 bits 8-11 color, 12-15 alpha (the fog bits 0-7 and 16-31 ignored); 0xFD r g b a from the low byte.
    uint32_t words[6][5] = {};
    for (int i = 0; i < 6; i++) memcpy(words[i], w, sizeof w);
    words[5][3] = 0x01020304u;
    CombinerConfig c = CombinerConfig::from_registers(words, 0xFFFF0000u | 0x3u << 12 | 0x5u << 8 | 0xA5u, 0x44332211u);
    CHECK(c.buffer_update_color == 5 && c.buffer_update_alpha == 3, "0xE0 masks");
    CHECK(c.buffer_color == px(0x11, 0x22, 0x33, 0x44), "0xFD buffer color");
    CHECK(c.stage[5].constant == px(4, 3, 2, 1) && c.stage[0].constant == px(0xAA, 0xBB, 0xCC, 0xDD), "six stages");
    // A default config is the identity on "previous": all stages pass zero through (stage 0's previous is zero).
    CHECK(combine(CombinerConfig(), CombinerInputs()) == px(0, 0, 0, 0), "default chain gives zero");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct { const char* name; void (*fn)(); } all[] = {
        {"cb_replace_modulate", test_cb_replace_modulate}, {"cb_add_signed_subtract", test_cb_add_signed_subtract},
        {"cb_interpolate_madd_addmul", test_cb_interpolate_madd_addmul}, {"cb_dot3", test_cb_dot3}, {"cb_operands", test_cb_operands},
        {"cb_sources", test_cb_sources}, {"cb_scales", test_cb_scales}, {"cb_buffer", test_cb_buffer},
        {"cb_paths_differ", test_cb_paths_differ}, {"cb_registers", test_cb_registers},
    };
    int ran = 0;
    for (auto& t : all) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) if (!strcmp(argv[i], t.name)) want = true;
        if (!want) continue;
        int before = g_failed;
        t.fn();
        ran++;
        printf("%s %s\n", g_failed == before ? "PASS" : "FAIL", t.name);
    }
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed || !ran ? 1 : 0;
}
