// Tests of the layout renderer (src/platform/ui/layout_raster) and of the picture, window, text and material detail the layout reader
// (src/platform/assets/layout) now keeps for it. No game bytes: every layout here is built by hand or by the encoder below, written
// from the field lists in layout.h, and every expected pixel is worked out in the comment above its test (layout pixels: x right,
// y down, (0,0) the top left; a layout of width W has its center at W/2; a pane's y is up in its own space).
// A pixel is drawn when its center is inside the pane's rectangle, so every rectangle here has whole-number edges.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../../src/platform/assets/layout.h"
#include "../../src/platform/fs/romfs.h"
#include "../../src/platform/fs/sarc.h"
#include "../../src/platform/fs/yaz0.h"
#include "../../src/platform/gfx/shader/shader.h"
#include "../../src/platform/assets/layout_anim.h"
#include "../../src/platform/gfx/texture/texture.h"
#include "../../src/platform/ui/layout_raster.h"
#include "../native/quiet_faults.h"

using namespace albw_assets;
using namespace albw_ui;
typedef std::vector<uint8_t> B;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, std::string(what).c_str());         \
        }                                                                     \
    } while (0)

// ---- an in-memory scene ---------------------------------------------------------------------------------------------------------

struct Scene {
    Layout lay;
    std::map<std::string, RasterTexture> tex;
    std::map<std::string, RasterFont> fonts;
    std::map<std::string, std::string> messages;
    std::map<std::string, Layout> others;      // layouts for parts
    std::vector<LayoutRgba> colors;            // the message project's color list
    RasterResources res() {
        RasterResources r;
        r.message_colors = colors;
        r.texture = [this](const std::string& n) -> const RasterTexture* { auto it = tex.find(n); return it == tex.end() ? nullptr : &it->second; };
        r.font = [this](const std::string& n) -> const RasterFont* { auto it = fonts.find(n); return it == fonts.end() ? nullptr : &it->second; };
        r.message = [this](const std::string& l, std::string* out) { auto it = messages.find(l); if (it == messages.end()) return false; *out = it->second; return true; };
        return r;
    }
    LayoutResolver resolver() {
        return [this](const std::string& n) -> const Layout* { auto it = others.find(n); return it == others.end() ? nullptr : &it->second; };
    }
};

static Layout new_layout(float w, float h) {
    Layout l;
    l.name = "T";
    l.width = w;
    l.height = h;
    LayoutPane root;
    root.name = "RootPane";
    root.size[0] = w;
    root.size[1] = h;
    l.panes.push_back(root);
    return l;
}
static int add_pane(Layout& l, int parent, PaneKind kind, const char* name, float tx, float ty, float w, float h, int material = -1) {
    LayoutPane p;
    p.name = name;
    p.kind = kind;
    p.translate[0] = tx;
    p.translate[1] = ty;
    p.size[0] = w;
    p.size[1] = h;
    p.parent = parent;
    if (material >= 0) p.materials.push_back(material);
    l.panes.push_back(p);
    const int idx = (int)l.panes.size() - 1;
    l.panes[(size_t)parent].children.push_back(idx);
    return idx;
}
// A material with the game's defaults (white, no blending change) and `textures` named textures, nearest sampling, clamped.
static int add_material(Layout& l, const std::vector<std::string>& textures, bool blend_off = true, LayoutRgba white = LayoutRgba()) {
    LayoutMaterial m;
    m.name = "M";
    m.detail = true;
    m.white = white;
    m.black = LayoutRgba{0, 0, 0, 0};
    m.textures = textures;
    for (size_t i = 0; i < textures.size(); i++) {
        LayoutTexMap tm;
        tm.mag_filter = 0;
        m.maps.push_back(tm);
        m.gens.push_back(LayoutTexGen{0, 0});
    }
    if (blend_off) { m.has_blend = true; m.blend = LayoutBlend{0, 0, 0, 0}; }      // the source replaces the destination
    l.materials.push_back(m);
    return (int)l.materials.size() - 1;
}
static RasterTexture make_tex(uint32_t w, uint32_t h, const std::vector<uint8_t>& rgba, bool alpha_only = false) {
    RasterTexture t;
    t.width = t.visible_width = w;
    t.height = t.visible_height = h;
    t.alpha_only = alpha_only;
    t.rgba = rgba;
    return t;
}
static RasterImage draw(Scene& s, int scale = 1, bool at_scale = false, RasterReport* rep = nullptr, uint32_t clear = 0) {
    RasterOptions o;
    o.scale = scale;
    o.draw_at_scale = at_scale;
    o.clear_rgba = clear;
    RasterImage img;
    RasterReport local;
    const RasterResources r = s.res();
    const bool ok = render_layout(s.lay, s.resolver(), r, o, &img, rep ? rep : &local);
    if (!ok) img = RasterImage();
    return img;
}
static bool is_px(const RasterImage& im, int x, int y, int r, int g, int b, int a) {
    if (x < 0 || y < 0 || (uint32_t)x >= im.width || (uint32_t)y >= im.height) return false;
    const uint8_t* p = im.at((uint32_t)x, (uint32_t)y);
    return p[0] == r && p[1] == g && p[2] == b && p[3] == a;
}
static int count_set(const RasterImage& im) {
    int n = 0;
    for (size_t i = 0; i < im.rgba.size(); i += 4) if (im.rgba[i] || im.rgba[i + 1] || im.rgba[i + 2] || im.rgba[i + 3]) n++;
    return n;
}
static void quad_colors(LayoutPane& p, LayoutRgba c) { for (int i = 0; i < 4; i++) p.quad.color[i] = c; }

// ---- picture panes -------------------------------------------------------------------------------------------------------------------

// An 8 x 8 layout with a 4 x 4 red picture at its center: the pixels 2 to 5 in both directions are red, nothing else is drawn.
static void test_lrs_solid() {
    Scene s;
    s.lay = new_layout(8, 8);
    const int m = add_material(s.lay, {});
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 0, 0, 255});
    RasterReport rep;
    const RasterImage im = draw(s, 1, false, &rep);
    CHECK(im.width == 8 && im.height == 8, "an 8 x 8 image");
    bool all = true;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            const bool inside = x >= 2 && x <= 5 && y >= 2 && y <= 5;
            all = all && (inside ? is_px(im, x, y, 255, 0, 0, 255) : is_px(im, x, y, 0, 0, 0, 0));
        }
    CHECK(all, "red inside the 4 x 4 rectangle, transparent black outside");
    CHECK(rep.panes_drawn == 1 && rep.pictures == 1 && rep.pixels_written == 16, "one picture, 16 pixels");
    // the same picture moved by (2, -1) in the pane's space (y up): x 4 to 7, y 3 to 6
    s.lay.panes[(size_t)p].translate[0] = 2;
    s.lay.panes[(size_t)p].translate[1] = -1;
    const RasterImage m2 = draw(s);
    CHECK(is_px(m2, 4, 3, 255, 0, 0, 255) && is_px(m2, 7, 6, 255, 0, 0, 255) && is_px(m2, 3, 3, 0, 0, 0, 0) && is_px(m2, 4, 2, 0, 0, 0, 0) && is_px(m2, 7, 7, 0, 0, 0, 0), "translate moves right and, with y up, the picture lower for a negative y");
    // the origin bits: left (1) and top (1 << 2) put the pane's top-left corner at its anchor: the anchor (0,0) is the center (4,4)
    s.lay.panes[(size_t)p].translate[0] = 0;
    s.lay.panes[(size_t)p].translate[1] = 0;
    s.lay.panes[(size_t)p].origin = 1 | (1 << 2);
    const RasterImage m3 = draw(s);
    CHECK(is_px(m3, 4, 4, 255, 0, 0, 255) && is_px(m3, 7, 7, 255, 0, 0, 255) && is_px(m3, 3, 4, 0, 0, 0, 0) && is_px(m3, 4, 3, 0, 0, 0, 0), "left-top origin: the rectangle runs right and down from the anchor");
    s.lay.panes[(size_t)p].origin = 2 | (2 << 2);      // right, bottom: it runs left and up from the anchor
    const RasterImage m4 = draw(s);
    CHECK(is_px(m4, 0, 0, 255, 0, 0, 255) && is_px(m4, 3, 3, 255, 0, 0, 255) && is_px(m4, 4, 3, 0, 0, 0, 0) && is_px(m4, 3, 4, 0, 0, 0, 0), "right-bottom origin: the rectangle runs left and up from the anchor, pixels 0 to 3");
}

// The pane's alpha and a half-transparent color over an opaque gray (100,100,100,255), the default blend (source alpha, one minus
// source alpha, for color and alpha alike): a white pane with alpha 128 gives
//   color = 255 * 128/255 + 100 * 127/255 = 128.0 + 49.8 = 177.8 -> 178, alpha = (128/255)^2 + 127/255 = 0.2520 + 0.4980 = 0.7500 -> 191.
static void test_lrs_blend_default() {
    Scene s;
    s.lay = new_layout(8, 8);
    const int m = add_material(s.lay, {}, false);       // no blend entry of its own: the default
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    s.lay.panes[(size_t)p].alpha = 128;
    const RasterImage im = draw(s, 1, false, nullptr, 0xFF646464);
    CHECK(is_px(im, 3, 3, 178, 178, 178, 191), "alpha 128 over gray");
    CHECK(is_px(im, 0, 0, 100, 100, 100, 255), "the clear color outside");
    // the additive entry: operation 1 (add), source factor 4 (source alpha), destination factor 1 (one):
    //   color = min(255, 255 * 128/255 + 100) = 228, alpha = min(255, 0.2520 * 255 + 255) = 255
    LayoutMaterial& mt = s.lay.materials[(size_t)m];
    mt.has_blend = true;
    mt.blend = LayoutBlend{1, 4, 1, 0};
    const RasterImage add = draw(s, 1, false, nullptr, 0xFF646464);
    CHECK(is_px(add, 3, 3, 228, 228, 228, 255), "additive blend");
    // operation 2 (subtract: source minus destination), factors source alpha and one: 128 - 100 = 28; alpha 64 - 255 clamps to 0
    mt.blend = LayoutBlend{2, 4, 1, 0};
    const RasterImage sub = draw(s, 1, false, nullptr, 0xFF646464);
    CHECK(is_px(sub, 3, 3, 28, 28, 28, 0), "subtract blend clamps at 0");
    // a logic operation is not drawn and is counted
    mt.blend = LayoutBlend{0, 0, 0, 3};
    RasterReport rep;
    const RasterImage lg = draw(s, 1, false, &rep, 0xFF646464);
    CHECK(is_px(lg, 3, 3, 100, 100, 100, 255) && rep.skipped_unsupported == 1, "a logic-operation blend leaves the pixels and is counted");
}

// Vertex colors: black on the left, white on the right of a 4-wide quad. A pixel's color is 255 * (x + 0.5 - 2) / 4 at its center,
// rounded: x = 2: 31.875 -> 32, 3: 95.625 -> 96, 4: 159.375 -> 159, 5: 223.125 -> 223. The alpha stays 255.
static void test_lrs_gradient() {
    Scene s;
    s.lay = new_layout(8, 8);
    const int m = add_material(s.lay, {});
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    LayoutPane& pp = s.lay.panes[(size_t)p];
    pp.quad.color[0] = pp.quad.color[2] = LayoutRgba{0, 0, 0, 255};
    pp.quad.color[1] = pp.quad.color[3] = LayoutRgba{255, 255, 255, 255};
    const RasterImage im = draw(s);
    const int want[4] = {32, 96, 159, 223};
    bool ok = true;
    for (int y = 2; y <= 5; y++)
        for (int x = 2; x <= 5; x++) ok = ok && is_px(im, x, y, want[x - 2], want[x - 2], want[x - 2], 255);
    CHECK(ok, "a horizontal gradient is the same in every row, whichever way the two triangles are cut");
    // a vertical one: top red, bottom blue; the pixel row y has t = (y + 0.5 - 2) / 4 = 0.125, 0.375, 0.625, 0.875
    pp.quad.color[0] = pp.quad.color[1] = LayoutRgba{255, 0, 0, 255};
    pp.quad.color[2] = pp.quad.color[3] = LayoutRgba{0, 0, 255, 255};
    const RasterImage v = draw(s);
    CHECK(is_px(v, 3, 2, 223, 0, 32, 255) && is_px(v, 3, 3, 159, 0, 96, 255) && is_px(v, 3, 4, 96, 0, 159, 255) && is_px(v, 3, 5, 32, 0, 223, 255), "a vertical gradient from the top corners to the bottom ones");
}

// ---- textures ------------------------------------------------------------------------------------------------------------------

// A 2 x 2 texture on a 4 x 4 pane with point sampling: each texel covers a 2 x 2 block. Pixel center (2.5, 2.5) is u = v = 0.125, which
// is texel coordinate 0.25: texel 0; (4.5, 2.5) is u = 0.625: 1.25: texel 1.
static void test_lrs_texture_nearest() {
    Scene s;
    s.lay = new_layout(8, 8);
    s.tex["t.bflim"] = make_tex(2, 2, {10, 20, 30, 255, 40, 50, 60, 255, 70, 80, 90, 255, 100, 110, 120, 255});
    const int m = add_material(s.lay, {"t.bflim"});
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    const RasterImage im = draw(s);
    CHECK(is_px(im, 2, 2, 10, 20, 30, 255) && is_px(im, 3, 3, 10, 20, 30, 255), "top-left texel");
    CHECK(is_px(im, 4, 2, 40, 50, 60, 255) && is_px(im, 5, 3, 40, 50, 60, 255), "top-right texel");
    CHECK(is_px(im, 2, 4, 70, 80, 90, 255) && is_px(im, 3, 5, 70, 80, 90, 255), "bottom-left texel");
    CHECK(is_px(im, 4, 4, 100, 110, 120, 255) && is_px(im, 5, 5, 100, 110, 120, 255), "bottom-right texel");
    // the picture's vertex color multiplies the texture: 128 gives each channel * 128 / 255, floored by the combiner
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{128, 128, 128, 255});
    const RasterImage dim = draw(s);
    CHECK(is_px(dim, 2, 2, 10 * 128 / 255, 20 * 128 / 255, 30 * 128 / 255, 255) && is_px(dim, 5, 5, 100 * 128 / 255, 110 * 128 / 255, 120 * 128 / 255, 255), "the vertex color modulates the texture");
}

// A 2 x 1 texture [A, B] over texture coordinates 0 to 2 across a 4-wide pane: texel coordinate = 2 * u * 2 at pixel centers u = 0.25 *
// (x - 2 + 0.5)... the four pixels see texel coordinates 0.5, 1.5, 2.5, 3.5. Clamp: A, B, B, B. Repeat: A, B, A, B. Mirror: A, B, B, A.
static void test_lrs_wrap() {
    const uint8_t A[4] = {200, 0, 0, 255}, Bt[4] = {0, 0, 200, 255};
    const int modes[3] = {0, 1, 2};
    const bool want_b[3][4] = {{false, true, true, true}, {false, true, false, true}, {false, true, true, false}};
    for (int mi = 0; mi < 3; mi++) {
        Scene s;
        s.lay = new_layout(8, 8);
        s.tex["t.bflim"] = make_tex(2, 1, {A[0], A[1], A[2], A[3], Bt[0], Bt[1], Bt[2], Bt[3]});
        const int m = add_material(s.lay, {"t.bflim"});
        s.lay.materials[(size_t)m].maps[0].wrap_s = (uint8_t)modes[mi];
        const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
        LayoutPane& pp = s.lay.panes[(size_t)p];
        quad_colors(pp, LayoutRgba{255, 255, 255, 255});
        pp.quad.texcoords.push_back({0, 0, 2, 0, 0, 1, 2, 1});
        const RasterImage im = draw(s);
        bool ok = true;
        for (int x = 2; x <= 5; x++) ok = ok && (want_b[mi][x - 2] ? is_px(im, x, 3, 0, 0, 200, 255) : is_px(im, x, 3, 200, 0, 0, 255));
        CHECK(ok, mi == 0 ? "clamp" : mi == 1 ? "repeat" : "mirror");
    }
}

// Bilinear: a 2 x 1 texture [0, 255] across 4 pixels: texel coordinates 0.5, 1.5 .. scaled: pixel centers u = 0.125, 0.375, 0.625, 0.875
// give x = u * 2 = 0.25, 0.75, 1.25, 1.75, and the sample point is x - 0.5 = -0.25, 0.25, 0.75, 1.25 between texel centers 0 and 1 (clamped
// beyond): 0, 0.25 * 255 = 63.75 -> 64, 191.25 -> 191, 255.
static void test_lrs_bilinear() {
    Scene s;
    s.lay = new_layout(8, 8);
    s.tex["t.bflim"] = make_tex(2, 1, {0, 0, 0, 255, 255, 255, 255, 255});
    const int m = add_material(s.lay, {"t.bflim"});
    s.lay.materials[(size_t)m].maps[0].mag_filter = 1;
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    const RasterImage im = draw(s);
    CHECK(is_px(im, 2, 3, 0, 0, 0, 255) && is_px(im, 3, 3, 64, 64, 64, 255) && is_px(im, 4, 3, 191, 191, 191, 255) && is_px(im, 5, 3, 255, 255, 255, 255), "bilinear between two texels, clamped at the ends");
    // the texture's translate: +0.5 in u with repeat turns [A, B] into [B, A] under point sampling
    s.lay.materials[(size_t)m].maps[0].mag_filter = 0;
    s.lay.materials[(size_t)m].maps[0].wrap_s = 1;
    LayoutTexSrt srt;
    srt.translate[0] = 0.5f;
    s.lay.materials[(size_t)m].srts.push_back(srt);
    const RasterImage sh = draw(s);
    // pixel centers u = 0.125 .. 0.875 plus 0.5 = 0.625, 0.875, 1.125, 1.375 -> texel coordinates 1.25, 1.75, 2.25, 2.75 -> B, B, A, A
    CHECK(is_px(sh, 2, 3, 255, 255, 255, 255) && is_px(sh, 3, 3, 255, 255, 255, 255) && is_px(sh, 4, 3, 0, 0, 0, 255) && is_px(sh, 5, 3, 0, 0, 0, 255), "a texture translate shifts the coordinates");
}

// A texture stored 4 wide of which 2 are shown: coordinates 0 to 1 span the shown part only.
static void test_lrs_visible() {
    Scene s;
    s.lay = new_layout(8, 8);
    RasterTexture t = make_tex(4, 1, {10, 0, 0, 255, 20, 0, 0, 255, 30, 0, 0, 255, 40, 0, 0, 255});
    t.visible_width = 2;
    s.tex["t.bflim"] = t;
    const int m = add_material(s.lay, {"t.bflim"});
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    const RasterImage im = draw(s);
    CHECK(is_px(im, 2, 3, 10, 0, 0, 255) && is_px(im, 3, 3, 10, 0, 0, 255) && is_px(im, 4, 3, 20, 0, 0, 255) && is_px(im, 5, 3, 20, 0, 0, 255), "only the first two texels are used");
}

// An alpha-only texture (A8): the colors come from the material's white color; the alpha is the texture's, times the vertex alpha.
// Material white (10, 200, 30); the 2 x 2 alphas 0, 85, 170, 255 give (10, 200, 30, alpha) in each quadrant (blending off).
static void test_lrs_alpha_only() {
    Scene s;
    s.lay = new_layout(8, 8);
    s.tex["a.bflim"] = make_tex(2, 2, {0, 0, 0, 0, 0, 0, 0, 85, 0, 0, 0, 170, 0, 0, 0, 255}, true);
    const int m = add_material(s.lay, {"a.bflim"}, true, LayoutRgba{10, 200, 30, 255});
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    const RasterImage im = draw(s);
    CHECK(is_px(im, 2, 2, 10, 200, 30, 0) && is_px(im, 4, 2, 10, 200, 30, 85) && is_px(im, 2, 4, 10, 200, 30, 170) && is_px(im, 4, 4, 10, 200, 30, 255), "color from the material, alpha from the texture");
    // the black and white colors: the pixel is the interpolation black + (white - black) * texture / 255 with the integer rounding of the
    // combiner: (white * c + black * (255 - c)) / 255. Black (50, 50, 50), white (150, 150, 150); a gray texel c = 128 gives
    // (150 * 128 + 50 * 127) / 255 = 25550 / 255 = 100; c = 0 gives black (50), c = 255 gives white (150). Alpha: black alpha 0, white 255.
    Scene t;
    t.lay = new_layout(8, 8);
    t.tex["g.bflim"] = make_tex(2, 1, {128, 128, 128, 255, 0, 0, 0, 255});
    const int m2 = add_material(t.lay, {"g.bflim"}, true, LayoutRgba{150, 150, 150, 255});
    t.lay.materials[(size_t)m2].black = LayoutRgba{50, 50, 50, 0};
    const int p2 = add_pane(t.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m2);
    quad_colors(t.lay.panes[(size_t)p2], LayoutRgba{255, 255, 255, 255});
    const RasterImage bl = draw(t);
    CHECK(is_px(bl, 2, 3, 100, 100, 100, 255) && is_px(bl, 4, 3, 50, 50, 50, 255), "black and white colors mixed by the texture");
}

// An alpha test: pass when the texture alpha is greater than or equal to 0.5 (file function 5; reference 0.5 -> 128). Alphas 0, 127, 128, 255.
static void test_lrs_alpha_test() {
    Scene s;
    s.lay = new_layout(8, 8);
    s.tex["a.bflim"] = make_tex(2, 2, {0, 0, 0, 0, 0, 0, 0, 127, 0, 0, 0, 128, 0, 0, 0, 255}, true);
    const int m = add_material(s.lay, {"a.bflim"}, true, LayoutRgba{255, 255, 255, 255});
    s.lay.materials[(size_t)m].has_alpha_compare = true;
    s.lay.materials[(size_t)m].alpha_func = 5;
    s.lay.materials[(size_t)m].alpha_ref = 0.5f;
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    RasterImage im = draw(s);
    CHECK(is_px(im, 2, 2, 0, 0, 0, 0) && is_px(im, 4, 2, 0, 0, 0, 0), "alpha 0 and 127 fail the test and nothing is written");
    CHECK(is_px(im, 2, 4, 255, 255, 255, 128) && is_px(im, 4, 4, 255, 255, 255, 255), "alpha 128 (equal to the reference) and 255 pass");
    // file function 1 is "less": 0 and 127 pass, 128 and 255 fail
    s.lay.materials[(size_t)m].alpha_func = 1;
    im = draw(s);
    CHECK(is_px(im, 2, 4, 0, 0, 0, 0) && is_px(im, 4, 4, 0, 0, 0, 0) && is_px(im, 4, 2, 255, 255, 255, 127), "less: only 127 is left (0 passes but is transparent)");
}

// Two textures. Texture 0 is an alpha-only 1 x 1 with alpha 128, texture 1 a 1 x 1 (200, 100, 50, 255). Mode 0 of the first TEV entry (the
// default) mixes by texture 1's alpha (255: texture 1's color) and multiplies the alpha when the entry's second byte is 1:
//   (0, 1): (200, 100, 50, 255 * 128 / 255 = 128); (0, 0): alpha added: min(255, 255 + 128) = 255;
// mode 1 modulates the colors: 200 * 255 / 255 = 200 ... likewise.
static void test_lrs_two_textures() {
    Scene s;
    s.lay = new_layout(8, 8);
    s.tex["a.bflim"] = make_tex(1, 1, {0, 0, 0, 128}, true);
    s.tex["c.bflim"] = make_tex(1, 1, {200, 100, 50, 255});
    const int m = add_material(s.lay, {"a.bflim", "c.bflim"});
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    s.lay.materials[(size_t)m].tev = {{0, 1}};
    RasterImage im = draw(s);
    CHECK(is_px(im, 3, 3, 200, 100, 50, 128), "mode 0, alpha multiplied");
    s.lay.materials[(size_t)m].tev = {{0, 0}};
    im = draw(s);
    CHECK(is_px(im, 3, 3, 200, 100, 50, 255), "mode 0, alpha added");
    s.lay.materials[(size_t)m].tev = {{1, 1}};
    im = draw(s);
    CHECK(is_px(im, 3, 3, 200, 100, 50, 128), "mode 1 (modulate), alpha multiplied");
    // texture 1 half transparent in mode 0: the color is mixed with the previous stage's white by texture 1's alpha 51 (of 255):
    // color = (200 * 51 + 255 * 204) / 255 = 244 (red), (100 * 51 + 255 * 204) / 255 = 224, (50 * 51 + 255 * 204) / 255 = 214; alpha 51 * 128 / 255 = 25
    s.tex["c.bflim"] = make_tex(1, 1, {200, 100, 50, 51});
    s.lay.materials[(size_t)m].tev = {{0, 1}};
    im = draw(s);
    CHECK(is_px(im, 3, 3, 244, 224, 214, 25), "the second texture's alpha mixes it with the first stage's color");
}

// ---- windows ------------------------------------------------------------------------------------------------------------------

static int add_window(Layout& l, float w, float h, int content_mat, const std::vector<int>& frame_mats, const std::vector<int>& flips, uint16_t fl, uint16_t fr,
                      uint16_t ft, uint16_t fb, uint8_t flags) {
    const int p = add_pane(l, 0, PaneKind::Window, "W", 0, 0, w, h);
    LayoutWindow& wd = l.panes[(size_t)p].window;
    wd.frame_size[0] = fl; wd.frame_size[1] = fr; wd.frame_size[2] = ft; wd.frame_size[3] = fb;
    wd.flags = flags;
    wd.content_material = content_mat;
    for (int i = 0; i < 4; i++) wd.content.color[i] = LayoutRgba{255, 255, 255, 255};
    for (size_t i = 0; i < frame_mats.size(); i++) {
        LayoutWindow::Frame f;
        f.material = frame_mats[i];
        f.flip = (uint8_t)flips[i];
        wd.frames.push_back(f);
    }
    wd.frame_count = (uint8_t)frame_mats.size();
    return p;
}

// The window's pieces are drawn the game's way (docs/layout-raster.md: 0x00402470, 0x0040279C, 0x00402B98 and the horizontal ones): the
// frames first, as strips that do not overlap, then the content inset by the frame sizes over them. Frames here are solid colors, so
// this test is about where each piece lands; the shader-driven tests (layout_window_tests) are about the texture on it.
//
// A 12 x 12 window, one frame (white), sizes 3 on every side, content (7, 8, 9): the four strips are the top (x 0-8, y 0-2), the right
// (x 9-11, y 0-8), the bottom (x 3-11, y 9-11) and the left (x 0-2, y 3-11), the content x 3-8, y 3-8: every pixel is covered once.
static void test_lrs_window_around_one_frame() {
    Scene s;
    s.lay = new_layout(12, 12);
    const int content = add_material(s.lay, {}, true, LayoutRgba{7, 8, 9, 255});
    const int frame = add_material(s.lay, {});
    add_window(s.lay, 12, 12, content, {frame}, {0}, 3, 3, 3, 3, 0);
    RasterReport rep;
    const RasterImage im = draw(s, 1, false, &rep);
    bool ok = true;
    for (int y = 0; y < 12; y++)
        for (int x = 0; x < 12; x++) {
            const bool in = x >= 3 && x <= 8 && y >= 3 && y <= 8;
            ok = ok && (in ? is_px(im, x, y, 7, 8, 9, 255) : is_px(im, x, y, 255, 255, 255, 255));
        }
    CHECK(ok, "the frame around the inset content, no gaps");
    CHECK(rep.windows == 1 && rep.rects_drawn == 5, "one window: four strips and the content");
    // no content (flags bit 4): the border alone
    s.lay.panes[1].window.flags = 0x10;
    const RasterImage nc = draw(s);
    CHECK(is_px(nc, 5, 5, 0, 0, 0, 0) && is_px(nc, 0, 0, 255, 255, 255, 255) && is_px(nc, 11, 11, 255, 255, 255, 255) && count_set(nc) == 12 * 12 - 6 * 6, "no content: the middle is empty");
    // the inflation (sixteenths of a pixel) grows the content over the frames, drawn after them: 16 on every side is one pixel
    s.lay.panes[1].window.flags = 0;
    for (int i = 0; i < 4; i++) s.lay.panes[1].window.inflate[i] = 16;
    const RasterImage in2 = draw(s);
    CHECK(is_px(in2, 2, 2, 7, 8, 9, 255) && is_px(in2, 9, 9, 7, 8, 9, 255) && is_px(in2, 1, 5, 255, 255, 255, 255) && is_px(in2, 10, 5, 255, 255, 255, 255), "inflation grows the content over the frames");
}

// Four frame materials (solid white colors: red, green, blue, yellow) in the order top, right, left, bottom (the game's order, one frame
// to a strip), no content (flags 0x10), frame sizes left 4, right 5, top 3, bottom 2 in a 12 x 10 window. The strips overlap nowhere:
// top x 0 to 6 (width 12 - 5), y 0 to 2; right x 7 to 11, y 0 to 7 (height 10 - 2); left x 0 to 3, y 3 to 9; bottom x 4 to 11, y 8 to 9.
static void test_lrs_window_four_frames() {
    Scene s;
    s.lay = new_layout(12, 10);
    const int content = add_material(s.lay, {});
    const int f0 = add_material(s.lay, {}, true, LayoutRgba{255, 0, 0, 255});
    const int f1 = add_material(s.lay, {}, true, LayoutRgba{0, 255, 0, 255});
    const int f2 = add_material(s.lay, {}, true, LayoutRgba{0, 0, 255, 255});
    const int f3 = add_material(s.lay, {}, true, LayoutRgba{255, 255, 0, 255});
    add_window(s.lay, 12, 10, content, {f0, f1, f2, f3}, {0, 1, 0, 1}, 4, 5, 3, 2, 0x10);
    RasterReport rep;
    const RasterImage im = draw(s, 1, false, &rep);
    bool ok = true;
    for (int y = 0; y < 10; y++)
        for (int x = 0; x < 12; x++) {
            int want = -1;                                   // 0 top, 1 right, 2 left, 3 bottom, -1 nothing
            if (y <= 2 && x <= 6) want = 0;
            else if (x >= 7 && y <= 7) want = 1;
            else if (x <= 3 && y >= 3) want = 2;
            else if (y >= 8 && x >= 4) want = 3;
            static const uint8_t C[4][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}};
            ok = ok && (want < 0 ? is_px(im, x, y, 0, 0, 0, 0) : is_px(im, x, y, C[want][0], C[want][1], C[want][2], 255));
        }
    CHECK(ok, "four strips in a pinwheel, each its own frame, the middle empty");
    CHECK(count_set(im) == 12 * 10 - (12 - 4 - 5) * (10 - 3 - 2), "the strips cover the border exactly");
    // two frames, three frames and a count of five or more draw no frame at all (the game's dispatch, 0x00403154)
    for (size_t n : {size_t(2), size_t(3), size_t(5), size_t(6), size_t(7)}) {
        Scene t;
        t.lay = new_layout(12, 10);
        const int c2 = add_material(t.lay, {});
        const int fm = add_material(t.lay, {}, true, LayoutRgba{255, 0, 0, 255});
        add_window(t.lay, 12, 10, c2, std::vector<int>(n, fm), std::vector<int>(n, 0), 4, 5, 3, 2, 0x10);
        const RasterImage none = draw(t);
        CHECK(count_set(none) == 0, "a frame count the dispatch does not know draws no frames");
    }
}

// Eight frames (0x00402B98): the corners (left top, right top, left bottom, right bottom), then the left, right, top and bottom sides. Eight
// solid colors in a 12 x 10 window, sizes left 3, right 2, top 2, bottom 3, no content: the corners are 3 x 2, 2 x 2, 3 x 3, 2 x 3, the
// sides between them.
static void test_lrs_window_eight_frames() {
    Scene s;
    s.lay = new_layout(12, 10);
    const int content = add_material(s.lay, {});
    std::vector<int> fm;
    for (int i = 0; i < 8; i++) fm.push_back(add_material(s.lay, {}, true, LayoutRgba{(uint8_t)(i * 30 + 10), (uint8_t)(255 - i * 30), 5, 255}));
    add_window(s.lay, 12, 10, content, fm, std::vector<int>(8, 0), 3, 2, 2, 3, 0x10);
    const RasterImage im = draw(s);
    bool ok = true;
    for (int y = 0; y < 10; y++)
        for (int x = 0; x < 12; x++) {
            const bool l = x < 3, r = x >= 10, t = y < 2, b = y >= 7;
            int want = -1;
            if (l && t) want = 0; else if (r && t) want = 1; else if (l && b) want = 2; else if (r && b) want = 3;
            else if (l) want = 4; else if (r) want = 5; else if (t) want = 6; else if (b) want = 7;
            ok = ok && (want < 0 ? is_px(im, x, y, 0, 0, 0, 0) : is_px(im, x, y, want * 30 + 10, 255 - want * 30, 5, 255));
        }
    CHECK(ok, "eight pieces: four corners and the four sides between them");
}

// Horizontal windows. Kind 2 (flags 0x08, no content), one frame, 12 x 4, sizes left 3, right 3: two pieces, the left one W - right
// wide (x 0 to 8) and the right one the right size (x 9 to 11), full height. With two frames the second is the right piece's. Kind 1
// (flags 0x04) draws the content between the sizes (x 3 to 8) over them.
static void test_lrs_window_horizontal() {
    Scene s;
    s.lay = new_layout(12, 4);
    const int content = add_material(s.lay, {}, true, LayoutRgba{1, 2, 3, 255});
    const int f0 = add_material(s.lay, {}, true, LayoutRgba{200, 0, 0, 255});
    const int f1 = add_material(s.lay, {}, true, LayoutRgba{0, 200, 0, 255});
    const int w = add_window(s.lay, 12, 4, content, {f0}, {0}, 3, 3, 4, 4, 0x08);
    RasterImage im = draw(s);
    bool ok = true;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 12; x++) ok = ok && is_px(im, x, y, 200, 0, 0, 255);
    CHECK(ok, "kind 2, one frame: both pieces from it, no content");
    LayoutWindow& wd = s.lay.panes[(size_t)w].window;
    LayoutWindow::Frame g;
    g.material = f1;
    wd.frames.push_back(g);
    wd.frame_count = 2;
    im = draw(s);
    CHECK(is_px(im, 8, 2, 200, 0, 0, 255) && is_px(im, 9, 2, 0, 200, 0, 255) && is_px(im, 11, 3, 0, 200, 0, 255) && is_px(im, 0, 0, 200, 0, 0, 255), "two frames: the second is the right piece");
    wd.frames.push_back(g);
    wd.frame_count = 3;
    im = draw(s);
    CHECK(count_set(im) == 0, "three frames: none drawn");
    wd.frames.resize(1);
    wd.frame_count = 1;
    wd.flags = 0x04;
    im = draw(s);
    CHECK(is_px(im, 3, 0, 1, 2, 3, 255) && is_px(im, 8, 3, 1, 2, 3, 255) && is_px(im, 5, 1, 1, 2, 3, 255), "kind 1: the content between the sizes");
    CHECK(is_px(im, 0, 0, 200, 0, 0, 255) && is_px(im, 2, 3, 200, 0, 0, 255) && is_px(im, 9, 0, 200, 0, 0, 255) && is_px(im, 11, 3, 200, 0, 0, 255), "and the frames at the ends");
}

// The frames take the window's corner colors only when the flags' bit 1 is set: a 12 x 12 window, four corners (255,0,0), (0,255,0),
// (0,0,255), (255,255,255), solid white frame pieces 3 wide. The top-left piece's corner pixel center (0.5, 0.5) is at u = v = 0.5 / 12 of
// the pane: color = red * (1 - u)(1 - v) + green * u (1 - v) + blue * (1 - u) v + white * u v, with u = v = 1/24 = 0.041667:
//   red 255 * (0.958333^2 + 0.041667^2) ... computed in the test from the formula.
static void test_lrs_window_colors() {
    Scene s;
    s.lay = new_layout(12, 12);
    const int content = add_material(s.lay, {});
    const int frame = add_material(s.lay, {});
    const int w = add_window(s.lay, 12, 12, content, {frame}, {0}, 3, 3, 3, 3, 0x10);
    LayoutWindow& wd = s.lay.panes[(size_t)w].window;
    wd.content.color[0] = LayoutRgba{255, 0, 0, 255};
    wd.content.color[1] = LayoutRgba{0, 255, 0, 255};
    wd.content.color[2] = LayoutRgba{0, 0, 255, 255};
    wd.content.color[3] = LayoutRgba{255, 255, 255, 255};
    RasterImage im = draw(s);
    CHECK(is_px(im, 0, 0, 255, 255, 255, 255), "bit 1 clear: the frames are white whatever the corner colors");
    wd.flags = 0x12;
    im = draw(s);
    // The top strip (9 x 3, x 0 to 9, y 0 to 3) gets the window's bilinear color at its own corners, rounded to bytes: at (0, 0) red
    // (255, 0, 0); at (0, 3) 0.75 red + 0.25 blue = (191, 0, 64); at (9, 3) 0.1875 red + 0.5625 green + 0.0625 blue + 0.1875 white =
    // (96, 191, 64). The pixel (0, 0) is at u = 0.5 / 9, v = 0.5 / 3 of the strip, in the triangle top left, bottom left, bottom right:
    // red = 255 (1 - v) + 191 (v - u) + 96 u = 239.1 -> 239, green = 191 u = 10.6 -> 11, blue = 64 (v - u) + 64 u = 10.7 -> 11.
    const uint8_t* p = im.at(0, 0);
    CHECK(p[0] == 239 && p[1] == 11 && p[2] == 11 && p[3] == 255, "bit 1 set: the top-left piece takes the window's corner colors");
    const uint8_t* q = im.at(11, 0);
    CHECK(q[1] > 240 && q[0] < 40 && q[2] < 40, "and green at the top-right");
    const uint8_t* r = im.at(0, 11);
    CHECK(r[2] > 240 && r[0] < 40 && r[1] < 40, "blue at the bottom-left");
}

// ---- windows against the game's own rect shader ---------------------------------------------------------------------------------------
// The texture on each frame piece is decided by the game's rect vertex shader (nwfont2_RectDrawerShader, in the player's RegionBoot
// archive), run here through the shader reference (src/platform/gfx/shader) with the uniforms the window draw code sets: the record (the
// piece's draw flags as 0x00401434 packs them into the fractions of its words), the geometry (size, position) and the texture window of
// the frame's material, and the per-texture vector of 0x00403360 (1 / width, 1 / height, ...). These tests need the dump: ALBW_DUMP names it,
// and without it they fail, rather than pass without having looked.
using albw_gfx::shader::Entry;
using albw_gfx::shader::Program;
using albw_gfx::shader::Status;
using albw_gfx::shader::Uniforms;
using albw_gfx::shader::Vec4;

struct RectShader {
    Program prog;
    bool ok = false;
    std::string why;
};
static RectShader& rect_shader() {
    static RectShader r;
    static bool tried = false;
    if (tried) return r;
    tried = true;
    const char* path = getenv("ALBW_DUMP");
    if (!path || !*path) { r.why = "ALBW_DUMP is not set"; return r; }
    albw_fs::RomFs fs;
    if (!fs.open(path)) { r.why = "the dump did not open: " + fs.error(); return r; }
    fs.for_each_file([&](const std::string& p, uint64_t sz) {
        if (r.ok || p.find("RegionBoot") == std::string::npos) return;
        auto f = fs.open_file(p);
        if (!f) return;
        auto buf = std::make_shared<std::vector<uint8_t>>((size_t)sz);
        if (f->read_at(0, buf->data(), (size_t)sz) != (size_t)sz) return;
        if (albw_fs::yaz0_is(buf->data(), buf->size())) {
            auto out = std::make_shared<std::vector<uint8_t>>();
            if (albw_fs::yaz0_decompress(buf->data(), buf->size(), 128u << 20, out.get()) != albw_fs::Yaz0Status::Ok) return;
            buf = out;
        }
        albw_fs::Sarc sa;
        if (!sa.open(buf)) return;
        for (const albw_fs::SarcEntry& e : sa.entries()) {
            const uint8_t* d = sa.data(e);
            if (e.size < 4 || memcmp(d, "DVLB", 4) != 0) continue;
            static const char sym[] = "nwfont2_rectdrawershader";
            bool has = false;
            for (uint64_t k = 0; k + sizeof sym <= e.size && !has; k++) has = memcmp(d + k, sym, sizeof sym - 1) == 0;
            if (has && albw_gfx::shader::read_dvlb(d, (size_t)e.size, &r.prog) == Status::Ok && !r.prog.entries.empty()) { r.ok = true; return; }
        }
    });
    if (!r.ok) r.why = "the rect shader was not found in the dump's RegionBoot archives";
    return r;
}

static void mem_vec(Uniforms& u, int reg, float m0, float m1, float m2, float m3) {    // a vec4 as the game uploads it: the port takes w first
    const float v[4] = {m3, m2, m1, m0};
    u.set_float(reg, v);
}

// What 0x00401434 puts in the first record word's fraction for a draw flag word (a byte, divided by 256).
static unsigned record_bits(uint32_t word) {
    unsigned b = 0;
    if (word & 0x2) b |= 0x80;
    if (word & 0x4) b |= 0x08;
    if (word & 0x8) b |= 0x04;
    if (word & 0x10) b |= 0x20;
    if (word & 0x20) b |= 0x10;
    if (word & 0x10000) b |= 0x40;
    if (word & 0x20000) b |= 0x02;
    if (word & 0x40000) b |= 0x01;
    return b;
}

// The shader's corners (top left, top right, bottom left, bottom right) of one piece: position (x right, y up from the origin) and the first
// texture's coordinates as (u, v from the top). m is the material's texture window (scale x, scale y, offset x, offset y).
static bool shader_piece(uint32_t word, double w, double h, double tw, double th, const float m[4], double pos[4][2], double uv[4][2]) {
    RectShader& rs = rect_shader();
    if (!rs.ok) return false;
    const Entry& e = rs.prog.entries[0];
    Uniforms u;
    u.load_constants(e);
    mem_vec(u, 0, 1, 0, 0, 0); mem_vec(u, 1, 0, 1, 0, 0); mem_vec(u, 2, 0, 0, 1, 0); mem_vec(u, 3, 0, 0, 0, 1);   // the projection: identity
    mem_vec(u, 6, (float)(1.0 / tw), (float)(1.0 / th), 1, 1);
    mem_vec(u, 9, 0 + record_bits(word) / 256.0f, 32 + 0.0f, 3 + 0x10 / 64.0f, 1.0f);   // modelview 0, geometry 0 of the second pool, texcoord 3 (a window)
    mem_vec(u, 32, 1, 0, 0, 0); mem_vec(u, 33, 0, 1, 0, 0); mem_vec(u, 34, 0, 0, 1, 0);        // the modelview: identity
    mem_vec(u, 35, m[0], m[1], m[2], m[3]);
    mem_vec(u, 64, (float)w, (float)h, 0, 0);
    const float cx[4] = {0, 1, 0, 1}, cy[4] = {0, 0, -1, -1};
    for (int k = 0; k < 4; k++) {
        Vec4 in[16], out[16];
        in[0].v[0] = 0; in[0].v[1] = (float)k; in[0].v[2] = cx[k]; in[0].v[3] = cy[k];
        for (int i = 0; i < 16; i++) for (int j = 0; j < 4; j++) in[i].v[j] = albw_gfx::shader::f24_round(in[i].v[j]);
        if (albw_gfx::shader::run(rs.prog, e, u, in, out) != Status::Ok) return false;
        pos[k][0] = out[0].v[0]; pos[k][1] = out[0].v[1];
        uv[k][0] = out[2].v[0]; uv[k][1] = 1.0 - out[2].v[1];
    }
    return true;
}

// Every combination of the shader's seven flag bits (a window, a quarter turn, the two natural-size scales, the two anchors, the two
// flips), several piece sizes and texture sizes: the renderer's window_fit_uv gives the shader's corners.
static void test_lrs_window_shader_fit() {
    RectShader& rs = rect_shader();
    CHECK(rs.ok, rs.ok ? "" : rs.why.c_str());
    if (!rs.ok) return;
    CHECK(rs.prog.code.size() == 228 && rs.prog.entries[0].main_offset == 109, "the rect shader is the 228-word program");
    static const double SIZES[][2] = {{266, 64}, {64, 196}, {9, 3}, {20, 16}, {8, 8}, {330, 32}};
    static const double TEX[][2] = {{64, 64}, {16, 32}, {32, 16}, {8, 8}, {128, 256}};
    bool ok = true, pos_ok = true;
    int cases = 0;
    const float ident[4] = {1, 1, 0, 0};
    for (uint32_t bits = 0; bits < 128; bits++) {
        // the flag word: bit 0 the quarter turn, 1 and 2 the scales, 3 and 4 the anchors, 5 and 6 the flips
        const uint32_t word = 0x2 | ((bits & 1) ? 0x10000 : 0) | ((bits & 2) ? 0x10 : 0) | ((bits & 4) ? 0x20 : 0) | ((bits & 8) ? 0x4 : 0) |
                              ((bits & 16) ? 0x8 : 0) | ((bits & 32) ? 0x20000 : 0) | ((bits & 64) ? 0x40000 : 0);
        for (const auto& sz : SIZES)
            for (const auto& tx : TEX) {
                double want[4][2], pos[4][2], got[4][2];
                if (!shader_piece(word, sz[0], sz[1], tx[0], tx[1], ident, pos, want)) { ok = false; continue; }
                albw_ui::window_fit_uv(word, sz[0], sz[1], tx[0], tx[1], got);
                cases++;
                for (int k = 0; k < 4; k++) {
                    if (std::fabs(got[k][0] - want[k][0]) > 2e-4 * (1 + std::fabs(want[k][0])) || std::fabs(got[k][1] - want[k][1]) > 2e-4 * (1 + std::fabs(want[k][1]))) ok = false;
                    const double ex = (k & 1) ? sz[0] : 0, ey = (k & 2) ? -sz[1] : 0;
                    if (std::fabs(pos[k][0] - ex) > 1e-3 || std::fabs(pos[k][1] - ey) > 1e-3) pos_ok = false;
                }
            }
    }
    CHECK(cases == 128 * 6 * 5, "all combinations ran");
    CHECK(ok, "window_fit_uv equals the shader's texture coordinates for every flag combination");
    CHECK(pos_ok, "the shader puts the corners where the geometry says");
    // a few corners worked by hand from the shader's disassembly (docs/layout-raster.md): a top strip 266 x 64 on a 64 x 64 texture with only the
    // x scale set (flags 0x813) runs the texture across 266 / 64 widths from the left and the whole height
    double hand[4][2];
    albw_ui::window_fit_uv(0x813, 266, 64, 64, 64, hand);
    CHECK(std::fabs(hand[1][0] - 266.0 / 64) < 1e-9 && hand[0][0] == 0 && hand[0][1] == 0 && hand[2][1] == 1, "the top strip's natural width from the left, the full height");
}

// A made-up window of every frame count the game draws, textured with a 4 x 4 image of different texels, drawn nearest with clamping: every
// pixel is compared with what the shader's corners give for the piece (bilinear across the piece, sampled nearest, clamped), the pieces and
// their draw flags written out here from the draw functions' tables (docs/layout-raster.md), the content solid over them.
struct TPiece { int frame; int x, y, w, h; uint32_t word; };
struct TWindow {
    const char* name;
    int W, H;
    int kind, nf;
    uint16_t sizes[4];                // left, right, top, bottom
    int flips[8];
    int mirror_frame;                 // the frame whose material scales x by -1 (-1: none)
    std::vector<TPiece> pieces;
    int cx, cy, cw, ch;               // the content rectangle (cw 0: none)
};

static void run_window_case(const TWindow& tw, RectShader& rs) {
    Scene s;
    s.lay = new_layout((float)tw.W, (float)tw.H);
    std::vector<uint8_t> v;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++) { v.push_back((uint8_t)(x * 60 + 10)); v.push_back((uint8_t)(y * 60 + 10)); v.push_back((uint8_t)(100 + x + 4 * y)); v.push_back(255); }
    s.tex["f.bflim"] = make_tex(4, 4, v);
    const int content = add_material(s.lay, {}, true, LayoutRgba{7, 8, 9, 255});
    std::vector<int> mats;
    for (int k = 0; k < tw.nf; k++) {
        const int m = add_material(s.lay, {"f.bflim"});
        if (k == tw.mirror_frame) s.lay.materials[(size_t)m].srts.push_back(LayoutTexSrt{{0, 0}, 0, {-1, 1}});
        else s.lay.materials[(size_t)m].srts.push_back(LayoutTexSrt());
        mats.push_back(m);
    }
    std::vector<int> fl(tw.flips, tw.flips + tw.nf);
    add_window(s.lay, (float)tw.W, (float)tw.H, content, mats, fl, tw.sizes[0], tw.sizes[1], tw.sizes[2], tw.sizes[3], (uint8_t)(tw.kind << 2));
    const RasterImage got = draw(s);
    std::vector<uint8_t> want((size_t)tw.W * tw.H * 4, 0);
    bool built = true;
    for (const TPiece& pc : tw.pieces) {
        const float m[4] = {pc.frame == tw.mirror_frame ? -1.0f : 1.0f, 1, pc.frame == tw.mirror_frame ? 1.0f : 0.0f, 0};   // 0.5 (1 - sx) + tx, 0.5 (1 - sy) + ty
        double pos[4][2], uv[4][2];
        if (!shader_piece(pc.word, pc.w, pc.h, 4, 4, m, pos, uv)) { built = false; continue; }
        for (int y = pc.y; y < pc.y + pc.h; y++)
            for (int x = pc.x; x < pc.x + pc.w; x++) {
                const double fx = (x + 0.5 - pc.x) / pc.w, fy = (y + 0.5 - pc.y) / pc.h;
                const double u = uv[0][0] + fx * (uv[1][0] - uv[0][0]) + fy * (uv[2][0] - uv[0][0]);
                const double vv = uv[0][1] + fx * (uv[1][1] - uv[0][1]) + fy * (uv[2][1] - uv[0][1]);
                int tx = (int)std::floor(u * 4), ty = (int)std::floor(vv * 4);
                tx = tx < 0 ? 0 : tx > 3 ? 3 : tx;
                ty = ty < 0 ? 0 : ty > 3 ? 3 : ty;
                memcpy(&want[((size_t)y * tw.W + x) * 4], &v[((size_t)ty * 4 + tx) * 4], 4);
            }
    }
    if (tw.cw > 0)
        for (int y = tw.cy; y < tw.cy + tw.ch; y++)
            for (int x = tw.cx; x < tw.cx + tw.cw; x++) { uint8_t* q = &want[((size_t)y * tw.W + x) * 4]; q[0] = 7; q[1] = 8; q[2] = 9; q[3] = 255; }
    (void)rs;
    bool ok = built && got.width == (uint32_t)tw.W && got.height == (uint32_t)tw.H;
    for (int y = 0; ok && y < tw.H; y++)
        for (int x = 0; x < tw.W; x++)
            if (memcmp(got.at((uint32_t)x, (uint32_t)y), &want[((size_t)y * tw.W + x) * 4], 4) != 0) { ok = false; break; }
    CHECK(ok, tw.name);
}

static void test_lrs_window_shader_pieces() {
    RectShader& rs = rect_shader();
    CHECK(rs.ok, rs.ok ? "" : rs.why.c_str());
    if (!rs.ok) return;
    // 20 x 16, sizes left 4, right 8, top 4, bottom 8. One frame (0x00402470): top, right, bottom, left, each turned by the game's fixed table.
    TWindow a = {"kind 0, one frame: four strips with the fixed turns", 20, 16, 0, 1, {4, 8, 4, 8}, {0}, -1,
                 {{0, 0, 0, 12, 4, 0x813}, {0, 12, 0, 8, 8, 0x923 | 0x20000}, {0, 4, 8, 16, 8, 0xB17 | 0x60000}, {0, 0, 4, 4, 12, 0xA2B | 0x40000}}, 4, 4, 8, 4};
    run_window_case(a, rs);
    // Four frames (0x0040279C): top, right, left, bottom, each its entry's flip code (0, 3, 5, 4) added.
    TWindow b = {"kind 0, four frames: the pinwheel with each entry's turn", 20, 16, 0, 4, {4, 8, 4, 8}, {0, 3, 5, 4}, -1,
                 {{0, 0, 0, 12, 4, 0x813}, {1, 12, 0, 8, 8, 0x923 | 0x30000}, {2, 0, 4, 4, 12, 0xA2B | 0x50000}, {3, 4, 8, 16, 8, 0xB17 | 0x60000}}, 4, 4, 8, 4};
    run_window_case(b, rs);
    // The same with the second frame's material scaling x by -1 (a frame whose own transform turns it over).
    TWindow b2 = b;
    b2.name = "kind 0, four frames, one frame's material mirrored by its own transform";
    b2.mirror_frame = 1;
    run_window_case(b2, rs);
    // Eight frames (0x00402B98): the four corners, then the left, right, top and bottom sides, the sides' texture at its own size.
    TWindow c = {"kind 0, eight frames: corners and sides", 20, 16, 0, 8, {4, 8, 4, 8}, {0, 1, 2, 4, 0, 1, 2, 3}, -1,
                 {{0, 0, 0, 4, 4, 0x3}, {1, 12, 0, 8, 4, 0x103 | 0x20000}, {2, 0, 8, 4, 8, 0x203 | 0x40000}, {3, 12, 8, 8, 8, 0x303 | 0x60000},
                  {4, 0, 4, 4, 4, 0x42B}, {5, 12, 4, 8, 4, 0x523 | 0x20000}, {6, 4, 0, 8, 4, 0x613 | 0x40000}, {7, 4, 8, 8, 8, 0x717 | 0x30000}}, 4, 4, 8, 4};
    run_window_case(c, rs);
    // Horizontal, one frame (0x00403694): a cap at each end, the right one turned over; the content between them.
    TWindow d = {"kind 1, one frame: two caps and the content", 24, 8, 1, 1, {4, 8, 8, 8}, {0}, -1, {{0, 0, 0, 4, 8, 0x403}, {0, 16, 0, 8, 8, 0x503 | 0x20000}}, 4, 0, 12, 8};
    run_window_case(d, rs);
    // Horizontal, two frames (0x00403848): the caps take their own entries' turns.
    TWindow e = {"kind 1, two frames", 24, 8, 1, 2, {4, 8, 8, 8}, {2, 1}, -1, {{0, 0, 0, 4, 8, 0x403 | 0x40000}, {1, 16, 0, 8, 8, 0x503 | 0x20000}}, 4, 0, 12, 8};
    run_window_case(e, rs);
    // Horizontal without content, one frame (0x00403A38): the left piece to the right size, the right piece the right size, turned over.
    TWindow f = {"kind 2, one frame", 24, 8, 2, 1, {8, 8, 8, 8}, {0}, -1, {{0, 0, 0, 16, 8, 0xC13}, {0, 16, 0, 8, 8, 0x503 | 0x20000}}, 0, 0, 0, 0};
    run_window_case(f, rs);
    // two frames (0x00403BEC), the first one mirrored by its own transform
    TWindow g = {"kind 2, two frames", 24, 8, 2, 2, {8, 8, 8, 8}, {0, 2}, 0, {{0, 0, 0, 16, 8, 0xC13}, {1, 16, 0, 8, 8, 0x503 | 0x40000}}, 0, 0, 0, 0};
    run_window_case(g, rs);
}

// ---- geometry --------------------------------------------------------------------------------------------------------------------

// A pane 4 wide and 2 tall turned 90 degrees about its anchor (the layout's center): it spans x -1 to 1 and y -2 to 2 (y up): the pixels
// x 3 and 4, y 2 to 5. A child at (2, 0) under a turned parent goes to (0, 2) (counterclockwise with y up), the pixel center (4, 2):
// a 2 x 2 child covers x 3 and 4, y 1 and 2.
static void test_lrs_rotation() {
    Scene s;
    s.lay = new_layout(8, 8);
    const int m = add_material(s.lay, {});
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 2, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 0, 0, 255});
    s.lay.panes[(size_t)p].rotate[2] = 90;
    RasterImage im = draw(s);
    bool ok = true;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) ok = ok && ((x >= 3 && x <= 4 && y >= 2 && y <= 5) ? is_px(im, x, y, 255, 0, 0, 255) : is_px(im, x, y, 0, 0, 0, 0));
    CHECK(ok, "4 x 2 turned 90 degrees covers 2 x 4 pixels");
    Scene t;
    t.lay = new_layout(8, 8);
    const int m2 = add_material(t.lay, {});
    const int par = add_pane(t.lay, 0, PaneKind::Pane, "Par", 0, 0, 0, 0);
    t.lay.panes[(size_t)par].rotate[2] = 90;
    const int c = add_pane(t.lay, par, PaneKind::Picture, "C", 2, 0, 2, 2, m2);
    quad_colors(t.lay.panes[(size_t)c], LayoutRgba{0, 255, 0, 255});
    im = draw(t);
    CHECK(is_px(im, 3, 1, 0, 255, 0, 255) && is_px(im, 4, 2, 0, 255, 0, 255) && is_px(im, 3, 3, 0, 0, 0, 0) && is_px(im, 6, 3, 0, 0, 0, 0), "a child of a pane turned counterclockwise moves up");
    // 45 degrees: a 4 x 4 square turned 45 degrees is a diamond with the corners 2 * sqrt(2) = 2.83 from the center: the pixel (4, 4) and
    // its neighbors in the diamond are drawn, (2, 2) (distance 2.83 along the diagonal, outside the |x| + |y| <= 2.83 edge) is not
    Scene u;
    u.lay = new_layout(8, 8);
    const int m3 = add_material(u.lay, {});
    const int d = add_pane(u.lay, 0, PaneKind::Picture, "D", 0, 0, 4, 4, m3);
    quad_colors(u.lay.panes[(size_t)d], LayoutRgba{1, 2, 3, 255});
    u.lay.panes[(size_t)d].rotate[2] = 45;
    im = draw(u);
    CHECK(is_px(im, 3, 3, 1, 2, 3, 255) && is_px(im, 4, 4, 1, 2, 3, 255) && is_px(im, 4, 2, 1, 2, 3, 255) && is_px(im, 1, 1, 0, 0, 0, 0) && is_px(im, 6, 6, 0, 0, 0, 0) && is_px(im, 4, 1, 0, 0, 0, 0), "a diamond");
}

// Alpha inheritance: a parent with alpha 128; one child that inherits it (full alpha itself) shows alpha 128, one that does not shows 255;
// a child with alpha 128 that inherits shows 128 * 128 / 255 -> 64 (the product 0.2520 * 255 = 64.25 -> 64).
static void test_lrs_alpha_inheritance() {
    Scene s;
    s.lay = new_layout(12, 4);
    const int m = add_material(s.lay, {});
    const int par = add_pane(s.lay, 0, PaneKind::Pane, "Par", 0, 0, 12, 4);
    s.lay.panes[(size_t)par].alpha = 128;
    const int a = add_pane(s.lay, par, PaneKind::Picture, "A", -4, 0, 4, 4, m);
    const int b = add_pane(s.lay, par, PaneKind::Picture, "B", 0, 0, 4, 4, m);
    const int c = add_pane(s.lay, par, PaneKind::Picture, "C", 4, 0, 4, 4, m);
    for (int i : {a, b, c}) quad_colors(s.lay.panes[(size_t)i], LayoutRgba{255, 255, 255, 255});
    s.lay.panes[(size_t)a].alpha_inherited = true;
    s.lay.panes[(size_t)b].alpha_inherited = false;
    s.lay.panes[(size_t)c].alpha_inherited = true;
    s.lay.panes[(size_t)c].alpha = 128;
    const RasterImage im = draw(s);
    CHECK(is_px(im, 1, 1, 255, 255, 255, 128), "inherits the parent's 128");
    CHECK(is_px(im, 5, 1, 255, 255, 255, 255), "does not inherit: its own 255");
    CHECK(is_px(im, 9, 1, 255, 255, 255, 64), "128 times the parent's 128");
}

// Hidden panes: a hidden pane, a pane of alpha 0 and the children of either are not drawn and are counted.
static void test_lrs_hidden() {
    Scene s;
    s.lay = new_layout(12, 4);
    const int m = add_material(s.lay, {});
    const int hid = add_pane(s.lay, 0, PaneKind::Pane, "Hid", -4, 0, 4, 4);
    s.lay.panes[(size_t)hid].visible = false;
    const int k1 = add_pane(s.lay, hid, PaneKind::Picture, "K1", 0, 0, 4, 4, m);
    const int zero = add_pane(s.lay, 0, PaneKind::Pane, "Zero", 0, 0, 4, 4);
    s.lay.panes[(size_t)zero].alpha = 0;
    const int k2 = add_pane(s.lay, zero, PaneKind::Picture, "K2", 0, 0, 4, 4, m);
    s.lay.panes[(size_t)k2].alpha_inherited = false;
    const int vis = add_pane(s.lay, 0, PaneKind::Picture, "Vis", 4, 0, 4, 4, m);
    for (int i : {k1, k2, vis}) quad_colors(s.lay.panes[(size_t)i], LayoutRgba{9, 9, 9, 255});
    RasterReport rep;
    const RasterImage im = draw(s, 1, false, &rep);
    CHECK(count_set(im) == 16 && is_px(im, 9, 1, 9, 9, 9, 255), "only the visible picture is drawn");
    CHECK(rep.hidden == 2 && rep.panes_drawn == 1, "two hidden subtrees counted");
}

// The rectangles of a layout with a part, drawn, are the ones place_layout works out: a 32 x 32 layout, a part at (4, -2) scaled (2, 2) with
// magnify (1, 1) over a layout whose picture is at (1, 1), 4 x 2. Its center is (4 + 2, -2 + 2) = (6, 0) in the part's layout, so the pixel
// center (22, 16); its size 8 x 4: x 18 to 26, y 14 to 18.
static void test_lrs_parts() {
    Scene s;
    Layout inner = new_layout(8, 8);
    const int im_ = add_material(inner, {});
    const int x = add_pane(inner, 0, PaneKind::Picture, "X", 1, 1, 4, 2, im_);
    quad_colors(inner.panes[(size_t)x], LayoutRgba{200, 100, 50, 255});
    inner.name = "Inner";
    s.others["Inner"] = inner;
    s.lay = new_layout(32, 32);
    const int prt = add_pane(s.lay, 0, PaneKind::Part, "Prt", 4, -2, 0, 0);
    s.lay.panes[(size_t)prt].part_layout = "Inner";
    s.lay.panes[(size_t)prt].scale[0] = s.lay.panes[(size_t)prt].scale[1] = 2;
    std::vector<PlacedPane> placed;
    PlaceReport pr;
    CHECK(place_layout(s.lay, s.resolver(), &placed, &pr) == LayoutStatus::Ok, "placed");
    const PlacedPane* px = nullptr;
    for (const PlacedPane& p : placed) if (p.path == "Prt/X") px = &p;
    CHECK(px != nullptr, "the part's picture is placed");
    RasterReport rep;
    const RasterImage img = draw(s, 1, false, &rep);
    int x0 = 99, y0 = 99, x1 = -1, y1 = -1;
    for (int yy = 0; yy < 32; yy++)
        for (int xx = 0; xx < 32; xx++)
            if (is_px(img, xx, yy, 200, 100, 50, 255)) { x0 = xx < x0 ? xx : x0; y0 = yy < y0 ? yy : y0; x1 = xx > x1 ? xx : x1; y1 = yy > y1 ? yy : y1; }
    CHECK(px && x0 == (int)std::ceil(px->rect.x0 - 0.5f) && x1 == (int)std::floor(px->rect.x1 - 0.5f) && y0 == (int)std::ceil(px->rect.y0 - 0.5f) && y1 == (int)std::floor(px->rect.y1 - 0.5f), "the drawn box is place_layout's rectangle");
    CHECK(x0 == 18 && x1 == 25 && y0 == 14 && y1 == 17, "18 to 25 across, 14 to 17 down");
    CHECK(rep.parts_missing == 0, "no part missing");
    // magnify has the same effect as the part's scale: scale 1, magnify 2 is the same box
    s.lay.panes[(size_t)prt].scale[0] = s.lay.panes[(size_t)prt].scale[1] = 1;
    s.lay.panes[(size_t)prt].magnify[0] = s.lay.panes[(size_t)prt].magnify[1] = 2;
    const RasterImage mg = draw(s);
    CHECK(is_px(mg, 18, 14, 200, 100, 50, 255) && is_px(mg, 25, 17, 200, 100, 50, 255) && is_px(mg, 17, 14, 0, 0, 0, 0) && is_px(mg, 26, 17, 0, 0, 0, 0), "a part's magnify scales its panes");
    // a part whose layout is missing is counted, nothing is drawn for it
    s.others.clear();
    const RasterImage miss = draw(s, 1, false, &rep);
    CHECK(count_set(miss) == 0 && rep.parts_missing == 1, "a missing part is counted");
}

// ---- text ------------------------------------------------------------------------------------------------------------------------

static RasterFont test_font() {
    RasterFont rf;
    Font& f = rf.font;
    f.height = 8; f.width = 8; f.ascent = f.baseline = 6; f.line_feed = 10; f.replacement_index = 0;
    f.default_width = FontWidth{0, 4, 5};
    f.encoding = 1;
    f.cell_w = 8; f.cell_h = 8; f.sheet_count = 1; f.sheet_w = 40; f.sheet_h = 24; f.columns = 4; f.rows = 2;
    Font::WidthRange wr;
    wr.first = 0; wr.last = 7;
    for (int i = 0; i < 8; i++) wr.entries.push_back(FontWidth{1, 4, 6});
    f.width_ranges.push_back(wr);
    Font::Map m;
    m.first = 0x41; m.last = 0x5A; m.method = Font::Direct; m.index_offset = 0;
    f.maps.push_back(m);
    // sheet: glyph 0 ('A') is the 4 x 8 cell at (1, 1) with alpha 200, glyph 1 ('B') the 4 x 8 cell at (10, 1) with alpha 100
    RasterTexture sheet;
    sheet.width = sheet.visible_width = 40;
    sheet.height = sheet.visible_height = 24;
    sheet.alpha_only = true;
    sheet.rgba.assign(40 * 24 * 4, 0);
    for (int y = 1; y < 9; y++)
        for (int x = 1; x < 5; x++) sheet.rgba[((size_t)y * 40 + (size_t)x) * 4 + 3] = 200;
    for (int y = 1; y < 9; y++)
        for (int x = 10; x < 14; x++) sheet.rgba[((size_t)y * 40 + (size_t)x) * 4 + 3] = 100;
    rf.sheets.push_back(sheet);
    return rf;
}
static int add_text(Layout& l, const char* label, const char* text, float w, float h) {
    l.fonts.push_back("F.bffnt");
    const int m = add_material(l, {}, false);
    const int p = add_pane(l, 0, PaneKind::Text, "T", 0, 0, w, h, m);
    LayoutText& t = l.panes[(size_t)p].text;
    t.label = label;
    t.text = text;
    t.font = 0;
    t.font_size[0] = 8;
    t.font_size[1] = 8;
    t.top = LayoutRgba{255, 0, 0, 255};
    t.bottom = LayoutRgba{0, 0, 255, 255};
    return p;
}
// 'A' in a 16 x 16 layout, in a centered 8 x 8 text box, font size 8 (scale 1), advance 6, left 1, cell 4 x 8, line feed 10, default blend:
// the block is 6 wide and 10 tall, so it starts 3 left of the middle and 5 above it; the glyph starts 1 right of the pen: x -2 to 2, y 5 down
// to -3: pixels x 6 to 9 (center 8), y 3 to 10, with half a texel more around it, which is clear here. Colors go from red at the top of that to
// blue at its bottom: at pixel row y, t = (y + 0.5 - 2.5) / 9; the glyph's alpha is 200 and the default blend (source alpha) puts color * 200/255 over nothing:
// red = round(255 (1 - t) * 200/255), blue = round(255 t * 200/255), alpha = round(200 * 200 / 255) = 157.
static void test_lrs_text() {
    Scene s;
    s.lay = new_layout(16, 16);
    s.fonts["F.bffnt"] = test_font();
    add_text(s.lay, "", "A", 8, 8);
    RasterReport rep;
    const RasterImage im = draw(s, 1, false, &rep);
    bool ok = true;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            const bool inside = x >= 6 && x <= 9 && y >= 3 && y <= 10;
            if (!inside) { ok = ok && is_px(im, x, y, 0, 0, 0, 0); continue; }
            const double t = (y + 0.5 - 2.5) / 9.0;
            const double rc = std::floor(255 * (1 - t) + 0.5), bc = std::floor(255 * t + 0.5);
            const int er = (int)std::floor(rc / 255 * (200.0 / 255) * 255 + 0.5), eb = (int)std::floor(bc / 255 * (200.0 / 255) * 255 + 0.5);
            ok = ok && is_px(im, x, y, er, 0, eb, 157);
        }
    CHECK(ok, "the glyph's cell, colored top to bottom, with the sheet's alpha");
    CHECK(rep.texts == 1 && rep.text_glyphs == 1 && rep.text_missing_glyphs == 0 && rep.panes_drawn == 1, "one text box, one glyph");
    // "AB": the block is 12 wide, starting at -4 + (8 - 12) / 2 = -6; A starts at -6 + 1 = -5 (pixels 3 to 6), B at -6 + 6 + 1 = 1 (pixels 9 to 12)
    s.lay.panes[1].text.text = "AB";
    const RasterImage ab = draw(s);
    CHECK(ab.at(3, 6)[3] == 157 && ab.at(6, 6)[3] == 157 && ab.at(7, 6)[3] == 0 && ab.at(8, 6)[3] == 0, "A of AB");
    CHECK(ab.at(9, 6)[3] == 39 && ab.at(12, 6)[3] == 39 && ab.at(13, 6)[3] == 0, "B of AB (alpha 100 -> 100 * 100 / 255 = 39)");
    // the character spacing goes between two characters: the block is 6 + 2 + 6 = 14 wide: A at -7 + 1 -> pixel 2, B at -7 + 8 + 1 -> pixel 10
    s.lay.panes[1].text.char_space = 2;
    const RasterImage sp = draw(s);
    CHECK(sp.at(1, 6)[3] == 0 && sp.at(2, 6)[3] == 157 && sp.at(5, 6)[3] == 157 && sp.at(6, 6)[3] == 0 && sp.at(9, 6)[3] == 0 && sp.at(10, 6)[3] == 39 && sp.at(13, 6)[3] == 39 &&
              sp.at(14, 6)[3] == 0, "the character spacing");
    // alignment: left-aligned text starts at the box's left edge (-4): A at -4 + 1 = -3 -> pixel 5
    s.lay.panes[1].text.char_space = 0;
    s.lay.panes[1].text.position = 1;
    const RasterImage la = draw(s);
    CHECK(la.at(5, 6)[3] == 157 && la.at(4, 6)[3] == 0, "left aligned");
    s.lay.panes[1].text.position = 2;      // right: the block's right edge is the box's right edge (4): 4 - 12 = -8: A at -7 -> pixel 1
    const RasterImage ra = draw(s);
    CHECK(ra.at(1, 6)[3] == 157 && ra.at(0, 6)[3] == 0, "right aligned");
}

// The rectangle every glyph fills, its half texel around it included: a sheet that is solid everywhere.
struct Box { int left, top, right, bottom; };   // pixels, the last ones included
static Box filled(const RasterImage& im, int x0 = 0, int y0 = 0, int x1 = 1 << 20, int y1 = 1 << 20) {
    Box b{1 << 20, 1 << 20, -1, -1};
    for (int y = y0; y < std::min(y1, (int)im.height); y++)
        for (int x = x0; x < std::min(x1, (int)im.width); x++)
            if (im.at((uint32_t)x, (uint32_t)y)[3]) b = Box{std::min(b.left, x), std::min(b.top, y), std::max(b.right, x), std::max(b.bottom, y)};
    return b;
}
static bool is_box(const Box& b, int left, int top, int right, int bottom) { return b.left == left && b.top == top && b.right == right && b.bottom == bottom; }

// How the game places a text (docs/layout-raster.md, "Text"): a middle rounded up to a whole pixel, half a texel around each glyph, places cut to
// quarters of a pixel and sizes to sixteenths.
static void test_lrs_text_place() {
    Scene s;
    s.lay = new_layout(16, 16);
    RasterFont solid = test_font();
    for (size_t i = 3; i < solid.sheets[0].rgba.size(); i += 4) solid.sheets[0].rgba[i] = 200;
    s.fonts["F.bffnt"] = solid;
    add_text(s.lay, "", "A", 8, 8);
    LayoutText& t = s.lay.panes[1].text;
    // Font scale 0.7, drawn at 4 times the size, so a quarter of a pixel is a pixel. Across: 6 x 0.7 = 4.2 wide, half of it rounded up is 3; the
    // glyph is at -3 + 0.7 - 0.35 = -2.65, kept as -2.5, and (4 + 1) x 0.7 = 3.5 wide: 5.5 to 9. Down: a line is 7 high, half of it rounded up is
    // 4; -4 - 0.35 = -4.35, kept as -4.25, and (8 + 1) x 0.7 = 6.3, kept as 6.25: 3.75 to 10.
    t.font_size[0] = t.font_size[1] = 5.6f;
    CHECK(is_box(filled(draw(s, 4, true)), 22, 15, 35, 39), "a text in the middle, of a scale that leaves fractions");
    // At the top left nothing is rounded up: across 4 + 0.35, kept as 4.25, to 7.75; down 4 - 0.35, kept as 3.75, to 10.
    t.position = 1 | 1 << 2;
    CHECK(is_box(filled(draw(s, 4, true)), 17, 15, 30, 39), "at the top left");
    // At the bottom right: across 12 - 4.2 + 0.35 = 8.15, that is -3.85 from the edge, kept as -3.75: 8.25 to 11.75; down 12 - 7 - 0.35 = 4.65, that is
    // -7.35, kept as -7.25: 4.75 to 11.
    t.position = 2 | 2 << 2;
    CHECK(is_box(filled(draw(s, 4, true)), 33, 19, 46, 43), "at the bottom right");

    // Two lines, the line spacing 1 between them: the text is 11 + 8 = 19 high (the last line counts its glyphs' height alone), half of it rounded up
    // is 10: the lines' glyphs start at 16 - 10 - 0.5 = 5.5 and 11 lower, 9 high (rows 6 to 14: a row centered on the lower edge is taken, one on
    // the upper isn't, as on the 3DS). Across, "AB" is 12 wide and "A" 6.
    s.lay = new_layout(32, 32);
    add_text(s.lay, "", "AB\nA", 8, 8);
    LayoutText& two = s.lay.panes[1].text;
    two.line_space = 1;
    const RasterImage lines = draw(s);
    CHECK(is_box(filled(lines, 0, 0, 32, 15), 10, 6, 20, 14), "the first of two lines");
    CHECK(is_box(filled(lines, 0, 15), 13, 17, 17, 25), "the second, in the middle as the box's place says");
    static const int kLeft[4] = {13, 10, 13, 16};   // by the place's own (the middle), left, middle, right
    for (int align = 0; align < 4; align++) {
        two.line_align = (uint8_t)align;
        const Box b = filled(draw(s), 0, 15);
        CHECK(is_box(b, kLeft[align], 17, kLeft[align] + 4, 25), "a short line's side " + std::to_string(align));
    }
}

// A texture put over a pane by a projection (docs/layout-raster.md, "What a material does"): 4 x 4 texels, each column's red and each row's green its
// number, repeated, on a pane of 8 x 8 whose middle is 1 right of and 1 above the layout's.
static void test_lrs_projection() {
    Scene s;
    s.lay = new_layout(16, 16);
    std::vector<uint8_t> px;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++) px.insert(px.end(), {(uint8_t)(10 + x), (uint8_t)(10 + y), 0, 255});
    s.tex["t"] = make_tex(4, 4, px);
    const int m = add_material(s.lay, {"t"});
    LayoutMaterial& mat = s.lay.materials[(size_t)m];
    mat.maps[0].wrap_s = mat.maps[0].wrap_t = 1;
    mat.proj.push_back(LayoutProjGen());
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 1, 1, 8, 8, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba());
    struct Case { int source, flags; float scale, tx, ty; const char* columns; const char* rows; const char* what; };
    // The pane's pixels are x 5 to 12 and y 3 to 10, the layout's middle is 8 and the pane's own 9 across and 7 down.
    static const Case cases[] = {
        {4, 0, 1, 0, 0, "23012301", "23012301", "its own size, its middle at the pane's"},
        {3, 0, 1, 0, 0, "30123012", "12301230", "its own size, its middle at the layout's"},
        {4, 0, 2, 0, 0, "00112233", "00112233", "twice its size"},
        {4, 0, 1, 1, 1, "12301230", "30123012", "moved 1 right and 1 up"},
        {3, 1, 1, 0, 0, "11122223", "01111222", "as large as the layout"},
    };
    for (const Case& c : cases) {
        mat.gens[0].source = (uint8_t)c.source;
        mat.proj[0].flags = (uint8_t)c.flags;
        mat.proj[0].scale[0] = mat.proj[0].scale[1] = c.scale;
        mat.proj[0].translate[0] = c.tx;
        mat.proj[0].translate[1] = c.ty;
        const RasterImage im = draw(s);
        std::string columns, rows;
        for (int i = 0; i < 8; i++) {
            columns += (char)('0' + im.at(5 + (uint32_t)i, 5)[0] - 10);
            rows += (char)('0' + im.at(7, 3 + (uint32_t)i)[1] - 10);
        }
        CHECK(columns == c.columns && rows == c.rows, std::string("a projection ") + c.what + ": " + columns + " " + rows);
    }
}

// A pane out of the screen or behind it, seen from RasterOptions::distance: twice as far away it is half as large and half as far from the middle.
static void test_lrs_distance() {
    Scene s;
    s.lay = new_layout(16, 16);
    const int m = add_material(s.lay, {});
    const int outer = add_pane(s.lay, 0, PaneKind::Pane, "O", 0, 0, 0, 0);
    const int p = add_pane(s.lay, outer, PaneKind::Picture, "P", 2, 0, 8, 8, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba());
    s.lay.panes[(size_t)outer].translate[2] = -60;
    s.lay.panes[(size_t)p].translate[2] = -40;
    CHECK(is_box(filled(draw(s)), 6, 4, 13, 11), "with no distance the depth changes nothing");
    RasterOptions o;
    o.distance = 100;
    RasterImage im;
    RasterReport rep;
    CHECK(render_layout(s.lay, s.resolver(), s.res(), o, &im, &rep) && is_box(filled(im), 7, 6, 10, 9), "100 behind the screen, seen from 100");
    s.lay.panes[(size_t)p].translate[2] = 80;   // 20 out of it, seen from 40: twice as large
    o.distance = 40;
    CHECK(render_layout(s.lay, s.resolver(), s.res(), o, &im, &rep) && is_box(filled(im), 4, 0, 15, 15), "20 out of it, seen from 40");
}

// A color mark in a box's text (message_text.h): the glyphs after it take the listed color's red, green and blue and keep the box's alpha; the end mark
// gives the box's color back; marks take no room; a number past the list, or no list, leaves the box's color.
static void test_lrs_message_colors() {
    const std::string m1 = "\xF4\x8F\x80\x81", end = "\xF4\x8F\x84\x80", m7 = "\xF4\x8F\x80\x87";   // U+10F001, U+10F100, U+10F007
    Scene s;
    s.lay = new_layout(16, 16);
    s.fonts["F.bffnt"] = test_font();
    add_text(s.lay, "", "AB", 8, 8);
    s.lay.panes[1].text.text = "AB";
    const RasterImage plain = draw(s);
    s.colors.assign(3, LayoutRgba());
    s.colors[1].r = 0; s.colors[1].g = 255; s.colors[1].b = 0;
    s.lay.panes[1].text.text = m1 + "A" + end + "B";
    const RasterImage col = draw(s);
    // A (pixels 3 to 6) is green now: its red and blue are gone, its green is the white color times 255 (200, as in lrs_text), its alpha is the box's
    CHECK(col.at(4, 6)[0] == 0 && col.at(4, 6)[1] == 200 && col.at(4, 6)[2] == 0 && col.at(4, 6)[3] == 157, "a marked glyph takes the listed color and the box's alpha");
    // the marks take no room: B stands where it stood, and has the box's own color back
    CHECK(col.at(9, 6)[3] == plain.at(9, 6)[3] && col.at(12, 6)[3] == plain.at(12, 6)[3] && col.at(13, 6)[3] == 0, "the marks take no room");
    CHECK(!memcmp(col.at(10, 6), plain.at(10, 6), 4), "after the end mark the box's color is back");
    CHECK(memcmp(col.at(4, 6), plain.at(4, 6), 4) != 0, "and the marked glyph differs from the unmarked one");
    // a number past the list leaves the box's color
    s.lay.panes[1].text.text = m7 + "AB";
    const RasterImage past = draw(s);
    CHECK(!memcmp(past.at(4, 6), plain.at(4, 6), 4) && !memcmp(past.at(10, 6), plain.at(10, 6), 4), "a color number past the list leaves the box's color");
    // no list: the marks are skipped
    s.colors.clear();
    s.lay.panes[1].text.text = m1 + "AB";
    const RasterImage none = draw(s);
    CHECK(!memcmp(none.at(4, 6), plain.at(4, 6), 4) && !memcmp(none.at(10, 6), plain.at(10, 6), 4), "with no list the marks change nothing");
}

// The message callback that knows where the box is: the name of the layout holding it and the parts around it joined by '_'.
static void test_lrs_message_for() {
    Scene s;
    s.fonts["F.bffnt"] = test_font();
    Layout inner = new_layout(8, 8);
    inner.name = "Inner";
    add_text(inner, "T_Name", "x", 8, 8);
    Layout mid = new_layout(8, 8);
    mid.name = "Mid";
    const int ip = add_pane(mid, 0, PaneKind::Part, "L_In_00", 0, 0, 0, 0);
    mid.panes[(size_t)ip].part_layout = "Inner";
    s.others["Inner"] = inner;
    s.others["Mid"] = mid;
    s.lay = new_layout(32, 32);
    s.lay.name = "Page";
    add_text(s.lay, "T_Top", "d", 8, 8);
    const int a = add_pane(s.lay, 0, PaneKind::Part, "L_Btn_00", 0, 0, 0, 0);
    s.lay.panes[(size_t)a].part_layout = "Inner";
    const int b = add_pane(s.lay, 0, PaneKind::Part, "L_Out_00", 0, 0, 0, 0);
    s.lay.panes[(size_t)b].part_layout = "Mid";
    s.messages["T_Top"] = "Z";      // the plain callback must not be used when message_for is set
    std::vector<std::string> calls;
    RasterResources r = s.res();
    r.message_for = [&](const std::string& layout, const std::string& parts, const std::string& label, std::string* out) {
        calls.push_back(layout + "|" + parts + "|" + label);
        if (label != "T_Name") return false;
        *out = "A";
        return true;
    };
    RasterImage img;
    RasterReport rep;
    CHECK(render_layout(s.lay, s.resolver(), r, RasterOptions(), &img, &rep), "drawn");
    CHECK(calls.size() == 3 && calls[0] == "Page||T_Top" && calls[1] == "Inner|L_Btn_00|T_Name" && calls[2] == "Inner|L_Out_00_L_In_00|T_Name",
          "the layout holding the box, and the parts around it outermost first");
    CHECK(rep.text_from_message == 2 && rep.text_default == 1, "two boxes from messages, one with its default text");
    r.message_for = nullptr;
    RasterReport rep2;
    CHECK(render_layout(s.lay, s.resolver(), r, RasterOptions(), &img, &rep2) && rep2.text_from_message == 1, "without it the plain callback is used");
}

// The message, the default text, a character the font lacks, and the shadow.
static void test_lrs_text_sources() {
    Scene s;
    s.lay = new_layout(16, 16);
    s.fonts["F.bffnt"] = test_font();
    add_text(s.lay, "LBL", "B", 8, 8);
    s.messages["LBL"] = "A";
    RasterImage im = draw(s);
    CHECK(im.at(7, 6)[3] == 157, "the message (A, alpha 200) replaces the default text (B)");
    s.messages.clear();
    im = draw(s);
    CHECK(im.at(7, 6)[3] == 39, "without the message, the default text (B, alpha 100)");
    s.lay.panes[1].text.text = "";
    RasterReport rep;
    im = draw(s, 1, false, &rep);
    CHECK(count_set(im) == 0 && rep.text_no_message == 1, "no message and no default text: counted");
    // a character the font lacks is drawn as its replacement glyph (index 0, the A) and counted
    s.lay.panes[1].text.text = "z";
    im = draw(s, 1, false, &rep);
    CHECK(rep.text_missing_glyphs == 1 && rep.text_glyphs == 1 && im.at(7, 6)[3] == 157, "a missing character: the replacement glyph, counted");
    // a font that is not given
    s.fonts.clear();
    im = draw(s, 1, false, &rep);
    CHECK(rep.skipped_missing_font == 1 && count_set(im) == 0, "a missing font is counted");
    // the shadow: offset (2, 1) means 2 right and 1 down (the stored y points down), colors green at the top and the bottom; flags bit 0
    s.fonts["F.bffnt"] = test_font();
    s.lay.panes[1].text.text = "A";
    LayoutText& t = s.lay.panes[1].text;
    t.flags = 1;
    t.has_shadow = true;
    t.shadow_offset[0] = 2;
    t.shadow_offset[1] = 1;
    t.shadow_top = t.shadow_bottom = LayoutRgba{0, 255, 0, 255};
    im = draw(s);
    // the shadow's glyph: pixels x 8 to 11, y 4 to 11, drawn first, the main glyph over it (x 6 to 9, y 3 to 10)
    const uint8_t* sh = im.at(11, 11);
    CHECK(sh[1] > 0 && sh[0] == 0 && sh[2] == 0 && sh[3] == 157, "the shadow, drawn offset by (2, 1), green");
    CHECK(im.at(10, 3)[3] == 0 && im.at(7, 3)[3] == 157, "and the main glyph over it");
}

// ---- animations applied -----------------------------------------------------------------------------------------------------------

// A one-target animation built in memory: `tag` ("FLMC", "FLTS", "FLTP", "FLAC", "FLVC") with curves {index, target, keys}; a Hermite
// curve of two keys with the chord for both slopes is a straight line, so the value at the middle frame is the mean of the two.
struct CurveIn { int index, target; std::vector<AnimKey> keys; CurveType type; };
static Anim make_anim(const char* name, bool material, const char* tag, const std::vector<CurveIn>& curves) {
    Anim a;
    a.frame_size = 10;
    AnimTarget t;
    t.name = name;
    t.material = material;
    AnimTag tg;
    memcpy(tg.id, tag, 4);
    for (const CurveIn& c : curves) {
        AnimCurve ac;
        ac.index = (uint8_t)c.index;
        ac.target = (uint8_t)c.target;
        ac.type = c.type;
        ac.keys = c.keys;
        tg.curves.push_back(ac);
    }
    t.tags.push_back(tg);
    a.targets.push_back(t);
    return a;
}
static CurveIn line(int index, int target, float v0, float v1) {
    const float slope = (v1 - v0) / 10;
    return CurveIn{index, target, {{0, v0, slope}, {10, v1, slope}}, CurveType::Hermite};
}
static CurveIn hold(int index, int target, float v) { return CurveIn{index, target, {{0, v, 0}}, CurveType::Hermite}; }

// FLMC (0x003FE97C): targets 0-3 are the black color's red, green, blue, alpha, 4-7 the white's, each (value + 0.5) cut to a byte. A gray
// texel (128) shows black + (white - black) * 128 / 255 = (white * 128 + black * 127) / 255. Base: black 0, white (150, 0, 0): red 75.
// Animated at frame 5: black red = 50 (a held value), white red = line 100 to 200 = 150, white green = line 0 to 40 = 20 (the pixel's
// green is 20 * 128 / 255 = 10): red = (150 * 128 + 50 * 127) / 255 = 100.
static void test_lrs_anim_material_color() {
    Scene s;
    s.lay = new_layout(8, 8);
    s.tex["g.bflim"] = make_tex(1, 1, {128, 128, 128, 255});
    const int m = add_material(s.lay, {"g.bflim"}, true, LayoutRgba{150, 0, 0, 255});
    s.lay.materials[(size_t)m].name = "M_Color";
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    CHECK(is_px(draw(s), 3, 3, 75, 0, 0, 255), "base: red 75");
    Anim a = make_anim("M_Color", true, "FLMC", {hold(0, 0, 50), line(0, 4, 100, 200), line(0, 5, 0, 40)});
    ApplyReport rep;
    apply_anim(&s.lay, a, 5, &rep);
    CHECK(rep.materials_posed == 1 && rep.material_colors == 3 && rep.unmatched_materials == 0, "one material, three color curves");
    CHECK(is_px(draw(s), 3, 3, 100, 10, 0, 255), "animated: red 100, green 10");
    // the target out of range (8) is ignored, as the game's code skips it
    Anim b = make_anim("M_Color", true, "FLMC", {hold(0, 8, 99)});
    apply_anim(&s.lay, b, 0, &rep);
    CHECK(rep.material_colors == 0 && is_px(draw(s), 3, 3, 100, 10, 0, 255), "target 8 changes nothing");
    // rounding: 149.5 + 0.5 = 150; a value below 0 is 0, above 255 is 255
    Anim c = make_anim("M_Color", true, "FLMC", {hold(0, 4, -20), hold(0, 5, 300)});
    apply_anim(&s.lay, c, 0);
    CHECK(s.lay.materials[(size_t)m].white.r == 0 && s.lay.materials[(size_t)m].white.g == 255, "clamped to 0 and 255");
}

// FLTS (0x003FEA40): the entry's index picks the texture transform, the target one of its five floats (translate x y, rotate, scale x y).
// A 2 x 1 texture [0, 255] over a repeat wrap with the translate x animated to 0.5 (held): pixels see u = 0.625, 0.875, 1.125, 1.375
// -> the texture's second texel, second, first, first: 255, 255, 0, 0. Without it: 0, 0, 255, 255 (u 0.125 .. 0.875 -> texels 0, 0, 1, 1).
static void test_lrs_anim_texture_transform() {
    Scene s;
    s.lay = new_layout(8, 8);
    s.tex["t.bflim"] = make_tex(2, 1, {0, 0, 0, 255, 255, 255, 255, 255});
    const int m = add_material(s.lay, {"t.bflim"});
    s.lay.materials[(size_t)m].name = "M_Tex";
    s.lay.materials[(size_t)m].maps[0].wrap_s = 1;
    s.lay.materials[(size_t)m].srts.push_back(LayoutTexSrt());
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    RasterImage im = draw(s);
    CHECK(is_px(im, 2, 3, 0, 0, 0, 255) && is_px(im, 3, 3, 0, 0, 0, 255) && is_px(im, 4, 3, 255, 255, 255, 255) && is_px(im, 5, 3, 255, 255, 255, 255), "base");
    Anim a = make_anim("M_Tex", true, "FLTS", {hold(0, 0, 0.5f)});
    ApplyReport rep;
    apply_anim(&s.lay, a, 0, &rep);
    CHECK(rep.texture_transforms == 1, "one transform curve");
    im = draw(s);
    CHECK(is_px(im, 2, 3, 255, 255, 255, 255) && is_px(im, 3, 3, 255, 255, 255, 255) && is_px(im, 4, 3, 0, 0, 0, 255) && is_px(im, 5, 3, 0, 0, 0, 255), "translated by 0.5");
    // the scale targets (3 and 4): scale x 2 stretches the texture to half its width on the pane (u * 2 about the center 0.5): with repeat
    // the pixels' u = 0.125, 0.375, 0.625, 0.875 become 0.5 + (u - 0.5) / 2... the SRT scale multiplies the coordinate about the
    // center as the combined test above: checked through the reader, here only that the float lands in the right slot
    Anim b = make_anim("M_Tex", true, "FLTS", {hold(0, 2, 30), hold(0, 3, 2), hold(0, 4, 3), hold(0, 1, -0.25f)});
    apply_anim(&s.lay, b, 0);
    const LayoutTexSrt& sr = s.lay.materials[(size_t)m].srts[0];
    CHECK(sr.rotate == 30 && sr.scale[0] == 2 && sr.scale[1] == 3 && sr.translate[1] == -0.25f && sr.translate[0] == 0.5f, "targets 0-4: translate x y, rotate, scale x y");
    // an index with no transform is ignored
    Anim c = make_anim("M_Tex", true, "FLTS", {hold(1, 0, 9)});
    apply_anim(&s.lay, c, 0, &rep);
    CHECK(rep.texture_transforms == 0, "an index past the material's transforms");
}

// FLTP (0x003FEAC0): a step curve whose value picks, from the animation's own list, the texture a map shows (the game swaps the map's
// texture for that entry). List {red, blue}: value 0 shows the red texel, value 1 the blue one; the curve holds the earlier key until the
// next: keys (0: 0), (10: 1) at frame 5 is still 0 and at 10 is 1.
static void test_lrs_anim_texture_pattern() {
    Scene s;
    s.lay = new_layout(8, 8);
    s.tex["red.bflim"] = make_tex(1, 1, {255, 0, 0, 255});
    s.tex["blue.bflim"] = make_tex(1, 1, {0, 0, 255, 255});
    const int m = add_material(s.lay, {"red.bflim"});
    s.lay.materials[(size_t)m].name = "M_Pat";
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    Anim a = make_anim("M_Pat", true, "FLTP", {CurveIn{0, 0, {{0, 0, 0}, {10, 1, 0}}, CurveType::Step}});
    a.textures = {"red.bflim", "blue.bflim"};
    ApplyReport rep;
    apply_anim(&s.lay, a, 5, &rep);
    CHECK(is_px(draw(s), 3, 3, 255, 0, 0, 255) && rep.texture_patterns == 1, "before the second key: the first texture");
    apply_anim(&s.lay, a, 10, &rep);
    CHECK(is_px(draw(s), 3, 3, 0, 0, 255, 255), "at the second key: the second texture");
    // a value past the list, or a map the material does not have, changes nothing
    Anim b = make_anim("M_Pat", true, "FLTP", {CurveIn{0, 0, {{0, 7, 0}}, CurveType::Step}, CurveIn{3, 0, {{0, 0, 0}}, CurveType::Step}});
    b.textures = a.textures;
    apply_anim(&s.lay, b, 0, &rep);
    CHECK(rep.texture_patterns == 0 && is_px(draw(s), 3, 3, 0, 0, 255, 255), "out of the list or of the maps: nothing");
}

// FLAC (0x003FECA4): the alpha reference, cut to 0 to 1. Texel alphas 127 and 128 with the test "greater or equal": reference 0 passes both,
// the animated 0.5 (reference 128) drops the 127.
static void test_lrs_anim_alpha_ref() {
    Scene s;
    s.lay = new_layout(8, 8);
    s.tex["a.bflim"] = make_tex(2, 1, {0, 0, 0, 127, 0, 0, 0, 128}, true);
    const int m = add_material(s.lay, {"a.bflim"}, true, LayoutRgba{255, 255, 255, 255});
    LayoutMaterial& mt = s.lay.materials[(size_t)m];
    mt.name = "M_Ref";
    mt.has_alpha_compare = true;
    mt.alpha_func = 5;
    mt.alpha_ref = 0;
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    RasterImage im = draw(s);
    CHECK(is_px(im, 2, 3, 255, 255, 255, 127) && is_px(im, 4, 3, 255, 255, 255, 128), "reference 0: both pass");
    apply_anim(&s.lay, make_anim("M_Ref", true, "FLAC", {hold(0, 0, 0.5f)}), 0);
    im = draw(s);
    CHECK(is_px(im, 2, 3, 0, 0, 0, 0) && is_px(im, 4, 3, 255, 255, 255, 128), "reference 0.5: 127 fails, 128 passes");
    apply_anim(&s.lay, make_anim("M_Ref", true, "FLAC", {hold(0, 0, 3)}), 0);
    CHECK(s.lay.materials[(size_t)m].alpha_ref == 1.0f, "a reference above 1 is 1");
}

// FLVC (0x003FE5D8 for the byte, the pane's setter for the corner): targets 0-15 are the corners' colors, four each (top left, top right,
// bottom left, bottom right; red, green, blue, alpha), 16 the pane alpha. A white picture whose left corners' red is animated to 0 shows
// the red gradient 32, 96, 159, 223 across, and green and blue stay 255.
static void test_lrs_anim_vertex_color() {
    Scene s;
    s.lay = new_layout(8, 8);
    const int m = add_material(s.lay, {});
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    ApplyReport rep;
    apply_anim(&s.lay, make_anim("P", false, "FLVC", {hold(0, 0, 0), hold(0, 8, 0)}), 0, &rep);
    CHECK(rep.vertex_colors == 2 && rep.panes_posed == 1, "two corner curves");
    const RasterImage im = draw(s);
    const int want[4] = {32, 96, 159, 223};
    bool ok = true;
    for (int y = 2; y <= 5; y++)
        for (int x = 2; x <= 5; x++) ok = ok && is_px(im, x, y, want[x - 2], 255, 255, 255);
    CHECK(ok, "left corners' red at 0");
    // every slot: target t sets corner t / 4, channel t % 4 (a window's colors are its content's)
    Layout l = new_layout(8, 8);
    add_pane(l, 0, PaneKind::Window, "W", 0, 0, 4, 4);
    std::vector<CurveIn> cs;
    for (int t = 0; t < 16; t++) cs.push_back(hold(0, t, (float)(t * 10 + 1)));
    apply_anim(&l, make_anim("W", false, "FLVC", cs), 0);
    bool slots = true;
    for (int t = 0; t < 16; t++) {
        const LayoutRgba& c = l.panes[1].window.content.color[t >> 2];
        const uint8_t v = t % 4 == 0 ? c.r : t % 4 == 1 ? c.g : t % 4 == 2 ? c.b : c.a;
        slots = slots && v == t * 10 + 1;
    }
    CHECK(slots, "the sixteen targets reach the sixteen bytes of a window's content colors");
}

// ---- output ---------------------------------------------------------------------------------------------------------------------------

static void test_lrs_output() {
    // upscale: nearest repeats, bilinear between pixel centers
    RasterImage in;
    in.width = 2; in.height = 1;
    in.rgba = {0, 0, 0, 255, 255, 255, 255, 255};
    const RasterImage n = upscale_image(in, 2, Upscale::Nearest);
    CHECK(n.width == 4 && n.height == 2 && is_px(n, 0, 0, 0, 0, 0, 255) && is_px(n, 1, 1, 0, 0, 0, 255) && is_px(n, 2, 0, 255, 255, 255, 255) && is_px(n, 3, 1, 255, 255, 255, 255), "nearest x 2");
    const RasterImage b = upscale_image(in, 2, Upscale::Bilinear);
    CHECK(is_px(b, 0, 0, 0, 0, 0, 255) && is_px(b, 1, 0, 64, 64, 64, 255) && is_px(b, 2, 0, 191, 191, 191, 255) && is_px(b, 3, 0, 255, 255, 255, 255), "bilinear x 2: 0, 64, 191, 255");
    // render options: scale 2 with the default draws at 1x and enlarges; at_scale draws at 2x
    Scene s;
    s.lay = new_layout(8, 8);
    const int m = add_material(s.lay, {});
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 0, 0, 255});
    const RasterImage up = draw(s, 2, false);
    CHECK(up.width == 16 && up.height == 16 && is_px(up, 4, 4, 255, 0, 0, 255) && is_px(up, 11, 11, 255, 0, 0, 255) && is_px(up, 3, 4, 0, 0, 0, 0) && is_px(up, 12, 11, 0, 0, 0, 0), "enlarged 2x: the rectangle 2 to 5 becomes 4 to 11");
    const RasterImage sc = draw(s, 2, true);
    CHECK(sc.width == 16 && is_px(sc, 4, 4, 255, 0, 0, 255) && is_px(sc, 11, 11, 255, 0, 0, 255) && is_px(sc, 3, 4, 0, 0, 0, 0), "drawn at 2x: the same pixels");
    // refused sizes
    RasterOptions o;
    o.scale = 0;
    RasterImage img;
    CHECK(!render_layout(s.lay, s.resolver(), s.res(), o, &img), "scale 0 is refused");
    o.scale = 9;
    CHECK(!render_layout(s.lay, s.resolver(), s.res(), o, &img), "scale 9 is refused");
    o.scale = 1;
    Layout bad = new_layout(0, 8);
    CHECK(!render_layout(bad, s.resolver(), s.res(), o, &img), "a layout of width 0 is refused");
}

// What the renderer cannot draw is counted and left out: a picture whose texture is missing, one whose material could not be read in full.
static void test_lrs_skips() {
    Scene s;
    s.lay = new_layout(8, 8);
    const int m = add_material(s.lay, {"gone.bflim"});
    const int p = add_pane(s.lay, 0, PaneKind::Picture, "P", 0, 0, 4, 4, m);
    quad_colors(s.lay.panes[(size_t)p], LayoutRgba{255, 255, 255, 255});
    RasterReport rep;
    RasterImage im = draw(s, 1, false, &rep);
    CHECK(count_set(im) == 0 && rep.skipped_missing_texture == 1 && rep.panes_drawn == 0 && !rep.notes.empty(), "a missing texture: skipped, counted, with a note");
    s.lay.materials[(size_t)m].textures.clear();
    s.lay.materials[(size_t)m].maps.clear();
    s.lay.materials[(size_t)m].gens.clear();
    s.lay.materials[(size_t)m].detail = false;
    s.lay.materials[(size_t)m].flags = 0x400;
    im = draw(s, 1, false, &rep);
    CHECK(count_set(im) == 0 && rep.skipped_unsupported == 1, "a material read only in part is not guessed at");
    // a picture with no material
    s.lay.panes[(size_t)p].materials.clear();
    im = draw(s, 1, false, &rep);
    CHECK(count_set(im) == 0 && rep.skipped_unsupported == 1, "a picture with no material");
}

// ---- reading the extra detail -------------------------------------------------------------------------------------------------------

static void put(B& b, uint32_t v, int n) { for (int i = 0; i < n; i++) b.push_back((uint8_t)(v >> (8 * i))); }
static void putf(B& b, float f) { uint32_t v; memcpy(&v, &f, 4); put(b, v, 4); }
static void putn(B& b, const std::string& s, size_t n) { for (size_t i = 0; i < n; i++) b.push_back(i < s.size() ? (uint8_t)s[i] : 0); }
static void put_rgba(B& b, int r, int g, int bl, int a) { b.push_back((uint8_t)r); b.push_back((uint8_t)g); b.push_back((uint8_t)bl); b.push_back((uint8_t)a); }
// A block from its body as the file lays it out from the start of the block: `full` begins with 8 bytes left blank for the header.
static B finish(const char* magic, B full) {
    memcpy(&full[0], magic, 4);
    const uint32_t n = (uint32_t)full.size();
    for (int i = 0; i < 4; i++) full[4 + (size_t)i] = (uint8_t)(n >> (8 * i));
    return full;
}
static B pane_block_start(const char* name) {
    B b(8, 0);
    b.push_back(1); b.push_back(0); b.push_back(255); b.push_back(0);
    putn(b, name, 24);
    putn(b, "", 8);
    for (int i = 0; i < 3; i++) putf(b, 0);
    for (int i = 0; i < 3; i++) putf(b, 0);
    putf(b, 1); putf(b, 1);
    putf(b, 10); putf(b, 10);
    return b;
}
static B lyt_file(const std::vector<B>& blocks) {
    B body;
    for (const B& b : blocks) body.insert(body.end(), b.begin(), b.end());
    B f = {'F', 'L', 'Y', 'T', 0xFF, 0xFE};
    put(f, 0x14, 2);
    put(f, 0x03000000, 4);
    put(f, (uint32_t)(0x14 + body.size()), 4);
    put(f, (uint32_t)blocks.size(), 2);
    put(f, 0, 2);
    f.insert(f.end(), body.begin(), body.end());
    return f;
}
static B lyt1_b() {
    B b(8, 0);
    b.push_back(1); b.push_back(0); b.push_back(0); b.push_back(0);
    putf(b, 320); putf(b, 240); putf(b, 0); putf(b, 0);
    putn(b, "L", 20);
    return finish("lyt1", b);
}
static B list_b(const char* magic, const std::vector<std::string>& names) {
    B b(8, 0);
    put(b, (uint32_t)names.size(), 4);
    B strs;
    size_t at = 4 * names.size();
    for (const std::string& n : names) {
        put(b, (uint32_t)(at + strs.size()), 4);               // offsets count from the first offset
        strs.insert(strs.end(), n.begin(), n.end());
        strs.push_back(0);
    }
    b.insert(b.end(), strs.begin(), strs.end());
    return finish(magic, b);
}
static B mat1_b(const std::vector<B>& mats) {
    B b(8, 0);
    put(b, (uint32_t)mats.size(), 2);
    put(b, 0, 2);
    size_t at = 12 + 4 * mats.size();
    B body;
    for (const B& m : mats) { put(b, (uint32_t)(at + body.size()), 4); body.insert(body.end(), m.begin(), m.end()); }
    b.insert(b.end(), body.begin(), body.end());
    return finish("mat1", b);
}
static B pas_b() { return finish("pas1", B(8, 0)); }
static B pae_b() { return finish("pae1", B(8, 0)); }

// A material with every kind of record, laid out as layout.h says: two texture maps, one transform, two generators, two TEV stages,
// an alpha compare, both blend modes, an indirect block, a projection generator and a font shadow.
static B full_material() {
    B m;
    putn(m, "Full", 28);
    put_rgba(m, 1, 2, 3, 4);        // black
    put_rgba(m, 250, 240, 230, 220);        // white
    const uint32_t flags = 2u | 1u << 2 | 2u << 4 | 2u << 6 | 1u << 9 | 1u << 10 | 1u << 12 | 1u << 14 | 1u << 15 | 1u << 17;
    put(m, flags, 4);
    // texture maps: texture 1, wrap S repeat (1), minification 1, wrap T mirror (2), magnification 1; then texture 0 with zeros
    put(m, 1, 2); m.push_back((uint8_t)(1 | 1 << 2)); m.push_back((uint8_t)(2 | 1 << 2));
    put(m, 0, 2); m.push_back(0); m.push_back(0);
    putf(m, 0.25f); putf(m, -0.5f); putf(m, 30); putf(m, 2); putf(m, 3);          // transform: translate, rotate, scale
    m.push_back(0); m.push_back(0); put(m, 0, 6);                                 // generator 0: type 0, source 0
    m.push_back(0); m.push_back(4); put(m, 0, 6);                                 // generator 1: type 0, source 4
    m.push_back(1); m.push_back(1); put(m, 0, 2); m.push_back(2); m.push_back(0); put(m, 0, 2);   // TEV: (1, 1), (2, 0)
    m.push_back(5); put(m, 0, 3); putf(m, 0.5f);                                   // alpha compare: function 5, reference 0.5
    m.push_back(1); m.push_back(4); m.push_back(1); m.push_back(0);               // blend
    m.push_back(2); m.push_back(3); m.push_back(4); m.push_back(0);               // blend for alpha
    put(m, 0, 12);                                                                // indirect
    putf(m, 0.125f); putf(m, 0.25f); putf(m, 2); putf(m, 4); m.push_back(7); put(m, 0, 3);   // projection
    for (int i = 0; i < 8; i++) m.push_back((uint8_t)(i + 11));                    // font shadow
    return m;
}
static B minimal_material(const char* name, uint32_t flags = 0) {
    B m;
    putn(m, name, 28);
    put_rgba(m, 0, 0, 0, 0);
    put_rgba(m, 255, 255, 255, 255);
    put(m, flags, 4);
    return m;
}

static void test_lrs_read_materials() {
    LayoutStatus st = LayoutStatus::Ok;
    Layout l;
    {
        const B f = lyt_file({lyt1_b(), list_b("txl1", {"a.bflim", "b.bflim"}), mat1_b({full_material(), minimal_material("Plain"), minimal_material("Cut", 0x400)})});
        st = layout_parse(f.data(), f.size(), &l);
    }
    CHECK(st == LayoutStatus::Ok && l.materials.size() == 3, "three materials read");
    if (l.materials.size() != 3) return;
    const LayoutMaterial& m = l.materials[0];
    CHECK(m.detail && m.textures.size() == 2 && m.textures[0] == "b.bflim" && m.textures[1] == "a.bflim", "textures by their map's index");
    CHECK(m.black.r == 1 && m.black.g == 2 && m.black.b == 3 && m.black.a == 4 && m.white.r == 250 && m.white.g == 240 && m.white.b == 230 && m.white.a == 220, "black and white colors");
    CHECK(m.maps.size() == 2 && m.maps[0].texture == 1 && m.maps[0].wrap_s == 1 && m.maps[0].min_filter == 1 && m.maps[0].wrap_t == 2 && m.maps[0].mag_filter == 1 && m.maps[1].wrap_s == 0, "texture maps: wraps and filters");
    CHECK(m.srts.size() == 1 && m.srts[0].translate[0] == 0.25f && m.srts[0].translate[1] == -0.5f && m.srts[0].rotate == 30 && m.srts[0].scale[0] == 2 && m.srts[0].scale[1] == 3, "texture transform");
    CHECK(m.gens.size() == 2 && m.gens[0].source == 0 && m.gens[1].source == 4, "coordinate generators");
    CHECK(m.tev.size() == 2 && m.tev[0].first == 1 && m.tev[0].second == 1 && m.tev[1].first == 2 && m.tev[1].second == 0, "TEV stages");
    CHECK(m.has_alpha_compare && m.alpha_func == 5 && m.alpha_ref == 0.5f, "alpha compare");
    CHECK(m.has_blend && m.blend.op == 1 && m.blend.src == 4 && m.blend.dst == 1 && m.has_blend_alpha && m.blend_alpha.op == 2 && m.blend_alpha.src == 3 && m.blend_alpha.dst == 4, "blend modes");
    CHECK(m.has_indirect && m.proj.size() == 1 && m.proj[0].translate[0] == 0.125f && m.proj[0].scale[1] == 4 && m.proj[0].flags == 7, "indirect and projection");
    CHECK(m.has_shadow && m.shadow[0] == 11 && m.shadow[7] == 18, "font shadow bytes");
    CHECK(l.materials[1].detail && l.materials[1].maps.empty() && !l.materials[1].has_blend && l.materials[1].white.a == 255, "a plain material");
    CHECK(!l.materials[2].detail, "a material whose slot is shorter than its flags say is not read in part");
}

static void test_lrs_read_panes() {
    // a picture: corners red, green, blue, white (top left, top right, bottom left, bottom right) and one set of texture coordinates
    B pic = pane_block_start("Pic");
    put_rgba(pic, 255, 0, 0, 255); put_rgba(pic, 0, 255, 0, 255); put_rgba(pic, 0, 0, 255, 255); put_rgba(pic, 255, 255, 255, 128);
    put(pic, 0, 2);               // material 0
    pic.push_back(1); pic.push_back(0);     // one set
    for (int i = 0; i < 8; i++) putf(pic, (float)i * 0.5f);
    // a text box
    B txt = pane_block_start("Txt");
    put(txt, 16, 2); put(txt, 6, 2); put(txt, 0, 2); put(txt, 0, 2);           // buffer 16 bytes, string 6 bytes, material 0, font 0
    txt.push_back(0x09); txt.push_back(1); txt.push_back(1); txt.push_back(0);   // position (left, bottom-ish), line alignment, flags
    put(txt, 0, 4);
    put(txt, 0xA0, 4);                    // string offset
    put_rgba(txt, 10, 20, 30, 40); put_rgba(txt, 50, 60, 70, 80);
    putf(txt, 18); putf(txt, 24); putf(txt, -1); putf(txt, 2.5f);
    put(txt, 0xA0 + 6 + 2, 4);            // name offset: after the string (and a pad)
    putf(txt, 1); putf(txt, 2); putf(txt, 3); putf(txt, 4);                    // shadow: offset, scale
    put_rgba(txt, 1, 1, 1, 1); put_rgba(txt, 2, 2, 2, 2); put(txt, 0, 4);
    // the string "Hi" and U+3042 in UTF-16, then the name
    put(txt, 'H', 2); put(txt, 'i', 2); put(txt, 0x3042, 2);
    put(txt, 0, 2);
    { const std::string n = "T_Name"; txt.insert(txt.end(), n.begin(), n.end()); txt.push_back(0); }
    // a window
    B wnd = pane_block_start("Wnd");
    put(wnd, (uint32_t)(uint16_t)(int16_t)-1, 2); put(wnd, 2, 2); put(wnd, (uint32_t)(uint16_t)(int16_t)-3, 2); put(wnd, 4, 2);   // inflate
    put(wnd, 5, 2); put(wnd, 6, 2); put(wnd, 7, 2); put(wnd, 8, 2);            // frame sizes
    wnd.push_back(2); wnd.push_back(0x1B); put(wnd, 0, 2);                     // two frames, flags
    const size_t content_at = wnd.size() + 8;
    put(wnd, (uint32_t)content_at, 4);
    put(wnd, (uint32_t)(content_at + 16 + 4), 4);       // frame table offset (no texture coordinate sets)
    put_rgba(wnd, 9, 8, 7, 6); put_rgba(wnd, 1, 2, 3, 4); put_rgba(wnd, 5, 6, 7, 8); put_rgba(wnd, 11, 12, 13, 14);
    put(wnd, 1, 2); wnd.push_back(0); wnd.push_back(0);       // content material 1, no coordinate sets
    const size_t table_at = wnd.size();
    put(wnd, (uint32_t)(table_at + 8), 4); put(wnd, (uint32_t)(table_at + 12), 4);
    put(wnd, 0, 2); wnd.push_back(1); wnd.push_back(0);       // frame 0: material 0, flip 1
    put(wnd, 1, 2); wnd.push_back(3); wnd.push_back(0);       // frame 1: material 1, flip 3
    B root = pane_block_start("RootPane");
    const B f = lyt_file({lyt1_b(), list_b("txl1", {"a.bflim"}), list_b("fnl1", {"F.bffnt"}), mat1_b({minimal_material("M0"), minimal_material("M1")}),
                          finish("pan1", root), pas_b(), finish("pic1", pic), finish("txt1", txt), finish("wnd1", wnd), pae_b()});
    Layout l;
    const LayoutStatus st = layout_parse(f.data(), f.size(), &l);
    CHECK(st == LayoutStatus::Ok && l.panes.size() == 4, "root, picture, text box and window read");
    if (l.panes.size() != 4) return;
    const LayoutPane& p = l.panes[1];
    CHECK(p.kind == PaneKind::Picture && p.quad.color[0].r == 255 && p.quad.color[1].g == 255 && p.quad.color[2].b == 255 && p.quad.color[3].a == 128 && p.quad.color[3].r == 255, "a picture's four corner colors, top left first");
    CHECK(p.quad.texcoords.size() == 1 && p.quad.texcoords[0][0] == 0 && p.quad.texcoords[0][1] == 0.5f && p.quad.texcoords[0][7] == 3.5f, "its coordinate set: eight floats");
    const LayoutPane& t = l.panes[2];
    CHECK(t.kind == PaneKind::Text && t.text.buffer_bytes == 16 && t.text.position == 9 && t.text.line_align == 1 && t.text.flags == 1, "a text box's header bytes");
    CHECK(t.text.top.r == 10 && t.text.top.a == 40 && t.text.bottom.g == 60 && t.text.bottom.a == 80, "its top and bottom colors");
    CHECK(t.text.font_size[0] == 18 && t.text.font_size[1] == 24 && t.text.char_space == -1 && t.text.line_space == 2.5f, "font size and spacing");
    CHECK(t.text.label == "T_Name" && t.text.text == "Hi\xE3\x81\x82", "the label, and the default text from UTF-16 to UTF-8");
    CHECK(t.text.has_shadow && t.text.shadow_offset[0] == 1 && t.text.shadow_offset[1] == 2 && t.text.shadow_scale[0] == 3 && t.text.shadow_scale[1] == 4 &&
              t.text.shadow_top.r == 1 && t.text.shadow_bottom.a == 2, "the shadow block");
    const LayoutPane& w = l.panes[3];
    CHECK(w.kind == PaneKind::Window && w.window.inflate[0] == -1 && w.window.inflate[1] == 2 && w.window.inflate[2] == -3 && w.window.inflate[3] == 4, "a window's inflation (signed)");
    CHECK(w.window.frame_size[0] == 5 && w.window.frame_size[1] == 6 && w.window.frame_size[2] == 7 && w.window.frame_size[3] == 8 && w.window.frame_count == 2 && w.window.flags == 0x1B, "frame sizes, count and flags");
    CHECK(w.window.content_material == 1 && w.window.content.color[0].r == 9 && w.window.content.color[3].a == 14, "the content's material and colors");
    CHECK(w.window.frames.size() == 2 && w.window.frames[0].material == 0 && w.window.frames[0].flip == 1 && w.window.frames[1].material == 1 && w.window.frames[1].flip == 3, "each frame's material and flip");
    // a text box whose string runs past its block is refused, as it always was
    B bad = txt;
    bad[0x64] = 0xFF; bad[0x65] = 0xFF;
    const B fb = lyt_file({lyt1_b(), list_b("txl1", {"a.bflim"}), list_b("fnl1", {"F.bffnt"}), mat1_b({minimal_material("M0")}), finish("pan1", root), pas_b(), finish("txt1", bad), pae_b()});
    Layout l2;
    CHECK(layout_parse(fb.data(), fb.size(), &l2) == LayoutStatus::BadString, "a string offset past the block");
}

// A BFLIM read into a RasterTexture: the stored image is turned a quarter, one way for flag bit 2 and the other for bit 3, and shown
// pixel (x, y) is the stored one named below. Display 8 x 16; stored 16 x 8 (bytes 1 apart: any bytes decode, the test compares with
// albw_gfx::decode of the same bytes).
static B flim_file(uint32_t w, uint32_t h, int code, uint8_t flags, size_t data_size) {
    B b(data_size + 0x28, 0);
    for (size_t i = 0; i < data_size; i++) b[i] = (uint8_t)(i * 37 + 11);
    const size_t f = data_size;
    memcpy(&b[f], "FLIM", 4);
    b[f + 4] = 0xFF; b[f + 5] = 0xFE; b[f + 6] = 0x14; b[f + 7] = 0;
    b[f + 8] = 0; b[f + 9] = 0; b[f + 10] = 0; b[f + 11] = 3;
    const uint32_t n = (uint32_t)b.size();
    for (int i = 0; i < 4; i++) b[f + 12 + (size_t)i] = (uint8_t)(n >> (8 * i));
    b[f + 0x10] = 1;
    memcpy(&b[f + 0x14], "imag", 4);
    b[f + 0x18] = 0x10;
    b[f + 0x1C] = (uint8_t)w; b[f + 0x1E] = (uint8_t)h; b[f + 0x20] = 0x80;
    b[f + 0x22] = (uint8_t)code; b[f + 0x23] = flags;
    for (int i = 0; i < 4; i++) b[f + 0x24 + (size_t)i] = (uint8_t)(data_size >> (8 * i));
    return b;
}
static void test_lrs_bflim() {
    // A8 (code 1): one byte a pixel; 8 x 16 = 128 bytes
    for (int mode = 0; mode < 3; mode++) {
        const uint8_t flags = mode == 0 ? 0 : mode == 1 ? 4 : 8;
        const B file = flim_file(8, 16, 1, flags, 128);
        RasterTexture t;
        CHECK(raster_texture_from_bflim(file.data(), file.size(), &t) && t.width == 8 && t.height == 16 && t.alpha_only && t.rgba.size() == 8 * 16 * 4, "read an A8 image");
        const uint32_t sw = mode == 0 ? 8 : 16, sh = mode == 0 ? 16 : 8;
        std::vector<uint8_t> raw(sw * sh * 4);
        CHECK(albw_gfx::decode(albw_gfx::TexFormat::A8, file.data(), 128, sw, sh, raw.data(), raw.size()) == albw_gfx::DecodeStatus::Ok, "decoded for comparison");
        bool ok = t.rgba.size() == 8 * 16 * 4;
        for (uint32_t y = 0; ok && y < 16; y++)
            for (uint32_t x = 0; x < 8; x++) {
                uint32_t sx, sy;
                if (mode == 0) { sx = x; sy = y; }
                else if (mode == 1) { sx = sw - 1 - y; sy = x; }          // bit 2: stored (width - 1 - y, x)
                else { sx = y; sy = x; }                                  // bit 3: stored (y, x)
                if (memcmp(&t.rgba[((size_t)y * 8 + x) * 4], &raw[((size_t)sy * sw + sx) * 4], 4) != 0) { ok = false; break; }
            }
        CHECK(ok, mode == 0 ? "flags 0: as stored" : mode == 1 ? "flags bit 2: the stored image turned one way" : "flags bit 3: transposed");
    }
    RasterTexture t;
    CHECK(!raster_texture_from_bflim(nullptr, 0, &t), "nothing is not a texture");
    const B shortf(10, 0);
    CHECK(!raster_texture_from_bflim(shortf.data(), shortf.size(), &t), "a short file is refused");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"lrs_solid", test_lrs_solid}, {"lrs_blend_default", test_lrs_blend_default}, {"lrs_gradient", test_lrs_gradient},
        {"lrs_texture_nearest", test_lrs_texture_nearest}, {"lrs_wrap", test_lrs_wrap}, {"lrs_bilinear", test_lrs_bilinear},
        {"lrs_visible", test_lrs_visible}, {"lrs_alpha_only", test_lrs_alpha_only}, {"lrs_alpha_test", test_lrs_alpha_test},
        {"lrs_two_textures", test_lrs_two_textures}, {"lrs_window_around_one_frame", test_lrs_window_around_one_frame}, {"lrs_window_eight_frames", test_lrs_window_eight_frames}, {"lrs_window_shader_fit", test_lrs_window_shader_fit}, {"lrs_window_shader_pieces", test_lrs_window_shader_pieces},
        {"lrs_window_four_frames", test_lrs_window_four_frames}, {"lrs_window_horizontal", test_lrs_window_horizontal},
        {"lrs_window_colors", test_lrs_window_colors}, {"lrs_rotation", test_lrs_rotation}, {"lrs_alpha_inheritance", test_lrs_alpha_inheritance},
        {"lrs_hidden", test_lrs_hidden}, {"lrs_parts", test_lrs_parts}, {"lrs_text", test_lrs_text}, {"lrs_text_place", test_lrs_text_place}, {"lrs_projection", test_lrs_projection}, {"lrs_distance", test_lrs_distance}, {"lrs_message_colors", test_lrs_message_colors}, {"lrs_text_sources", test_lrs_text_sources}, {"lrs_message_for", test_lrs_message_for},
        {"lrs_output", test_lrs_output}, {"lrs_skips", test_lrs_skips}, {"lrs_read_materials", test_lrs_read_materials}, {"lrs_read_panes", test_lrs_read_panes}, {"lrs_bflim", test_lrs_bflim}, {"lrs_anim_material_color", test_lrs_anim_material_color}, {"lrs_anim_texture_transform", test_lrs_anim_texture_transform}, {"lrs_anim_texture_pattern", test_lrs_anim_texture_pattern}, {"lrs_anim_alpha_ref", test_lrs_anim_alpha_ref}, {"lrs_anim_vertex_color", test_lrs_anim_vertex_color},
    };
    bool any = false;
    for (const T& t : tests) {
        bool want = argc <= 1;
        for (int i = 1; i < argc; i++) if (!strcmp(argv[i], t.name)) want = true;
        if (!want) continue;
        any = true;
        t.fn();
    }
    if (!any) { printf("no such test\n"); return 2; }
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
