#include "raster.h"

#include <algorithm>
#include <cmath>

namespace albw_gfx {
namespace cpu {

namespace {

constexpr float kEpsilonW = 0.00001f;     // the clip plane at w = epsilon keeps every surviving w positive

struct Plane { float c[4]; float bias_w; };
// Inside when c . (x, y, z, w) + bias >= 0. The order is the order the polygon is cut in.
const Plane kPlanes[7] = {
    {{-1, 0, 0, 1}, 0},     // x <= w
    {{1, 0, 0, 1}, 0},      // x >= -w
    {{0, -1, 0, 1}, 0},     // y <= w
    {{0, 1, 0, 1}, 0},      // y >= -w
    {{0, 0, -1, 0}, 0},     // z <= 0
    {{0, 0, 1, 1}, 0},      // z >= -w
    {{0, 0, 0, 1}, -kEpsilonW},   // w >= epsilon
};

float plane_dot(const Plane& p, const ClipVertex& v) {
    return p.c[0] * v.pos[0] + p.c[1] * v.pos[1] + p.c[2] * v.pos[2] + p.c[3] * v.pos[3] + p.bias_w;
}

ClipVertex lerp_vertex(const ClipVertex& a, const ClipVertex& b, float t) {
    ClipVertex r;
    for (int i = 0; i < 4; i++) r.pos[i] = a.pos[i] + (b.pos[i] - a.pos[i]) * t;
    for (int i = 0; i < kVaryings; i++) r.attr[i] = a.attr[i] + (b.attr[i] - a.attr[i]) * t;
    return r;
}

// True when the edge a to b is a right edge, or a flat edge whose triangle lies below it (the third vertex has the smaller y): a pixel
// exactly on such an edge is not covered. `c` is the triangle's third vertex; the triangle is counter-clockwise.
bool excluded_edge(int cx, int cy, int ax, int ay, int bx, int by) {
    if (ay == by) return cy < ay;
    return (int64_t)cx < (int64_t)ax + (int64_t)(bx - ax) * (cy - ay) / (by - ay);
}

}  // namespace

int32_t to_fixed_12_4(float screen) {
    const float f = std::round(screen * 16.0f);
    if (!(f > 0.0f)) return 0;                     // NaN and negatives
    return f > 65535.0f ? 65535 : (int32_t)f;
}

int64_t edge_area(int ax, int ay, int bx, int by, int px, int py) {
    return (int64_t)(bx - ax) * (py - ay) - (int64_t)(by - ay) * (px - ax);
}

int clip_triangle(const ClipVertex v[3], ClipVertex out[9]) {
    ClipVertex buf_a[9], buf_b[9];
    ClipVertex* in = buf_a;
    ClipVertex* res = buf_b;
    int n = 3;
    for (int i = 0; i < 3; i++) in[i] = v[i];
    for (const Plane& pl : kPlanes) {
        int m = 0;
        for (int i = 0; i < n; i++) {
            const ClipVertex& cur = in[i];
            const ClipVertex& nxt = in[(i + 1) % n];
            const float dc = plane_dot(pl, cur), dn = plane_dot(pl, nxt);
            if (dc >= 0) {
                res[m++] = cur;
                if (dn < 0) res[m++] = lerp_vertex(cur, nxt, dc / (dc - dn));
            } else if (dn >= 0) {
                res[m++] = lerp_vertex(cur, nxt, dc / (dc - dn));
            }
        }
        n = m;
        if (n < 3) return 0;
        std::swap(in, res);
    }
    for (int i = 0; i < n; i++) out[i] = in[i];
    return n;
}

namespace {

struct Screen {
    int x, y;          // 12.4, relative to the viewport's corner
    float z;           // z / w
    float inv_w;
    const ClipVertex* v;
};

void draw_ccw(const Screen s[3], const Viewport& vp, int width, int height, bool front,
              const std::function<void(const Fragment&)>& emit, RasterStats* stats) {
    // w0 belongs to the edge 1 -> 2, w1 to 2 -> 0, w2 to 0 -> 1; each edge's bias is judged against the vertex across from it.
    const int b0 = excluded_edge(s[0].x, s[0].y, s[1].x, s[1].y, s[2].x, s[2].y) ? -1 : 0;
    const int b1 = excluded_edge(s[1].x, s[1].y, s[2].x, s[2].y, s[0].x, s[0].y) ? -1 : 0;
    const int b2 = excluded_edge(s[2].x, s[2].y, s[0].x, s[0].y, s[1].x, s[1].y) ? -1 : 0;
    int min_x = std::min({s[0].x, s[1].x, s[2].x}), max_x = std::max({s[0].x, s[1].x, s[2].x});
    int min_y = std::min({s[0].y, s[1].y, s[2].y}), max_y = std::max({s[0].y, s[1].y, s[2].y});
    min_x &= ~15;
    min_y &= ~15;
    max_x = (max_x + 15) & ~15;
    max_y = (max_y + 15) & ~15;
    for (int y = min_y + 8; y < max_y; y += 16) {
        const int py = (y >> 4) + vp.corner_y;
        if (py < 0 || py >= height) continue;
        for (int x = min_x + 8; x < max_x; x += 16) {
            const int px = (x >> 4) + vp.corner_x;
            if (px < 0 || px >= width) continue;
            const int64_t a0 = edge_area(s[1].x, s[1].y, s[2].x, s[2].y, x, y);
            const int64_t a1 = edge_area(s[2].x, s[2].y, s[0].x, s[0].y, x, y);
            const int64_t a2 = edge_area(s[0].x, s[0].y, s[1].x, s[1].y, x, y);
            if (a0 + b0 < 0 || a1 + b1 < 0 || a2 + b2 < 0) continue;
            const double sum = (double)(a0 + a1 + a2);
            if (sum <= 0) continue;
            const double l0 = (double)a0 / sum, l1 = (double)a1 / sum, l2 = (double)a2 / sum;
            Fragment f;
            f.x = px;
            f.y = py;
            f.front = front;
            double z = l0 * s[0].z + l1 * s[1].z + l2 * s[2].z;
            double depth = z * vp.depth_scale + vp.depth_offset;
            f.depth = (float)(depth < 0 ? 0 : depth > 1 ? 1 : depth);
            const double iw = l0 * s[0].inv_w + l1 * s[1].inv_w + l2 * s[2].inv_w;
            for (int k = 0; k < kVaryings; k++) {
                const double over = l0 * s[0].v->attr[k] * s[0].inv_w + l1 * s[1].v->attr[k] * s[1].inv_w + l2 * s[2].v->attr[k] * s[2].inv_w;
                f.attr[k] = (float)(over / iw);
            }
            if (stats) stats->fragments++;
            emit(f);
        }
    }
}

}  // namespace

void rasterize_triangle(const ClipVertex tri[3], const Viewport& vp, Cull cull, int width, int height,
                        const std::function<void(const Fragment&)>& emit, RasterStats* stats) {
    if (stats) stats->triangles_in++;
    ClipVertex poly[9];
    const int n = clip_triangle(tri, poly);
    if (n < 3) {
        if (stats) stats->triangles_clipped_away++;
        return;
    }
    Screen sc[9];
    for (int i = 0; i < n; i++) {
        const float inv_w = 1.0f / poly[i].pos[3];
        sc[i].inv_w = inv_w;
        sc[i].z = poly[i].pos[2] * inv_w;
        sc[i].x = to_fixed_12_4((poly[i].pos[0] * inv_w + 1.0f) * vp.half_width);
        sc[i].y = to_fixed_12_4((poly[i].pos[1] * inv_w + 1.0f) * vp.half_height);
        sc[i].v = &poly[i];
    }
    bool drew = false, culled = false;
    for (int i = 0; i + 2 < n; i++) {
        Screen t[3] = {sc[0], sc[i + 1], sc[i + 2]};
        const int64_t area = edge_area(t[0].x, t[0].y, t[1].x, t[1].y, t[2].x, t[2].y);
        const bool ccw = area > 0;
        bool keep = false;
        switch (cull) {
            case Cull::KeepClockwise: keep = area < 0; break;
            case Cull::KeepCounterClockwise: keep = area > 0; break;
            default: keep = area != 0; break;
        }
        if (!keep) { culled = true; continue; }
        if (!ccw) std::swap(t[1], t[2]);
        draw_ccw(t, vp, width, height, ccw, emit, stats);
        drew = true;
    }
    if (stats) {
        if (drew) stats->triangles_drawn++;
        else if (culled) stats->triangles_culled++;
    }
}

}  // namespace cpu
}  // namespace albw_gfx
