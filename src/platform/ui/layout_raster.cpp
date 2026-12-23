#include "layout_raster.h"

#include "../assets/message_text.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "../../crt/game_sine.h"
#include "../assets/font_layout.h"
#include "../assets/lim.h"
#include "../gfx/combiner/combiner.h"

namespace albw_ui {

using namespace albw_assets;
using albw_gfx::Rgba;

namespace {

// ---- 2 x 3 matrices (x' = a x + c y + e, y' = b x + d y + f) ----------------------------------------------------------------------

struct Mat {
    double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    double z = 0;                     // how far out of the screen, for RasterOptions::distance
    void apply(double x, double y, double* ox, double* oy) const { *ox = a * x + c * y + e; *oy = b * x + d * y + f; }
};
Mat mul(const Mat& p, const Mat& q) {       // p after q: (p * q)(v) = p(q(v))
    Mat r;
    r.a = p.a * q.a + p.c * q.b;
    r.b = p.b * q.a + p.d * q.b;
    r.c = p.a * q.c + p.c * q.d;
    r.d = p.b * q.c + p.d * q.d;
    r.e = p.a * q.e + p.c * q.f + p.e;
    r.f = p.b * q.e + p.d * q.f + p.f;
    r.z = p.z + q.z;
    return r;
}
Mat translate(double x, double y, double z) { Mat m; m.e = x; m.f = y; m.z = z; return m; }
Mat scale_m(double x, double y) { Mat m; m.a = x; m.d = y; return m; }
// The layout library's sine and cosine of an angle in degrees: the angle times 256/360 (the float 0x3F360B61) through the game's table
// routine 0x003E183C, which game_sine.h reproduces. Pane rotation (0x003FFC30) and texture rotation (0x00568BD8) both use it.
void layout_sin_cos(double deg, double* s, double* c) {
    float sn, cs;
    albw_crt::game_sin_cos((float)deg * 0.71111113f, &sn, &cs);
    *s = sn; *c = cs;
}
Mat rotate_m(double deg) {
    double s, c;
    layout_sin_cos(deg, &s, &c);
    Mat m;
    m.a = c; m.b = s; m.c = -s; m.d = c;
    return m;
}

// ---- the canvas -------------------------------------------------------------------------------------------------------------------

struct Canvas {
    int w = 0, h = 0;
    double scale = 1;                 // output pixels per layout pixel
    std::vector<uint8_t> px;          // RGBA, row 0 the top
    uint8_t* at(int x, int y) { return &px[((size_t)y * (size_t)w + (size_t)x) * 4]; }
};

// ---- texture sampling -------------------------------------------------------------------------------------------------------------

enum { kClamp = 0, kRepeat = 1, kMirror = 2 };

int wrap_index(int i, int n, int mode) {
    if (n <= 0) return 0;
    switch (mode) {
        case kRepeat: { int m = i % n; return m < 0 ? m + n : m; }
        case kMirror: {
            int p = i % (2 * n);
            if (p < 0) p += 2 * n;
            return p < n ? p : 2 * n - 1 - p;
        }
        default: return i < 0 ? 0 : i >= n ? n - 1 : i;
    }
}

struct Sample { double r, g, b, a; };      // 0 to 255

Sample texel(const RasterTexture& t, int x, int y, int ws, int wt) {
    x = wrap_index(x, (int)t.width, ws);
    y = wrap_index(y, (int)t.height, wt);
    const uint8_t* p = &t.rgba[((size_t)y * t.width + (size_t)x) * 4];
    return {(double)p[0], (double)p[1], (double)p[2], (double)p[3]};
}

// (u, v) 0 to 1 span the visible part of the image, v from the top.
Rgba sample(const RasterTexture& t, double u, double v, int ws, int wt, bool linear) {
    const double fx = u * t.visible_width, fy = v * t.visible_height;
    Sample s;
    if (!linear) {
        s = texel(t, (int)std::floor(fx), (int)std::floor(fy), ws, wt);
    } else {
        const double gx = fx - 0.5, gy = fy - 0.5;
        const int x0 = (int)std::floor(gx), y0 = (int)std::floor(gy);
        const double tx = gx - x0, ty = gy - y0;
        const Sample a = texel(t, x0, y0, ws, wt), b = texel(t, x0 + 1, y0, ws, wt), c = texel(t, x0, y0 + 1, ws, wt), d = texel(t, x0 + 1, y0 + 1, ws, wt);
        auto mix = [&](double p, double q, double r, double z) { return (p * (1 - tx) + q * tx) * (1 - ty) + (r * (1 - tx) + z * tx) * ty; };
        s = {mix(a.r, b.r, c.r, d.r), mix(a.g, b.g, c.g, d.g), mix(a.b, b.b, c.b, d.b), mix(a.a, b.a, c.a, d.a)};
    }
    auto q = [](double x) { return (uint8_t)std::min(255.0, std::max(0.0, std::floor(x + 0.5))); };
    return Rgba{q(s.r), q(s.g), q(s.b), q(s.a)};
}

// ---- the pipeline a material sets up ----------------------------------------------------------------------------------------------

// Blend factors and equations as the PICA200 numbers them.
enum { kFactorZero = 0, kFactorOne, kFactorSrcColor, kFactorOneMinusSrcColor, kFactorDstColor, kFactorOneMinusDstColor, kFactorSrcAlpha,
       kFactorOneMinusSrcAlpha, kFactorDstAlpha, kFactorOneMinusDstAlpha };
enum { kEqAdd = 0, kEqSub, kEqRevSub, kEqMin, kEqMax };
enum { kFuncNever = 0, kFuncAlways, kFuncEqual, kFuncNotEqual, kFuncLess, kFuncLessEqual, kFuncGreater, kFuncGreaterEqual };

struct Blend {
    bool enable = true;
    int eq_rgb = kEqAdd, eq_a = kEqAdd;
    int src_rgb = kFactorSrcAlpha, dst_rgb = kFactorOneMinusSrcAlpha, src_a = kFactorSrcAlpha, dst_a = kFactorOneMinusSrcAlpha;
};

struct Pipeline {
    albw_gfx::CombinerConfig combiner;
    int textures = 0;
    const RasterTexture* tex[3] = {nullptr, nullptr, nullptr};
    int wrap_s[3] = {0, 0, 0}, wrap_t[3] = {0, 0, 0};
    bool linear[3] = {true, true, true};
    bool alpha_test = false;
    int alpha_func = kFuncAlways;
    uint8_t alpha_ref = 0;
    Blend blend;
};

// The stage templates the game copies for layout materials (USA 006A860C-006A8714 by albw-native's reading of the EU copy).
using namespace albw_gfx;
enum : uint8_t { S_PRIM = kSrcPrimaryColor, S_T0 = kSrcTexture0, S_T1 = kSrcTexture1, S_T2 = kSrcTexture2, S_BUF = kSrcPreviousBuffer, S_K = kSrcConstant, S_PREV = kSrcPrevious };

TevStage stage(uint8_t s0, uint8_t s1, uint8_t s2, uint8_t a0, uint8_t a1, uint8_t a2, uint8_t o0, uint8_t o1, uint8_t o2, uint8_t cr, uint8_t ca, Rgba k) {
    TevStage s;
    s.color_source[0] = s0; s.color_source[1] = s1; s.color_source[2] = s2;
    s.alpha_source[0] = a0; s.alpha_source[1] = a1; s.alpha_source[2] = a2;
    s.color_operand[0] = o0; s.color_operand[1] = o1; s.color_operand[2] = o2;
    s.color_op = cr;
    s.alpha_op = ca;
    s.constant = k;
    return s;
}
const Rgba kWhite{255, 255, 255, 255}, kZero{0, 0, 0, 0};

TevStage t_const() { return stage(S_K, S_K, S_K, S_K, S_K, S_K, 0, 0, 0, kOpReplace, kOpReplace, kWhite); }
TevStage t_tex0() { return stage(S_T0, S_T0, S_K, S_T0, S_K, S_K, 0, 0, 0, kOpReplace, kOpReplace, kWhite); }
TevStage t_tex0_premult() { return stage(S_T0, S_T0, S_K, S_T0, S_K, S_K, 0, kColorAlpha, 0, kOpModulate, kOpReplace, kWhite); }
TevStage t_n_int(uint8_t t) { return stage(t, S_PREV, t, t, S_PREV, t, 0, 0, kColorAlpha, kOpInterpolate, kOpReplace, kWhite); }
TevStage t_n_mod(uint8_t t) { return stage(t, S_PREV, t, t, S_PREV, t, 0, 0, kColorAlpha, kOpModulate, kOpReplace, kWhite); }
TevStage t_n_add(uint8_t t) { return stage(t, t, S_PREV, t, S_PREV, t, 0, kColorAlpha, 0, kOpMultiplyAdd, kOpReplace, kWhite); }
TevStage t_n_pre(uint8_t t) { return stage(t, t, S_PREV, t, S_PREV, t, 0, kColorAlpha, 0, kOpModulate, kOpReplace, kWhite); }
TevStage t_2_sub() { return stage(S_BUF, S_PREV, S_PREV, S_T2, S_PREV, S_T2, 0, 0, 0, kOpSubtract, kOpReplace, kWhite); }
TevStage t_2_mul() { return stage(S_BUF, S_BUF, S_PREV, S_T2, S_PREV, S_T2, kColorOneMinusSrc, 0, 0, kOpInterpolate, kOpReplace, kWhite); }

// Draw-begin state: stage 3 the white color, stage 4 a mix of black and stage 3 by the buffer, stage 5 the vertex color times that.
void set_draw_begin(albw_gfx::CombinerConfig* c, Rgba white, Rgba black) {
    c->stage[3] = stage(S_K, S_K, S_K, S_K, S_K, S_K, 0, 0, 0, kOpReplace, kOpReplace, white);
    c->stage[4] = stage(S_PREV, S_K, S_BUF, S_PREV, S_K, S_BUF, 0, 0, 0, kOpInterpolate, kOpInterpolate, black);
    c->stage[5] = stage(S_PRIM, S_PREV, S_PREV, S_PRIM, S_PREV, S_PREV, 0, 0, 0, kOpModulate, kOpModulate, kZero);
}

// A texture blend mode of the file's TEV entry: the game remaps 1, 2 to themselves, 3 to 4, 5 to 3, anything else to 0; the second byte
// 1 says the alpha is multiplied (else added). With no stages, or one for the second texture, the mode is 0.
int blend_mode_of(const LayoutMaterial& m, int k, bool* alpha_mul) {
    *alpha_mul = false;
    if (m.tev.empty()) return 0;
    if (k == 1 && m.tev.size() < 2) return 0;
    if ((size_t)k >= m.tev.size()) return 0;
    *alpha_mul = m.tev[(size_t)k].second == 1;
    switch (m.tev[(size_t)k].first) {
        case 1: return 1;
        case 2: return 2;
        case 3: return 4;
        case 5: return 3;
        default: return 0;
    }
}

void set_buffer_update(albw_gfx::CombinerConfig* c, uint32_t e0) {
    c->buffer_update_color = (uint8_t)(e0 >> 8 & 15);
    c->buffer_update_alpha = (uint8_t)(e0 >> 12 & 15);
}

bool setup_combiner(const LayoutMaterial& m, const RasterTexture* const* tex, int n, albw_gfx::CombinerConfig* c) {
    *c = albw_gfx::CombinerConfig();
    auto ao = [&](int i) { return tex[i] && tex[i]->alpha_only; };
    auto rgb_const = [](TevStage s, bool yes) { if (yes) s.color_source[0] = S_K; return s; };
    auto alpha_patch = [](TevStage s, bool mul) { s.alpha_op = mul ? kOpModulate : kOpAdd; return s; };
    if (n == 0) {
        c->stage[0] = t_const();
        set_buffer_update(c, 0x1100);
    } else if (n == 1) {
        c->stage[0] = rgb_const(t_tex0(), ao(0));
        set_buffer_update(c, 0x1100);
    } else if (n == 2) {
        bool mul = false;
        const int mode = blend_mode_of(m, 0, &mul);
        TevStage s0, s1, s2;
        bool three = false;
        uint32_t e0 = 0x2200;
        switch (mode) {
            case 1: s0 = t_tex0(); s1 = t_n_mod(S_T1); break;
            case 2: s0 = t_tex0_premult(); s1 = t_n_add(S_T1); break;
            case 3: s0 = t_tex0_premult(); s1 = t_n_pre(S_T1); s2 = t_2_sub(); three = true; e0 = 0x2500; break;
            case 4: s0 = t_tex0_premult(); s1 = t_n_pre(S_T1); s2 = t_2_mul(); three = true; e0 = 0x2500; break;
            default: s0 = t_tex0(); s1 = t_n_int(S_T1); break;
        }
        c->stage[0] = rgb_const(s0, ao(0));
        c->stage[1] = alpha_patch(rgb_const(s1, ao(1)), mul);
        if (three) c->stage[2] = s2;
        set_buffer_update(c, e0);
    } else {
        bool mul1 = false, mul2 = false;
        const int mode1 = blend_mode_of(m, 0, &mul1), mode2 = blend_mode_of(m, 1, &mul2);
        TevStage s0, s1, s2;
        if (mode1 == 1) { s0 = t_tex0(); s1 = t_n_mod(S_T1); }
        else if (mode1 == 2) { s0 = t_tex0_premult(); s1 = t_n_add(S_T1); }
        else { s0 = t_tex0(); s1 = t_n_int(S_T1); }
        if (mode2 == 1) s2 = t_n_mod(S_T2);
        else if (mode2 == 2) s2 = t_n_add(S_T2);
        else s2 = t_n_int(S_T2);
        c->stage[0] = rgb_const(s0, ao(0));
        c->stage[1] = alpha_patch(rgb_const(s1, ao(1)), mul1);
        c->stage[2] = alpha_patch(rgb_const(s2, ao(2)), mul2);
        set_buffer_update(c, 0x4400);
    }
    return true;
}

// The blend a material asks for: the file's operation, source and destination numbers become the PICA200's.
void blend_from(const LayoutBlend& b, const LayoutBlend& a, bool separate, Blend* out, bool* logic) {
    static const uint8_t OPT[6] = {0, 0, 1, 2, 3, 4};
    static const uint8_t SRC[8] = {0, 1, 4, 5, 6, 7, 8, 9};
    static const uint8_t DST[8] = {0, 1, 2, 3, 6, 7, 8, 9};
    *logic = false;
    if (b.op == 0) {
        if (b.logic != 0) { *logic = true; return; }
        out->enable = false;                  // blending off: the source replaces the destination
        return;
    }
    const LayoutBlend& al = separate ? a : b;
    out->enable = true;
    out->eq_rgb = OPT[b.op % 6];
    out->eq_a = OPT[al.op % 6];
    out->src_rgb = SRC[b.src & 7];
    out->dst_rgb = DST[b.dst & 7];
    out->src_a = SRC[al.src & 7];
    out->dst_a = DST[al.dst & 7];
}

bool setup_pipeline(const LayoutMaterial& m, const Layout& lay, const RasterResources& res, Pipeline* p, RasterReport* rep, std::string* why) {
    *p = Pipeline();
    if (!m.detail) { *why = "a material the reader could not read in full"; if (rep) rep->skipped_unsupported++; return false; }
    const int n = (int)std::min<size_t>(m.textures.size(), 3);
    p->textures = n;
    for (int i = 0; i < n; i++) {
        const RasterTexture* t = res.texture ? res.texture(m.textures[(size_t)i]) : nullptr;
        if (!t || t->rgba.empty() || !t->width || !t->height) { *why = "missing texture " + m.textures[(size_t)i]; if (rep) rep->skipped_missing_texture++; return false; }
        p->tex[i] = t;
        if ((size_t)i < m.maps.size()) {
            p->wrap_s[i] = m.maps[(size_t)i].wrap_s;
            p->wrap_t[i] = m.maps[(size_t)i].wrap_t;
            p->linear[i] = m.maps[(size_t)i].mag_filter != 0;
        }
    }
    (void)lay;
    setup_combiner(m, p->tex, n, &p->combiner);
    const Rgba white{m.white.r, m.white.g, m.white.b, m.white.a}, black{m.black.r, m.black.g, m.black.b, m.black.a};
    set_draw_begin(&p->combiner, white, black);
    if (m.has_alpha_compare) {
        static const uint8_t FUNC[8] = {0, 4, 5, 2, 3, 7, 6, 1};
        p->alpha_test = true;
        p->alpha_func = FUNC[m.alpha_func & 7];
        p->alpha_ref = (uint8_t)(uint32_t)(0.5f + m.alpha_ref * 255.0f);
    }
    if (m.has_blend) {
        bool logic = false;
        blend_from(m.blend, m.blend_alpha, m.has_blend_alpha, &p->blend, &logic);
        if (logic) { *why = "a logic-operation blend"; if (rep) rep->skipped_unsupported++; return false; }
    }
    return true;
}

// ---- per-pixel work -----------------------------------------------------------------------------------------------------------------

bool alpha_passes(int func, uint8_t a, uint8_t ref) {
    switch (func) {
        case kFuncNever: return false;
        case kFuncAlways: return true;
        case kFuncEqual: return a == ref;
        case kFuncNotEqual: return a != ref;
        case kFuncLess: return a < ref;
        case kFuncLessEqual: return a <= ref;
        case kFuncGreater: return a > ref;
        default: return a >= ref;
    }
}

double factor_of(int f, const double s[4], const double d[4], int ch, bool alpha_channel) {
    switch (f) {
        case kFactorZero: return 0;
        case kFactorOne: return 1;
        case kFactorSrcColor: return alpha_channel ? s[3] : s[ch];
        case kFactorOneMinusSrcColor: return 1 - (alpha_channel ? s[3] : s[ch]);
        case kFactorDstColor: return alpha_channel ? d[3] : d[ch];
        case kFactorOneMinusDstColor: return 1 - (alpha_channel ? d[3] : d[ch]);
        case kFactorSrcAlpha: return s[3];
        case kFactorOneMinusSrcAlpha: return 1 - s[3];
        case kFactorDstAlpha: return d[3];
        default: return 1 - d[3];
    }
}

void blend_pixel(uint8_t* dst, Rgba src, const Blend& b) {
    if (!b.enable) { dst[0] = src.r; dst[1] = src.g; dst[2] = src.b; dst[3] = src.a; return; }
    const double s[4] = {src.r / 255.0, src.g / 255.0, src.b / 255.0, src.a / 255.0};
    const double d[4] = {dst[0] / 255.0, dst[1] / 255.0, dst[2] / 255.0, dst[3] / 255.0};
    for (int ch = 0; ch < 4; ch++) {
        const bool al = ch == 3;
        const int eq = al ? b.eq_a : b.eq_rgb;
        const int fs = al ? b.src_a : b.src_rgb, fd = al ? b.dst_a : b.dst_rgb;
        const double ps = s[ch] * factor_of(fs, s, d, ch, al), pd = d[ch] * factor_of(fd, s, d, ch, al);
        double v;
        switch (eq) {
            case kEqSub: v = ps - pd; break;
            case kEqRevSub: v = pd - ps; break;
            case kEqMin: v = std::min(s[ch], d[ch]); break;
            case kEqMax: v = std::max(s[ch], d[ch]); break;
            default: v = ps + pd; break;
        }
        dst[ch] = (uint8_t)std::min(255.0, std::max(0.0, std::floor(v * 255.0 + 0.5)));
    }
}

// One corner of a quad: its place on the canvas (output pixels), its color (0 to 255 per channel) and its texture coordinates (per unit).
struct Corner {
    double x = 0, y = 0;
    double color[4] = {255, 255, 255, 255};
    double uv[3][2] = {{0, 0}, {0, 0}, {0, 0}};
};

// What colors a pixel: a material's pipeline, or a glyph's coverage.
struct PixelShader {
    const Pipeline* pipe = nullptr;
    // a glyph sheet pass: sampled alpha times `white_alpha` with the vertex color
    const RasterTexture* glyph = nullptr;
    double glyph_alpha = 1;       // the pane's alpha times the material's white alpha, 0 to 1
    Rgba glyph_rgb{255, 255, 255, 255};
    bool glyph_linear = true;
};

Rgba shade(const PixelShader& ps, const double color[4], const double uv[3][2]) {
    auto q = [](double x) { return (uint8_t)std::min(255.0, std::max(0.0, std::floor(x + 0.5))); };
    if (ps.glyph) {
        const Rgba s = sample(*ps.glyph, uv[0][0], uv[0][1], kClamp, kClamp, ps.glyph_linear);
        // stage 0 gives alpha = the sheet's alpha; stage 4 mixes 0 to the white color's alpha by it; stage 5 multiplies by the vertex color
        const double a = (s.a / 255.0) * ps.glyph_alpha * (color[3] / 255.0);
        return Rgba{q(ps.glyph_rgb.r * (color[0] / 255.0)), q(ps.glyph_rgb.g * (color[1] / 255.0)), q(ps.glyph_rgb.b * (color[2] / 255.0)), q(a * 255.0)};
    }
    const Pipeline& p = *ps.pipe;
    albw_gfx::CombinerInputs in;
    in.primary = Rgba{q(color[0]), q(color[1]), q(color[2]), q(color[3])};
    for (int i = 0; i < p.textures; i++) in.texture[i] = sample(*p.tex[i], uv[i][0], uv[i][1], p.wrap_s[i], p.wrap_t[i], p.linear[i]);
    return albw_gfx::combine(p.combiner, in);
}

// Fills one triangle by the center rule (a pixel whose center is inside; one centered on a left or a bottom edge is taken, on the others not,
// as on the 3DS, whose picture lies on its side: docs/cpu-render.md).
void fill_triangle(Canvas& cv, const PixelShader& ps, const Pipeline* blend_pipe, const Corner& v0, const Corner& v1, const Corner& v2, int* written) {
    const double area = (v1.x - v0.x) * (v2.y - v0.y) - (v1.y - v0.y) * (v2.x - v0.x);
    if (area == 0 || !std::isfinite(area)) return;
    const double sign = area > 0 ? 1 : -1;
    const double minx = std::min({v0.x, v1.x, v2.x}), maxx = std::max({v0.x, v1.x, v2.x});
    const double miny = std::min({v0.y, v1.y, v2.y}), maxy = std::max({v0.y, v1.y, v2.y});
    const int x0 = std::max(0, (int)std::floor(minx - 0.5)), x1 = std::min(cv.w - 1, (int)std::ceil(maxx + 0.5));
    const int y0 = std::max(0, (int)std::floor(miny - 0.5)), y1 = std::min(cv.h - 1, (int)std::ceil(maxy + 0.5));
    // a left or a flat bottom edge a -> b of a triangle of positive orientation (y down on screen)
    auto taken = [&](const Corner& a, const Corner& b) {
        double dx = (b.x - a.x) * sign, dy = (b.y - a.y) * sign;
        return (dy == 0 && dx < 0) || dy < 0;
    };
    const bool tl0 = taken(v1, v2), tl1 = taken(v2, v0), tl2 = taken(v0, v1);
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            const double px = x + 0.5, py = y + 0.5;
            const double w0 = ((v2.x - v1.x) * (py - v1.y) - (v2.y - v1.y) * (px - v1.x)) * sign;
            const double w1 = ((v0.x - v2.x) * (py - v2.y) - (v0.y - v2.y) * (px - v2.x)) * sign;
            const double w2 = ((v1.x - v0.x) * (py - v0.y) - (v1.y - v0.y) * (px - v0.x)) * sign;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            if ((w0 == 0 && !tl0) || (w1 == 0 && !tl1) || (w2 == 0 && !tl2)) continue;
            const double inv = 1.0 / (std::fabs(area));
            const double b0 = w0 * inv, b1 = w1 * inv, b2 = w2 * inv;
            double color[4], uv[3][2];
            for (int c = 0; c < 4; c++) color[c] = v0.color[c] * b0 + v1.color[c] * b1 + v2.color[c] * b2;
            for (int t = 0; t < 3; t++)
                for (int c = 0; c < 2; c++) uv[t][c] = v0.uv[t][c] * b0 + v1.uv[t][c] * b1 + v2.uv[t][c] * b2;
            const Rgba out = shade(ps, color, uv);
            if (blend_pipe->alpha_test && !alpha_passes(blend_pipe->alpha_func, out.a, blend_pipe->alpha_ref)) continue;
            blend_pixel(cv.at(x, y), out, blend_pipe->blend);
            (*written)++;
        }
    }
}

// A quad as the game draws it: the strip top left, bottom left, top right, bottom right (two triangles sharing bottom left - top right).
void fill_quad(Canvas& cv, const PixelShader& ps, const Pipeline* blend_pipe, const Corner c[4], int* written) {   // c: TL, TR, BL, BR
    fill_triangle(cv, ps, blend_pipe, c[0], c[2], c[1], written);
    fill_triangle(cv, ps, blend_pipe, c[2], c[3], c[1], written);
}

// ---- traversal ----------------------------------------------------------------------------------------------------------------------

struct Item {
    const Layout* layout;
    int index;
    Mat m;                   // pane space (anchor at the origin, y up) to layout space (origin at the middle, y up)
    double alpha;            // 0 to 1, with the inheritance applied
    float size[2];           // after a part's override
    std::string path;
    std::string parts;       // the names of the parts it sits in, outermost first, joined by '_' (empty at the page's own level)
};

struct Walk {
    const LayoutResolver* resolve;
    std::vector<Item>* items;
    RasterReport* rep;
    int hidden = 0;
};

void walk_pane(Walk& w, const Layout& lay, int idx, const Mat& parent, double parent_alpha, const std::vector<PartProperty>* props, int depth, const std::string& path, const std::string& parts);

void walk_children(Walk& w, const Layout& lay, int idx, const Mat& m, double alpha, const std::vector<PartProperty>* props, int depth, const std::string& path, const std::string& parts) {
    for (int c : lay.panes[(size_t)idx].children) walk_pane(w, lay, c, m, alpha, props, depth, path, parts);
}

void walk_pane(Walk& w, const Layout& lay, int idx, const Mat& parent, double parent_alpha, const std::vector<PartProperty>* props, int depth, const std::string& path, const std::string& parts) {
    const LayoutPane& p = lay.panes[(size_t)idx];
    if (!p.visible) { w.hidden++; return; }
    float tr[3] = {p.translate[0], p.translate[1], p.translate[2]}, sc[2] = {p.scale[0], p.scale[1]}, sz[2] = {p.size[0], p.size[1]};
    if (props) {
        for (const PartProperty& pr : *props) {
            if (pr.name != p.name || !pr.has_basic) continue;
            if (pr.basic_usage & 0x08) { tr[0] = pr.basic[2]; tr[1] = pr.basic[3]; tr[2] = pr.basic[4]; }
            if (pr.basic_usage & 0x10) { sz[0] = pr.basic[10]; sz[1] = pr.basic[11]; }
            if (pr.basic_usage & 0x20) { sc[0] = pr.basic[8]; sc[1] = pr.basic[9]; }
            break;
        }
    }
    const double alpha = (double)p.alpha / 255.0 * (p.alpha_inherited ? parent_alpha : 1.0);
    Mat m = mul(parent, mul(translate(tr[0], tr[1], tr[2]), mul(rotate_m(p.rotate[2]), scale_m(sc[0], sc[1]))));
    if ((p.rotate[0] != 0 || p.rotate[1] != 0) && w.rep) w.rep->rotated_x_or_y++;
    Item it;
    it.layout = &lay;
    it.index = idx;
    it.m = m;
    it.alpha = alpha;
    it.size[0] = sz[0];
    it.size[1] = sz[1];
    it.path = path.empty() ? p.name : path + "/" + p.name;
    it.parts = parts;
    if (alpha <= 0.0) { w.hidden++; return; }       // hidden by alpha: nothing of it or its children shows (as layout.h's shown())
    w.items->push_back(it);
    if (p.kind != PaneKind::Part) { walk_children(w, lay, idx, m, alpha, props, depth, it.path, parts); return; }
    const Layout* sub = (*w.resolve) ? (*w.resolve)(p.part_layout) : nullptr;
    if (!sub || sub->panes.empty()) { if (w.rep) w.rep->parts_missing++; return; }
    if (depth + 1 > kMaxPartDepth) return;
    const LayoutPane& root = sub->panes[0];
    if (!root.visible) { w.hidden++; return; }
    Mat rm = mul(m, mul(scale_m(p.magnify[0], p.magnify[1]), mul(translate(root.translate[0], root.translate[1], root.translate[2]), mul(rotate_m(root.rotate[2]), scale_m(root.scale[0], root.scale[1])))));
    const double ralpha = alpha * (double)root.alpha / 255.0;
    walk_children(w, *sub, 0, rm, ralpha, &p.properties, depth + 1, it.path, parts.empty() ? p.name : parts + "_" + p.name);
}

// A pane's rectangle in its own space (y up): left, top, width, height.
void pane_rect(const LayoutPane& p, const float size[2], double* l, double* t, double* wd, double* ht) {
    const int ax = p.origin & 3, ay = (p.origin >> 2) & 3;
    *wd = size[0];
    *ht = size[1];
    *l = ax == 1 ? 0 : ax == 2 ? -*wd : -*wd / 2;
    *t = ay == 1 ? 0 : ay == 2 ? *ht : *ht / 2;
}

// ---- drawing a pane -------------------------------------------------------------------------------------------------------------------

struct Ctx {
    Canvas* cv;
    const RasterResources* res;
    RasterReport* rep;
    const RasterOptions* opt;
    double half_w, half_h;
};

void to_canvas(const Ctx& c, const Mat& m, double x, double y, double* ox, double* oy) {
    double lx, ly;
    m.apply(x, y, &lx, &ly);
    const double nearer = c.opt->distance > 0 ? c.opt->distance / (c.opt->distance - m.z) : 1;
    lx *= nearer;
    ly *= nearer;
    *ox = (c.half_w + lx) * c.cv->scale;
    *oy = (c.half_h - ly) * c.cv->scale;
}

void note(const Ctx& c, const std::string& s) {
    if (c.rep && c.rep->notes.size() < 64) c.rep->notes.push_back(s);
}

const double kDefaultUv[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};

// Texture coordinates of the quad's four corners for the material's texture `i`: its generator's source, then the transform.
void corner_uvs(const LayoutMaterial& m, const LayoutQuad& q, int i, const Mat& pane_m, const Ctx& c, double l, double t, double w, double h,
                const RasterTexture& texture, double out[4][2]) {
    int source = 0;
    if ((size_t)i < m.gens.size()) source = m.gens[(size_t)i].source;
    double base[4][2];
    if (source <= 2) {
        const size_t set = (size_t)source;
        for (int k = 0; k < 4; k++) {
            if (set < q.texcoords.size()) { base[k][0] = q.texcoords[set][(size_t)(2 * k)]; base[k][1] = q.texcoords[set][(size_t)(2 * k + 1)]; }
            else { base[k][0] = kDefaultUv[k][0]; base[k][1] = kDefaultUv[k][1]; }
        }
    } else {
        // A projection (0x003FF2A8): the picture at its own size times the generator's scale, or the layout's size when flag bit 0 is set, its
        // middle at the layout's (source 3) or at the pane's own place (4), moved by the generator's translate. Pixels, y up.
        size_t pj = 0;
        for (int g = 0; g < i && (size_t)g < m.gens.size(); g++) if (m.gens[(size_t)g].source >= 3) pj++;
        LayoutProjGen pg;
        if (pj < m.proj.size()) pg = m.proj[pj];
        const double wide = ((pg.flags & 1) ? 2 * c.half_w : texture.visible_width) * pg.scale[0], high = ((pg.flags & 1) ? 2 * c.half_h : texture.visible_height) * pg.scale[1];
        const double mx = pg.translate[0] + (source == 4 ? pane_m.e : 0), my = pg.translate[1] + (source == 4 ? pane_m.f : 0);
        const double cx[4] = {l, l + w, l, l + w}, cy[4] = {t, t, t - h, t - h};
        for (int k = 0; k < 4; k++) {
            double x, y;
            pane_m.apply(cx[k], cy[k], &x, &y);
            base[k][0] = wide != 0 ? (x - mx) / wide + 0.5 : 0;
            base[k][1] = high != 0 ? 0.5 - (y - my) / high : 0;
        }
    }
    LayoutTexSrt srt;
    if ((size_t)i < m.srts.size()) srt = m.srts[(size_t)i];
    double sn, cs;
    layout_sin_cos(srt.rotate, &sn, &cs);
    for (int k = 0; k < 4; k++) {
        double x = (base[k][0] - 0.5) * srt.scale[0], y = (base[k][1] - 0.5) * srt.scale[1];
        out[k][0] = x * cs - y * sn + 0.5 + srt.translate[0];
        out[k][1] = x * sn + y * cs + 0.5 + srt.translate[1];
    }
}

// Draws one rectangle (a picture, a window's content or one of its frames) of a pane with a material.
void draw_rect(const Ctx& c, const Layout& lay, const Item& it, int material, const LayoutQuad& quad, double l, double t, double w, double h,
               const double (*uv_override)[4][2], const LayoutRgba* colors_override) {
    if (material < 0 || (size_t)material >= lay.materials.size()) { c.rep->skipped_unsupported++; note(c, it.path + ": no material"); return; }
    const LayoutMaterial& m = lay.materials[(size_t)material];
    Pipeline pipe;
    std::string why;
    if (!setup_pipeline(m, lay, *c.res, &pipe, c.rep, &why)) { note(c, it.path + ": " + why); return; }
    Corner cn[4];
    const double cxs[4] = {l, l + w, l, l + w}, cys[4] = {t, t, t - h, t - h};
    for (int k = 0; k < 4; k++) {
        to_canvas(c, it.m, cxs[k], cys[k], &cn[k].x, &cn[k].y);
        const LayoutRgba& col = colors_override ? colors_override[k] : quad.color[k];
        cn[k].color[0] = col.r; cn[k].color[1] = col.g; cn[k].color[2] = col.b;
        cn[k].color[3] = col.a * it.alpha;
    }
    for (int i = 0; i < pipe.textures; i++) {
        double uv[4][2];
        if (uv_override && (m.gens.size() <= (size_t)i || m.gens[(size_t)i].source <= 2)) {
            LayoutQuad q;
            std::array<float, 8> a;
            for (int k = 0; k < 4; k++) { a[(size_t)(2 * k)] = (float)uv_override[i][k][0]; a[(size_t)(2 * k + 1)] = (float)uv_override[i][k][1]; }
            q.texcoords.assign(3, a);
            corner_uvs(m, q, i, it.m, c, l, t, w, h, *pipe.tex[i], uv);
        } else {
            corner_uvs(m, quad, i, it.m, c, l, t, w, h, *pipe.tex[i], uv);
        }
        for (int k = 0; k < 4; k++) { cn[k].uv[i][0] = uv[k][0]; cn[k].uv[i][1] = uv[k][1]; }
    }
    PixelShader ps;
    ps.pipe = &pipe;
    int written = 0;
    fill_quad(*c.cv, ps, &pipe, cn, &written);
    c.rep->pixels_written += written;
    c.rep->rects_drawn++;
}

void draw_picture(const Ctx& c, const Item& it) {
    const LayoutPane& p = it.layout->panes[(size_t)it.index];
    if (p.materials.empty()) { c.rep->skipped_unsupported++; return; }
    double l, t, w, h;
    pane_rect(p, it.size, &l, &t, &w, &h);
    const int before = c.rep->rects_drawn;
    draw_rect(c, *it.layout, it, p.materials[0], p.quad, l, t, w, h, nullptr, nullptr);
    if (c.rep->rects_drawn > before) { c.rep->pictures++; c.rep->panes_drawn++; }
}

void draw_window(const Ctx& c, const Item& it);
void draw_text(const Ctx& c, const Item& it);

}  // namespace

// Window and text drawing are in their own sections below.
namespace {

// A window as the layout library has it (docs/layout-raster.md): the frames first, then the content over them, inset by the frame sizes
// (a horizontal window: by the left and right sizes only) and grown by the inflation.
//
// Each frame piece is a rectangle drawn by the rect shader in its "fit" mode: the piece's draw flags (the tables below, from the draw
// functions of the window, each entry's flip code added) pick how the frame texture lands on it, and the shader works that out per corner
// from the piece's size and the texture's size. fit_uv() is that computation, written from the shader's disassembly (the tests run the
// shader itself and compare).
constexpr uint32_t kFlagFit = 0x2, kFlagTranspose = 0x10000, kFlagScaleX = 0x10, kFlagScaleY = 0x20, kFlagAnchorX = 0x4, kFlagAnchorY = 0x8,
                   kFlagFlipH = 0x20000, kFlagFlipV = 0x40000;
// The flip codes of a frame entry as draw flag words (0x006F8198): none, horizontal, vertical, transposed and horizontal, both, transposed and vertical.
const uint32_t kFlipWords[6] = {0, 0x20000, 0x40000, 0x30000, 0x60000, 0x50000};

// The shader's texture window for the four corners (top left, top right, bottom left, bottom right) of a piece of size w x h on a texture of
// tw x th: out[k] is (u, v) with v counted from the top, before the material's own transform.
void fit_uv(uint32_t flags, double w, double h, double tw, double th, double out[4][2]) {
    const double cxs[4] = {0, 1, 0, 1}, cys[4] = {1, 1, 0, 0};          // n starts as (corner x, 1 + corner y)
    for (int k = 0; k < 4; k++) {
        double nx = cxs[k], ny = cys[k];
        double wx = tw > 0 ? 1.0 / tw : 0, wy = th > 0 ? 1.0 / th : 0;
        if (flags & kFlagTranspose) std::swap(wx, wy);
        wx *= w; wy *= h;
        if (flags & kFlagScaleX) nx *= wx;
        if (flags & kFlagScaleY) ny = ny * wy + 1 - wy;
        wx = 1 - wx; wy = 1 - wy;
        if (flags & kFlagAnchorX) nx += wx;
        if (flags & kFlagAnchorY) ny -= wy;
        if (flags & kFlagFlipH) nx = 1 - nx;
        if (flags & kFlagFlipV) ny = 1 - ny;
        if (flags & kFlagTranspose) { const double ox = nx; nx = 1 - ny; ny = 1 - ox; }
        out[k][0] = nx;
        out[k][1] = 1 - ny;
    }
}

uint32_t flip_word(int code) { return code >= 0 && code < 6 ? kFlipWords[code] : 0; }

void draw_window(const Ctx& c, const Item& it) {
    const LayoutPane& p = it.layout->panes[(size_t)it.index];
    const LayoutWindow& wnd = p.window;
    double l, t, w, h;
    pane_rect(p, it.size, &l, &t, &w, &h);
    const int before = c.rep->rects_drawn;
    const int kind = (wnd.flags >> 2) & 3;                       // 0 around, 1 horizontal, 2 horizontal without content
    const bool draw_content = kind != 2 && !((wnd.flags >> 4) & 1);
    const double fl = wnd.frame_size[0], fr = wnd.frame_size[1], ft = kind == 0 ? wnd.frame_size[2] : 0, fb = kind == 0 ? wnd.frame_size[3] : 0;
    const Layout& lay = *it.layout;
    const size_t nf = wnd.frames.size();
    // A piece: the frame entry whose material it uses, its rectangle, its draw flags (0x00401434 turns them into the record's bits).
    struct Piece { size_t frame; double l, t, w, h; uint32_t flags; };
    std::vector<Piece> pieces;
    auto flips = [&](size_t k) { return flip_word(k < nf ? wnd.frames[k].flip : 0); };
    if (kind == 0 && nf == 1) {
        // 0x00402470: four strips of the one frame, in this order, with fixed turns (the tables 0x006F81B0 and 0x006F8198)
        pieces = {{0, l, t, w - fr, ft, 0x813}, {0, l + w - fr, t, fr, h - fb, 0x923 | 0x20000}, {0, l + fl, t - h + fb, w - fl, fb, 0xB17 | 0x60000},
                  {0, l, t - ft, fl, h - ft, 0xA2B | 0x40000}};
    } else if (kind == 0 && nf == 4) {
        // 0x0040279C: the pinwheel, one frame a strip, each turned by its entry's flip code
        pieces = {{0, l, t, w - fr, ft, 0x813u | flips(0)}, {1, l + w - fr, t, fr, h - fb, 0x923u | flips(1)}, {2, l, t - ft, fl, h - ft, 0xA2Bu | flips(2)},
                  {3, l + fl, t - h + fb, w - fl, fb, 0xB17u | flips(3)}};
    } else if (kind == 0 && nf == 8) {
        // 0x00402B98: four corners, then the left, right, top and bottom sides (the sides' texture at its own size along them)
        static const uint32_t F[8] = {0x3, 0x103, 0x203, 0x303, 0x42B, 0x523, 0x613, 0x717};
        pieces = {{0, l, t, fl, ft, F[0] | flips(0)}, {1, l + w - fr, t, fr, ft, F[1] | flips(1)}, {2, l, t - h + fb, fl, fb, F[2] | flips(2)},
                  {3, l + w - fr, t - h + fb, fr, fb, F[3] | flips(3)}, {4, l, t - ft, fl, h - ft - fb, F[4] | flips(4)},
                  {5, l + w - fr, t - ft, fr, h - ft - fb, F[5] | flips(5)}, {6, l + fl, t, w - fl - fr, ft, F[6] | flips(6)},
                  {7, l + fl, t - h + fb, w - fl - fr, fb, F[7] | flips(7)}};
    } else if (kind == 1 && nf == 1) {
        // 0x00403694: a cap at each end, the right one turned over
        pieces = {{0, l, t, fl, h, 0x403}, {0, l + w - fr, t, fr, h, 0x503 | 0x20000}};
    } else if (kind == 1 && (nf == 2 || nf == 4)) {
        // 0x00403848: the first two entries are the left and right caps
        pieces = {{0, l, t, fl, h, 0x403u | flips(0)}, {1, l + w - fr, t, fr, h, 0x503u | flips(1)}};
    } else if (kind == 2 && nf == 1) {
        // 0x00403A38: the left piece runs to the right piece, which is the frame's own size and turned over
        pieces = {{0, l, t, w - fr, h, 0xC13}, {0, l + w - fr, t, fr, h, 0x503 | 0x20000}};
    } else if (kind == 2 && (nf == 2 || nf == 4)) {
        // 0x00403BEC
        pieces = {{0, l, t, w - fr, h, 0xC13u | flips(0)}, {1, l + w - fr, t, fr, h, 0x503u | flips(1)}};
    }
    const bool frame_colors = (wnd.flags & 2) != 0;      // bit 1: the frames take the window's corner colors
    for (const Piece& pc : pieces) {
        const LayoutWindow::Frame& f = wnd.frames[pc.frame];
        double uv[3][4][2];
        for (int i = 0; i < 3; i++) {
            double tw = 1, th = 1;
            if (f.material >= 0 && (size_t)f.material < lay.materials.size()) {
                const LayoutMaterial& fm = lay.materials[(size_t)f.material];
                const RasterTexture* tx = (size_t)i < fm.textures.size() && c.res->texture ? c.res->texture(fm.textures[(size_t)i]) : nullptr;
                if (tx) { tw = tx->visible_width ? tx->visible_width : tx->width; th = tx->visible_height ? tx->visible_height : tx->height; }
            }
            fit_uv(pc.flags | kFlagFit, pc.w, pc.h, tw, th, uv[i]);
        }
        LayoutRgba cols[4];
        const double cxs[4] = {pc.l, pc.l + pc.w, pc.l, pc.l + pc.w}, cys[4] = {pc.t, pc.t, pc.t - pc.h, pc.t - pc.h};
        for (int k = 0; k < 4; k++) {
            if (!frame_colors || w == 0 || h == 0) { cols[k] = LayoutRgba(); continue; }
            const double fx = std::min(1.0, std::max(0.0, (cxs[k] - l) / w)), fy = std::min(1.0, std::max(0.0, (t - cys[k]) / h));
            auto mix = [&](uint8_t a, uint8_t b2, uint8_t c2, uint8_t d2) {
                return (uint8_t)std::floor((a * (1 - fx) + b2 * fx) * (1 - fy) + (c2 * (1 - fx) + d2 * fx) * fy + 0.5);
            };
            const LayoutRgba* q = wnd.content.color;
            cols[k].r = mix(q[0].r, q[1].r, q[2].r, q[3].r);
            cols[k].g = mix(q[0].g, q[1].g, q[2].g, q[3].g);
            cols[k].b = mix(q[0].b, q[1].b, q[2].b, q[3].b);
            cols[k].a = mix(q[0].a, q[1].a, q[2].a, q[3].a);
        }
        draw_rect(c, lay, it, f.material, wnd.content, pc.l, pc.t, pc.w, pc.h, uv, cols);
    }
    if (draw_content && wnd.content_material >= 0) {
        // 0x00402F68: the pane inset by the frame sizes, grown by the inflation (sixteenths of a pixel)
        const double k16 = 0.0625;
        const double i0 = wnd.inflate[0] * k16, i1 = wnd.inflate[1] * k16, i2 = wnd.inflate[2] * k16, i3 = wnd.inflate[3] * k16;
        draw_rect(c, lay, it, wnd.content_material, wnd.content, l + fl - i0, t - ft + i2, w - fl - fr + i0 + i1, h - ft - fb + i2 + i3, nullptr, nullptr);
    }
    if (c.rep->rects_drawn > before) { c.rep->windows++; c.rep->panes_drawn++; }
}

void draw_text(const Ctx& c, const Item& it) {
    const LayoutPane& p = it.layout->panes[(size_t)it.index];
    const LayoutText& tx = p.text;
    const Layout& lay = *it.layout;
    if (!c.opt->draw_text) return;
    std::string text = tx.text;
    bool from_message = false;
    if (!tx.label.empty() && c.res->message_for) {
        std::string m;
        if (c.res->message_for(lay.name, it.parts, tx.label, &m)) { text = m; from_message = true; }
    } else if (!tx.label.empty() && c.res->message) {
        std::string m;
        if (c.res->message(tx.label, &m)) { text = m; from_message = true; }
    }
    if (from_message) c.rep->text_from_message++;
    else if (!text.empty()) c.rep->text_default++;
    if (!from_message && text.empty()) { c.rep->text_no_message++; return; }
    if (text.empty()) { c.rep->text_empty++; return; }
    const std::string fname = tx.font < lay.fonts.size() ? lay.fonts[tx.font] : std::string();
    const RasterFont* rf = c.res->font ? c.res->font(fname) : nullptr;
    if (!rf || rf->sheets.empty()) { c.rep->skipped_missing_font++; note(c, it.path + ": missing font " + fname); return; }
    const Font& font = rf->font;
    const float sx = font.width ? tx.font_size[0] / float(font.width) : 1.0f, sy = font.height ? tx.font_size[1] / float(font.height) : 1.0f;
    // Lay the text out as the game does (docs/layout-raster.md, "Text"), in its single precision: each glyph's pen position in layout pixels
    // (the font's widths scaled to the box's font size, the box's character spacing between two), line by line.
    struct Placed { float x; int line; uint32_t cp; Glyph g; int color; };
    std::vector<Placed> placed;
    std::vector<float> line_w(1, 0.0f);
    {
        size_t pos = 0; uint32_t cp; int line = 0; float pen = 0; bool first = true; int color = -1;
        while (utf8_next(text.data(), text.size(), &pos, &cp)) {
            if (cp == '\r') continue;
            if (cp >= kMsgColorBase && cp <= kMsgColorBase + kMsgColorMax) { color = (int)(cp - kMsgColorBase); continue; }   // a color mark: no glyph, no room
            if (cp == kMsgColorEnd) { color = -1; continue; }
            if (cp == '\n') { line_w[(size_t)line] = pen; pen = 0; first = true; line++; line_w.push_back(0.0f); continue; }
            const Glyph g = font.find(cp);
            if (!first) pen += tx.char_space;
            first = false;
            placed.push_back({pen, line, cp, g, color});
            pen += float(g.widths.advance) * sx;
        }
        line_w[(size_t)line] = pen;
    }
    const int lines = (int)line_w.size();
    const float block_w = *std::max_element(line_w.begin(), line_w.end());
    const float line_h = float(font.line_feed) * sy + tx.line_space;
    const float block_h = std::max(float(font.line_feed) * sy, lines > 1 ? float(font.height) * sy + float(lines - 1) * line_h : 0.0f);
    double l, t, w, h;
    pane_rect(p, it.size, &l, &t, &w, &h);
    // The place in the box the text is held to, and where its first line starts from there (y down).
    const int hx = tx.position & 3, vy = (tx.position >> 2) & 3;
    const double held_x = hx == 0 ? l + w / 2 : hx == 2 ? l + w : l, held_y = vy == 0 ? t - h / 2 : vy == 2 ? t - h : t;
    const float start_x = hx == 0 ? -std::ceil(block_w * 0.5f) : hx == 2 ? -block_w : 0.0f;
    const float start_y = (vy == 0 ? -std::ceil(block_h * 0.5f) : vy == 2 ? -block_h : 0.0f) + float(font.ascent - font.baseline) * sy;
    const int align = tx.line_align & 3 ? (tx.line_align & 3) - 1 : hx == 0 ? 1 : hx == 2 ? 2 : 0;   // 0 left, 1 center, 2 right
    const LayoutMaterial* mat = !p.materials.empty() ? &lay.materials[(size_t)p.materials[0]] : nullptr;
    const Rgba white = mat ? Rgba{mat->white.r, mat->white.g, mat->white.b, mat->white.a} : Rgba{255, 255, 255, 255};
    for (int pass = (tx.flags & 1) && tx.has_shadow ? 0 : 1; pass < 2; pass++) {       // the shadow first
        const bool shadow = pass == 0;
        const LayoutRgba top = shadow ? tx.shadow_top : tx.top, bottom = shadow ? tx.shadow_bottom : tx.bottom;
        Rgba rgb = white;
        if (shadow && mat && mat->has_shadow) rgb = Rgba{mat->shadow[3], mat->shadow[4], mat->shadow[5], 255};
        const double ox = shadow ? tx.shadow_offset[0] : 0, oy = shadow ? -tx.shadow_offset[1] : 0;
        const double ssx = shadow ? tx.shadow_scale[0] : 1, ssy = shadow ? tx.shadow_scale[1] : 1;
        for (const Placed& pl : placed) {
            const Glyph& g = pl.g;
            if (g.widths.glyph <= 0 || g.sheet >= rf->sheets.size()) continue;
            const RasterTexture& sheet = rf->sheets[g.sheet];
            const float lw = line_w[(size_t)pl.line];
            const float lx = align == 1 ? std::ceil(block_w * 0.5f) - std::ceil(lw * 0.5f) : align == 2 ? block_w - lw : 0.0f;
            // Half a texel of its cell more on every side (0x0041E368), its place kept in quarters of a pixel and its size in sixteenths, the rest
            // cut off.
            const double gx = std::trunc((start_x + lx + pl.x + float(g.widths.left) * sx - 0.5f * sx) * 4) / 4;
            const double gy = std::trunc((start_y + float(pl.line) * line_h - 0.5f * sy) * 4) / 4;
            const double gw = std::trunc(float(g.src_w + 1) * sx * 16) / 16, gh = std::trunc(float(g.src_h + 1) * sy * 16) / 16;
            const double gl = held_x + gx * ssx + ox, gt = held_y - gy * ssy + oy;
            const double gwi = gw * ssx, ghi = gh * ssy;
            Corner cn[4];
            const double cxs[4] = {gl, gl + gwi, gl, gl + gwi}, cys[4] = {gt, gt, gt - ghi, gt - ghi};
            const double u0 = (g.src_x - 0.5) / sheet.visible_width, u1 = (g.src_x + g.src_w + 0.5) / sheet.visible_width;
            const double v0 = (g.src_y - 0.5) / sheet.visible_height, v1 = (g.src_y + g.src_h + 0.5) / sheet.visible_height;
            const double us[4] = {u0, u1, u0, u1}, vs[4] = {v0, v0, v1, v1};
            for (int k = 0; k < 4; k++) {
                to_canvas(c, it.m, cxs[k], cys[k], &cn[k].x, &cn[k].y);
                LayoutRgba col = k < 2 ? top : bottom;
                if (!shadow && pl.color >= 0 && (size_t)pl.color < c.res->message_colors.size()) {
                    const LayoutRgba& mc = c.res->message_colors[(size_t)pl.color];
                    col.r = mc.r; col.g = mc.g; col.b = mc.b;
                }
                cn[k].color[0] = col.r; cn[k].color[1] = col.g; cn[k].color[2] = col.b; cn[k].color[3] = col.a;
                cn[k].uv[0][0] = us[k]; cn[k].uv[0][1] = vs[k];
            }
            PixelShader ps;
            ps.glyph = &sheet;
            ps.glyph_alpha = it.alpha * (white.a / 255.0);
            ps.glyph_rgb = rgb;
            Pipeline bp;
            int written = 0;
            fill_quad(*c.cv, ps, &bp, cn, &written);
            c.rep->pixels_written += written;
            if (!shadow) {
                c.rep->text_glyphs++;
                if (g.replacement) c.rep->text_missing_glyphs++;
            }
        }
    }
    c.rep->panes_drawn++;
    c.rep->texts++;
}

}  // namespace

bool render_layout(const Layout& top, const LayoutResolver& resolve, const RasterResources& res, const RasterOptions& opt, RasterImage* out, RasterReport* report) {
    RasterReport local;
    RasterReport* rep = report ? report : &local;
    *rep = RasterReport();
    if (!(top.width >= 1 && top.width <= 4096 && top.height >= 1 && top.height <= 4096) || opt.scale < 1 || opt.scale > 8) return false;
    const int sc = opt.draw_at_scale ? opt.scale : 1;
    Canvas cv;
    cv.scale = sc;
    cv.w = (int)std::lround(top.width * sc);
    cv.h = (int)std::lround(top.height * sc);
    cv.px.resize((size_t)cv.w * (size_t)cv.h * 4);
    for (size_t i = 0; i < (size_t)cv.w * (size_t)cv.h; i++) {
        cv.px[i * 4] = (uint8_t)(opt.clear_rgba & 0xFF);
        cv.px[i * 4 + 1] = (uint8_t)(opt.clear_rgba >> 8 & 0xFF);
        cv.px[i * 4 + 2] = (uint8_t)(opt.clear_rgba >> 16 & 0xFF);
        cv.px[i * 4 + 3] = (uint8_t)(opt.clear_rgba >> 24 & 0xFF);
    }
    std::vector<Item> items;
    if (!top.panes.empty()) {
        Walk w;
        w.resolve = &resolve;
        w.items = &items;
        w.rep = rep;
        const LayoutPane& root = top.panes[0];
        if (root.visible && root.alpha > 0) {
            Mat rm = mul(translate(root.translate[0], root.translate[1], root.translate[2]), mul(rotate_m(root.rotate[2]), scale_m(root.scale[0], root.scale[1])));
            for (int ch : root.children) walk_pane(w, top, ch, rm, (double)root.alpha / 255.0, nullptr, 0, "", "");
        } else {
            w.hidden++;
        }
        rep->hidden += w.hidden;
    }
    Ctx cx{&cv, &res, rep, &opt, top.width / 2.0, top.height / 2.0};
    for (const Item& it : items) {
        const LayoutPane& p = it.layout->panes[(size_t)it.index];
        switch (p.kind) {
            case PaneKind::Picture: draw_picture(cx, it); break;
            case PaneKind::Window: draw_window(cx, it); break;
            case PaneKind::Text: draw_text(cx, it); break;
            default: break;
        }
    }
    RasterImage img;
    img.width = (uint32_t)cv.w;
    img.height = (uint32_t)cv.h;
    img.rgba = std::move(cv.px);
    *out = (!opt.draw_at_scale && opt.scale > 1) ? upscale_image(img, opt.scale, opt.upscale) : std::move(img);
    return true;
}

void window_fit_uv(uint32_t flags, double w, double h, double tw, double th, double out[4][2]) { fit_uv(flags | kFlagFit, w, h, tw, th, out); }

bool raster_texture_from_bflim(const uint8_t* data, size_t n, RasterTexture* out) {
    *out = RasterTexture();
    TextureInfo ti;
    uint8_t flags = 0;
    if (lim_read(data, n, &ti, &flags) != LimStatus::Ok) return false;
    if (ti.offset > n || ti.size > n - ti.offset) return false;
    const bool turned = (flags & 12) != 0;      // bit 2: turned a quarter (every format but ETC1), bit 3: transposed (every ETC1 and ETC1A4 image in the dump)
    const bool transposed = (flags & 8) != 0;
    const uint32_t sw = turned ? ti.height : ti.width, sh = turned ? ti.width : ti.height;
    std::vector<uint8_t> px((size_t)sw * sh * 4);
    if (albw_gfx::decode(ti.format, data + ti.offset, (size_t)ti.size, sw, sh, px.data(), px.size()) != albw_gfx::DecodeStatus::Ok) return false;
    out->width = ti.width;
    out->height = ti.height;
    out->visible_width = ti.visible_width ? ti.visible_width : ti.width;
    out->visible_height = ti.visible_height ? ti.visible_height : ti.height;
    out->alpha_only = ti.format == albw_gfx::TexFormat::A8 || ti.format == albw_gfx::TexFormat::A4;
    if (!turned) { out->rgba = std::move(px); return true; }
    out->rgba.resize((size_t)ti.width * ti.height * 4);
    for (uint32_t y = 0; y < ti.height; y++)
        for (uint32_t x = 0; x < ti.width; x++) memcpy(&out->rgba[((size_t)y * ti.width + x) * 4],
                   transposed ? &px[((size_t)x * sw + y) * 4] : &px[((size_t)x * sw + (sw - 1 - y)) * 4], 4);
    return true;
}

bool raster_font_from_bffnt(const uint8_t* data, size_t n, RasterFont* out) {
    *out = RasterFont();
    if (font_read(data, n, &out->font) != FontStatus::Ok) return false;
    const Font& f = out->font;
    for (uint32_t s = 0; s < f.sheet_count; s++) {
        uint64_t size = 0;
        const uint64_t off = f.sheet_span(s, &size);
        if (off > n || size > n - off) return false;
        RasterTexture t;
        t.width = t.visible_width = f.sheet_w;
        t.height = t.visible_height = f.sheet_h;
        t.alpha_only = true;
        t.rgba.resize((size_t)t.width * t.height * 4);
        if (albw_gfx::decode(f.sheet_format, data + off, (size_t)size, t.width, t.height, t.rgba.data(), t.rgba.size()) != albw_gfx::DecodeStatus::Ok) return false;
        out->sheets.push_back(std::move(t));
    }
    return true;
}

RasterImage upscale_image(const RasterImage& in, int f, Upscale how) {
    RasterImage out;
    if (f < 1 || in.width == 0 || in.height == 0) return in;
    out.width = in.width * (uint32_t)f;
    out.height = in.height * (uint32_t)f;
    out.rgba.resize((size_t)out.width * out.height * 4);
    for (uint32_t y = 0; y < out.height; y++) {
        for (uint32_t x = 0; x < out.width; x++) {
            uint8_t* o = out.at(x, y);
            if (how == Upscale::Nearest) {
                memcpy(o, in.at(x / (uint32_t)f, y / (uint32_t)f), 4);
                continue;
            }
            const double gx = (x + 0.5) / f - 0.5, gy = (y + 0.5) / f - 0.5;
            const int x0 = (int)std::floor(gx), y0 = (int)std::floor(gy);
            const double tx = gx - x0, ty = gy - y0;
            auto px = [&](int xx, int yy, int ch) {
                xx = std::min<int>((int)in.width - 1, std::max(0, xx));
                yy = std::min<int>((int)in.height - 1, std::max(0, yy));
                return (double)in.at((uint32_t)xx, (uint32_t)yy)[ch];
            };
            for (int ch = 0; ch < 4; ch++) {
                const double v = (px(x0, y0, ch) * (1 - tx) + px(x0 + 1, y0, ch) * tx) * (1 - ty) + (px(x0, y0 + 1, ch) * (1 - tx) + px(x0 + 1, y0 + 1, ch) * tx) * ty;
                o[ch] = (uint8_t)std::min(255.0, std::max(0.0, std::floor(v + 0.5)));
            }
        }
    }
    return out;
}

}  // namespace albw_ui
