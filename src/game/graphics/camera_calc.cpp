// The cameras' step of the game's frame (render_cameras.h, render_singleton.h): each camera set's calc, the two eyes of
// the stereo sets, and the space the Culling thread draws in, decompiled by hand (docs/render-task.md, "The calc").
#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_mathf.h"
#include "crt/game_sine.h"
#include "game/app/engine_singleton.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/engine/camera_math.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/holder_50450c.h"
#include "game/graphics/render_singleton.h"
#include "game/sdk/os_slider.h"

namespace albw {
namespace display {

// 0x00498470
void PerspectiveProjection::setSides(float top, float bottom, float left, float right) {
    const float height = top - bottom;
    const float width = right - left;
    aspect = width / height;
    dirty = 1;
    fovy = albw_crt::atan2f(height * 0.5f, nearZ) * 2.0f;
    const float half = fovy * 0.5f;
    sinHalf = albw_crt::sinf(half);
    cosHalf = albw_crt::cosf(half);
    tanHalf = albw_crt::tanf(half);
    dirty = 1;
    const float x = (right + left) * 0.5f;
    const float y = (top + bottom) * 0.5f;
    offset[0] = x / width;
    offset[1] = y / height;
}

namespace {

// 0x00492298: the inverse of a 4x4 by its cofactors; the identity (0x00115B3C) when the determinant is zero. The sums
// are in the original's order.
void mtx44_inverse(float out[16], const float m[16]) {
    const float a = m[0], b = m[1], c = m[2], d = m[3];
    const float e = m[4], f = m[5], g = m[6], h = m[7];
    const float i = m[8], j = m[9], k = m[10], l = m[11];
    const float n = m[12], o = m[13], p = m[14], q = m[15];
    auto mla = [](float x, float y, float z) { return albw_vfp_mla(x, y, z); };
    auto mls = [](float x, float y, float z) { return albw_vfp_mls(x, y, z); };
    // Three products of three, each rounded in turn.
    auto sum3 = [&](float x0, float y0, float z0, float x1, float y1, float z1, float x2, float y2, float z2) {
        return mla(mla((x0 * y0) * z0, x1 * y1, z1), x2 * y2, z2);
    };
    float det = sum3(f, k, q, g, l, o, h, j, p) * a;
    det = mla(det, b, sum3(e, l, p, g, i, q, h, k, n));
    det = mla(det, c, sum3(e, j, q, f, l, n, h, i, o));
    det = mla(det, d, sum3(e, k, o, f, i, p, g, j, n));
    det = mls(det, a, sum3(f, l, p, g, j, q, h, k, o));
    det = mls(det, b, sum3(e, k, q, g, l, n, h, i, p));
    det = mls(det, c, sum3(e, l, o, f, i, q, h, j, n));
    det = mls(det, d, sum3(e, j, p, f, k, n, g, i, o));
    if (albw_fcmp_eq(det, 0.0f)) {
        mtx44_identity(out);
        return;
    }
    const float inv = 1.0f / det;
    const float kq_lp = mls(k * q, l, p), jq_lo = mls(j * q, l, o), iq_ln = mls(i * q, l, n);
    const float ko_jp = mls(k * o, j, p), kn_ip = mls(k * n, i, p), jn_io = mls(j * n, i, o);
    const float gq_hp = mls(g * q, h, p), eq_hn = mls(e * q, h, n), ho_fq = mls(h * o, f, q);
    const float fp_go = mls(f * p, g, o), gn_ep = mls(g * n, e, p), eo_fn = mls(e * o, f, n);
    const float hk_gl = mls(h * k, g, l), fl_hj = mls(f * l, h, j), gj_fk = mls(g * j, f, k);
    const float hi_el = mls(h * i, e, l), ek_gi = mls(e * k, g, i), fi_ej = mls(f * i, e, j);
    const float r[16] = {
        mls(mls(f * kq_lp, g, jq_lo), h, ko_jp),
        mls(mla(c * jq_lo, d, ko_jp), b, kq_lp),
        mla(mla(b * gq_hp, c, ho_fq), d, fp_go),
        mla(mla(b * hk_gl, c, fl_hj), d, gj_fk),
        mls(mla(g * iq_ln, h, kn_ip), e, kq_lp),
        mls(mls(a * kq_lp, c, iq_ln), d, kn_ip),
        mls(mla(c * eq_hn, d, gn_ep), a, gq_hp),
        mls(mla(c * hi_el, d, ek_gi), a, hk_gl),
        mls(mls(e * jq_lo, f, iq_ln), h, jn_io),
        mls(mla(b * iq_ln, d, jn_io), a, jq_lo),
        mls(mls(d * eo_fn, a, ho_fq), b, eq_hn),
        mls(mls(d * fi_ej, a, fl_hj), b, hi_el),
        mla(mls(e * ko_jp, f, kn_ip), g, jn_io),
        mls(mls(b * kn_ip, c, jn_io), a, ko_jp),
        mls(mls(-(c * eo_fn), a, fp_go), b, gn_ep),
        mls(mls(-(c * fi_ej), a, gj_fk), b, ek_gi),
    };
    for (int x = 0; x < 16; ++x)
        out[x] = r[x] * inv;
}

// Made unit length with no check for zero, as the calc's code does it inline.
void normalize(float v[3]) {
    float sum = v[0] * v[0];
    sum = albw_vfp_mla(sum, v[1], v[1]);
    sum = albw_vfp_mla(sum, v[2], v[2]);
    const float inv = 1.0f / std::sqrt(sum);
    v[0] = v[0] * inv;
    v[1] = v[1] * inv;
    v[2] = v[2] * inv;
}

// One eye: the sides of its frustum, then where its camera is, its right, its up and the point it looks at.
struct Eye {
    float left, right, bottom, top, nearZ, farZ;   // +0x00
    float at[3];                                   // +0x18
    float rightward[3];                            // +0x24
    float up[3];                                   // +0x30
    float target[3];                               // +0x3C
};

// What the two builders below end with: each eye's projection and view.
void eyeMatrices(const Eye& e, float projection[16], float view[12]) {
    mtx44_frustum(projection, e.left, e.right, e.bottom, e.top, e.nearZ, e.farZ);   // 0x003E1E9C
    quad8_orient(projection, 0);                                                   // 0x003E1A70
    mtx34_look_at(view, e.at, e.up, e.target);                                     // 0x003E1B2C
}

// The eye moved by `shift` along the base camera's right, from `base`: to its left when `leftward`.
void placeEye(const StereoParams& s, const float base[3], bool leftward, Eye& e) {
    for (int i = 0; i < 3; ++i) {
        const float d = s.rightward[i] * s.shift;
        e.at[i] = leftward ? base[i] - d : base[i] + d;
        e.target[i] = e.at[i] + s.forward[i];
        e.rightward[i] = s.rightward[i];
        e.up[i] = s.up[i];
    }
}

}  // namespace

// 0x0048A2C4: the frustum a projection's matrix was made from.
void StereoParams::setFrustum(const float m[16]) {
    const float n = m[11] / m[10];
    nearZ = n;
    farZ = m[10] * n / (m[10] + 1.0f);
    right = n * (m[2] + 1.0f) / m[0];
    left = right - n * 2.0f / m[0];
    top = n * (m[6] + 1.0f) / m[5];
    bottom = top - n * 2.0f / m[5];
}

// 0x0055A478
void StereoCameraSet::eyeFrustum(FrustumProjection& out, float nearZ, float farZ, int eye) {
    const float* const m = projections[eye].baseMatrix();   // 0x0057D258
    const float n = m[11] / m[10], width = n * 2.0f;
    const float right = n * (m[2] + 1.0f) / m[0], top = n * (m[6] + 1.0f) / m[5];
    const float left = right - width / m[0], bottom = top - width / m[5];
    const float scale = nearZ / n;
    out.top = scale * top;   // 0x00494EAC
    out.bottom = scale * bottom;
    out.left = scale * left;
    out.right = scale * right;
    out.nearZ = nearZ;
    out.farZ = farZ;
    out.dirty = 1;
}

// 0x003E23A4 and 0x003E2E88. FIX (A): with a view whose inverse does not exist the original reads the inverse from what
// the stack held; ours reads zeros (docs/fixes.md).
void StereoParams::setView(const float view[12]) {
    float m[12] = {};
    mtx34_try_inverse(m, view);   // 0x00114F58
    for (int i = 0; i < 3; ++i) {
        at[i] = m[4 * i + 3];
        rightward[i] = m[4 * i];
        up[i] = m[4 * i + 1];
        forward[i] = -m[4 * i + 2];
    }
    normalize(rightward);
    normalize(up);
    normalize(forward);
}

// The check both ways of making the eyes start with: a strength that is not from 0 to 1 panics (0x0010C1B8, which ends in
// a Break). As the original compares: -0 and a negative NaN pass, a positive NaN does not.
void checkStrength(float strength, uint32_t at) {
    if (arm_fcmp(strength, 0.0f).lo() || int32_t(albw_f32_bits(strength)) > 0x3F800000)
        originalFaults(at, "a 3D strength outside 0 to 1: the original panics");
}

// 0x003E27CC
void StereoParams::makeEyes(float depth, float strength, StereoMatrices& out) {
    checkStrength(strength, 0x003E2810);
    const float* const screen = stereoCameraBlock();   // 0x0079D13C
    screenDepth = depth;
    float s = std::fabs(top - bottom) * depth / (nearZ * screen[3]) * eyeDistance;
    if (arm_fcmp(farZ, depth).le())
        s = 0.0f;
    else
        s = farZ / (farZ - depth) * s;
    s = s * strength;
    shift = nn::os::Get3DSlider() * 0.5f * s;
    Eye l, r;
    const float skew = shift * nearZ / depth;
    l.left = skew + left;
    l.right = skew + right;
    r.left = left - skew;
    r.right = right - skew;
    for (Eye* e : {&l, &r}) {
        e->bottom = bottom;
        e->top = top;
        e->nearZ = nearZ;
        e->farZ = farZ;
    }
    placeEye(*this, at, true, l);
    placeEye(*this, at, false, r);
    eyeNear = nearZ;
    eyeFar = farZ;
    screenWidth = std::fabs(right - left) * (screenDepth / nearZ);
    eyeMatrices(l, out.projection[0], out.view[0]);
    eyeMatrices(r, out.projection[1], out.view[1]);
}

// 0x003E2B04: the same with the cameras moved so that the screen's plane is where the console's settings put it.
void StereoParams::makeEyesAtScreen(float depth, float strength, StereoMatrices& out) {
    checkStrength(strength, 0x003E2B4C);
    const float* const screen = stereoCameraBlock();   // 0x0079D13C
    const float ratio = depth / nearZ;
    const float width = std::fabs(right - left) * ratio;
    const float tall = std::fabs(top - bottom);
    const float height = tall * ratio;
    const float scale = height / screen[3];
    const float distance = screen[1] * scale;
    screenDepth = distance;
    float n = distance - (depth - nearZ);
    if (arm_fcmp(n, 0.0f).ls())
        n = distance * albw_f32_from_bits(0x3C23D70A);   // 0.01
    float f = distance + (farZ - depth);
    if (arm_fcmp(f, n).ls())
        f = n * 2.0f;
    const float k = n / distance;
    const float nearWidth = width * k;
    const float side = height * k / tall;
    const float s = screen[0] * scale * strength;
    const float l0 = left * side, r0 = right * side, b0 = bottom * side, t0 = top * side;
    shift = nn::os::Get3DSlider() * 0.5f * s;
    const float skew = shift * n / distance;
    Eye l, r;
    l.left = skew + l0;
    l.right = skew + r0;
    r.left = l0 - skew;
    r.right = r0 - skew;
    for (Eye* e : {&l, &r}) {
        e->bottom = b0;
        e->top = t0;
        e->nearZ = n;
        e->farZ = f;
    }
    const float back = screenDepth - depth;
    const float base[3] = {at[0] - forward[0] * back, at[1] - forward[1] * back, at[2] - forward[2] * back};
    placeEye(*this, base, true, l);
    placeEye(*this, base, false, r);
    eyeNear = n;
    eyeFar = f;
    screenWidth = screenDepth / n * nearWidth;
    eyeMatrices(l, out.projection[0], out.view[0]);
    eyeMatrices(r, out.projection[1], out.view[1]);
}

// 0x003E23F4
float StereoParams::makeEyesFor(float depth, float strength, const float p[16], const float view_[12], bool atScreen,
                                StereoMatrices& out) {
    checkStrength(strength, 0x003E2448);
    const float* const screen = stereoCameraBlock();   // 0x0079D13C
    const float baseNear = p[11] / p[10];
    const float overX = p[11] / (p[0] * p[10]);
    const float l0 = (p[2] - 1.0f) * overX, r0 = (p[2] + 1.0f) * overX;
    const float overY = p[11] / (p[5] * p[10]);
    const float width = r0 - l0;
    const float t0 = (p[6] + 1.0f) * overY, b0 = (p[6] - 1.0f) * overY;
    const float ratio = depth / baseNear;
    const float tall = t0 - b0;
    float across = width;
    const float baseFar = p[11] / (p[10] - 1.0f);
    const float height = tall * ratio;
    const float scale = height / screen[3];
    float l = l0, r = r0, b = b0, t = t0, n = baseNear, f = baseFar;
    if (atScreen) {
        const float distance = screen[1] * scale;
        screenDepth = distance;
        n = distance - (depth - baseNear);
        f = distance + (baseFar - depth);
        if (arm_fcmp(n, 0.0f).ls())
            n = distance * albw_f32_from_bits(0x3C23D70A);   // 0.01
        if (arm_fcmp(f, n).ls())
            f = n * 2.0f;
        const float k = n / distance;
        shift = screen[0] * scale;
        across = width * ratio * k;
        const float side = height * k / tall;
        t = side * t0;
        b = side * b0;
        l = side * l0;
        r = side * r0;
    } else {
        screenDepth = depth;
        const float s = eyeDistance * scale;
        shift = arm_fcmp(baseFar, depth).le() ? 0.0f : baseFar / (baseFar - depth) * s;
    }
    shift = nn::os::Get3DSlider() * (shift * strength) * 0.5f;
    const float skew = (screenDepth - n) / screenDepth * shift;
    const float leftSide = l - skew + shift, rightSide = r + skew - shift;
    mtx44_frustum(out.projection[0], leftSide, leftSide + across, b, t, n, f);   // 0x003E1E9C
    quad8_orient(out.projection[0], 1);                                         // 0x003E1A70
    mtx44_frustum(out.projection[1], rightSide - across, rightSide, b, t, n, f);
    quad8_orient(out.projection[1], 1);
    setView(view_);   // 0x003E2E88
    const float back = screenDepth - depth;
    const float base[3] = {at[0] - back * forward[0], at[1] - back * forward[1], at[2] - back * forward[2]};
    for (int i = 0; i < 2; ++i) {
        Eye e;
        placeEye(*this, base, i == 0, e);
        mtx34_look_at(out.view[i], e.at, e.up, e.target);   // 0x003E1B2C
    }
    eyeNear = n;
    eyeFar = f;
    bottom = b0;
    top = t0;
    nearZ = baseNear;
    farZ = baseFar;
    left = l0;
    right = r0;
    screenWidth = screenDepth / n * across;
    return shift / screenWidth;
}

// 0x00564688
float StereoParams::sliderDistance() const {
    return eyeDistance / stereoCameraBlock()[2] * 0.5f * nn::os::Get3DSlider();
}

// 0x0048E924, by 0x00495670 (`atScreen` false) and 0x004956A8 (true)
float StereoCameraSet::updateEyes(const float base[16], const float view[12], bool atScreen, float depth, float strength) {
    stereo.setFrustum(base);
    stereo.setView(view);
    StereoMatrices eyes;
    if (atScreen)
        stereo.makeEyesAtScreen(depth, strength, eyes);
    else
        stereo.makeEyes(depth, strength, eyes);
    for (int i = 0; i < 2; ++i) {
        for (int k = 8; k < 12; ++k)
            eyes.projection[i][k] = -eyes.projection[i][k];
        projections[i].set(eyes.projection[i], 0);   // 0x00493EE0
    }
    for (int i = 0; i < 2; ++i) {
        std::memcpy(cameras[i].matrix, eyes.view[i], sizeof cameras[i].matrix);   // 0x001151EC
        cameras[i].updateMatrix(cameras[i].view);                                // slot +0x10 (0x0057D9FC)
    }
    return stereo.sliderDistance();
}

CameraSet& RenderSingleton::topCameras() {
    if (!sInstance || !sInstance->stereoSets[0])
        originalFaults(sInstance ? 0x0051E5C4 : 0x0051E5C0, "a point put on the screen with no cameras");
    return *sInstance->stereoSets[0];
}

// 0x0057D2C4, in its order of rounding
void projectPoint(float out[3], const float m[16], const float v[3]) {
    const float x = v[0], y = v[1], z = v[2];
    const auto row = [&](int r) {
        return albw_vfp_mla(m[r + 1] * y, m[r + 2], z) + albw_vfp_mla(m[r + 3], m[r], x);
    };
    const float inverse = 1.0f / row(12);
    const float px = row(0) * inverse, py = row(4) * inverse, pz = row(8) * inverse;
    out[0] = px;
    out[1] = py;
    out[2] = pz;
}

// 0x0049224C; a stereo set's is 0x003880E8.
void CameraSet::calc() {
    if (isStereo) {
        static_cast<StereoCameraSet*>(this)->calcStereo();
        return;
    }
    mtx34_inverse(inverseView, usedCamera().view);   // 0x0011558C
    mtx44_inverse(inverseProjection, m2C8 & 2 ? directProjection.finishedMatrix() : perspective.finishedMatrix());
}

// 0x003880E8
void StereoCameraSet::calcStereo() {
    float depth = m7F8;
    const float least = albw_f32_from_bits(0x3DCCCCCD);   // 0.1
    if (arm_fcmp(depth, least).lo())
        depth = least;
    const Camera& camera = usedCamera();
    const float* const m = m2C8 & 2 ? directProjection.baseMatrix() : perspective.matrix();   // 0x0057D258
    updateEyes(m, camera.view, m800 != 0, depth, m7FC);
    mtx34_inverse(inverseView, camera.view);   // 0x0011558C
    // The frustum of the projection, brought to the near plane at +0x804.
    const float n = m[11] / m[10];
    const float twice = n * 2.0f;
    const float right = n * (m[2] + 1.0f) / m[0];
    const float left = right - twice / m[0];
    const float top = n * (m[6] + 1.0f) / m[5];
    const float bottom = top - twice / m[5];
    PerspectiveProjection p;   // 0x00498624
    const float k = m804 / n;
    p.setSides(k * top, k * bottom, k * left, k * right);
    p.nearZ = m804;
    p.farZ = m808;
    p.dirty = 1;
    mtx44_inverse(inverseProjection, p.finishedMatrix());   // 0x0057D5C4, 0x00492298
}

// 0x0053AB8C, then for a stereo set 0x0055A3DC: when `other` is one too (its slot +0x08, 0x0055A52C), the three fields
// from +0x7F8 on (0x0058FBCC).
void CameraSet::copyTo(CameraSet& other) const {
    other.lookAt = lookAt;
    other.perspective = perspective;
    std::memcpy(other.inverseView, inverseView, sizeof inverseView);
    other.direct = direct;
    other.directProjection = directProjection;
    other.m2C8 = m2C8;
    if (!isStereo || !other.isStereo)
        return;
    const auto& from = static_cast<const StereoCameraSet&>(*this);
    auto& to = static_cast<StereoCameraSet&>(other);
    to.m7F8 = from.m7F8;
    to.m7FC = from.m7FC;
    to.m800 = from.m800;
}

namespace {

// 0x00421398: the plane through `a`, `b` and `c`: its normal, of unit length, and its distance.
void planeThrough(float out[4], const float a[3], const float b[3], const float c[3]) {
    const float ux = c[0] - a[0], uy = c[1] - a[1], uz = c[2] - a[2];
    const float vx = b[0] - a[0], vy = b[1] - a[1], vz = b[2] - a[2];
    const float y = albw_vfp_mls(uz * vx, ux, vz);
    const float z = albw_vfp_mls(ux * vy, uy, vx);
    const float x = albw_vfp_mls(uy * vz, uz, vy);
    float sum = x * x;
    sum = albw_vfp_mla(sum, y, y);
    sum = albw_vfp_mla(sum, z, z);
    const float inv = 1.0f / std::sqrt(sum);
    out[0] = x * inv;
    out[1] = y * inv;
    out[2] = z * inv;
    float d = out[0] * a[0];
    d = albw_vfp_mla(d, out[1], a[1]);
    d = albw_vfp_mla(d, out[2], a[2]);
    out[3] = -d;
}

// 0x004212DC (upstream's matched copy is the one counted): the least and the most of `count` points.
void bounds(float least[3], float most[3], const float (*points)[3], int count) {
    for (int k = 0; k < 3; ++k) {
        least[k] = most[k] = points[0][k];
        for (int i = 1; i < count; ++i) {
            const float v = points[i][k];
            if (arm_fcmp(v, least[k]).lo())
                least[k] = v;
            else if (!arm_fcmp(v, most[k]).le())
                most[k] = v;
        }
    }
}

// The point one unit from `from` towards `to`, as the view's code does it inline.
void unitTowards(float out[3], const float from[3], const float to[3]) {
    float d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    normalize(d);
    for (int i = 0; i < 3; ++i)
        out[i] = from[i] + d[i];
}

}  // namespace

// 0x003FB1D0
void viewOfBothEyes(H3dCullView& out, const float left[16], const float right[16], const float leftInverse[12],
                    const float rightInverse[12], float nearZ, float farZ) {
    float(&planes)[6][4] = out.planes;
    const float x0 = (right[6] - 1.0f) * nearZ / right[4];
    const float x1 = (left[6] + 1.0f) * nearZ / left[4];
    const float x2 = (left[6] - 1.0f) * nearZ / left[4];
    const float x3 = (right[6] + 1.0f) * nearZ / right[4];
    const float y0 = (right[2] + 1.0f) * nearZ / right[1];
    const float y1 = (right[2] - 1.0f) * nearZ / right[1];
    const float k = 1.0f / nearZ * farZ;
    // The corners: four at the near distance, four at the far one, each seen from one of the eyes.
    float p[8][3] = {{x0, y0, -nearZ}, {x1, y0, -nearZ}, {x1, y1, -nearZ}, {x0, y1, -nearZ},
                     {x2 * k, y0 * k, -farZ}, {x3 * k, y0 * k, -farZ}, {x3 * k, y1 * k, -farZ}, {x2 * k, y1 * k, -farZ}};
    const float* const eye[8] = {rightInverse, leftInverse, leftInverse, rightInverse,
                                 leftInverse, rightInverse, rightInverse, leftInverse};
    for (int i = 0; i < 8; ++i)
        mtx34_transform_point(p[i], eye[i], p[i]);   // 0x00115074
    bounds(out.box, out.box + 3, p, 8);
    float a[3], b[3];
    unitTowards(a, p[0], p[4]);
    unitTowards(b, p[2], p[6]);
    planeThrough(planes[0], a, p[3], p[0]);
    planeThrough(planes[1], b, p[1], p[2]);
    planeThrough(planes[2], b, p[2], p[3]);
    planeThrough(planes[3], a, p[0], p[1]);
    planeThrough(planes[4], p[6], p[7], p[4]);
    planeThrough(planes[5], p[2], p[1], p[0]);
    for (float(&plane)[4] : planes) {
        float sum = plane[0] * plane[0];
        sum = albw_vfp_mla(sum, plane[1], plane[1]);
        sum = albw_vfp_mla(sum, plane[2], plane[2]);
        const float inv = 1.0f / std::sqrt(sum);
        for (float& v : plane)
            v = v * inv;
    }
}

namespace {

// The light's view of a flat picture (the floats at 0x0070B97C and 0x0070B990 to 0x0070B99C, as the static initializer
// 0x005A5A6C leaves them): its field of view, the two axes' scales and the two offsets.
constexpr uint32_t kLightFovy = 0x3F28E45B;
constexpr float kLightScale[2] = {0.5f, 0.5f}, kLightOffset[2] = {0.5f, 0.5f};

// How far from where it was the point 30 behind the camera is, and the second view's way back with it.
bool cameraStill(RenderSingleton& s) {
    float ahead[3];
    const float ez[3] = {0.0f, 0.0f, 1.0f};   // 0x007A9248
    vec3_scale(ahead, ez, 30.0f);                                                // 0x00115D70
    mtx34_transform_point_copy(ahead, s.stereoSets[0]->inverseView, ahead);   // 0x00115CA8
    const float dx = ahead[0] - s.m29E8[0], dy = ahead[1] - s.m29E8[1], dz = ahead[2] - s.m29E8[2];
    float sum = dx * dx;
    sum = albw_vfp_mla(sum, dy, dy);
    sum = albw_vfp_mla(sum, dz, dz);
    const float moved = std::sqrt(sum);
    const bool still = moved <= 0.5f;   // a NaN is not
    if (still) {
        const float least = albw_f32_from_bits(0x3DF5C28F);   // 0.12
        if (moved <= least)
            s.m29F4 = 2.0f;
        else if (moved >= 0.5f)
            s.m29F4 = 15.0f;
        else
            s.m29F4 = 13.0f * (moved - least) / albw_f32_from_bits(0x3EC28F5C) + 2.0f;   // 0.38
    }
    std::memcpy(s.m29E8, ahead, sizeof s.m29E8);
    return still;
}

// The lights' first view: the camera used, and a projection onto the picture 0x0070B97C describes.
void lightView(const RenderSingleton& s) {
    Object70BB18* const lights = Object70BB18::sInstance;
    if (!lights)
        originalFaults(0x0013204C, "no light singleton: its views read through null");
    float sine, cosine;
    albw_crt::game_sin_cos(albw_f32_from_bits(kLightFovy) * 0.5f * albw_f32_from_bits(0x4222F983), &sine, &cosine);   // 0x003E183C
    const float cot = 1.0f / (sine / cosine);
    const float across = cot / albw_f32_from_bits(0x3FD55555) * kLightScale[0];   // 5/3
    const float projection[12] = {across, 0, -kLightOffset[0], 0, 0, cot * kLightScale[1], -kLightOffset[1], 0, 0, 0, -1, 0};
    writeFirstView(lights->buffers, projection, s.stereoSets[0]->usedCamera().view, s.m2C10, s.m2C14);
}

}  // namespace

// 0x00131988 to 0x0013200C, which the original has four times over, for each answer of `ready` and `still`
// (the camera moved is always ready, so the fourth, for neither, never runs).
void RenderSingleton::stepInstances(bool ready, bool still) {
    const float* const view = stereoSets[0]->usedCamera().view;
    const float* const inverse = stereoSets[0]->inverseView;
    Holder2330F8* const holder = Holder2330F8::sInstance;
    sead::PtrArrayImpl& pool = poolA.array;
    poolB.array.ptrNum = 0;
    lockB->lock();
    for (int32_t i = 0; i < pool.ptrNum;) {
        PoolSlot* const slot = static_cast<PoolSlot*>(pool.ptrs[i]);
        if (!slot)
            originalFaults(!ready ? 0x00131DA8 : still ? 0x001319E4 : 0x00131BEC, "an instance listed with no slot: read through null");
        ModelInstance* const instance = slot->taken.instance;
        if (slot->taken.leaving || !instance) {
            if (instance)
                instance->poolSlot = nullptr;
            slot->next = poolA.freeHead;
            poolA.freeHead = slot;
            pool.erase(i, 1);   // 0x0048C320
            continue;
        }
        const bool visible = instance->choosePasses(m28CC) != 0;
        if (ready && visible && instance->shadowSlot >= 0 && !(instance->flags & 0x1000)) {
            const int32_t place = instance->shadowSlot;
            if (instance->flags & 0x2000000)
                still ? holder->placeSlot(instance, place) : holder->cullPlacedSlot(instance, place);
            else if (instance->flags & 0x4000000)
                still ? holder->placeShadowSlot(instance, place) : holder->cullPlacedShadowSlot(instance, place);
        }
        instance->prepareDraw(view, inverse, m2C18[5] == 0);
        ++i;
    }
    sead::PtrArrayImpl& items = poolB.array;
    for (sead::ListNode* n = lists[0].front(); n != lists[0].end(); n = n->next)
        if (items.ptrNum < items.ptrNumMax)
            items.ptrs[items.ptrNum++] = static_cast<sead::TListNode<DrawItem>*>(n)->data;
    lockB->unlock();
}

// 0x001312BC. FIX (A): with no singleton or no engine singleton the original reads or writes through null. The camera
// sets are there: the start (0x00132384) stops the program without them.
bool RenderSingleton::updateCameras(RenderSingleton* self, bool covered) {
    if (!EngineSingleton::sInstance)
        originalFaults(0x00131308, "no engine singleton: its +0x22 read through null");
    if (!self)
        originalFaults(0x00131328, "no render singleton: its +0x2C1D written through null");
    self->m2C18[5] = EngineSingleton::sInstance->m22;
    const bool drawn = !covered && !(self->m2C18[7] & 2);
    CameraSet* const sets[2][3] = {{self->stereoSets[0], self->stereoSets[1], self->stereoSets[2]},
                                   {self->cameraSets[0], self->cameraSets[1], self->cameraSets[2]}};
    for (CameraSet* const(&row)[3] : sets)
        for (int j = 0; j < 3; ++j) {
            if (j == 1 && !(self->m2C18[7] & 1))
                row[0]->copyTo(*row[1]);   // slot +0x14
            row[j]->calc();                // slot +0x10
        }
    const bool still = drawn && cameraStill(*self) && self->m2C18[3];
    StereoCameraSet& top = *self->stereoSets[0];
    const float* const left = top.projections[0].finishedMatrix();    // slot +0x20 with 1, 0x0057D5C4
    const float* const right = top.projections[1].finishedMatrix();   // with 0
    float leftInverse[12], rightInverse[12];
    mtx34_inverse(leftInverse, top.cameras[0].view);    // slot +0x18 with 1, 0x0011558C
    mtx34_inverse(rightInverse, top.cameras[1].view);   // with 0
    self->views[0].planeCount = 4;
    viewOfBothEyes(self->views[0], left, right, leftInverse, rightInverse, self->m2C10, self->m2C14);
    // The second from +0x29F4 further back along each camera's view.
    for (float* const m : {leftInverse, rightInverse}) {
        const float back[3] = {m[2], m[6], m[10]};
        float moved[3];
        vec3_scale(moved, back, self->m29F4);   // 0x00115D70
        for (int i = 0; i < 3; ++i)
            m[4 * i + 3] = m[4 * i + 3] + moved[i];
    }
    self->views[1].planeCount = 4;
    viewOfBothEyes(self->views[1], left, right, leftInverse, rightInverse, self->m2C10, self->m2C14);
    if (!drawn)
        return false;
    if (!self->m2C18[2])
        self->views[1].planeCount = 0;
    Holder2330F8* const holder = Holder2330F8::sInstance;
    if (!holder)
        originalFaults(0x00232D48, "no culling singleton: its count read through null");
    const bool ready = holder->begin(self->views[1], still);   // 0x00232D34
    self->culling->m8C = still;
    ++self->m28CC;
    self->stepInstances(ready, still);
    if (ready && still)
        holder->handOver();   // 0x00233828
    self->m2C18[3] = 1;
    lightView(*self);
    return true;
}

// 0x001312BC
void RenderSingleton::calc(RenderSingleton* self, bool covered) {
    const bool drawn = updateCameras(self, covered);
    const StereoCameraSet& top = *self->stereoSets[0];
    Object70BB18::calc(Object70BB18::sInstance, top.cameras[0].view, top.cameras[1].view);   // 0x0016AAAC
    if (!drawn)
        return;
    Holder50450C::calc(Holder50450C::sInstance);           // 0x00503F50
    PostEffectHolder::calc(PostEffectHolder::sInstance);   // 0x002709CC
}

// 0x0026EB74
uint32_t CameraSet::putFog(uint32_t at) {
    m524 = 0;
    const uint32_t bytes = m2CC[0] ? 0x220 : 0x10;
    uint32_t* const out = gpu::commandSpace(at, bytes / 4, 0x0026EBAC);
    out[0] = (m2CC[0] ? 5 : 0) | (m2CC[1] ? 1 : 0) << 16;
    out[1] = 0x000500E0;
    out[2] = m2CC[2] | uint32_t(m2CC[3]) << 8 | uint32_t(m2CC[4]) << 16;
    out[3] = 0x000F00E1;
    if (m2CC[0])
        std::memcpy(out + 4, cleared, sizeof cleared);   // 0x00110D44
    return at + bytes;
}

}  // namespace display
}  // namespace albw
