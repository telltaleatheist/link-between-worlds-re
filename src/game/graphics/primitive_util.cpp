// sead's primitive renderer's tables (primitive_util.h), decompiled by hand. The arithmetic is the VFP's
// (docs/arm-arithmetic.md): products through the flush-to-zero multiply, vmls as a rounded product then a subtraction,
// sines and cosines through the game's own (0x0059163C, 0x005909A0).
#include "game/graphics/primitive_util.h"

#include "crt/arm_int.h"
#include "crt/arm_mathf.h"
#include "game/common/mem_copy.h"

namespace sead {
namespace PrimitiveRendererUtil {

namespace {

using albw_crt::cosf;
using albw_crt::sinf;

float mul(float a, float b) { return albw_crt::mathf_detail::mul(a, b); }
float mls(float d, float n, float m) { return d - mul(n, m); }   // vmls

constexpr float kPi = 3.14159274f;       // 0x40490FDB
constexpr float k2Pi = 6.28318548f;      // 0x40C90FDB
constexpr float kThird = 0.333333343f;   // 0x3EAAAAAB
constexpr float kTwoThirds = 0.666666687f;   // 0x3F2AAAAB

// The quad's and cube's indices (the read-only data at 0x0069C786 and 0x0069C792).
constexpr uint16_t kQuadIndices[6] = {0, 2, 1, 1, 2, 3};
constexpr uint16_t kCubeIndices[36] = {2, 1, 0, 3, 2, 0, 5, 2, 3, 4, 5, 3, 6, 5, 7, 7, 5, 4,
                                       1, 6, 0, 6, 7, 0, 0, 7, 3, 3, 7, 4, 1, 2, 6, 2, 5, 6};

int32_t remainder(int32_t a, int32_t b) { return albw_s32_divmod(a, b).remainder; }   // 0x001104E4

void set(Vertex& v, float x, float y, float z, float u, float w, float rate) {
    v.pos[0] = x;
    v.pos[1] = y;
    v.pos[2] = z;
    v.uv[0] = u;
    v.uv[1] = w;
    v.color[0] = rate;
    v.color[1] = 0;
    v.color[2] = 0;
    v.color[3] = 0;
}

// The C library's guard (0x00100174): taken when its word is 0, which it then sets to 1.
bool takeGuard(uint32_t& guard) {
    if (guard != 0)
        return false;
    guard = 1;
    return true;
}

}  // namespace

uint32_t sQuadGuard = 0;
uint32_t sCubeGuard = 0;
Vertex sQuad[4];
Vertex sCube[8];

// 0x00499094
Vertex::Vertex() {
    color[0] = 0.0f;   // 0x006A8B44
    color[1] = 0.0f;
    color[2] = 0.0f;
    color[3] = 1.0f;   // 0x006A8B40
}

// 0x004989EC
void setQuadVertex(Vertex* vertices, uint16_t* indices) {
    if (!(sQuadGuard & 1) && takeGuard(sQuadGuard)) {
        set(sQuad[0], -0.5f, 0.5f, 0.0f, 0.0f, 1.0f, 0.0f);
        set(sQuad[1], 0.5f, 0.5f, 0.0f, 1.0f, 1.0f, 0.0f);
        set(sQuad[2], -0.5f, -0.5f, 0.0f, 0.0f, 0.0f, 1.0f);
        set(sQuad[3], 0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 1.0f);
    }
    if (vertices)
        albw::mem_cpy(vertices, sQuad, sizeof sQuad);   // 0x0010E3C4
    if (indices)
        albw::mem_cpy(indices, kQuadIndices, sizeof kQuadIndices);
}

// 0x00498700
void setCubeVertex(Vertex* vertices, uint16_t* indices) {
    if (!(sCubeGuard & 1) && takeGuard(sCubeGuard)) {
        set(sCube[0], -0.5f, -0.5f, -0.5f, 0.0f, 0.0f, kThird);
        set(sCube[1], -0.5f, 0.5f, -0.5f, 0.0f, 1.0f, 0.0f);
        set(sCube[2], -0.5f, 0.5f, 0.5f, 1.0f, 1.0f, kThird);
        set(sCube[3], -0.5f, -0.5f, 0.5f, 1.0f, 0.0f, kTwoThirds);
        set(sCube[4], 0.5f, -0.5f, 0.5f, 0.0f, 0.0f, 1.0f);
        set(sCube[5], 0.5f, 0.5f, 0.5f, 0.0f, 1.0f, kTwoThirds);
        set(sCube[6], 0.5f, 0.5f, -0.5f, 1.0f, 1.0f, kThird);
        set(sCube[7], 0.5f, -0.5f, -0.5f, 1.0f, 0.0f, kTwoThirds);
    }
    if (vertices)
        albw::mem_cpy(vertices, sCube, sizeof sCube);
    if (indices)
        albw::mem_cpy(indices, kCubeIndices, sizeof kCubeIndices);
}

// 0x004988D4. The texture coordinates are the position's x and 1 minus its y.
void setCircleVertex(Vertex* vertices, uint16_t* indices, int32_t divisions) {
    const int32_t n = divisions;
    if (vertices) {
        for (int32_t i = 0; i < n; ++i) {
            const float a = mul(float(i), k2Pi) / float(n);
            Vertex& v = vertices[i];
            v.pos[0] = mul(cosf(a), 0.5f);
            const float y = mul(sinf(a), 0.5f);
            v.pos[2] = 0.0f;
            v.pos[1] = y;
            v.uv[0] = v.pos[0];
            v.color[0] = 1.0f;
            v.uv[1] = 1.0f - y;
        }
        Vertex& c = vertices[n];
        c.pos[0] = 0.0f;
        c.pos[1] = 0.0f;
        c.pos[2] = 0.0f;
        c.uv[0] = 0.5f;
        c.uv[1] = 0.5f;
        c.color[0] = 0.0f;
    }
    if (!indices || n <= 0)
        return;
    for (int32_t i = 0; i < n; ++i) {
        uint16_t* t = indices + 3 * i;
        t[0] = uint16_t(i);
        t[2] = uint16_t(n);
        t[1] = uint16_t(remainder(i + 1, n));
    }
}

// 0x00498B18. A ring's texture coordinates are its height plus a half and the slice's share of the turn; its color
// rate a half minus its height.
void setSphereVertex(Vertex* vertices, uint16_t* indices, int32_t slices, int32_t stacks) {
    const int32_t n = albw_s32_mul(slices, stacks);
    if (vertices) {
        for (int32_t i = 0; i < stacks; ++i) {
            const float t = float(i + 1) / (float(stacks) + 1.0f);
            const float lat = mul(t - 0.5f, kPi);
            const float y = mul(sinf(lat), 0.5f);
            const float r = mul(cosf(lat), 0.5f);
            const float up = y + 0.5f;
            const float down = 0.5f - y;
            for (int32_t j = 0; j < slices; ++j) {
                const int32_t k = albw_s32_add(albw_s32_mul(i, slices), j);
                float a = mul(float(j), k2Pi) / float(slices);
                if (!(i & 1))
                    a = mls(a, k2Pi / float(slices), 0.5f);
                Vertex& v = vertices[k];
                v.pos[0] = mul(cosf(a), r);
                const float z = mul(sinf(a), r);
                v.pos[1] = y;
                v.pos[2] = z;
                v.uv[0] = up;
                v.uv[1] = float(j) / float(slices);
                v.color[0] = down;
            }
        }
        Vertex& south = vertices[n];
        south.pos[0] = 0.0f;
        south.pos[1] = -0.5f;
        south.pos[2] = 0.0f;
        south.uv[0] = 0.0f;
        south.uv[1] = 0.5f;
        south.color[0] = 1.0f;
        Vertex& north = vertices[albw_s32_add(n, 1)];
        north.pos[0] = 0.0f;
        north.pos[1] = 0.5f;
        north.pos[2] = 0.0f;
        north.uv[0] = 1.0f;
        north.uv[1] = 0.5f;
        north.color[0] = 0.0f;
    }
    if (!indices)
        return;
    // The south pole's fan, then two triangles for each slice between rings, then the north pole's fan.
    for (int32_t j = 0; j < slices; ++j) {
        uint16_t* t = indices + 3 * j;
        t[0] = uint16_t(n);
        t[1] = uint16_t(j);
        t[2] = uint16_t(remainder(j + 1, slices));
    }
    const int32_t last = stacks - 1;
    for (int32_t i = 0; i < last; ++i) {
        const int32_t odd = i & 1;
        const int32_t ring = albw_s32_mul(i, slices);
        const int32_t next = albw_s32_mul(i + 1, slices);
        uint16_t* t = indices + albw_s32_mul(3 + 6 * i, slices);
        for (int32_t j = 0; j < slices; ++j, t += 6) {
            t[0] = uint16_t(ring + j);
            const int32_t b = next + remainder(j + odd, slices);
            t[1] = uint16_t(b);
            const int32_t c = ring + remainder(j + 1, slices);
            t[2] = uint16_t(c);
            t[3] = uint16_t(b);
            t[5] = uint16_t(c);
            t[4] = uint16_t(next + remainder(j + 1 + odd, slices));
        }
    }
    if (slices <= 0)
        return;
    // 3 * slices + 6 * slices * (stacks - 1) entries on: before the list when stacks is 0, as the original has it.
    const int32_t top = albw_s32_mul(slices, last);
    uint16_t* t = indices + albw_s32_add(3 * slices, albw_s32_mul(3 * top, 2));
    for (int32_t j = 0; j < slices; ++j, t += 3) {
        t[0] = uint16_t(n + 1);
        t[1] = uint16_t(top + remainder(j + 1, slices));
        t[2] = uint16_t(top + j);
    }
}

// 0x00498E5C. The top circle first (its y a half, its color rate 0), then the bottom (-0.5, 1); the texture
// coordinates are the top's x and 1 minus its z.
void setCylinderVertex(Vertex* vertices, uint16_t* indices, int32_t divisions) {
    const int32_t n = divisions;
    const int32_t m = n + 1;
    if (vertices) {
        for (int32_t i = 0; i < n; ++i) {
            const float a = mul(float(i), k2Pi) / float(n);
            Vertex& top = vertices[i];
            top.pos[0] = mul(cosf(a), 0.5f);
            top.pos[2] = mul(sinf(a), -0.5f);
            const float w = 1.0f - top.pos[2];
            top.pos[1] = 0.5f;
            top.uv[0] = top.pos[0];
            top.uv[1] = w;
            top.color[0] = 0.0f;
            Vertex& bottom = vertices[i + m];
            bottom.pos[0] = mul(cosf(a), 0.5f);
            bottom.pos[2] = mul(sinf(a), -0.5f);
            bottom.pos[1] = -0.5f;
            bottom.uv[0] = top.pos[0];
            bottom.uv[1] = 1.0f - top.pos[2];
            bottom.color[0] = 1.0f;
        }
        Vertex& c = vertices[n];
        c.pos[0] = 0.0f;
        c.pos[1] = 0.5f;
        c.pos[2] = 0.0f;
        c.uv[0] = 0.5f;
        c.uv[1] = 0.5f;
        c.color[0] = 0.0f;
        Vertex& d = vertices[n + m];
        d.pos[0] = 0.0f;
        d.pos[1] = -0.5f;
        d.pos[2] = 0.0f;
        d.uv[0] = 0.5f;
        d.uv[1] = 0.5f;
        d.color[0] = 1.0f;
    }
    if (!indices || n <= 0)
        return;
    // The two caps' fans, then two triangles for each side.
    for (int32_t j = 0; j < n; ++j) {
        const int32_t r = remainder(j + 1, n);
        uint16_t* t = indices + 3 * j;
        t[0] = uint16_t(j);
        t[1] = uint16_t(r);
        t[2] = uint16_t(n);
        uint16_t* b = indices + 3 * n + 3 * j;
        b[0] = uint16_t(j + m);
        b[1] = uint16_t(n + m);
        b[2] = uint16_t(r + m);
    }
    for (int32_t j = 0; j < n; ++j) {
        uint16_t* t = indices + 6 * n + 6 * j;
        const int32_t r = remainder(j + 1, n);
        t[0] = uint16_t(j);
        t[1] = uint16_t(j + m);
        t[4] = uint16_t(j + m);
        t[2] = uint16_t(r);
        t[3] = uint16_t(r);
        t[5] = uint16_t(r + m);
    }
}

}  // namespace PrimitiveRendererUtil
}  // namespace sead
