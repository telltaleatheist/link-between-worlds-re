#include "euler_angles.h"

#include <cstring>

#include "../../crt/arm_arith.h"

namespace albw {

namespace {

struct Trig {
    float sx, cx, sy, cy, sz, cz;
};

Trig trig_of(const SinCosTable& table, uint32_t ax, uint32_t ay, uint32_t az) {
    Trig t;
    angle_table_pair(table, &t.sx, &t.cx, ax);
    angle_table_pair(table, &t.sy, &t.cy, ay);
    angle_table_pair(table, &t.sz, &t.cz, az);
    return t;
}

// The pitch-y product, row by row (0x00491624's order of operations; 0x00491E80 and 0x0049216C do the same sums).
void pitch_y(const Trig& t, float m[9]) {
    const float cx_sz = t.cx * t.sz;
    const float cx_cz = t.cx * t.cz;
    const float sx_sy = t.sx * t.sy;
    m[0] = t.cy * t.cz;
    m[1] = albw_vfp_nmls(cx_sz, sx_sy, t.cz);              // sx*sy*cz - cx*sz
    m[2] = albw_vfp_mla(t.sx * t.sz, cx_cz, t.sy);         // sx*sz + cx*cz*sy
    m[3] = t.cy * t.sz;
    m[4] = albw_vfp_mla(cx_cz, sx_sy, t.sz);               // cx*cz + sx*sy*sz
    m[5] = albw_vfp_mls(t.sy * cx_sz, t.sx, t.cz);         // sy*(cx*sz) - sx*cz
    m[6] = -t.sy;
    m[7] = t.sx * t.cy;
    m[8] = t.cx * t.cy;
}

// The pitch-x product (0x00491338 and 0x00491A18).
void pitch_x(const Trig& t, float m[9]) {
    const float cy_cz = t.cy * t.cz;
    const float sy_cz = t.sy * t.cz;
    const float sy_sz = t.sy * t.sz;
    const float cy_sz = t.cy * t.sz;
    m[0] = albw_vfp_mla(cy_cz, t.sx, sy_sz);               // cy*cz + sx*(sy*sz)
    m[1] = albw_vfp_nmls(cy_sz, t.sx, sy_cz);              // sx*(sy*cz) - cy*sz
    m[2] = t.cx * t.sy;
    m[3] = t.cx * t.sz;
    m[4] = t.cx * t.cz;
    m[5] = -t.sx;
    m[6] = albw_vfp_nmls(sy_cz, t.sx, cy_sz);              // sx*(cy*sz) - sy*cz
    m[7] = albw_vfp_mla(sy_sz, t.sx, cy_cz);               // sy*sz + sx*(cy*cz)
    m[8] = t.cx * t.cy;
}

// A 3x3 laid into the left three columns of a 3x4.
void to_mtx34(const float m[9], float out[12]) {
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) out[r * 4 + c] = m[r * 3 + c];
}

void copy_translation(float out[12], const float translation[3]) {   // word moves: the bits stay as they are
    for (int r = 0; r < 3; r++) memcpy(&out[r * 4 + 3], &translation[r], 4);
}

}  // namespace

void mtx33_from_euler_pitch_y(const SinCosTable& table, float out[9], uint32_t ax, uint32_t ay, uint32_t az) {   // 0x00491624
    pitch_y(trig_of(table, ax, ay, az), out);
}

void mtx33_from_euler_pitch_x(const SinCosTable& table, float out[9], uint32_t ax, uint32_t ay, uint32_t az) {   // 0x00491338
    pitch_x(trig_of(table, ax, ay, az), out);
}

void mtx34_from_euler_pitch_y(const SinCosTable& table, float out[12], uint32_t ax, uint32_t ay, uint32_t az) {   // 0x00491E80
    float m[9];
    pitch_y(trig_of(table, ax, ay, az), m);
    to_mtx34(m, out);
    const float zero = 0.0f;
    for (int r = 0; r < 3; r++) out[r * 4 + 3] = zero;
}

void mtx34_from_euler_pitch_y_translation(const SinCosTable& table, float out[12], const uint32_t angles[3], const float translation[3]) {   // 0x0049216C
    float m[9];
    pitch_y(trig_of(table, angles[0], angles[1], angles[2]), m);
    to_mtx34(m, out);
    copy_translation(out, translation);
}

void mtx34_from_euler_pitch_x_translation(const SinCosTable& table, float out[12], const uint32_t angles[3], const float translation[3]) {   // 0x00491A18
    float m[9];
    pitch_x(trig_of(table, angles[0], angles[1], angles[2]), m);
    to_mtx34(m, out);
    copy_translation(out, translation);
}

}  // namespace albw
