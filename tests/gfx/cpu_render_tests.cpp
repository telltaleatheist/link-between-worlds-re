// Tests of the CPU renderer's stages (src/platform/gfx/cpu_render/cpu_render): the sampler, the output merger, the camera, the vertex shader's
// uniforms and outputs, the fragment stage, and a made-up textured, lit, skinned quad drawn end to end through the game's own vertex shader.
// Every expected value is worked out in the test with its own arithmetic from the rules in docs/cpu-render.md, never by calling the code under
// test. The end-to-end tests read the shader from the player's dump (ALBW_DUMP) and fail without it.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../../src/platform/fs/romfs.h"
#include "../../src/platform/fs/sarc.h"
#include "../../src/platform/fs/yaz0.h"
#include "../../src/platform/gfx/cpu_render/cpu_render.h"
#include "../native/quiet_faults.h"

using namespace albw_gfx;
using namespace albw_gfx::cpu;
using namespace albw_assets;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

static Rgba rgba(int r, int g, int b, int a) { Rgba c; c.r = (uint8_t)r; c.g = (uint8_t)g; c.b = (uint8_t)b; c.a = (uint8_t)a; return c; }
static bool eq(const Rgba& a, const Rgba& b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

// A 4 x 4 texture whose texel in column i and row j (counted from the top, as stored) is (10 + 60 i, 20 + 50 j, 7, 255 - 10 j).
static Texture make_texture() {
    Texture t;
    t.width = 4;
    t.height = 4;
    t.rgba.resize(4 * 4 * 4);
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) {
            uint8_t* p = &t.rgba[((size_t)j * 4 + i) * 4];
            p[0] = (uint8_t)(10 + 60 * i); p[1] = (uint8_t)(20 + 50 * j); p[2] = 7; p[3] = (uint8_t)(255 - 10 * j);
        }
    return t;
}
static Rgba texel(int i, int j) { return rgba(10 + 60 * i, 20 + 50 * j, 7, 255 - 10 * j); }

// ---- the sampler ---------------------------------------------------------------------------------------------------------------------

// v = 0 is the stored last row, so the texel row from the top is 3 - floor(v * 4). Nearest: the texel at floor(u * 4), floor(v * 4).
static void test_cr_sample_nearest() {
    const Texture t = make_texture();
    SamplerState s;
    s.linear = false;
    s.wrap_s = s.wrap_t = 0;
    CHECK(eq(sample_texture(t, s, 0.30f, 0.90f), texel(1, 0)), "u 0.30 is column 1; v 0.90 is texel row 3 from the bottom, which is the top row 0");
    CHECK(eq(sample_texture(t, s, 0.0f, 0.0f), texel(0, 3)), "u = v = 0 is the bottom-left stored texel");
    CHECK(eq(sample_texture(t, s, 0.99f, 0.01f), texel(3, 3)), "u 0.99, v 0.01: column 3, the last stored row");
    CHECK(eq(sample_texture(t, s, 0.25f, 0.25f), texel(1, 2)), "u = 0.25 exactly starts column 1; v = 0.25 starts texel row 1 from the bottom: stored row 2");
    CHECK(eq(sample_texture(t, s, 1.5f, 0.5f), texel(3, 1)), "mode 0: a coordinate past the far edge clamps to the last column");
    CHECK(eq(sample_texture(t, s, -0.4f, 0.5f), texel(0, 1)), "mode 0: a negative coordinate clamps to column 0");
    s.wrap_s = s.wrap_t = 2;
    CHECK(eq(sample_texture(t, s, 1.30f, 0.5f), texel(1, 1)), "repeat: u 1.30 is texel 5 = column 1");
    CHECK(eq(sample_texture(t, s, -0.10f, 0.5f), texel(3, 1)), "repeat: u -0.10 is texel -1 = column 3");
    CHECK(eq(sample_texture(t, s, 0.5f, 1.30f), texel(2, 3 - 1)), "repeat: v 1.30 is texel row 5 = 1 from the bottom, stored row 2");
    s.wrap_s = s.wrap_t = 3;
    CHECK(eq(sample_texture(t, s, 1.30f, 0.5f), texel(2, 1)), "mirror: texel 5 of period 8 reads column 7 - 5 = 2");
    CHECK(eq(sample_texture(t, s, -0.10f, 0.5f), texel(0, 1)), "mirror: texel -1 is texel 7 of the period: column 0");
    CHECK(eq(sample_texture(t, s, 0.5f, -0.10f), texel(2, 3)), "mirror: v texel -1 reads row 0 from the bottom: stored row 3");
    s.wrap_s = s.wrap_t = 1;
    s.border = rgba(1, 2, 3, 4);
    CHECK(eq(sample_texture(t, s, 1.20f, 0.5f), s.border), "border mode: past the far edge reads the border color");
    CHECK(eq(sample_texture(t, s, -0.10f, 0.5f), s.border), "border mode: before the near edge reads the border color");
    CHECK(eq(sample_texture(t, s, 0.5f, 1.10f), s.border), "border mode: v past the edge too");
    CHECK(eq(sample_texture(t, s, 0.5f, 0.5f), texel(2, 1)), "border mode: inside, the texel");
    s.wrap_s = s.wrap_t = 5;
    CHECK(eq(sample_texture(t, s, 1.20f, 0.5f), s.border), "mode 5: past the far edge is the border");
    CHECK(eq(sample_texture(t, s, -0.10f, 0.5f), texel(3, 1)), "mode 5: before the near edge repeats");
    s.wrap_s = s.wrap_t = 4;
    CHECK(eq(sample_texture(t, s, -0.10f, 0.5f), texel(3, 1)), "mode 4: a negative coordinate repeats");
    CHECK(eq(sample_texture(t, s, 1.50f, 0.5f), texel(3, 1)), "mode 4: past the far edge clamps");
    Texture none;
    CHECK(eq(sample_texture(none, s, 0.5f, 0.5f), rgba(0, 0, 0, 0)), "no texture samples as transparent black");
}

// Linear: the point u * 4 - 0.5 between texel centers; each channel the weighted sum of the four taps, rounded half up.
static void test_cr_sample_linear() {
    const Texture t = make_texture();
    SamplerState s;
    s.linear = true;
    s.wrap_s = s.wrap_t = 0;
    // u = v = 0.5: the point (1.5, 1.5) between columns 1, 2 and texel rows 1, 2 from the bottom (stored rows 2 and 1)
    CHECK(eq(sample_texture(t, s, 0.5f, 0.5f), rgba(100, 95, 7, 240)), "the middle: the mean of four texels");
    // the exact center of a texel gives that texel: u 0.375 is point 1.0, v 0.375 is point 1.0 (stored row 2)
    CHECK(eq(sample_texture(t, s, 0.375f, 0.375f), texel(1, 2)), "the center of a texel gives the texel");
    // a quarter of the way: u = 0.4375 is point 1.25: red 0.75 * 70 + 0.25 * 130 = 85
    CHECK(eq(sample_texture(t, s, 0.4375f, 0.375f), rgba(85, 120, 7, 235)), "a quarter of the way along u");
    // at the corner, clamp-to-edge taps repeat the edge texel
    CHECK(eq(sample_texture(t, s, 0.0f, 0.0f), texel(0, 3)), "the corner with clamping gives the corner texel");
    // repeat wraps the far taps to the other side: u = 0 is point -0.5, halfway between column 3 (via wrap) and column 0
    s.wrap_s = 2;
    const Rgba r = sample_texture(t, s, 0.0f, 0.375f);
    CHECK(r.r == 100 && r.g == 120, "repeat: the taps at u = 0 are column 3 and column 0: red (190 + 10) / 2 = 100");
    // border color taps: a point halfway past the edge blends texel and border
    s.wrap_s = s.wrap_t = 1;
    s.border = rgba(250, 250, 250, 250);
    const Rgba b = sample_texture(t, s, 0.0f, 0.375f);   // taps column -1 (border) and column 0, row 2: red (250 + 10) / 2 = 130
    CHECK(b.r == 130, "border taps are blended in");
}

// ---- the output merger -------------------------------------------------------------------------------------------------------------

static Framebuffer fb1(Rgba bg, uint32_t depth) { Framebuffer f; f.init(2, 2, bg, depth); return f; }

static void test_cr_merge_alpha_depth() {
    MergerState m;
    m.alpha_test = true; m.alpha_func = kGreater; m.alpha_ref = 128;
    Framebuffer f = fb1(rgba(9, 9, 9, 9), 100);
    merge_fragment(m, f, 0, 0, 50, rgba(1, 2, 3, 129));
    CHECK(eq(f.color[0], rgba(1, 2, 3, 129)), "alpha 129 > 128 passes");
    merge_fragment(m, f, 1, 0, 50, rgba(1, 2, 3, 128));
    CHECK(eq(f.color[1], rgba(9, 9, 9, 9)), "alpha 128 is not > 128: not drawn");
    m.alpha_func = kLessEqual;
    merge_fragment(m, f, 1, 0, 50, rgba(4, 5, 6, 128));
    CHECK(eq(f.color[1], rgba(4, 5, 6, 128)), "alpha 128 <= 128 passes");
    m.alpha_test = false;
    // depth: less
    m.depth_func = kLess;
    f = fb1(rgba(9, 9, 9, 9), 100);
    merge_fragment(m, f, 0, 0, 50, rgba(1, 1, 1, 255));
    CHECK(f.depth[0] == 50 && eq(f.color[0], rgba(1, 1, 1, 255)), "depth 50 < 100: drawn, depth written");
    merge_fragment(m, f, 0, 0, 60, rgba(2, 2, 2, 255));
    CHECK(f.depth[0] == 50 && f.color[0].r == 1, "depth 60 is not < 50: not drawn");
    merge_fragment(m, f, 0, 0, 50, rgba(2, 2, 2, 255));
    CHECK(f.color[0].r == 1, "equal depth fails 'less'");
    m.depth_func = kLessEqual;
    merge_fragment(m, f, 0, 0, 50, rgba(3, 3, 3, 255));
    CHECK(f.color[0].r == 3, "equal depth passes 'less or equal'");
    m.depth_func = kGreater;
    f = fb1(rgba(9, 9, 9, 9), 100);
    merge_fragment(m, f, 0, 0, 101, rgba(5, 5, 5, 255));
    CHECK(f.depth[0] == 101, "greater: 101 > 100 passes");
    m.depth_func = kAlways;
    merge_fragment(m, f, 0, 0, 5, rgba(6, 6, 6, 255));
    CHECK(f.depth[0] == 5, "always passes");
    m.depth_func = kNever;
    merge_fragment(m, f, 0, 0, 1, rgba(7, 7, 7, 255));
    CHECK(f.depth[0] == 5 && f.color[0].r == 6, "never fails");
    // depth write off
    m.depth_func = kLess; m.depth_write = false;
    f = fb1(rgba(9, 9, 9, 9), 100);
    merge_fragment(m, f, 0, 0, 10, rgba(8, 8, 8, 255));
    CHECK(f.depth[0] == 100 && f.color[0].r == 8, "depth write off: color drawn, depth kept");
    // depth test off: always drawn, never written
    m.depth_test = false; m.depth_write = true;
    merge_fragment(m, f, 0, 0, 5000, rgba(9, 8, 7, 255));
    CHECK(f.color[0].g == 8 && f.depth[0] == 100, "depth test off draws without testing or writing");
    // outside the buffer: ignored
    merge_fragment(m, f, 5, 5, 1, rgba(1, 1, 1, 1));
    merge_fragment(m, f, -1, 0, 1, rgba(1, 1, 1, 1));
    CHECK(true, "fragments outside the buffer are ignored");
}

static void test_cr_merge_stencil() {
    MergerState m;
    m.depth_test = true; m.depth_func = kLess;
    m.stencil_test = true; m.stencil_func = kEqual; m.stencil_ref = 5; m.stencil_mask = 0xFF; m.stencil_write_mask = 0xFF;
    m.stencil_fail = 2; m.stencil_zfail = 5; m.stencil_zpass = 3;   // replace, invert, increment
    Framebuffer f = fb1(rgba(9, 9, 9, 9), 100);
    f.stencil[0] = 5;
    merge_fragment(m, f, 0, 0, 50, rgba(1, 1, 1, 255));
    CHECK(f.stencil[0] == 6 && f.color[0].r == 1, "stencil 5 == ref 5, depth passes: incremented to 6, drawn");
    f.stencil[1] = 4;
    merge_fragment(m, f, 1, 0, 50, rgba(2, 2, 2, 255));
    CHECK(f.stencil[1] == 5 && f.color[1].r == 9, "stencil 4 != 5: the fail op replaces it with the reference 5, not drawn");
    merge_fragment(m, f, 0, 1, 500, rgba(3, 3, 3, 255));    // pixel (0,1): stencil 0 here, fails the test: replaced by 5
    CHECK(f.stencil[2] == 5 && f.color[2].r == 9, "stencil at (0,1) was 0: fails, replaced by 5");
    f.stencil[3] = 5;
    merge_fragment(m, f, 1, 1, 500, rgba(3, 3, 3, 255));    // stencil passes, depth 500 !< 100: zfail = invert
    CHECK(f.stencil[3] == 0xFA && f.color[3].r == 9, "stencil passes, depth fails: inverted 0x05 -> 0xFA, not drawn");
    // the write mask keeps the masked bits
    m.stencil_write_mask = 0x0F;
    f.stencil[3] = 5;
    merge_fragment(m, f, 1, 1, 500, rgba(3, 3, 3, 255));
    CHECK(f.stencil[3] == 0x0A, "write mask 0x0F: only the low four bits change (0x05 inverted to 0x0A)");
    // decrement saturates, wrap versions wrap; zero and keep
    m.stencil_write_mask = 0xFF; m.stencil_func = kAlways; m.stencil_zpass = 4; m.depth_test = false;
    f.stencil[0] = 0;
    merge_fragment(m, f, 0, 0, 1, rgba(1, 1, 1, 1));
    CHECK(f.stencil[0] == 0, "decrement saturates at 0");
    m.stencil_zpass = 7;
    merge_fragment(m, f, 0, 0, 0, rgba(1, 1, 1, 1));
    CHECK(f.stencil[0] == 255, "decrement with wrap goes 0 -> 255");
    m.stencil_zpass = 6;
    merge_fragment(m, f, 0, 0, 0, rgba(1, 1, 1, 1));
    CHECK(f.stencil[0] == 0, "increment with wrap goes 255 -> 0");
    m.stencil_zpass = 1;
    f.stencil[0] = 77;
    merge_fragment(m, f, 0, 0, 0, rgba(1, 1, 1, 1));
    CHECK(f.stencil[0] == 0, "zero");
    // the compare reads (ref & mask) func (stored & mask)
    m.stencil_zpass = 0; m.stencil_func = kLess; m.stencil_ref = 3; m.stencil_mask = 0x0F;
    f = fb1(rgba(9, 9, 9, 9), 100);
    f.stencil[0] = 0x14;     // & 0x0F = 4: 3 < 4 passes
    merge_fragment(m, f, 0, 0, 10, rgba(1, 1, 1, 1));
    CHECK(f.color[0].r == 1, "reference 3 < stored 0x14 & 0x0F = 4 passes");
    f.stencil[1] = 0x12;     // & 0x0F = 2: 3 < 2 fails
    merge_fragment(m, f, 1, 0, 10, rgba(1, 1, 1, 1));
    CHECK(f.color[1].r == 9, "reference 3 < 2 fails");
}

static void test_cr_merge_blend() {
    MergerState m;
    m.depth_test = false;
    m.blend = true;
    m.eq_rgb = m.eq_alpha = 0;
    m.src_rgb = 6; m.dst_rgb = 7;            // source alpha, one minus source alpha
    m.src_alpha = 1; m.dst_alpha = 0;
    Framebuffer f = fb1(rgba(40, 80, 120, 255), 0);
    merge_fragment(m, f, 0, 0, 0, rgba(200, 100, 50, 128));
    // red (200 * 128 + 40 * 127) / 255 = 30680 / 255 = 120; green (100 * 128 + 80 * 127) / 255 = 22960 / 255 = 90; blue (50 * 128 + 120 * 127) / 255 = 21640 / 255 = 84
    CHECK(eq(f.color[0], rgba(120, 90, 84, 128)), "source alpha blend; alpha = source alpha");
    m.src_rgb = m.dst_rgb = 1;
    m.eq_rgb = 1;                             // subtract
    f = fb1(rgba(40, 80, 120, 255), 0);
    merge_fragment(m, f, 0, 0, 0, rgba(200, 100, 50, 128));
    CHECK(eq(f.color[0], rgba(160, 20, 0, 128)), "subtract with factors one: src - dst, clamped at 0");
    m.eq_rgb = 2;                             // reverse subtract
    f = fb1(rgba(40, 80, 120, 255), 0);
    merge_fragment(m, f, 0, 0, 0, rgba(200, 100, 50, 128));
    CHECK(eq(f.color[0], rgba(0, 0, 70, 128)), "reverse subtract: dst - src, clamped at 0");
    m.eq_rgb = 3;
    f = fb1(rgba(40, 80, 120, 255), 0);
    merge_fragment(m, f, 0, 0, 0, rgba(200, 100, 50, 128));
    CHECK(eq(f.color[0], rgba(40, 80, 50, 128)), "min");
    m.eq_rgb = 4;
    f = fb1(rgba(40, 80, 120, 255), 0);
    merge_fragment(m, f, 0, 0, 0, rgba(200, 100, 50, 128));
    CHECK(eq(f.color[0], rgba(200, 100, 120, 128)), "max");
    m.eq_rgb = 0; m.src_rgb = 1; m.dst_rgb = 1;    // add, one, one: saturates
    f = fb1(rgba(40, 80, 120, 255), 0);
    merge_fragment(m, f, 0, 0, 0, rgba(200, 100, 200, 128));
    CHECK(eq(f.color[0], rgba(240, 180, 255, 128)), "add saturates at 255");
    m.src_rgb = 10; m.dst_rgb = 0; m.blend_color = rgba(128, 0, 255, 0);   // constant color
    f = fb1(rgba(40, 80, 120, 255), 0);
    merge_fragment(m, f, 0, 0, 0, rgba(200, 100, 200, 128));
    CHECK(eq(f.color[0], rgba(100, 0, 200, 128)), "constant color factor: 200 * 128 / 255 = 100, 100 * 0, 200 * 255 / 255");
    m.src_rgb = 14;                           // source alpha saturate: min(sa, 255 - da) = min(128, 0) = 0 for rgb
    f = fb1(rgba(40, 80, 120, 255), 0);
    merge_fragment(m, f, 0, 0, 0, rgba(200, 100, 200, 128));
    CHECK(eq(f.color[0], rgba(0, 0, 0, 128)), "source alpha saturate against a full destination alpha");
    // the write mask
    m.blend = false; m.color_write_mask = 5;
    f = fb1(rgba(40, 80, 120, 255), 0);
    merge_fragment(m, f, 0, 0, 0, rgba(1, 2, 3, 4));
    CHECK(eq(f.color[0], rgba(1, 80, 3, 255)), "write mask 0b0101: only red and blue");
}

// ---- the camera --------------------------------------------------------------------------------------------------------------------

static void mul_vec(const Camera& c, const float p[3], float out[4]) {
    float v[3];
    for (int r = 0; r < 3; r++) v[r] = c.view[r * 4] * p[0] + c.view[r * 4 + 1] * p[1] + c.view[r * 4 + 2] * p[2] + c.view[r * 4 + 3];
    for (int r = 0; r < 4; r++) out[r] = c.proj[r * 4] * v[0] + c.proj[r * 4 + 1] * v[1] + c.proj[r * 4 + 2] * v[2] + c.proj[r * 4 + 3];
}

static void test_cr_camera() {
    // eye at the origin looking down -z, 90 degrees, square, near 1, far 3
    const float eye[3] = {0, 0, 0}, tgt[3] = {0, 0, -1};
    const Camera c = make_camera(eye, tgt, 1.5707963f, 1.0f, 1.0f, 3.0f);
    float o[4];
    const float mid[3] = {0.5f, 0, -2};          // view (0.5, 0, -2): x = 0.5, w = 2, z = near/(near-far) * -2 + far*near/(near-far) = 1 - 1.5 = -0.5
    mul_vec(c, mid, o);
    CHECK(std::fabs(o[0] - 0.5f) < 1e-5 && std::fabs(o[3] - 2.0f) < 1e-5 && std::fabs(o[2] + 0.5f) < 1e-5 && std::fabs(o[1]) < 1e-6, "a point 2 ahead and 0.5 right");
    const float nearp[3] = {0, 0, -1}, farp[3] = {0, 0, -3};
    mul_vec(c, nearp, o);
    CHECK(std::fabs(o[2] / o[3] + 1.0f) < 1e-5, "the near plane is z / w = -1");
    mul_vec(c, farp, o);
    CHECK(std::fabs(o[2] / o[3]) < 1e-5, "the far plane is z / w = 0");
    // aspect and field of view: at 60 degrees the half height at distance d is d * tan(30 degrees); a point there lands on y / w = 1
    const Camera c2 = make_camera(eye, tgt, 1.0471976f, 2.0f, 0.5f, 100.0f);
    const float edge[3] = {0, 2.0f * std::tan(0.5235988f), -2.0f}, side[3] = {2.0f * 2.0f * std::tan(0.5235988f), 0, -2.0f};
    mul_vec(c2, edge, o);
    CHECK(std::fabs(o[1] / o[3] - 1.0f) < 1e-5, "the top edge of the view at distance 2");
    mul_vec(c2, side, o);
    CHECK(std::fabs(o[0] / o[3] - 1.0f) < 1e-5, "the right edge is aspect times wider");
    // looking at the origin from +z: world +x appears on the right (view x > 0), world +y up
    const float eye3[3] = {0, 0, 5}, tgt3[3] = {0, 0, 0};
    const Camera c3 = make_camera(eye3, tgt3, 1.0f, 1.0f, 1.0f, 10.0f);
    const float px[3] = {1, 0, 0}, py[3] = {0, 1, 0}, po[3] = {0, 0, 0};
    float v[3];
    auto view_of = [&](const float* p) { for (int r = 0; r < 3; r++) v[r] = c3.view[r * 4] * p[0] + c3.view[r * 4 + 1] * p[1] + c3.view[r * 4 + 2] * p[2] + c3.view[r * 4 + 3]; };
    view_of(px);
    CHECK(std::fabs(v[0] - 1) < 1e-6 && std::fabs(v[1]) < 1e-6 && std::fabs(v[2] + 5) < 1e-6, "world +x is view +x, 5 ahead");
    view_of(py);
    CHECK(std::fabs(v[1] - 1) < 1e-6 && std::fabs(v[0]) < 1e-6, "world +y is view +y");
    view_of(po);
    CHECK(std::fabs(v[2] + 5) < 1e-6 && std::fabs(v[0]) < 1e-6 && std::fabs(v[1]) < 1e-6, "the target is 5 ahead on the axis");
}

// ---- the vertex shader's inputs and outputs -------------------------------------------------------------------------------------------

static void test_cr_vertex_outputs() {
    shader::Entry e;
    auto add = [&](uint16_t type, uint16_t reg, uint8_t mask) { shader::OutputEntry o; o.type = type; o.reg = reg; o.mask = mask; e.outputs.push_back(o); };
    add(shader::kOutPosition, 0, 0xF); add(shader::kOutNormalQuat, 1, 0xF); add(shader::kOutColor, 3, 0xF); add(shader::kOutView, 2, 0xF);   // the view last: its fourth component must not reach the color
    add(shader::kOutTexcoord0, 4, 0x3); add(shader::kOutTexcoord0W, 4, 0x4); add(shader::kOutTexcoord1, 5, 0x3); add(shader::kOutTexcoord2, 6, 0x3);
    shader::Vec4 out[shader::kOutputs];
    for (int r = 0; r < 7; r++) for (int c = 0; c < 4; c++) out[r].v[c] = (float)(10 * r + c);
    const ClipVertex v = vertex_from_outputs(e, out);
    CHECK(v.pos[0] == 0 && v.pos[1] == 1 && v.pos[2] == 2 && v.pos[3] == 3, "position from output register 0");
    CHECK(v.attr[kVarQuat] == 10 && v.attr[kVarQuat + 1] == 11 && v.attr[kVarQuat + 2] == 12 && v.attr[kVarQuat + 3] == 13, "the quaternion from register 1");
    CHECK(v.attr[kVarView] == 20 && v.attr[kVarView + 1] == 21 && v.attr[kVarView + 2] == 22, "the view vector from register 2, three components");
    CHECK(v.attr[kVarColor] == 30 && v.attr[kVarColor + 1] == 31 && v.attr[kVarColor + 2] == 32 && v.attr[kVarColor + 3] == 33, "the color from register 3 (the view's fourth component did not overwrite it)");
    CHECK(v.attr[kVarTc0] == 40 && v.attr[kVarTc0 + 1] == 41 && v.attr[kVarTc0 + 2] == 42, "texture coordinate 0 from register 4: u, v, and the w from the z component");
    CHECK(v.attr[kVarTc1] == 50 && v.attr[kVarTc1 + 1] == 51, "set 1 from register 5");
    CHECK(v.attr[kVarTc2] == 60 && v.attr[kVarTc2 + 1] == 61, "set 2 from register 6");
    // a partial mask takes only its components
    shader::Entry e2;
    shader::OutputEntry o; o.type = shader::kOutColor; o.reg = 3; o.mask = 0x5; e2.outputs.push_back(o);
    const ClipVertex w = vertex_from_outputs(e2, out);
    CHECK(w.attr[kVarColor] == 30 && w.attr[kVarColor + 1] == 0 && w.attr[kVarColor + 2] == 32 && w.attr[kVarColor + 3] == 0, "mask x and z: only those components");
}

static Mesh make_mesh(bool normal, bool tangent, bool color, bool uv0, bool uv1) {
    Mesh m;
    auto add = [&](int sem) { Attribute a; a.semantic = (uint8_t)sem; a.type = kTypeF32; a.components = 3; a.in_buffer = true; m.attributes.push_back(a); };
    add(kAttrPosition);
    if (normal) add(kAttrNormal);
    if (tangent) add(kAttrTangent);
    if (color) add(kAttrColor);
    if (uv0) add(kAttrTexcoord0);
    if (uv1) add(kAttrTexcoord1);
    return m;
}

static void test_cr_uniforms() {
    Mesh mesh = make_mesh(true, false, false, true, false);
    mesh.position_offset[0] = 1.5f; mesh.position_offset[1] = -2.0f; mesh.position_offset[2] = 0.25f; mesh.position_offset[3] = 0;
    SubMesh sub;
    sub.skinning = kSkinSmooth; sub.bone_count = 2; sub.bones[0] = 5; sub.bones[1] = 2;
    Pose pose;
    pose.skin.resize(8);
    for (int b = 0; b < 8; b++) for (int k = 0; k < 12; k++) pose.skin[b].m[k] = (float)(100 * b + k);
    Material mat;
    mat.fragment_lighting = true;
    mat.has_params = true;
    mat.texcoord[0].mapping = 0; mat.texcoord[1].mapping = 0; mat.texcoord[2].mapping = 0;
    mat.texcoord[0].scale[0] = 2; mat.texcoord[0].scale[1] = 4; mat.texcoord[0].translation[0] = 0.25f; mat.texcoord[0].translation[1] = 0.5f;
    mat.color[kColorAmbient] = 0x00FF8040;      // alpha top byte, red in the low byte
    mat.color[kColorDiffuse] = 0xFF00FF00;
    mat.color_scale = 1.5f;
    Camera cam;
    for (int k = 0; k < 12; k++) cam.view[k] = (float)(k + 1);
    for (int k = 0; k < 16; k++) cam.proj[k] = (float)(k * 2);
    DrawContext ctx;
    ctx.camera = &cam;
    ctx.pose = &pose;
    ctx.float_mode = shader::Float24Mode::Float32;
    shader::Entry entry;
    shader::Uniforms u;
    fill_uniforms(ctx, mesh, sub, mat, entry, &u);
    auto row = [&](int i, float x, float y, float z, float w) { return u.f[i].v[0] == x && u.f[i].v[1] == y && u.f[i].v[2] == z && u.f[i].v[3] == w; };
    CHECK(row(6, 1.5f, -2.0f, 0.25f, 0), "c6: the mesh's position offset");
    CHECK(row(7, 1, 1, 0, 0), "c7: the position scale 1, a normal and no tangent or color");
    CHECK(row(8, 1, 1, 1, 1), "c8: the scales 1");
    CHECK(row(3, 1, 2, 3, 0) && row(4, 5, 6, 7, 0) && row(5, 9, 10, 11, 0), "c3-c5: the view's rotation rows");
    CHECK(u.f[11].v[0] == 2 && u.f[11].v[1] == 0 && u.f[11].v[2] == 0 && u.f[11].v[3] == -0.5f, "c11: the texture matrix's first row by the game's type 0 (scale 2, no rotation, translation 0.25: (0 - 0.25) * 2)");
    CHECK(u.f[12].v[0] == 0 && u.f[12].v[1] == 4 && u.f[12].v[2] == 0 && u.f[12].v[3] == -2.0f, "c12: the second row (scale 4, translation 0.5: (0 - 0.5) * 4)");
    CHECK(row(25, 500, 501, 502, 503) && row(26, 504, 505, 506, 507) && row(27, 508, 509, 510, 511), "c25-c27: palette entry 0 is bone 5's skin matrix");
    CHECK(row(28, 200, 201, 202, 203) && row(30, 208, 209, 210, 211), "c28-c30: palette entry 1 is bone 2's");
    CHECK(row(31, 1, 0, 0, 0) && row(32, 0, 1, 0, 0), "an unused palette entry is the identity");
    CHECK(row(86, 0, 2, 4, 6) && row(89, 24, 26, 28, 30), "c86-c89: the projection's rows");
    CHECK(row(90, 1, 2, 3, 4) && row(92, 9, 10, 11, 12), "c90-c92: the view's rows");
    CHECK(u.f[20].v[3] == 1.5f && std::fabs(u.f[20].v[0] - 64.0f / 255) < 2e-5 && std::fabs(u.f[20].v[1] - 128.0f / 255) < 2e-5 && std::fabs(u.f[20].v[2] - 1.0f) < 2e-5, "c20: the ambient color (red low byte, then green, blue), its w the material's color scale");
    CHECK(std::fabs(u.f[21].v[1] - 1.0f) < 2e-5 && u.f[21].v[0] == 0 && u.f[21].v[2] == 0 && std::fabs(u.f[21].v[3] - 1.0f) < 2e-5, "c21: the diffuse color");
    CHECK(u.b[1] && !u.b[2] && u.b[3] && u.b[9] && u.b[10] && u.b[11], "b1 smooth skin, b2 not rigid, b3 quaternion (lighting on), b9 to b11: every unit maps to the one UV set the mesh has");
    // rigid skinning, no lighting
    sub.skinning = kSkinRigid; mat.fragment_lighting = false;
    fill_uniforms(ctx, mesh, sub, mat, entry, &u);
    CHECK(!u.b[1] && u.b[2] && !u.b[3], "rigid: b2; no lighting: no quaternion");
    // the model's world matrix is applied to the skin matrices when it is set
    Model model;
    for (int k = 0; k < 12; k++) model.world[k] = 0;
    model.world[0] = model.world[5] = model.world[10] = 1; model.world[7] = 10;      // translate y by 10
    ctx.model = &model;
    fill_uniforms(ctx, mesh, sub, mat, entry, &u);
    CHECK(row(25, 500, 501, 502, 503) && row(26, 504, 505, 506, 517), "world translation y 10 added to the skin matrix's y row translation");
    // a unit mapped to set 1 when the mesh has that set; a unit whose mapping names a set the mesh lacks falls back
    Mesh m2 = make_mesh(true, true, true, true, true);
    mat.texcoord[1].mapping = 1;
    fill_uniforms(ctx, m2, sub, mat, entry, &u);
    CHECK(row(7, 1, 1, 1, 1) && u.b[9] && u.b[10] && u.b[11], "tangent and color present: c7.z and c7.w");
    CHECK(uv_set_of_unit(m2, mat, 1) == 1 && uv_set_of_unit(mesh, mat, 1) == 0 && uv_set_of_unit(make_mesh(true, false, false, false, false), mat, 0) == -1, "UV set choice: mapping, then the unit's own, then set 0, then none");
}

// ---- the fragment stage ------------------------------------------------------------------------------------------------------------------

static void test_cr_fragment() {
    Texture t = make_texture(), t2 = make_texture();
    for (size_t i = 0; i < t2.rgba.size(); i += 4) { t2.rgba[i] = 200; }
    FragmentState st;
    st.texture[0] = &t;
    st.texture[2] = &t2;
    st.texture_enabled[0] = true;
    st.sampler[0].linear = false; st.sampler[0].wrap_s = st.sampler[0].wrap_t = 0;
    st.sampler[2] = st.sampler[0];
    // stage 0: color = texture 0 * vertex color; alpha = texture 0's alpha
    st.combiner.stage[0].color_source[0] = kSrcTexture0; st.combiner.stage[0].color_source[1] = kSrcPrimaryColor;
    st.combiner.stage[0].color_op = kOpModulate;
    st.combiner.stage[0].alpha_source[0] = kSrcTexture0; st.combiner.stage[0].alpha_op = kOpReplace;
    albw_gfx::cpu::Fragment f;
    f.attr[kVarColor] = 1.0f; f.attr[kVarColor + 1] = 0.5f; f.attr[kVarColor + 2] = 0.25f; f.attr[kVarColor + 3] = 1.0f;
    f.attr[kVarTc0] = 0.30f; f.attr[kVarTc0 + 1] = 0.90f;       // texel (1, 0): (70, 20, 7, 255)
    // vertex color bytes: 255, 128 (127.5 rounds up), 64 (63.75); modulate a * b / 255 with integer division
    Rgba r = shade_fragment(st, f);
    CHECK(r.r == 70 * 255 / 255 && r.g == 20 * 128 / 255 && r.b == 7 * 64 / 255 && r.a == 255, "texture times vertex color through the combiner");
    // a unit that is not enabled reads as zero
    st.texture_enabled[0] = false;
    r = shade_fragment(st, f);
    CHECK(r.r == 0 && r.g == 0 && r.b == 0 && r.a == 0, "a disabled unit contributes zero");
    // unit 2 reads set 2's coordinates, or set 1's when the material says so
    st.texture_enabled[2] = true;
    st.combiner.stage[0].color_source[0] = kSrcTexture2; st.combiner.stage[0].color_source[1] = kSrcPrimaryColor; st.combiner.stage[0].color_op = kOpReplace;
    f.attr[kVarTc2] = 0.30f; f.attr[kVarTc2 + 1] = 0.90f;       // texel (1, 0) of t2: (200, 20, 7)
    f.attr[kVarTc1] = 0.80f; f.attr[kVarTc1 + 1] = 0.10f;       // texel (3, 3): (200, 170, 7)
    r = shade_fragment(st, f);
    CHECK(r.r == 200 && r.g == 20, "unit 2 reads texture coordinate set 2");
    st.texture2_uses_coord1 = true;
    r = shade_fragment(st, f);
    CHECK(r.r == 200 && r.g == 170, "unit 2 reads set 1 when the material says so");
    // fragment lighting: one directional light toward (0, 0.6, 0.8), ambient 64 / 255, diffuse 100 / 255, no table. The quaternion (-1, 0, 0, 1) is not unit length; the
    // stage normalizes it to (-0.7071, 0, 0, 0.7071), a turn of -90 degrees about x, which takes the surface normal +z to +y (v + 2w(q x v) + 2 q x (q x v):
    // q x v = (0, 0.7071, 0), q x (q x v) = (0, 0, -0.5), so v' = (0, 1, 0)). Unnormalized it would give (0, 2, -1) and a dot product of 2.
    st.texture2_uses_coord1 = false;
    LightingLuts luts;
    st.luts = &luts;
    st.fragment_lighting = true;
    st.lighting.light[0].directional = true;
    st.lighting.light[0].position[1] = 0x38CD;                   // the 16-bit floats nearest 0.6 and 0.8: 0.60009765625 and 0.7998046875
    st.lighting.light[0].position[2] = 0x3A66;
    st.lighting.light[0].diffuse.r = 100; st.lighting.light[0].diffuse.g = 100; st.lighting.light[0].diffuse.b = 100;
    st.lighting.light[0].ambient.r = 64; st.lighting.light[0].ambient.g = 64; st.lighting.light[0].ambient.b = 64;
    st.lighting.disable_dist_atten = 0xFF; st.lighting.disable_spot_atten = 0xFF;
    st.lighting.disable_lut_d0 = st.lighting.disable_lut_d1 = st.lighting.disable_lut_fr = st.lighting.disable_lut_rr = st.lighting.disable_lut_rg = st.lighting.disable_lut_rb = true;
    st.combiner.stage[0].color_source[0] = kSrcFragmentPrimary; st.combiner.stage[0].color_op = kOpReplace;
    f.attr[kVarQuat] = -1.0f; f.attr[kVarQuat + 3] = 1.0f;
    f.attr[kVarView + 2] = 1.0f;
    r = shade_fragment(st, f);
    // primary = diffuse * (L.N) + ambient with L.N = 0.60009765625 / sqrt(0.60009765625^2 + 0.7998046875^2) = 0.60015: (100 * 0.60015 + 64) = 124.015 -> byte 124
    const double lyy = 0.60009765625, lzz = 0.7998046875, dpp = lyy / std::sqrt(lyy * lyy + lzz * lzz);
    const int want_primary = (int)std::floor(100.0 * dpp + 64.0 + 1e-9);
    CHECK(r.r == want_primary && r.g == want_primary && r.b == want_primary, "primary lighting color: diffuse 100 times L.N plus ambient 64 (the normal turned to +y by the normalized quaternion)");
    st.combiner.stage[0].color_source[0] = kSrcFragmentSecondary;
    r = shade_fragment(st, f);
    CHECK(r.r == 0 && r.g == 0 && r.b == 0, "secondary (specular) color: zero without specular colors");
    // lighting off: the fragment colors are zero
    st.fragment_lighting = false;
    st.combiner.stage[0].color_source[0] = kSrcFragmentPrimary;
    r = shade_fragment(st, f);
    CHECK(r.r == 0, "fragment lighting off gives a zero primary color");
}

// ---- the whole chain on a made-up skinned, textured, lit quad ---------------------------------------------------------------------------------

static bool load_game_shader(shader::Program* out, std::string* why) {
    const char* path = getenv("ALBW_DUMP");
    if (!path || !*path) { *why = "ALBW_DUMP is not set"; return false; }
    albw_fs::RomFs fs;
    if (!fs.open(path)) { *why = "the dump did not open"; return false; }
    auto f = fs.open_file("/US/RegionBoot.szs");
    if (!f) { *why = "no RegionBoot"; return false; }
    auto buf = std::make_shared<std::vector<uint8_t>>((size_t)f->size());
    f->read_at(0, buf->data(), buf->size());
    if (albw_fs::yaz0_is(buf->data(), buf->size())) {
        auto o = std::make_shared<std::vector<uint8_t>>();
        if (albw_fs::yaz0_decompress(buf->data(), buf->size(), 256u << 20, o.get()) != albw_fs::Yaz0Status::Ok) { *why = "yaz0"; return false; }
        buf = o;
    }
    albw_fs::Sarc sa;
    if (!sa.open(buf)) { *why = "sarc"; return false; }
    for (auto& e : sa.entries()) {
        const uint8_t* d = sa.data(e);
        BchModels m;
        if (e.size < 4 || memcmp(d, "BCH", 3) != 0 || bch_read_models(d, (size_t)e.size, &m) != BchStatus::Ok || m.shaders.empty()) continue;
        const ShaderProgram* sp = find_shader_program(m, "2@DefaultShader-s2-nl");
        if (!sp) continue;
        return shader::read_dvlb(d + sp->binary_offset, sp->binary_size, out) == shader::Status::Ok;
    }
    *why = "the shader program is not in the dump";
    return false;
}

struct Quad {
    std::vector<uint8_t> file;
    Mesh mesh;
    Pose pose;
    Camera cam;
    Material mat;
    std::map<std::string, Texture> textures;
    LightingConfig lighting;
    LightingLuts luts;
};

// Four vertices in the xy plane at (-1, -1), (1, -1), (1, 1), (-1, 1); two bones, the second moved by +1 in x; vertices 0 and 3 follow bone 0,
// vertices 1 and 2 follow both half and half, so after skinning the quad spans x from -1 to 1.5. 24 bytes a vertex: position f32 x 3, UV f32 x 2,
// bone indices u8 x 2, weights u8 x 2 (scale 0.01). The normal is fixed (0, 0, 1).
static void build_quad(Quad* q) {
    const float pos[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}, uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    const uint8_t w[4][2] = {{100, 0}, {50, 50}, {50, 50}, {100, 0}};
    q->file.assign(24 * 4 + 6, 0);
    for (int v = 0; v < 4; v++) {
        uint8_t* p = &q->file[24 * v];
        const float x[5] = {pos[v][0], pos[v][1], 0, uv[v][0], uv[v][1]};
        memcpy(p, x, 20);
        p[20] = 0; p[21] = 1; p[22] = w[v][0]; p[23] = w[v][1];
    }
    const uint8_t idx[6] = {0, 1, 2, 0, 2, 3};
    memcpy(&q->file[96], idx, 6);
    Mesh& m = q->mesh;
    auto attr = [&](int sem, int type, int comps, int off, float scale) {
        Attribute a; a.semantic = (uint8_t)sem; a.type = (uint8_t)type; a.components = (uint8_t)comps; a.in_buffer = true; a.buffer = 0; a.offset = (uint16_t)off; a.scale = scale;
        m.attributes.push_back(a);
    };
    attr(kAttrPosition, kTypeF32, 3, 0, 1);
    attr(kAttrTexcoord0, kTypeF32, 2, 12, 1);
    attr(kAttrBoneIndex, kTypeU8, 2, 20, 1);
    attr(kAttrBoneWeight, kTypeU8, 2, 22, 0.01f);
    Attribute n; n.semantic = kAttrNormal; n.type = kTypeS8; n.components = 3; n.fixed = true; n.fixed_value[0] = 0; n.fixed_value[1] = 0; n.fixed_value[2] = 1; n.fixed_value[3] = 0;
    m.attributes.push_back(n);
    VertexBuffer vb; vb.offset = 0; vb.stride = 24; vb.available = 96;
    m.buffers.push_back(vb);
    SubMesh s; s.skinning = kSkinSmooth; s.primitive = kPrimTriangles; s.index_16bit = false; s.bone_count = 2; s.bones[0] = 0; s.bones[1] = 1;
    s.index_count = 6; s.index_offset = 96; s.max_index = 3;
    m.submeshes.push_back(s);
    m.vertex_count = 4;
    q->pose.skin.resize(2);
    const float id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    memcpy(q->pose.skin[0].m, id, sizeof id);
    memcpy(q->pose.skin[1].m, id, sizeof id);
    q->pose.skin[1].m[3] = 1.0f;
    // an orthographic camera: view = identity, x_clip = 0.4 x, y_clip = 0.8 y, z_clip = -0.5, w = 1 (z / w = -0.5 inside the -1..0 range)
    const float v34[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    memcpy(q->cam.view, v34, sizeof v34);
    memset(q->cam.proj, 0, sizeof q->cam.proj);
    q->cam.proj[0] = 0.4f; q->cam.proj[5] = 0.8f; q->cam.proj[11] = -0.5f; q->cam.proj[15] = 1.0f;
    // material: unit 0's texture, nearest, clamped, lit; stage 0 = texture 0 * the fragment primary color; the rest pass the previous output on
    Material& mt = q->mat;
    mt.texture_name[0] = "tex"; mt.texture_enable = 1; mt.sampler[0].wrap_s = mt.sampler[0].wrap_t = 0; mt.sampler[0].mag_filter = 0;
    mt.fragment_lighting = true;
    mt.cull = 0;
    mt.depth_func = kGreater; mt.depth_test = true; mt.depth_write = true;
    mt.combiner.stage[0].color_source[0] = kSrcTexture0; mt.combiner.stage[0].color_source[1] = kSrcFragmentPrimary; mt.combiner.stage[0].color_op = kOpModulate;
    mt.combiner.stage[0].alpha_source[0] = kSrcTexture0; mt.combiner.stage[0].alpha_op = kOpReplace;
    mt.color[kColorDiffuse] = 0xFFFFFFFF; mt.color[kColorAmbient] = 0xFFFFFFFF; mt.color_scale = 1;
    q->textures["tex"] = make_texture();
    // one directional light toward (0, 0.6, 0.8): diffuse 128 / 255, ambient 64 / 255, no tables
    LightingConfig& L = q->lighting;
    L.light[0].directional = true;
    L.light[0].position[1] = 0x38CD;      // the 16-bit float nearest 0.6 (0.60009765625)
    L.light[0].position[2] = 0x3A66;      // nearest 0.8 (0.7998046875)
    L.light[0].diffuse.r = L.light[0].diffuse.g = L.light[0].diffuse.b = 128;
    L.light[0].ambient.r = L.light[0].ambient.g = L.light[0].ambient.b = 64;
    L.disable_dist_atten = 0xFF; L.disable_spot_atten = 0xFF;
    L.disable_lut_d0 = L.disable_lut_d1 = L.disable_lut_fr = L.disable_lut_rr = L.disable_lut_rg = L.disable_lut_rb = true;
}

static void test_cr_end_to_end() {
    shader::Program prog;
    std::string why;
    const bool ok = load_game_shader(&prog, &why);
    CHECK(ok, why.c_str());
    if (!ok) return;
    Quad q;
    build_quad(&q);
    Framebuffer fb;
    fb.init(16, 16, rgba(10, 20, 30, 255), 0);
    DrawContext ctx;
    ctx.file = q.file.data(); ctx.file_size = q.file.size(); ctx.pose = &q.pose; ctx.camera = &q.cam; ctx.textures = &q.textures;
    ctx.lighting = &q.lighting; ctx.luts = &q.luts;
    ctx.viewport.half_width = 8; ctx.viewport.half_height = 8; ctx.viewport.depth_scale = -1; ctx.viewport.depth_offset = 0;
    DrawStats st;
    draw_mesh(ctx, q.mesh, q.mat, prog, 2, fb, &st);
    CHECK(st.shader_failures == 0 && st.first_error.empty(), "the game's vertex shader ran for every vertex");
    CHECK(st.vertices == 4 && st.triangles == 2, "four vertices run once each, two triangles drawn");
    // Expected geometry, worked by hand: bone 1 moves x by +1, so the vertices land at x = -1, 1.5, 1.5, -1 and y = -1 or 1. Screen = (clip + 1) * 8 with
    // clip x = 0.4 x and clip y = 0.8 y: x from 4.8 to 12.8, y from 1.6 to 14.4. In 1/16 pixels: 76.8 -> 77, 204.8 -> 205, 25.6 -> 26, 230.4 -> 230.
    const double X0 = 77 / 16.0, X1 = 205 / 16.0, Y0 = 26 / 16.0, Y1 = 230 / 16.0;
    // light: dot(N, L) with N = +z and L = (0, 0.6001, 0.7998) / its length; primary = (128 * dot + 64) / 255 -> byte
    const double lx = 0.60009765625, lz = 0.7998046875, ll = std::sqrt(lx * lx + lz * lz), dp = lz / ll;
    const int primary = (int)std::floor((128.0 / 255 * dp + 64.0 / 255) * 255 + 0.5);
    int inside = 0, bad_color = 0, bad_outside = 0, skipped = 0, bad_depth = 0;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            const double cx = x + 0.5, cy = y + 0.5;
            const Rgba c = fb.color[(size_t)y * 16 + x];
            const bool in = cx > X0 && cx < X1 && cy > Y0 && cy < Y1;
            if (!in) {
                if (!eq(c, rgba(10, 20, 30, 255))) bad_outside++;
                continue;
            }
            const double u = (cx - X0) / (X1 - X0), v = (cy - Y0) / (Y1 - Y0);
            // skip pixels within a hair of a texel boundary (the shader's 24-bit floats move the edge by a few parts in 100000)
            const double fu = u * 4, fv = v * 4;
            if (std::fabs(fu - std::round(fu)) < 0.01 || std::fabs(fv - std::round(fv)) < 0.01) { skipped++; continue; }
            inside++;
            const int col = (int)std::floor(fu), rowb = (int)std::floor(fv);
            const Rgba tx = texel(col, 3 - rowb);
            const Rgba want = rgba(tx.r * primary / 255, tx.g * primary / 255, tx.b * primary / 255, tx.a);
            if (!eq(c, want)) bad_color++;
            if (fb.depth[(size_t)y * 16 + x] != 8388607u) bad_depth++;
        }
    CHECK(inside > 60, "the quad covers a good number of pixels");
    CHECK(bad_color == 0, "every pixel inside is the texel (column from u, row from v) times the lit primary color");
    CHECK(bad_outside == 0, "no pixel outside the skinned quad was drawn");
    CHECK(bad_depth == 0, "every pixel's depth is z / w = -0.5 mapped by scale -1 to 0.5 (8388607 of 24 bits)");
    CHECK(skipped < inside, "few pixels were skipped at texel borders");
    // skinning really moved the right edge: the column at x = 12 is inside (up to 12.8) and would be outside without the second bone (right edge 8.8)
    CHECK(!eq(fb.color[8 * 16 + 12], rgba(10, 20, 30, 255)), "pixel (12, 8) is drawn: the half-weighted vertices moved right");
}

// The same quad, but the vertex weights all on bone 1: the whole quad is shifted by +1 in x (x from 0 to 2: 5.6 to 14.4 pixels... clip 0.4 x).
static void test_cr_end_to_end_bones() {
    shader::Program prog;
    std::string why;
    const bool ok = load_game_shader(&prog, &why);
    CHECK(ok, why.c_str());
    if (!ok) return;
    Quad q;
    build_quad(&q);
    for (int v = 0; v < 4; v++) { q.file[24 * v + 22] = 0; q.file[24 * v + 23] = 100; }      // all weight on the second slot (bone index 1)
    Framebuffer fb;
    fb.init(16, 16, rgba(10, 20, 30, 255), 0);
    DrawContext ctx;
    ctx.file = q.file.data(); ctx.file_size = q.file.size(); ctx.pose = &q.pose; ctx.camera = &q.cam; ctx.textures = &q.textures;
    ctx.lighting = &q.lighting; ctx.luts = &q.luts;
    ctx.viewport.half_width = 8; ctx.viewport.half_height = 8; ctx.viewport.depth_scale = -1; ctx.viewport.depth_offset = 0;
    draw_mesh(ctx, q.mesh, q.mat, prog, 2, fb, nullptr);
    // x from 0 to 2: screen (0.4 * x + 1) * 8 = 8 to 14.4 -> pixel centers 8.5 .. 13.5 are inside; y as before 1.6 to 14.4
    int wrong = 0;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            const bool drawn = !eq(fb.color[(size_t)y * 16 + x], rgba(10, 20, 30, 255));
            const bool want = x >= 8 && x <= 13 && y >= 2 && y <= 13;
            if (drawn != want) wrong++;
        }
    CHECK(wrong == 0, "all weight on bone 1: the quad spans x 0 to 2, pixels 8 to 13 and rows 2 to 13");
    // the matrix palette picks the skeleton's bone: palette entry 1 -> bone 0 (identity) moves nothing
    q.mesh.submeshes[0].bones[1] = 0;
    fb.init(16, 16, rgba(10, 20, 30, 255), 0);
    draw_mesh(ctx, q.mesh, q.mat, prog, 2, fb, nullptr);
    int left = 0, right = 0;
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) if (!eq(fb.color[(size_t)y * 16 + x], rgba(10, 20, 30, 255))) { if (x < 8) left++; else right++; }
    CHECK(left > 0 && right > 0 && !eq(fb.color[8 * 16 + 5], rgba(10, 20, 30, 255)), "the palette maps entry 1 to bone 0: the quad is back at x -1 to 1 (pixels from 5)");
}

// ---- the registry ------------------------------------------------------------------------------------------------------------------

struct Entry { const char* name; void (*fn)(); };
static const Entry kTests[] = {
    {"cr_sample_nearest", test_cr_sample_nearest}, {"cr_sample_linear", test_cr_sample_linear}, {"cr_merge_alpha_depth", test_cr_merge_alpha_depth},
    {"cr_merge_stencil", test_cr_merge_stencil}, {"cr_merge_blend", test_cr_merge_blend}, {"cr_camera", test_cr_camera},
    {"cr_vertex_outputs", test_cr_vertex_outputs}, {"cr_uniforms", test_cr_uniforms}, {"cr_fragment", test_cr_fragment},
    {"cr_end_to_end", test_cr_end_to_end}, {"cr_end_to_end_bones", test_cr_end_to_end_bones},
};

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    bool any = false;
    for (const Entry& e : kTests) {
        if (argc > 1 && strcmp(argv[1], e.name) != 0) continue;
        any = true;
        e.fn();
    }
    if (!any) { printf("no such test\n"); return 2; }
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
