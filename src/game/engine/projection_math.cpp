#include "projection_math.h"

#include <cstring>

#include "../../crt/arm_arith.h"
#include "../../crt/arm_mul_fz.h"

namespace albw {

namespace {
float field(const uint8_t* o, int off) { float f; memcpy(&f, o + off, 4); return f; }
// The matrix as the VFP leaves it: a NaN is its default NaN, whatever sign and payload the host gives one (arm_float.h).
void store_matrix(float out[16], const float m[16]) {
    for (int i = 0; i < 16; i++) out[i] = albw_f32_canon(m[i]);
}
}  // namespace

void mtx44_swap_first_rows(float m[16]) {   // 0x0049AFD0
    float t[8];
    memcpy(t, m, sizeof t);
    memcpy(m + 4, t, 16);
    memcpy(m, t + 4, 16);
}

void projection_perspective_matrix(const uint8_t* o, float out[16]) {   // 0x0057F6C0
    const float near_ = field(o, 0x94), far_ = field(o, 0x98), tan_half = field(o, 0xa8), aspect = field(o, 0xac), shift_x = field(o, 0xb0),
                shift_y = field(o, 0xb4);
    const float two = 2.0f, half = 0.5f, one = 1.0f, zero = 0.0f;
    float h = near_ * tan_half;
    h = h * two;
    float w = h * aspect;
    const float sx = shift_x * w;
    w = w * half;
    const float left = sx - w, right = w + sx;
    const float sy = shift_y * h;
    h = h * half;
    const float rml = right - left, rpl = right + left;
    const float inv_w = one / rml;
    const float top = h + sy, bottom = sy - h;
    float c0 = inv_w * two;
    const float c2 = rpl * inv_w;
    const float tmb = top - bottom;
    c0 = near_ * c0;
    const float inv_h = one / tmb;
    float c5 = inv_h * two;
    c5 = near_ * c5;
    const float tpb = top + bottom;
    const float c6 = tpb * inv_h;
    const float fmn = far_ - near_;
    const float inv_d = one / fmn;
    const float c10 = -albw_f32_mul_fz(far_, inv_d);   // flush-to-zero before rounding, as the VFP (arm_mul_fz.h)
    const float fn = far_ * near_;
    const float c11 = -albw_f32_mul_fz(fn, inv_d);
    const float o16[16] = {c0, zero, c2, zero, zero, c5, c6, zero, zero, zero, c10, c11, zero, zero, -1.0f, zero};
    store_matrix(out, o16);
}

void projection_frustum_matrix(const uint8_t* o, float out[16]) {   // 0x0057EFC0
    const float near_ = field(o, 0x94), far_ = field(o, 0x98), c_ = field(o, 0x9c), d_ = field(o, 0xa0), a_ = field(o, 0xa4), b_ = field(o, 0xa8);
    const float one = 1.0f, two = 2.0f, zero = 0.0f;
    const float bma = b_ - a_;
    const float inv_x = one / bma;
    float c0 = inv_x * two;
    c0 = near_ * c0;
    const float apb = a_ + b_;
    const float c2 = apb * inv_x;
    const float cmd = c_ - d_;
    const float inv_y = one / cmd;
    float c5 = inv_y * two;
    c5 = near_ * c5;
    const float cpd = c_ + d_;
    const float c6 = cpd * inv_y;
    const float fmn = far_ - near_;
    const float inv_d = one / fmn;
    const float c10 = -albw_f32_mul_fz(far_, inv_d);   // flush-to-zero before rounding, as the VFP (arm_mul_fz.h)
    const float fn = far_ * near_;
    const float c11 = -albw_f32_mul_fz(fn, inv_d);
    const float o16[16] = {c0, zero, c2, zero, zero, c5, c6, zero, zero, zero, c10, c11, zero, zero, -1.0f, zero};
    store_matrix(out, o16);
}

void projection_ortho_matrix(const uint8_t* o, float out[16]) {   // 0x0057EAFC
    const float near_ = field(o, 0x94), far_ = field(o, 0x98), c_ = field(o, 0x9c), d_ = field(o, 0xa0), a_ = field(o, 0xa4), b_ = field(o, 0xa8);
    const float half = 0.5f, one = 1.0f, zero = 0.0f;
    const float apb = a_ + b_;
    const float cpd = c_ + d_;
    const float m03_num = -(apb * half);
    const float bma = b_ - a_;
    const float c_half = -(cpd * half);   // negated after the product: -(c + d) / 2
    const float half_w = bma * half;
    const float c0 = one / half_w;
    const float c3 = m03_num / half_w;
    float cmd = c_ - d_;
    cmd = cmd * half;
    const float c5 = one / cmd;
    const float c7 = c_half / cmd;
    const float fmn = far_ - near_;
    const float inv_d = one / fmn;
    const float c10 = -inv_d;
    const float c11 = -(near_ * inv_d);
    const float o16[16] = {c0, zero, zero, c3, zero, c5, zero, c7, zero, zero, c10, c11, zero, zero, zero, one};
    store_matrix(out, o16);
}

void projection_finish_matrix(const uint8_t* o, float out[16], const float base[16], uint32_t pivot) {   // 0x0057D3E0
    memcpy(out, base, 16 * sizeof(float));
    const uint32_t sign = 0x80000000u;
    auto neg = [&](int i) { uint32_t w; memcpy(&w, out + i, 4); w ^= sign; memcpy(out + i, &w, 4); };
    auto neg_row = [&](int r) { for (int k = 0; k < 4; k++) neg(4 * r + k); };
    switch (pivot) {
        case 1: neg_row(0); mtx44_swap_first_rows(out); break;
        case 2: neg_row(1); mtx44_swap_first_rows(out); break;
        case 3: neg_row(0); neg_row(1); break;
        case 4: neg_row(0); break;
        case 5: neg_row(1); break;
        default: break;
    }
    const float p8c = field(o, 0x8c), p90 = field(o, 0x90);
    out[8] = out[8] * p8c;
    out[9] = out[9] * p8c;
    float m10 = albw_vfp_mla(out[10], out[14], p90);
    out[10] = m10 * p8c;
    float m11 = out[11] * p8c;
    out[11] = albw_vfp_mla(m11, out[15], p90);
}

}  // namespace albw
