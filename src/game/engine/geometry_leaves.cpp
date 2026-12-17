#include "geometry_leaves.h"

#include <cmath>

#include "../../crt/arm_arith.h"

namespace albw {

float segment_turn_xz(const float a[6], const float b[6]) {   // 0x005500C0
    const float dx = a[3] - a[0];
    const float dz = a[5] - a[2];
    const float step_z = b[5] - a[5];
    const float step_x = b[3] - a[3];
    return albw_vfp_mls(dx * step_z, dz, step_x);   // dx*step_z - dz*step_x
}

void box_from_center_size(float out[6], const float center[3], float size_x, float size_y, float size_z) {   // 0x0068B294
    const float cx = center[0], cy = center[1], cz = center[2];
    const float hx = size_x * 0.5f, hy = size_y * 0.5f, hz = size_z * 0.5f;
    out[0] = cx - hx;
    out[1] = cy - hy;
    out[2] = cz - hz;
    out[3] = cx + hx;
    out[4] = cy + hy;
    out[5] = cz + hz;
}

namespace {

// Writes the rotation about z for the direction (u, v) given by its squared length's root; the unit direction (0, 1) when the squared length is zero.
void write_z_rotation(float out[12], float u, float v, float length_squared) {
    float nu, nv;
    if (arm_fcmp(length_squared, 0.0f).eq()) {
        nu = 0.0f;
        nv = 1.0f;
    } else {
        const float inv = 1.0f / std::sqrt(length_squared);
        nu = u * inv;
        nv = v * inv;
    }
    out[0] = nv;
    out[1] = nu;
    out[2] = 0.0f;
    out[4] = -nu;
    out[5] = nv;
    out[6] = 0.0f;
    out[8] = 0.0f;
    out[9] = 0.0f;
    out[10] = 1.0f;
}

}  // namespace

void mtx34_z_rotation_of_column1(float out[12], const float m[12]) {   // 0x003FB540
    const float u = m[1], v = m[5];
    write_z_rotation(out, u, v, albw_vfp_mla(u * u, v, v));
}

void mtx34_z_rotation_of_product_column1(float out[12], const float a[12], const float b[12]) {   // 0x003FBC88
    float u = a[0] * b[1];
    u = albw_vfp_mla(u, a[1], b[5]);
    u = albw_vfp_mla(u, a[2], b[9]);
    float v = a[4] * b[1];
    v = albw_vfp_mla(v, a[5], b[5]);
    v = albw_vfp_mla(v, a[6], b[9]);
    write_z_rotation(out, u, v, albw_vfp_mla(u * u, v, v));
}

}  // namespace albw
