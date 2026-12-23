#include "mtx_math.h"

#include <cstring>
#include <cmath>

#include "../../crt/arm_float.h"
#include "../../crt/arm_mathf.h"
#include "../../crt/arm_arith.h"

namespace albw {

static void put_words(void* dst, const uint32_t* src, int n) { memcpy(dst, src, n * sizeof(uint32_t)); }

void mtx33_zero(float out[9]) { memset(out, 0, 9 * sizeof(float)); }                        // 0x00115570
void mtx34_zero(float out[12]) { memset(out, 0, 12 * sizeof(float)); }                      // 0x0011591C
void mtx44_zero(float out[16]) { memset(out, 0, 16 * sizeof(float)); }                      // 0x00115B14

void mtx34_identity(float out[12]) {   // 0x0011593C
    static const float rows[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    memcpy(out, rows, sizeof rows);
}

void mtx44_identity(float out[16]) {   // 0x00115B3C
    static const float rows[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    memcpy(out, rows, sizeof rows);
}

void mtx33_from_mtx34(float out[9], const float m[12]) {   // 0x001151D8
    uint32_t w[12];
    memcpy(w, m, sizeof w);
    const uint32_t r[9] = {w[0], w[1], w[2], w[4], w[5], w[6], w[8], w[9], w[10]};
    put_words(out, r, 9);
}

void mtx34_from_mtx33_translation(float out[12], const float m[9], const float t[3]) {   // 0x001151F8
    uint32_t a[9], b[3];
    memcpy(a, m, sizeof a);
    memcpy(b, t, sizeof b);
    const uint32_t r[12] = {a[0], a[1], a[2], b[0], a[3], a[4], a[5], b[1], a[6], a[7], a[8], b[2]};
    put_words(out, r, 12);
}

void mtx44_from_mtx34_row(float out[16], const float m[12], const float row[4]) {   // 0x00115234
    uint32_t r[16];
    memcpy(r, m, 12 * sizeof(uint32_t));
    memcpy(r + 12, row, 4 * sizeof(uint32_t));
    put_words(out, r, 16);
}

void mtx44_from_mtx33_translation_row(float out[16], const float m[9], const float t[3], const float row[4]) {   // 0x00115244
    uint32_t a[9], b[3], c[4];
    memcpy(a, m, sizeof a);
    memcpy(b, t, sizeof b);
    memcpy(c, row, sizeof c);
    const uint32_t r[16] = {a[0], a[1], a[2], b[0], a[3], a[4], a[5], b[1], a[6], a[7], a[8], b[2], c[0], c[1], c[2], c[3]};
    put_words(out, r, 16);
}

void mtx34_transpose_rotation(float out[12], const float m[12]) {   // 0x001158E0: the matrix is read as eleven words (the last unused)
    uint32_t w[11];
    memcpy(w, m, sizeof w);
    const uint32_t r[12] = {w[0], w[4], w[8], 0, w[1], w[5], w[9], 0, w[2], w[6], w[10], 0};
    put_words(out, r, 12);
}

void mtx44_transpose(float m[16]) {   // 0x00115A90
    uint32_t w[16];
    memcpy(w, m, sizeof w);
    const uint32_t stored[16] = {w[0], w[4], w[8], w[12], w[1], w[5], w[9], w[13], w[2], w[6], w[10], w[14], w[3], w[7], w[11], w[15]};
    // the original leaves the diagonal words where they are and writes the other twelve
    for (int i = 0; i < 16; i++) if (i % 5 != 0) memcpy(&m[i], &stored[i], 4);
}

void mtx34_to_shader_constants(uint32_t out[13], const float m[12], uint32_t word) {   // 0x001150CC
    uint32_t w[12];
    memcpy(w, m, sizeof w);
    const uint32_t r[13] = {w[3], word, w[2], w[1], w[0], w[7], w[6], w[5], w[4], w[11], w[10], w[9], w[8]};
    // the original stores them by offset: 0x04 first of all
    put_words(out, r, 13);
}

void mtx44_to_shader_constants(uint32_t out[17], const float m[16], uint32_t word) {   // 0x00115108
    uint32_t w[16];
    memcpy(w, m, sizeof w);
    const uint32_t r[17] = {w[3], word, w[2], w[1], w[0], w[7], w[6], w[5], w[4], w[11], w[10], w[9], w[8], w[15], w[14], w[13], w[12]};
    put_words(out, r, 17);
}

static void transform_point(float out[3], const float m[12], const float v[3]) {
    float t[12];
    memcpy(t, m, sizeof t);
    const float vx = v[0], vy = v[1], vz = v[2];
    float x = t[3], y = t[7], z = t[11];
    x = albw_vfp_mla(x, t[0], vx); y = albw_vfp_mla(y, t[4], vx); z = albw_vfp_mla(z, t[8], vx);
    x = albw_vfp_mla(x, t[1], vy); y = albw_vfp_mla(y, t[5], vy); z = albw_vfp_mla(z, t[9], vy);
    x = albw_vfp_mla(x, t[2], vz); y = albw_vfp_mla(y, t[6], vz); z = albw_vfp_mla(z, t[10], vz);
    out[0] = x; out[1] = y; out[2] = z;
}

void mtx34_transform_point(float out[3], const float m[12], const float v[3]) { transform_point(out, m, v); }        // 0x00115074
void mtx34_transform_point_copy(float out[3], const float m[12], const float v[3]) { transform_point(out, m, v); }   // 0x00115CA8

void mtx34_transform_vector(float out[3], const float m[12], const float v[3]) {   // 0x00115D18
    float t[12];
    memcpy(t, m, sizeof t);
    const float vx = v[0], vy = v[1], vz = v[2];
    float x = t[0] * vx, y = t[4] * vx, z = t[8] * vx;
    x = albw_vfp_mla(x, t[1], vy); y = albw_vfp_mla(y, t[5], vy); z = albw_vfp_mla(z, t[9], vy);
    x = albw_vfp_mla(x, t[2], vz); y = albw_vfp_mla(y, t[6], vz); z = albw_vfp_mla(z, t[10], vz);
    out[0] = x; out[1] = y; out[2] = z;
}

void mtx33_transform_vector(float out[3], const float m[9], const float v[3]) {   // 0x00115CE4
    float t[9];
    memcpy(t, m, sizeof t);
    const float vx = v[0], vy = v[1], vz = v[2];
    float x = t[0] * vx, y = t[3] * vx, z = t[6] * vx;
    x = albw_vfp_mla(x, t[1], vy); y = albw_vfp_mla(y, t[4], vy); z = albw_vfp_mla(z, t[7], vy);
    x = albw_vfp_mla(x, t[2], vz); y = albw_vfp_mla(y, t[5], vz); z = albw_vfp_mla(z, t[8], vz);
    out[0] = x; out[1] = y; out[2] = z;
}

void mtx22_multiply(float out[4], const float a[4], const float b[4]) {   // 0x00115268
    const float a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3], b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    float r0 = a0 * b0, r1 = a0 * b1, r2 = a2 * b0, r3 = a2 * b1;
    r0 = albw_vfp_mla(r0, a1, b2); r1 = albw_vfp_mla(r1, a1, b3); r2 = albw_vfp_mla(r2, a3, b2); r3 = albw_vfp_mla(r3, a3, b3);
    out[0] = r0; out[1] = r1; out[2] = r2; out[3] = r3;
}

void mtx33_multiply(float out[9], const float a[9], const float b[9]) {   // 0x0011549C
    float A[9], B[9];
    memcpy(A, a, sizeof A);
    memcpy(B, b, sizeof B);
    float r[9];
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) r[i * 3 + j] = B[j] * A[i * 3];                   // row i of a times row 0 of b
        for (int j = 0; j < 3; j++) r[i * 3 + j] = albw_vfp_mla(r[i * 3 + j], B[3 + j], A[i * 3 + 1]);
        for (int j = 0; j < 3; j++) r[i * 3 + j] = albw_vfp_mla(r[i * 3 + j], B[6 + j], A[i * 3 + 2]);
    }
    memcpy(out, r, sizeof r);
}

void mtx34_multiply(float out[12], const float a[12], const float b[12]) {   // 0x001157FC and its copy 0x00114E74
    float A[12], B[12];
    memcpy(A, a, sizeof A);
    memcpy(B, b, sizeof B);
    float r[12];
    for (int i = 0; i < 4 - 1; i++) {
        for (int j = 0; j < 3; j++) r[i * 4 + j] = B[j] * A[i * 4];
        r[i * 4 + 3] = albw_vfp_mla(A[i * 4 + 3], B[3], A[i * 4]);                        // the translation starts from a's own
        for (int j = 0; j < 4; j++) r[i * 4 + j] = albw_vfp_mla(r[i * 4 + j], B[4 + j], A[i * 4 + 1]);
        for (int j = 0; j < 4; j++) r[i * 4 + j] = albw_vfp_mla(r[i * 4 + j], B[8 + j], A[i * 4 + 2]);
    }
    memcpy(out, r, sizeof r);
}

void mtx44_multiply(float out[16], const float a[16], const float b[16]) {   // 0x00115960
    float A[16], B[16];
    memcpy(A, a, sizeof A);
    memcpy(B, b, sizeof B);
    float r[16];
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) r[i * 4 + j] = B[j] * A[i * 4];
        for (int j = 0; j < 4; j++) r[i * 4 + j] = albw_vfp_mla(r[i * 4 + j], B[4 + j], A[i * 4 + 1]);
        for (int j = 0; j < 4; j++) r[i * 4 + j] = albw_vfp_mla(r[i * 4 + j], B[8 + j], A[i * 4 + 2]);
        for (int j = 0; j < 4; j++) r[i * 4 + j] = albw_vfp_mla(r[i * 4 + j], B[12 + j], A[i * 4 + 3]);
    }
    memcpy(out, r, sizeof r);
}

void mtx33_mul_mtx34(float out[12], const float a_in[9], const float b_in[12]) {   // 0x00491F5C
    float a[9], b[12];
    memcpy(a, a_in, sizeof a);
    memcpy(b, b_in, sizeof b);
    float r[12];
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            float v = a[i * 3] * b[j];
            v = albw_vfp_mla(v, a[i * 3 + 1], b[4 + j]);
            v = albw_vfp_mla(v, a[i * 3 + 2], b[8 + j]);
            r[i * 4 + j] = v;
        }
    }
    memcpy(out, r, sizeof r);
}

void mtx34_mul_mtx33(float out[12], const float a_in[12], const float b_in[9]) {   // 0x00492078
    float a[12], b[9];
    memcpy(a, a_in, sizeof a);
    memcpy(b, b_in, sizeof b);
    float r[12];
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            float v = a[i * 4] * b[j];
            v = albw_vfp_mla(v, a[i * 4 + 1], b[3 + j]);
            v = albw_vfp_mla(v, a[i * 4 + 2], b[6 + j]);
            r[i * 4 + j] = v;
        }
        memcpy(&r[i * 4 + 3], &a[i * 4 + 3], sizeof(float));
    }
    memcpy(out, r, sizeof r);
}

void mtx44_mul_mtx34(float out[16], const float a_in[16], const float b_in[12]) {   // 0x00492604
    float a[16], b[12];
    memcpy(a, a_in, sizeof a);
    memcpy(b, b_in, sizeof b);
    float r[16];
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 3; j++) {
            float v = a[i * 4] * b[j];
            v = albw_vfp_mla(v, a[i * 4 + 1], b[4 + j]);
            v = albw_vfp_mla(v, a[i * 4 + 2], b[8 + j]);
            r[i * 4 + j] = v;
        }
        float sum_a = a[i * 4 + 1] * b[7];                       // the right column: two products, then the other two terms
        sum_a = albw_vfp_mla(sum_a, a[i * 4 + 2], b[11]);
        const float sum_b = albw_vfp_mla(a[i * 4 + 3], a[i * 4], b[3]);
        r[i * 4 + 3] = sum_a + sum_b;
    }
    memcpy(out, r, sizeof r);
}

// the 3x3 determinant as the original sums it: (m00 m11 m22 - m20 m11 m02) + (m01 m12 m20 - m10 m01 m22) + (m02 m10 m21 - m00 m21 m12)
static float det3(const float m[9]) {
    float t0 = (m[0] * m[4]) * m[8];
    float t1 = (m[1] * m[5]) * m[6];
    float t2 = (m[2] * m[3]) * m[7];
    t0 = albw_vfp_mls(t0, m[6] * m[4], m[2]);
    t1 = albw_vfp_mls(t1, m[3] * m[1], m[8]);
    t2 = albw_vfp_mls(t2, m[0] * m[7], m[5]);
    return (t0 + t1) + t2;
}

static bool is_zero_bits(float x) { return (albw_f32_bits(x) & 0x7FFFFFFFu) == 0; }

// the nine cofactors, in the order and with the roundings of the original's two forms
static void cofactors_a(const float m[9], float c[9]) {
    float s16 = m[4] * m[8], s17 = m[1] * m[8], s18 = m[1] * m[5], s19 = m[3] * m[8], s20 = m[0] * m[8], s21 = m[0] * m[5];
    float s9 = m[3] * m[7], s10 = m[0] * m[7], s11 = m[0] * m[4];
    s16 = albw_vfp_mls(s16, m[7], m[5]); s17 = albw_vfp_mls(s17, m[7], m[2]); s18 = albw_vfp_mls(s18, m[4], m[2]);
    s19 = albw_vfp_mls(s19, m[6], m[5]); s20 = albw_vfp_mls(s20, m[6], m[2]); s21 = albw_vfp_mls(s21, m[3], m[2]);
    s9 = albw_vfp_mls(s9, m[6], m[4]); s10 = albw_vfp_mls(s10, m[6], m[1]); s11 = albw_vfp_mls(s11, m[3], m[1]);
    c[0] = s16; c[1] = s17; c[2] = s18; c[3] = s19; c[4] = s20; c[5] = s21; c[6] = s9; c[7] = s10; c[8] = s11;
}

static void cofactors_b(const float m[9], float c[9]) {
    float s16 = m[4] * m[8], s17 = m[3] * m[8], s18 = m[3] * m[7], s19 = m[1] * m[8], s20 = m[0] * m[8], s21 = m[0] * m[7];
    float s9 = m[1] * m[5], s10 = m[0] * m[5], s11 = m[0] * m[4];
    s16 = albw_vfp_mls(s16, m[7], m[5]); s17 = albw_vfp_mls(s17, m[6], m[5]); s18 = albw_vfp_mls(s18, m[6], m[4]);
    s19 = albw_vfp_mls(s19, m[7], m[2]); s20 = albw_vfp_mls(s20, m[6], m[2]); s21 = albw_vfp_mls(s21, m[6], m[1]);
    s9 = albw_vfp_mls(s9, m[4], m[2]); s10 = albw_vfp_mls(s10, m[3], m[2]); s11 = albw_vfp_mls(s11, m[3], m[1]);
    c[0] = s16; c[1] = s17; c[2] = s18; c[3] = s19; c[4] = s20; c[5] = s21; c[6] = s9; c[7] = s10; c[8] = s11;
}

// c scaled by 1/det with the alternate signs the original's vnmul gives (the product rounded, then negated)
static void scaled_cofactors(const float c[9], float inv, float r[9]) {
    r[0] = c[0] * inv; r[1] = -(c[1] * inv); r[2] = c[2] * inv;
    r[3] = -(c[3] * inv); r[4] = c[4] * inv; r[5] = -(c[5] * inv);
    r[6] = c[6] * inv; r[7] = -(c[7] * inv); r[8] = c[8] * inv;
}

void mtx33_inverse(float out[9], const float in[9]) {   // 0x0011529C
    float m[9];
    memcpy(m, in, sizeof m);
    const float det = det3(m);
    if (is_zero_bits(det)) { static const float id[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; memcpy(out, id, sizeof id); return; }
    const float inv = 1.0f / det;
    float c[9], r[9];
    cofactors_a(m, c);
    scaled_cofactors(c, inv, r);
    memcpy(out, r, sizeof r);
}

void mtx33_inverse_transpose(float out[9], const float in[9]) {   // 0x001153A0
    float m[9];
    memcpy(m, in, sizeof m);
    const float det = det3(m);
    if (is_zero_bits(det)) { static const float id[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; memcpy(out, id, sizeof id); return; }
    const float inv = 1.0f / det;
    float c[9], r[9];
    cofactors_b(m, c);
    scaled_cofactors(c, inv, r);
    memcpy(out, r, sizeof r);
}

static void rotation_of(const float in[12], float m[9]) {
    m[0] = in[0]; m[1] = in[1]; m[2] = in[2];
    m[3] = in[4]; m[4] = in[5]; m[5] = in[6];
    m[6] = in[8]; m[7] = in[9]; m[8] = in[10];
}

// The inverse of a 3x4 whose rotation has the determinant `det` (not zero): the rotation's cofactors scaled, the translation
// carried through.
static void mtx34_inverse_of(float out[12], const float t[12], const float m[9], float det) {
    const float inv = 1.0f / det;
    float c[9], r[9];
    cofactors_a(m, c);
    scaled_cofactors(c, inv, r);
    const float tx = t[3], ty = t[7], tz = t[11];
    float o[12] = {r[0], r[1], r[2], 0, r[3], r[4], r[5], 0, r[6], r[7], r[8], 0};
    for (int i = 0; i < 3; i++) {   // translation: -(row . t), one term at a time
        float v = -(o[i * 4] * tx);
        v = albw_vfp_mls(v, o[i * 4 + 1], ty);
        v = albw_vfp_mls(v, o[i * 4 + 2], tz);
        o[i * 4 + 3] = v;
    }
    memcpy(out, o, sizeof o);
}

void mtx34_inverse(float out[12], const float in[12]) {   // 0x0011558C
    float t[12], m[9];
    memcpy(t, in, sizeof t);
    rotation_of(t, m);
    const float det = det3(m);
    if (is_zero_bits(det)) { mtx34_identity(out); return; }
    mtx34_inverse_of(out, t, m, det);
}

bool mtx34_try_inverse(float out[12], const float in[12]) {   // 0x00114F58
    float t[12], m[9];
    memcpy(t, in, sizeof t);
    rotation_of(t, m);
    const float det = det3(m);
    if (is_zero_bits(det)) return false;
    mtx34_inverse_of(out, t, m, det);
    return true;
}

void mtx34_inverse_transpose_rotation(float out[12], const float in[12]) {   // 0x001156D4
    float t[12], m[9];
    memcpy(t, in, sizeof t);
    rotation_of(t, m);
    const float det = det3(m);
    if (is_zero_bits(det)) { mtx34_identity(out); return; }
    const float inv = 1.0f / det;
    float c[9], r[9];
    cofactors_b(m, c);
    scaled_cofactors(c, inv, r);
    const float o[12] = {r[0], r[1], r[2], 0, r[3], r[4], r[5], 0, r[6], r[7], r[8], 0};
    memcpy(out, o, sizeof o);
}

void angle_table_pair(const SinCosTable& table, float* a_out, float* b_out, uint32_t angle) {   // 0x00115154
    const float fraction = (float)(angle & 0xFFFFFFu) * 5.9604644775390625e-08f;   // x 2^-24 (vcvt of the unsigned low 24 bits)
    const float* row = table.row[angle >> 24];
    float a = row[0], b = row[2];
    a = albw_vfp_mla(a, row[1], fraction);
    b = albw_vfp_mla(b, row[3], fraction);
    *a_out = a;
    *b_out = b;
}

float angle_table_tangent(const SinCosTable& table, uint32_t angle) {   // 0x00115194
    float s, c;
    angle_table_pair(table, &s, &c, angle);
    return s / c;
}

void quat_from_axis_angle(const SinCosTable& table, float out[4], const float axis[3], uint32_t angle) {   // 0x0048B5D4
    float s, c;
    angle_table_pair(table, &s, &c, angle >> 1);
    const float x = axis[0] * s, y = axis[1] * s, z = axis[2] * s;
    out[3] = c;
    out[2] = z;
    out[0] = x;
    out[1] = y;
}

// 0x0048B57C
void quat_from_axis_radians(float out[4], const float axis[3], float angle) {
    const float half = angle * 0.5f;
    const float c = albw_crt::cosf(half), s = albw_crt::sinf(half);
    const float x = axis[0] * s, y = axis[1] * s, z = axis[2] * s;
    out[0] = x;
    out[1] = y;
    out[2] = z;
    out[3] = c;
}

// 0x00491D78
void mtx34_from_srt(float out[12], const float scale[3], const float turn[3], const float move[3]) {
    const float sx = albw_crt::sinf(turn[0]), sy = albw_crt::sinf(turn[1]), sz = albw_crt::sinf(turn[2]);
    const float cx = albw_crt::cosf(turn[0]), cy = albw_crt::cosf(turn[1]), cz = albw_crt::cosf(turn[2]);
    const float cxsz = cx * sz, sxsz = sx * sz, sxsy = sx * sy, cysz = cy * sz, cxcz = cx * cz, cycz = cy * cz;
    const float sxcy = sx * cy, cxcy = cx * cy;
    const float r[9] = {cycz * scale[0], (sxsy * cz - cxsz) * scale[1], (sxsz + cxcz * sy) * scale[2],
                        cysz * scale[0], (cxcz + sxsy * sz) * scale[1], (sy * cxsz - sx * cz) * scale[2],
                        -(scale[0] * sy), sxcy * scale[1], cxcy * scale[2]};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j)
            out[4 * i + j] = r[3 * i + j];
        std::memcpy(&out[4 * i + 3], &move[i], 4);
    }
}

// 0x0068B134
void mtx34_from_scale(float out[12], const float scale[3], const float move[3]) {
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j)
            out[4 * i + j] = 0.0f;
        std::memcpy(&out[5 * i], &scale[i], 4);
        std::memcpy(&out[4 * i + 3], &move[i], 4);
    }
}

}  // namespace albw
