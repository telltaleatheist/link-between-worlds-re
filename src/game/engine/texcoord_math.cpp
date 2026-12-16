#include "texcoord_math.h"

#include <cstring>

#include "../../crt/game_sine.h"

namespace albw {

namespace {

float rd(const uint8_t* p) { float f; memcpy(&f, p, 4); return f; }

}  // namespace

void texcoord_matrix(const uint8_t rec[24], float m[16]) {
    for (int i = 0; i < 16; i++) m[i] = 0.0f;
    m[0] = 1.0f; m[5] = 1.0f; m[10] = 1.0f; m[15] = 1.0f;    // the identity, which an unknown type keeps (the global at 0x007AF2D4)
    const float sx = rd(rec + 4), sy = rd(rec + 8);
    const float rot = rd(rec + 0xC);
    const float tx = rd(rec + 0x10), ty = rd(rec + 0x14);
    const uint8_t type = rec[1];
    float sn, cs;
    const float half = 0.5f;
    if (type == 0) {                                    // 0x003FA990
        albw_crt::game_sin_cos(rot * 40.743664f, &sn, &cs);
        const float s0 = sx * cs, s4 = sy * cs, s5 = sy * sn;
        float s3 = sn * half, s2 = sn * -half;
        s3 = s3 - cs * half;
        s2 = s2 - cs * half;
        const float a = (s3 + half) - tx, b = (s2 + half) - ty;
        m[0] = s0;
        m[1] = -(sx * sn);
        m[3] = a * sx;
        m[4] = s5;
        m[5] = s4;
        m[7] = b * sy;
    } else if (type == 1) {                             // 0x003FAA38
        albw_crt::game_sin_cos(rot * 40.743664f, &sn, &cs);
        const float s1 = sx * cs;
        float s2 = -(cs * tx);
        const float s3 = sy * cs;
        float s4 = sn * tx;
        s2 = s2 - sn * ty;
        const float s5 = sx * sn;
        const float s1c = -(sy * sn);
        s4 = s4 - cs * ty;
        m[0] = s1;
        m[1] = s5;
        m[3] = s2 * sx;
        m[4] = s1c;
        m[5] = s3;
        m[7] = s4 * sy;
    } else if (type == 2) {                             // 0x003FAAD0: here the record's +0x10 is read as the second value and +0x14 as the first
        const float t21 = tx, t20 = ty;
        albw_crt::game_sin_cos(rot * 40.743664f, &sn, &cs);
        float s5 = -t21;
        const float s1 = sx * cs, s2 = sy * sn;
        s5 = s5 - half;
        const float s4 = -(sx * sn), s6 = sx * sn, s0 = sy * cs, s3 = t20 - half;
        float s7 = s1 * s5;
        s5 = s2 * s5;
        s7 = s7 - s6 * s3;
        s5 = s5 + s0 * s3;
        m[0] = s1;
        m[1] = s4;
        m[3] = s7 + half;
        m[4] = s2;
        m[5] = s0;
        m[7] = s5 + half;
    }
}

bool texcoord_update(uint8_t* block, uint16_t dirty, uint8_t mode, bool* built) {
    static const uint16_t kUnitBit[3] = {0x1000, 0x2000, 0x4000};          // 0x006A8504
    static const uint16_t kMode[6] = {0x429, 0x69, 0xE1, 0x861, 0x4A1, 0xC21};   // 0x006A854E
    static const uint8_t kRows[3] = {3, 3, 2};                             // 0x006A855A
    static const uint8_t kBase[3] = {0, 3, 6};                             // 0x006A855D
    *built = false;
    // first check every unit can be done here
    for (int u = 0; u < 3; u++) {
        const uint8_t* rec = block + 0x94 + 24 * u;
        const uint8_t map = rec[2];
        const bool marked = rec[0] & 1;
        if (map == 1 || map == 3 || map == 4) return false;
        if (!marked && map == 5) return false;
    }
    if (mode > 5) return false;
    for (int u = 0; u < 3; u++) {
        uint8_t* rec = block + 0x94 + 24 * u;
        if (!(rec[0] & 1) && !(dirty & kUnitBit[u])) continue;
        rec[0] &= (uint8_t)~1;
        float m[16];
        texcoord_matrix(rec, m);
        const uint32_t parts = (kMode[mode] >> (4 * u)) & 7;
        for (int k = 0; k < 3; k++) {
            if (!(parts & (1u << k))) continue;
            for (int i = 0; i < kRows[k]; i++) memcpy(block + 16 * (kBase[k] + i), m + 4 * i, 16);
        }
        if (parts) *built = true;
    }
    return true;
}

}  // namespace albw
