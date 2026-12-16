// The PICA200's triangle rasterizer as a CPU reference: clipping, the viewport, the depth mapping, the fill rule and perspective-correct
// interpolation. No GPU code, no game wiring: a pure function from three clip-space vertices (what the vertex shader writes to its position
// and varying outputs) and the viewport to the covered pixels, each with its depth and its interpolated varyings. docs/cpu-render.md has
// every rule, its source and the places the sources disagree.
//
// The rules were written from how the hardware is described and checked against the Azahar/Citra software rasterizer (GPL, read only):
//   * Clipping is Sutherland-Hodgman in clip space against x = -w and +w, y = -w and +w, z = -w and 0 (the PICA's z range is -w to 0), and
//     a plane at w = a small epsilon so every vertex that survives has a positive w. Every varying is clipped along with the position.
//   * A vertex's screen position is ((x / w + 1) * half width, (y / w + 1) * half height), plus the viewport corner; z / w is kept apart.
//     The position then becomes 12.4 fixed point (rounded to 1/16 pixel, saturating at 0 and 4095.9375) and the coverage works on those
//     integers only, so a shared edge is decided identically for both triangles that meet there.
//   * Pixel centers are at x + 1/2, y + 1/2. A pixel belongs to a triangle when it is inside all three edges. A pixel exactly on an edge
//     belongs to the triangle unless the edge is a right edge of the (counter-clockwise, y up) triangle or a horizontal edge with the
//     triangle below it (its third vertex has the smaller y): those edges are biased by one unit of area. Of two triangles that share an
//     edge, exactly one therefore owns the pixels on it.
//   * Varyings are interpolated as value / w and 1 / w linearly in screen space and divided; depth is z / w interpolated linearly in screen
//     space, times the depth scale plus the depth offset, clamped to 0 to 1.
//   * Culling: KeepClockwise and KeepCounterClockwise keep one winding only (judged on the fixed-point screen positions, y up); KeepAll draws both.
// Not modeled: the hardware's 1024-pixel wrap of window positions and the triangles it drops (docs/cpu-render.md, hardware questions).
#pragma once
#include <cstdint>
#include <functional>

namespace albw_gfx {
namespace cpu {

constexpr int kVaryings = 18;       // the varyings of a vertex (see Varying)
// Where each shader output lands in a vertex's `attr` array.
enum Varying : int {
    kVarQuat = 0,      // 4: the normal's quaternion (x y z w), shader output type 1
    kVarView = 4,      // 3: the view vector, output type 8
    kVarColor = 7,     // 4: the vertex color (r g b a), output type 2
    kVarTc0 = 11,      // 3: texture coordinate set 0 (u, v) and its w, output types 3 and 4
    kVarTc1 = 14,      // 2: set 1, output type 5
    kVarTc2 = 16,      // 2: set 2, output type 6
};

struct ClipVertex {
    float pos[4] = {0, 0, 0, 1};        // clip space: x y z w
    float attr[kVaryings] = {};
};

enum class Cull : uint8_t { KeepAll = 0, KeepClockwise = 1, KeepCounterClockwise = 2 };   // register 0x40 bits 0-1 (3 acts as 0)

struct Viewport {
    float half_width = 120, half_height = 200;   // registers 0x41 and 0x43: half the width and height of the window, in pixels
    int corner_x = 0, corner_y = 0;               // register 0x68: where the window starts
    float depth_scale = 1, depth_offset = 0;      // registers 0x4D and 0x4E
};

struct Fragment {
    int x = 0, y = 0;                    // window pixel, y counted up from the viewport's corner (the hardware's row 0)
    float depth = 0;                     // 0 to 1
    float attr[kVaryings] = {};          // perspective-correct
    bool front = true;                   // the triangle was counter-clockwise on screen
};

struct RasterStats {
    int triangles_in = 0, triangles_culled = 0, triangles_clipped_away = 0, triangles_drawn = 0;
    long fragments = 0;
};

// Rasterizes one triangle into a width x height window (pixels outside it are not produced). `emit` is called once per covered pixel in
// scanline order from the bottom row up.
void rasterize_triangle(const ClipVertex v[3], const Viewport& vp, Cull cull, int width, int height,
                        const std::function<void(const Fragment&)>& emit, RasterStats* stats = nullptr);

// The pieces, exposed so a test can work each rule on its own.
// Clips a triangle against the seven planes; returns the vertex count of the polygon (0, or 3 to 9) written to out[] (room for 9).
int clip_triangle(const ClipVertex v[3], ClipVertex out[9]);
// The 12.4 value of a screen coordinate: rounded to 1/16, saturated to 0..65535.
int32_t to_fixed_12_4(float screen);
// Twice the signed area of (a, b, p) in 12.4 units: positive when p is to the left of the edge a to b (counter-clockwise).
int64_t edge_area(int ax, int ay, int bx, int by, int px, int py);

}  // namespace cpu
}  // namespace albw_gfx
