// Tests of the CPU renderer's rasterizer (src/platform/gfx/cpu_render/raster): made-up triangles, with the expected pixels worked out in the test with its own
// triangle's pixels worked out in the test with its own arithmetic (exact integer geometry, closed-form interpolation), never by calling the code under test.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../../src/platform/gfx/cpu_render/raster.h"
#include "../native/quiet_faults.h"

using namespace albw_gfx::cpu;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

// ---- helpers ------------------------------------------------------------------------------------------------------------------------

// A clip-space vertex at window pixel position (px, py) (as a viewport with half sizes hw and hh sees it) with w and depth z (already / w).
static ClipVertex at_pixel(double px, double py, double z_over_w, double w, const Viewport& vp) {
    ClipVertex v;
    v.pos[0] = (float)((px / vp.half_width - 1.0) * w);
    v.pos[1] = (float)((py / vp.half_height - 1.0) * w);
    v.pos[2] = (float)(z_over_w * w);
    v.pos[3] = (float)w;
    return v;
}

struct Grid {
    int w, h;
    std::vector<int> count;
    std::vector<float> depth;
    std::vector<std::vector<float>> attr;
    Grid(int w_, int h_) : w(w_), h(h_), count((size_t)w_ * h_, 0), depth((size_t)w_ * h_, 0), attr((size_t)w_ * h_) {}
    int& n(int x, int y) { return count[(size_t)y * w + x]; }
};

static Grid draw(const std::vector<std::array<ClipVertex, 3>>& tris, const Viewport& vp, Cull cull, int w, int h, RasterStats* st = nullptr) {
    Grid g(w, h);
    for (const auto& t : tris) {
        rasterize_triangle(t.data(), vp, cull, w, h, [&](const Fragment& f) {
            g.n(f.x, f.y)++;
            g.depth[(size_t)f.y * w + f.x] = f.depth;
            g.attr[(size_t)f.y * w + f.x].assign(f.attr, f.attr + kVaryings);
        }, st);
    }
    return g;
}

static Viewport vp_of(int w, int h) {
    Viewport v;
    v.half_width = w / 2.0f;
    v.half_height = h / 2.0f;
    return v;
}

static uint32_t rng_state = 12345;
static uint32_t rnd() { rng_state = rng_state * 1664525u + 1013904223u; return rng_state >> 8; }

// ---- fixed point -------------------------------------------------------------------------------------------------------------------

// 12.4: 1/16 steps, round half away from zero, saturate at 0 and 65535 (4095.9375 pixels); a NaN is 0.
static void test_cr_fixed() {
    CHECK(to_fixed_12_4(0.0f) == 0, "0");
    CHECK(to_fixed_12_4(1.0f) == 16, "1 pixel is 16 units");
    CHECK(to_fixed_12_4(0.03125f) == 1, "half a unit (1/32) rounds up to 1");
    CHECK(to_fixed_12_4(0.03124f) == 0, "just under half a unit rounds down");
    CHECK(to_fixed_12_4(0.09375f) == 2, "3/32 is 1.5 units and rounds to 2");
    CHECK(to_fixed_12_4(-3.0f) == 0, "negative saturates to 0");
    CHECK(to_fixed_12_4(5000.0f) == 65535, "large saturates at 65535");
    CHECK(to_fixed_12_4(4095.9375f) == 65535, "the top value is exact");
    CHECK(to_fixed_12_4(NAN) == 0, "NaN is 0");
    CHECK(edge_area(0, 0, 16, 0, 0, 16) == 256, "twice the area of a counter-clockwise right triangle with legs 16 is 256");
    CHECK(edge_area(0, 0, 16, 0, 0, -16) == -256, "and negative on the other side");
}

// ---- the fill rule: a shared edge belongs to exactly one triangle -----------------------------------------------------------------

// A square from pixel (2, 3) to (10, 11) cut along either diagonal: the pixel centers on the diagonal lie exactly on the shared edge and
// must be drawn once (not twice, not never). Every pixel of the square is covered exactly once, none outside it.
static void test_cr_fill_square() {
    const Viewport vp = vp_of(16, 16);
    for (int diag = 0; diag < 2; diag++) {
        const ClipVertex a = at_pixel(2, 3, 0, 1, vp), b = at_pixel(10, 3, 0, 1, vp), c = at_pixel(10, 11, 0, 1, vp), d = at_pixel(2, 11, 0, 1, vp);
        std::vector<std::array<ClipVertex, 3>> t;
        if (diag == 0) { t.push_back({a, b, c}); t.push_back({a, c, d}); }       // the diagonal a-c, pixel centers (x+.5, y+.5) on it
        else { t.push_back({a, b, d}); t.push_back({b, c, d}); }                 // the diagonal b-d
        Grid g = draw(t, vp, Cull::KeepAll, 16, 16);
        bool ok = true;
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) ok = ok && g.n(x, y) == ((x >= 2 && x < 10 && y >= 3 && y < 11) ? 1 : 0);
        CHECK(ok, diag == 0 ? "square cut along a-c: every pixel once, none outside" : "square cut along b-d: every pixel once, none outside");
    }
    // the winding does not matter with KeepAll: the same square with the triangles reversed
    {
        const ClipVertex a = at_pixel(2, 3, 0, 1, vp), b = at_pixel(10, 3, 0, 1, vp), c = at_pixel(10, 11, 0, 1, vp), d = at_pixel(2, 11, 0, 1, vp);
        Grid g = draw({{a, c, b}, {a, d, c}}, vp, Cull::KeepAll, 16, 16);
        bool ok = true;
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) ok = ok && g.n(x, y) == ((x >= 2 && x < 10 && y >= 3 && y < 11) ? 1 : 0);
        CHECK(ok, "reversed triangles cover the square once too");
    }
}

// Random convex polygons with vertices on the 1/16 grid, drawn as fans. Independent expectation: a pixel center strictly inside the polygon
// (exact integer cross products against every polygon edge, centers at 16x + 8) is covered exactly once, one strictly outside never, and no
// pixel is ever covered twice.
static void test_cr_fill_fans() {
    const int W = 32, H = 32;
    const Viewport vp = vp_of(W, H);
    bool once = true, inside_ok = true, outside_ok = true;
    int polygons = 0, inside_pixels = 0;
    for (int iter = 0; iter < 200; iter++) {
        // a convex polygon: points on a circle (fixed-point coordinates), sorted by angle
        const int n = 3 + (int)(rnd() % 6);
        const double cx = 12 + rnd() % 8, cy = 12 + rnd() % 8, r = 3 + rnd() % 8;     // always inside the window: clipping would move an edge by a unit
        std::vector<double> ang;
        for (int i = 0; i < n; i++) ang.push_back((rnd() % 1000) / 1000.0 * 6.2831853);
        std::sort(ang.begin(), ang.end());
        std::vector<int> px, py;     // 12.4
        for (double a : ang) { px.push_back((int)std::lround((cx + r * std::cos(a)) * 16)); py.push_back((int)std::lround((cy + r * std::sin(a)) * 16)); }
        // keep it convex and counter-clockwise: drop the polygon when a turn is not strictly left
        bool convex = true;
        for (int i = 0; i < n; i++) {
            const int j = (i + 1) % n, k = (i + 2) % n;
            const int64_t cr = (int64_t)(px[j] - px[i]) * (py[k] - py[j]) - (int64_t)(py[j] - py[i]) * (px[k] - px[j]);
            if (cr <= 0) convex = false;
        }
        if (!convex) continue;
        polygons++;
        std::vector<ClipVertex> v;
        for (int i = 0; i < n; i++) v.push_back(at_pixel(px[i] / 16.0, py[i] / 16.0, 0, 1, vp));
        std::vector<std::array<ClipVertex, 3>> tris;
        for (int i = 1; i + 1 < n; i++) tris.push_back({v[0], v[i], v[i + 1]});
        Grid g = draw(tris, vp, Cull::KeepAll, W, H);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                const int cx16 = x * 16 + 8, cy16 = y * 16 + 8;
                bool strictly_in = true, strictly_out = false, on_edge = false;
                for (int i = 0; i < n; i++) {
                    const int j = (i + 1) % n;
                    const int64_t cr = (int64_t)(px[j] - px[i]) * (cy16 - py[i]) - (int64_t)(py[j] - py[i]) * (cx16 - px[i]);
                    if (cr <= 0) strictly_in = false;
                    if (cr < 0) strictly_out = true;
                    if (cr == 0) on_edge = true;
                }
                const int c = g.n(x, y);
                if (c > 1) once = false;
                if (strictly_in) { inside_pixels++; if (c != 1) inside_ok = false; }
                else if (strictly_out) { if (c != 0) outside_ok = false; }
                else (void)on_edge;
            }
    }
    CHECK(polygons > 50, "enough random convex polygons were drawn");
    CHECK(once, "no pixel is covered twice by the triangles of a fan");
    CHECK(inside_ok, "every pixel center strictly inside the polygon is covered once");
    CHECK(outside_ok, "no pixel center outside the polygon is covered");
    CHECK(inside_pixels > 5000, "a lot of pixels were checked");
}

// The bias on right edges and flat edges: one right triangle with its legs on pixel centers' lines. A triangle with vertices (2,2), (6,2), (2,6)
// (pixel units): the left edge x = 2 and the bottom... each pixel center (x+.5, y+.5) is off the integer lines, so nothing is on an edge there; use
// vertices at half pixels so the centers are on edges: (2.5,2.5), (6.5,2.5), (2.5,6.5): centers on x = 2.5 (the left edge), y = 2.5 (the flat edge
// with the triangle above it, i.e. larger y) and on the diagonal x + y = 9 (the right edge).
static void test_cr_edges() {
    const Viewport vp = vp_of(16, 16);
    const ClipVertex a = at_pixel(2.5, 2.5, 0, 1, vp), b = at_pixel(6.5, 2.5, 0, 1, vp), c = at_pixel(2.5, 6.5, 0, 1, vp);
    Grid g = draw({{a, b, c}}, vp, Cull::KeepAll, 16, 16);
    // pixels (x, y) with center (x+.5, y+.5). Inside: x + .5 >= 2.5, y + .5 >= 2.5, x + y + 1 <= 9 (so x + y <= 8), with the bottom flat edge y = 2.5
    // belonging to the triangle (it lies above it: larger y), the left edge x = 2.5 too (a left edge), the diagonal (a right edge) excluded.
    bool ok = true;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            const bool inside = x >= 2 && y >= 2 && x + y < 8;     // x + y == 8 is on the diagonal: excluded
            ok = ok && g.n(x, y) == (inside ? 1 : 0);
        }
    CHECK(ok, "left edge and the flat edge below the triangle are in, the right edge (the diagonal) is out");
    // the mirror image (a flat edge on top of the triangle: its third vertex has the smaller y) is out
    const ClipVertex a2 = at_pixel(2.5, 6.5, 0, 1, vp), b2 = at_pixel(6.5, 6.5, 0, 1, vp), c2 = at_pixel(2.5, 2.5, 0, 1, vp);
    Grid g2 = draw({{a2, b2, c2}}, vp, Cull::KeepAll, 16, 16);
    int on_flat = 0;
    for (int x = 0; x < 16; x++) on_flat += g2.n(x, 6);
    CHECK(on_flat == 0, "a flat edge with the triangle on the smaller-y side owns no pixels");
    int left = 0;
    for (int y = 0; y < 16; y++) left += g2.n(2, y);
    CHECK(left > 0, "but its left edge pixels are covered");
}

// ---- clipping ----------------------------------------------------------------------------------------------------------------------

static void test_cr_clip() {
    const Viewport vp = vp_of(20, 20);
    // a triangle far larger than the window: the clipped polygon is the whole window
    {
        ClipVertex a, b, c;
        a.pos[0] = -1; a.pos[1] = -1; a.pos[2] = -0.5f; a.pos[3] = 1;
        b.pos[0] = 5; b.pos[1] = -1; b.pos[2] = -0.5f; b.pos[3] = 1;
        c.pos[0] = -1; c.pos[1] = 5; c.pos[2] = -0.5f; c.pos[3] = 1;
        Grid g = draw({{a, b, c}}, vp, Cull::KeepAll, 20, 20);
        bool ok = true;
        for (int y = 0; y < 20; y++)
            for (int x = 0; x < 20; x++) ok = ok && g.n(x, y) == 1 && std::fabs(g.depth[(size_t)y * 20 + x] - 0.5f * 0 - (-0.5f)) < 2.0f;
        CHECK(ok, "a triangle larger than the window covers every pixel once");
    }
    // z crosses the near plane (z = 0): A and B at z = -0.5, C at z = +1.5; the visible part has z <= 0, that is y <= -0.5 (z = -0.5 + (y + 1)),
    // and there x lies between the edges A-C (x = -1 + (y + 1) / 2) and B-C (x = 1 - (y + 1) / 2)
    {
        ClipVertex a, b, c;
        a.pos[0] = -1; a.pos[1] = -1; a.pos[2] = -0.5f; a.pos[3] = 1;
        b.pos[0] = 1; b.pos[1] = -1; b.pos[2] = -0.5f; b.pos[3] = 1;
        c.pos[0] = 0; c.pos[1] = 1; c.pos[2] = 1.5f; c.pos[3] = 1;
        Grid g = draw({{a, b, c}}, vp, Cull::KeepAll, 20, 20);
        bool ok = true;
        int covered = 0;
        for (int y = 0; y < 20; y++)
            for (int x = 0; x < 20; x++) {
                const double yn = (y + 0.5) / 10 - 1, xn = (x + 0.5) / 10 - 1;
                const double half = 1 - (yn + 1) / 2;
                const bool inside = yn < -0.5 && std::fabs(xn) < half;
                const bool outside = yn > -0.5 || std::fabs(xn) > half;
                if (inside) { covered++; ok = ok && g.n(x, y) == 1; }
                else if (outside) ok = ok && g.n(x, y) == 0;
            }
        CHECK(ok && covered > 30, "z beyond 0 is clipped: only the part with z <= 0 is drawn");
    }
    // z below -w is clipped too: the triangle at z/w = -2 is not drawn at all
    {
        ClipVertex a = at_pixel(2, 2, -2, 1, vp), b = at_pixel(10, 2, -2, 1, vp), c = at_pixel(2, 10, -2, 1, vp);
        RasterStats st;
        Grid g = draw({{a, b, c}}, vp, Cull::KeepAll, 20, 20, &st);
        int n = 0;
        for (int v : g.count) n += v;
        CHECK(n == 0 && st.triangles_clipped_away == 1, "beyond the far plane (z < -w) nothing is drawn");
    }
    // w <= 0 (behind the eye): clipped away
    {
        ClipVertex a, b, c;
        a.pos[0] = 0; a.pos[1] = 0; a.pos[2] = 0; a.pos[3] = -1;
        b.pos[0] = 1; b.pos[1] = 0; b.pos[2] = 0; b.pos[3] = -1;
        c.pos[0] = 0; c.pos[1] = 1; c.pos[2] = 0; c.pos[3] = -1;
        Grid g = draw({{a, b, c}}, vp, Cull::KeepAll, 20, 20);
        int n = 0;
        for (int v : g.count) n += v;
        CHECK(n == 0, "a triangle with w < 0 is not drawn");
    }
    // clip_triangle's vertex counts: a triangle with one corner past x = w becomes a quad
    {
        ClipVertex v[3], out[9];
        v[0].pos[0] = 0; v[0].pos[1] = 0; v[0].pos[2] = -0.5f; v[0].pos[3] = 1;
        v[1].pos[0] = 2; v[1].pos[1] = 0; v[1].pos[2] = -0.5f; v[1].pos[3] = 1;
        v[2].pos[0] = 0; v[2].pos[1] = 0.5f; v[2].pos[2] = -0.5f; v[2].pos[3] = 1;
        v[1].attr[0] = 10; v[0].attr[0] = 0; v[2].attr[0] = 0;
        const int n = clip_triangle(v, out);
        CHECK(n == 4, "one vertex outside a side plane: a quad");
        // the new vertex on the edge v0-v1 is at x = 1, a half of the way: its attribute is 5
        bool found = false;
        for (int i = 0; i < n; i++) if (std::fabs(out[i].pos[0] - 1) < 1e-6 && std::fabs(out[i].pos[1]) < 1e-6) found = std::fabs(out[i].attr[0] - 5) < 1e-5;
        CHECK(found, "the vertex made at the plane carries the attribute interpolated along the edge");
    }
}

// ---- culling, depth, perspective -------------------------------------------------------------------------------------------------------

static void test_cr_cull() {
    const Viewport vp = vp_of(16, 16);
    const ClipVertex a = at_pixel(2.5, 2.5, 0, 1, vp), b = at_pixel(10.5, 2.5, 0, 1, vp), c = at_pixel(2.5, 10.5, 0, 1, vp);
    auto count = [&](bool ccw, Cull cull, int* fronts) {
        int n = 0;
        *fronts = 0;
        std::array<ClipVertex, 3> t = ccw ? std::array<ClipVertex, 3>{a, b, c} : std::array<ClipVertex, 3>{a, c, b};
        rasterize_triangle(t.data(), vp, cull, 16, 16, [&](const Fragment& f) { n++; *fronts += f.front ? 1 : 0; });
        return n;
    };
    int f;
    const int total = count(true, Cull::KeepAll, &f);
    CHECK(total > 20 && f == total, "KeepAll draws a counter-clockwise triangle, marked front");
    CHECK(count(false, Cull::KeepAll, &f) == total && f == 0, "and a clockwise one with the same pixels, not marked front");
    CHECK(count(true, Cull::KeepCounterClockwise, &f) == total, "KeepCounterClockwise keeps counter-clockwise");
    CHECK(count(false, Cull::KeepCounterClockwise, &f) == 0, "and drops clockwise");
    CHECK(count(false, Cull::KeepClockwise, &f) == total && f == 0, "KeepClockwise keeps clockwise");
    CHECK(count(true, Cull::KeepClockwise, &f) == 0, "and drops counter-clockwise");
    // a degenerate triangle (three points on a line) has no area: nothing, under any mode
    const ClipVertex m = at_pixel(6.5, 6.5, 0, 1, vp);
    std::array<ClipVertex, 3> flat = {a, m, at_pixel(10.5, 10.5, 0, 1, vp)};
    int n = 0;
    rasterize_triangle(flat.data(), vp, Cull::KeepAll, 16, 16, [&](const Fragment&) { n++; });
    CHECK(n == 0, "a triangle of zero area draws nothing");
}

// Depth: z / w interpolated linearly in screen space, times the scale plus the offset, clamped. Three vertices at pixel positions with z / w
// -0.2, -0.6 and -0.9 (w = 1; the visible range is -w to 0): the plane through them, evaluated at each pixel center, is the expected depth.
static void test_cr_depth() {
    Viewport vp = vp_of(32, 32);
    vp.depth_scale = -0.5f;
    vp.depth_offset = 0.25f;
    const double X[3] = {2, 26, 4}, Y[3] = {3, 5, 28}, Z[3] = {-0.2, -0.6, -0.9};
    ClipVertex v[3];
    for (int i = 0; i < 3; i++) v[i] = at_pixel(X[i], Y[i], Z[i], 1, vp);
    Grid g = draw({{v[0], v[1], v[2]}}, vp, Cull::KeepAll, 32, 32);
    // the plane z = Z0 + A (x - X0) + B (y - Y0) through the three points
    const double det = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
    const double A = ((Z[1] - Z[0]) * (Y[2] - Y[0]) - (Z[2] - Z[0]) * (Y[1] - Y[0])) / det;
    const double B = ((X[1] - X[0]) * (Z[2] - Z[0]) - (X[2] - X[0]) * (Z[1] - Z[0])) / det;
    double worst = 0;
    int n = 0;
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++)
            if (g.n(x, y) == 1) {
                const double z = Z[0] + A * (x + 0.5 - X[0]) + B * (y + 0.5 - Y[0]);
                worst = std::max(worst, std::fabs(g.depth[(size_t)y * 32 + x] - (z * -0.5 + 0.25)));
                n++;
            }
    CHECK(n > 100, "the triangle covers pixels");
    CHECK(worst < 2e-4, "depth equals the plane through the three vertices, times the scale plus the offset");
    // clamped to 0..1
    Viewport v2 = vp_of(32, 32);
    v2.depth_scale = 4;
    v2.depth_offset = 0;
    ClipVertex w[3];
    for (int i = 0; i < 3; i++) w[i] = at_pixel(X[i], Y[i], -0.5, 1, v2);
    Grid h = draw({{w[0], w[1], w[2]}}, v2, Cull::KeepAll, 32, 32);
    bool low = true;
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) if (h.n(x, y) == 1) low = low && h.depth[(size_t)y * 32 + x] == 0.0f;
    CHECK(low, "a negative depth clamps to 0");
}

// Perspective-correct varyings: the triangle (0,0), (16,0), (0,16) in window pixels with w = 1, 2, 4. A pixel center (x + .5, y + .5) has the
// screen barycentric weights l1 = (x + .5) / 16, l2 = (y + .5) / 16, l0 = 1 - l1 - l2; the attribute is sum(l_i a_i / w_i) / sum(l_i / w_i).
static void test_cr_perspective() {
    const Viewport vp = vp_of(32, 32);
    const double W[3] = {1, 2, 4}, A[3] = {10, 50, 90};
    ClipVertex v[3] = {at_pixel(0, 0, 0, W[0], vp), at_pixel(16, 0, 0, W[1], vp), at_pixel(0, 16, 0, W[2], vp)};
    for (int i = 0; i < 3; i++) { v[i].attr[kVarColor] = (float)A[i]; v[i].attr[kVarTc0] = (float)i; }
    Grid g = draw({{v[0], v[1], v[2]}}, vp, Cull::KeepAll, 32, 32);
    double worst = 0;
    int n = 0;
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++)
            if (g.n(x, y) == 1) {
                const double l1 = (x + 0.5) / 16, l2 = (y + 0.5) / 16, l0 = 1 - l1 - l2;
                const double den = l0 / W[0] + l1 / W[1] + l2 / W[2];
                const double want = (l0 * A[0] / W[0] + l1 * A[1] / W[1] + l2 * A[2] / W[2]) / den;
                worst = std::max(worst, std::fabs(g.attr[(size_t)y * 32 + x][kVarColor] - want) / 90.0);
                n++;
            }
    CHECK(n > 100, "the triangle covers pixels");
    CHECK(worst < 1e-5, "attributes are interpolated perspective-correct");
    // where all w are equal it is the screen-linear interpolation
    ClipVertex u[3] = {at_pixel(0, 0, 0, 1, vp), at_pixel(16, 0, 0, 1, vp), at_pixel(0, 16, 0, 1, vp)};
    for (int i = 0; i < 3; i++) u[i].attr[kVarColor] = (float)A[i];
    Grid h = draw({{u[0], u[1], u[2]}}, vp, Cull::KeepAll, 32, 32);
    const double l1 = 4.5 / 16, l2 = 4.5 / 16, l0 = 1 - l1 - l2;
    CHECK(std::fabs(h.attr[4 * 32 + 4][kVarColor] - (l0 * A[0] + l1 * A[1] + l2 * A[2])) < 1e-4, "equal w: plain linear interpolation");
    // the viewport corner moves the pixels
    Viewport vc = vp;
    vc.corner_x = 3;
    vc.corner_y = 5;
    Grid k = draw({{u[0], u[1], u[2]}}, vc, Cull::KeepAll, 32, 32);
    CHECK(k.n(3 + 4, 5 + 4) == 1 && k.n(3, 5) == 1 && k.n(2, 5) == 0 && k.n(3, 4) == 0, "the viewport corner offsets the window position");
}

// ---- the registry -------------------------------------------------------------------------------------------------------------------

struct Entry { const char* name; void (*fn)(); };
static const Entry kTests[] = {
    {"cr_fixed", test_cr_fixed}, {"cr_fill_square", test_cr_fill_square}, {"cr_fill_fans", test_cr_fill_fans}, {"cr_edges", test_cr_edges},
    {"cr_clip", test_cr_clip}, {"cr_cull", test_cr_cull}, {"cr_depth", test_cr_depth}, {"cr_perspective", test_cr_perspective},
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
