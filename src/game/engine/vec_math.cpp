#include "vec_math.h"

#include <cmath>

#include "../../crt/arm_arith.h"

namespace albw {

float vec2_normalize(float v[2]) {   // 0x00115C14
    const float x = v[0], y = v[1];
    const float len = std::sqrt(albw_vfp_mla(x * x, y, y));
    if (arm_fcmp(len, 0.0f).le()) return len;   // vcmpe, ble
    const float inv = 1.0f / len;
    v[0] = x * inv;
    v[1] = y * inv;
    return len;
}

float vec3_normalize(float v[3]) {   // 0x00115DC8
    const float x = v[0], y = v[1], z = v[2];
    float sum = x * x;
    sum = albw_vfp_mla(sum, y, y);
    sum = albw_vfp_mla(sum, z, z);
    const float len = std::sqrt(sum);
    if (arm_fcmp(len, 0.0f).le()) return len;
    const float inv = 1.0f / len;
    v[0] = x * inv;
    v[1] = y * inv;
    v[2] = z * inv;
    return len;
}

void vec3_add(float out[3], const float a[3], const float b[3]) {   // 0x00115C54
    const float x = a[0] + b[0], y = a[1] + b[1], z = a[2] + b[2];
    out[0] = x; out[1] = y; out[2] = z;
}

void vec3_sub(float out[3], const float a[3], const float b[3]) {   // 0x00115C70
    const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    out[0] = x; out[1] = y; out[2] = z;
}

void vec3_mul(float out[3], const float a[3], const float b[3]) {   // 0x00115C8C
    const float x = a[0] * b[0], y = a[1] * b[1], z = a[2] * b[2];
    out[0] = x; out[1] = y; out[2] = z;
}

void vec3_div(float out[3], const float a[3], const float b[3]) {   // 0x00115D54
    const float x = a[0] / b[0], y = a[1] / b[1], z = a[2] / b[2];
    out[0] = x; out[1] = y; out[2] = z;
}

void vec3_scale(float out[3], const float v[3], float s) {   // 0x00115D70
    const float x = v[0] * s, y = v[1] * s, z = v[2] * s;
    out[0] = x; out[1] = y; out[2] = z;
}

void vec3_scale_by_reciprocal(float out[3], const float v[3], float s) {   // 0x00115D88
    const float inv = 1.0f / s;
    const float x = v[0] * inv, y = v[1] * inv, z = v[2] * inv;
    out[0] = x; out[1] = y; out[2] = z;
}

void vec3_scale_add(float out[3], const float v[3], float s, const float a[3]) {   // 0x00115DAC
    const float x = albw_vfp_mla(a[0], v[0], s), y = albw_vfp_mla(a[1], v[1], s), z = albw_vfp_mla(a[2], v[2], s);
    out[0] = x; out[1] = y; out[2] = z;
}

void vec3_cross(float out[3], const float a[3], const float b[3]) {   // 0x00115E10
    const float x = albw_vfp_mls(a[1] * b[2], a[2], b[1]);
    const float y = albw_vfp_mls(a[2] * b[0], a[0], b[2]);
    const float z = albw_vfp_mls(a[0] * b[1], a[1], b[0]);
    out[0] = x; out[1] = y; out[2] = z;
}

}  // namespace albw
