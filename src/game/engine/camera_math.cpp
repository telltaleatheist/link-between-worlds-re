#include "camera_math.h"

#include <cmath>
#include <cstring>

#include "../../crt/arm_float.h"
#include "../../crt/arm_arith.h"
#include "../../crt/arm_mul_fz.h"
#include "vec_math.h"

namespace albw {

void mtx34_look_at(float out[12], const float pos_in[3], const float up_in[3], const float target_in[3]) {   // 0x003E1B2C
    const float px = pos_in[0], py = pos_in[1], pz = pos_in[2];
    const float tx = target_in[0], ty = target_in[1], tz = target_in[2];
    const float ux = up_in[0], uy = up_in[1], uz = up_in[2];
    // the z axis points from the target back at the camera
    const float dx = px - tx, dy = py - ty, dz = pz - tz;
    float len2 = dx * dx;
    len2 = albw_vfp_mla(len2, dy, dy);
    len2 = albw_vfp_mla(len2, dz, dz);
    const float inv_z = 1.0f / std::sqrt(len2);
    const float zz = dz * inv_z, zy = dy * inv_z, zx = dx * inv_z;
    // the x axis is up x z, made unit length
    float cx = uy * zz, cz = ux * zy, cy = uz * zx;
    cx = albw_vfp_mls(cx, uz, zy);
    cz = albw_vfp_mls(cz, uy, zx);
    cy = albw_vfp_mls(cy, ux, zz);
    float xlen2 = cx * cx;
    xlen2 = albw_vfp_mla(xlen2, cy, cy);
    xlen2 = albw_vfp_mla(xlen2, cz, cz);
    const float inv_x = 1.0f / std::sqrt(xlen2);
    const float xz = cz * inv_x, xx = cx * inv_x, xy = cy * inv_x;
    float tz_row = px * zx;                      // the camera position on the z axis
    tz_row = albw_vfp_mla(tz_row, py, zy);
    // the y axis is z x x
    float yx = zy * xz, yy = zz * xx, yz = zx * xy;
    float tx_row = px * xx;
    tz_row = albw_vfp_mla(tz_row, pz, zz);
    yx = albw_vfp_mls(yx, zz, xy);
    yy = albw_vfp_mls(yy, zx, xz);
    yz = albw_vfp_mls(yz, zy, xx);
    tx_row = albw_vfp_mla(tx_row, py, xy);
    float ty_row = px * yx;
    tx_row = albw_vfp_mla(tx_row, pz, xz);
    ty_row = albw_vfp_mla(ty_row, py, yy);
    ty_row = albw_vfp_mla(ty_row, pz, yz);
    const float o[12] = {xx, xy, xz, -tx_row, yx, yy, yz, -ty_row, zx, zy, zz, -tz_row};
    memcpy(out, o, sizeof o);
}

static void frustum(float out[16], float l, float r, float b, float t, float n, float f) {
    const float one = 1.0f, two = 2.0f;
    const float rml = r - l, rpl = r + l, tmb = t - b, tpb = t + b, fmn = f - n;
    const float nf = f * n;
    const float n2 = n * two;
    const float inv_w = one / rml, inv_h = one / tmb, inv_d = one / fmn;
    const float c0 = n2 * inv_w, c2 = rpl * inv_w;
    const float c5 = n2 * inv_h, c6 = tpb * inv_h;
    const float c11 = albw_f32_mul_fz(nf, inv_d), c10 = albw_f32_mul_fz(f, inv_d);   // flush-to-zero before rounding, as the VFP (arm_mul_fz.h)
    const float o[16] = {c0, 0, c2, 0, 0, c5, c6, 0, 0, 0, c10, c11, 0, 0, -1.0f, 0};
    for (int i = 0; i < 16; i++) out[i] = albw_f32_canon(o[i]);   // a NaN is the VFP's default NaN, whatever the host makes of one (arm_float.h)
}

void mtx44_frustum(float out[16], float l, float r, float b, float t, float n, float f) { frustum(out, l, r, b, t, n, f); }   // 0x003E1E9C

void mtx44_frustum_oriented(float out[16], uint32_t mode, float l, float r, float b, float t, float n, float f) {   // 0x003E18CC
    frustum(out, l, r, b, t, n, f);
    quad8_orient(out, mode);
}

void quad8_orient(float m[8], uint32_t mode) {   // 0x003E1A70
    uint32_t w[8];
    memcpy(w, m, sizeof w);
    const uint32_t sign = 0x80000000u;
    uint32_t o[8];
    if (mode == 0 || mode == 4) return;
    if (mode == 2) {
        for (int i = 0; i < 8; i++) o[i] = w[i] ^ sign;
    } else if (mode == 3) {
        const uint32_t r[8] = {w[4] ^ sign, w[5] ^ sign, w[6] ^ sign, w[7] ^ sign, w[0], w[1], w[2], w[3]};
        memcpy(o, r, sizeof o);
    } else {
        const uint32_t r[8] = {w[4], w[5], w[6], w[7], w[0] ^ sign, w[1] ^ sign, w[2] ^ sign, w[3] ^ sign};
        memcpy(o, r, sizeof o);
    }
    memcpy(m, o, sizeof o);
}

// The quaternion of a rotation from its diagonal (a, e, i) and the off-diagonal elements the original names m1, m2, m4, m6, m8, m9 in
// the 3x4 layout: the trace case when the trace is positive, else the case of the largest diagonal element.
static void quat_from_rotation(float q[4], float a, float e, float i, float m1, float m2, float m4, float m6, float m8, float m9) {
    const float zero = 0.0f, one = 1.0f, half = 0.5f;
    const float ae = a + e;
    const float trace = ae + i;
    float x, y, z, w;
    if (!arm_fcmp(trace, zero).le()) {
        const float s = std::sqrt(trace + one);
        w = s * half;
        const float inv = half / s;
        x = (m9 - m6) * inv; y = (m2 - m8) * inv; z = (m4 - m1) * inv;
    } else {
        int axis;   // 0 x, 1 y, 2 z: the largest diagonal element
        if (!arm_fcmp(e, a).le()) axis = arm_fcmp(i, e).gt() ? 2 : 1;
        else axis = arm_fcmp(i, a).gt() ? 2 : 0;
        float d;
        if (axis == 1) d = e - (i + a);
        else if (axis == 0) d = a - (e + i);
        else d = i - ae;
        float s = std::sqrt(d + one);
        const float big = s * half;
        if (!arm_fcmp(s, zero).eq()) s = half / s;
        if (axis == 1) { y = big; w = (m2 - m8) * s; z = (m6 + m9) * s; x = (m4 + m1) * s; }
        else if (axis == 0) { x = big; y = (m1 + m4) * s; z = (m2 + m8) * s; w = (m9 - m6) * s; }
        else { z = big; w = (m4 - m1) * s; x = (m8 + m2) * s; y = (m9 + m6) * s; }
    }
    q[0] = x; q[1] = y; q[2] = z; q[3] = w;
}

void mtx34_to_quat(float q[4], const float m_in[12]) {   // 0x003E1C24
    float m[12];
    memcpy(m, m_in, sizeof m);
    quat_from_rotation(q, m[0], m[5], m[10], m[1], m[2], m[4], m[6], m[8], m[9]);
}

void mtx34_to_quat_copy(float q[4], const float m_in[12]) {   // 0x00491C08
    float m[12];
    memcpy(m, m_in, sizeof m);
    quat_from_rotation(q, m[0], m[5], m[10], m[1], m[2], m[4], m[6], m[8], m[9]);
}

void mtx33_to_quat(float q[4], const float m_in[9]) {   // 0x004914B4
    float m[9];
    memcpy(m, m_in, sizeof m);
    quat_from_rotation(q, m[0], m[4], m[8], m[1], m[2], m[3], m[5], m[6], m[7]);
}

void quat_multiply(float out[4], const float a_in[4], const float b_in[4]) {   // 0x0048B620
    const float ax = a_in[0], ay = a_in[1], az = a_in[2], aw = a_in[3];
    const float bx = b_in[0], by = b_in[1], bz = b_in[2], bw = b_in[3];
    float x = aw * bx, y = aw * by, z = aw * bz, w = aw * bw;
    x = albw_vfp_mla(x, ax, bw); y = albw_vfp_mls(y, ax, bz); z = albw_vfp_mla(z, ax, by); w = albw_vfp_mls(w, ax, bx);
    x = albw_vfp_mla(x, ay, bz); y = albw_vfp_mla(y, ay, bw); z = albw_vfp_mls(z, ay, bx); w = albw_vfp_mls(w, ay, by);
    x = albw_vfp_mls(x, az, by); y = albw_vfp_mla(y, az, bx); z = albw_vfp_mla(z, az, bw); w = albw_vfp_mls(w, az, bz);
    out[0] = x; out[1] = y; out[2] = z; out[3] = w;
}

void mtx34_scale_columns(float m[12], float sx, float sy, float sz) {   // 0x004918CC
    float t[11];
    memcpy(t, m, sizeof t);
    m[0] = t[0] * sx; m[1] = t[1] * sy; m[2] = t[2] * sz;
    m[4] = t[4] * sx; m[5] = t[5] * sy; m[6] = t[6] * sz;
    m[8] = t[8] * sx; m[9] = t[9] * sy; m[10] = t[10] * sz;
}

void mtx34_copy(float out[12], const float in[12]) {   // 0x001119F4
    if (in == out) return;
    uint32_t w[12];
    memcpy(w, in, sizeof w);
    memcpy(out, w, sizeof w);
}

void quat_to_mtx33(float out[9], const float q[4]) {   // 0x00491404
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float two = 2.0f, one = 1.0f;
    const float xx = x * x, xy = x * y, xz = x * z, yz = y * z, yy = y * y, zz = z * z, wz = w * z, wy = w * y, wx = w * x;
    const float one_xx = albw_vfp_mls(one, two, xx);
    const float c2xy = xy * two, c2xz = xz * two, c2yz = yz * two;
    float r0 = albw_vfp_mls(albw_vfp_mls(one, two, yy), two, zz);
    float r1 = albw_vfp_mls(c2xy, two, wz);
    float r2 = albw_vfp_mla(c2xz, two, wy);
    float r3 = albw_vfp_mla(c2xy, two, wz);
    float r4 = albw_vfp_mls(one_xx, two, zz);
    float r5 = albw_vfp_mls(c2yz, two, wx);
    float r6 = albw_vfp_mls(c2xz, two, wy);
    float r7 = albw_vfp_mla(c2yz, two, wx);
    float r8 = albw_vfp_mls(one_xx, two, yy);
    const float o[9] = {r0, r1, r2, r3, r4, r5, r6, r7, r8};
    memcpy(out, o, sizeof o);
}

bool quat_between(float out[4], const float from[3], const float to[3]) {   // 0x00115B68
    const float x = from[0], y = from[1], z = from[2], tx = to[0], ty = to[1], tz = to[2];
    const float near = albw_vfp_mla(albw_vfp_mla(albw_vfp_mla(1.0f, x, tx), y, ty), z, tz);
    const float cross[3] = {albw_vfp_mls(y * tz, z, ty), albw_vfp_mls(z * tx, x, tz), albw_vfp_mls(x * ty, y, tx)};
    if (arm_fcmp(1.1920929e-07f, near).ge()) {
        out[0] = out[1] = out[2] = 0.0f;
        out[3] = 1.0f;
        return false;
    }
    const float twice = sqrtf(near * 2.0f);   // twice the cosine of half the turn
    const float per = 1.0f / twice;
    out[0] = cross[0] * per;
    out[1] = cross[1] * per;
    out[2] = cross[2] * per;
    out[3] = twice * 0.5f;
    return true;
}

void quat_to_mtx34(float out[12], const float q[4]) {   // 0x00491B3C
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float two = 2.0f, one = 1.0f, zero = 0.0f;
    const float xy = x * y, xz = x * z, xx = x * x, yz = y * z, yy = y * y, wy = w * y, wz = w * z, zz = z * z, wx = w * x;
    const float c2xy = xy * two, c2xz = xz * two, c2yz = yz * two;
    const float one_xx = albw_vfp_mls(one, two, xx);
    const float r0 = albw_vfp_mls(albw_vfp_mls(one, two, yy), two, zz);
    const float r1 = albw_vfp_mls(c2xy, two, wz);
    const float r2 = albw_vfp_mla(c2xz, two, wy);
    const float r4 = albw_vfp_mla(c2xy, two, wz);
    const float r5 = albw_vfp_mls(one_xx, two, zz);
    const float r6 = albw_vfp_mls(c2yz, two, wx);
    const float r8 = albw_vfp_mls(c2xz, two, wy);
    const float r9 = albw_vfp_mla(c2yz, two, wx);
    const float r10 = albw_vfp_mls(one_xx, two, yy);
    const float o[12] = {r0, r1, r2, zero, r4, r5, r6, zero, r8, r9, r10, zero};
    memcpy(out, o, sizeof o);
}

float point_segment_distance2(const float p[2], const float seg[4], float* t_out) {   // 0x0049EEDC
    const float ax = seg[0], ay = seg[1], bx = seg[2], by = seg[3];
    const float px = p[0], py = p[1];
    const float dx = bx - ax, apx = px - ax, dy = by - ay, apy = py - ay;
    const float zero = 0.0f, one = 1.0f;
    float dot = apx * dx;
    dot = albw_vfp_mla(dot, apy, dy);
    float cx = ax, cy = ay, t = zero;
    if (!arm_fcmp(dot, zero).ls()) {
        float len2 = dx * dx;
        len2 = albw_vfp_mla(len2, dy, dy);
        if (arm_fcmp(dot, len2).lt()) {
            t = dot / len2;
            cx = albw_vfp_mla(ax, dx, t);
            cy = albw_vfp_mla(ay, dy, t);
        } else {
            cx = bx; cy = by; t = one;
        }
    }
    if (t_out) *t_out = t;
    const float ex = cx - px, ey = cy - py;
    float d2 = ex * ex;
    d2 = albw_vfp_mla(d2, ey, ey);
    return d2;
}

// 0x0042CF00
bool ray_meets_plane(const float plane[4], const float start[3], const float direction[3], float most, PlaneHit* hit) {
    constexpr int32_t kNone = 0x34000000;   // 2^-23, its bits compared
    const auto along = [plane](const float v[3]) {
        return albw_vfp_mla(albw_vfp_mla(v[0] * plane[0], v[1], plane[1]), v[2], plane[2]);
    };
    const auto size = [](float v) { return v > 0.0f ? v : -v; };
    float point[3] = {start[0], start[1], start[2]};
    const float rate = along(direction);
    if (albw_f32_bits_s(size(rate)) < kNone) {
        if (albw_f32_bits_s(size(along(start)) - plane[3]) >= kNone)
            return false;
    } else {
        const float t = (plane[3] - along(start)) / rate;
        if (t < 0.0f || t > most)
            return false;
        float way[3];
        vec3_scale(way, direction, t);
        vec3_add(point, start, way);
    }
    if (hit) {
        hit->m1C = 0.0f;
        for (int k = 0; k < 3; ++k) {
            hit->normal[k] = plane[k];
            hit->point[k] = point[k];
        }
    }
    return true;
}

}  // namespace albw
