// The game's own sine and cosine, as its Euler-angle routine computes them (USA 003E1F40, the table at 006A6D54).
//
// Angles are in table units: 256 to a turn (the callers multiply radians by 0x4222F983, 40.743664f). Each of the three angles
// is made positive, reduced below 65536 by repeated subtraction, split into a whole index (low 8 bits) and a fraction, and
// each of sin and cos is the table's value plus the fraction times the table's slope. The table holds 256 rows of
// {sin, cos, next sin - sin, next cos - cos}; it is computable, bit for bit, from the rows' own definition (docs/animations.md),
// so nothing is read from the game. Multiplies and adds round separately, as the VFP's chained multiply-add does: build with
// -ffp-contract=off.
#ifndef ALBW_CRT_GAME_SINE_H
#define ALBW_CRT_GAME_SINE_H

#include <cmath>
#include <cstdint>
#include <cstring>

namespace albw_crt {

struct GameSineRow { float sin, cos, dsin, dcos; };

// The row for index i of 256: sin and cos of i/256 of a turn, rounded to float; the slopes are the double difference to the
// next row, rounded once. A quarter turn is exact (0 and 1), as the game's table has it.
inline void game_sine_quarter(int i, double* s, double* c) {
    const int q = (i / 64) & 3;
    if (i % 64 == 0) {
        static const double S[4] = {0, 1, 0, -1}, C[4] = {1, 0, -1, 0};
        *s = S[q]; *c = C[q];
        return;
    }
    const double a = 2.0 * 3.14159265358979323846 * (double)i / 256.0;
    *s = std::sin(a); *c = std::cos(a);
}
inline void game_sine_table(GameSineRow rows[256]) {
    for (int i = 0; i < 256; i++) {
        double s, c, s1, c1;
        game_sine_quarter(i, &s, &c);
        game_sine_quarter(i + 1, &s1, &c1);
        rows[i].sin = (float)s; rows[i].cos = (float)c; rows[i].dsin = (float)(s1 - s); rows[i].dcos = (float)(c1 - c);
    }
}
inline const GameSineRow* game_sine_rows() {
    static GameSineRow rows[256];
    static bool made = false;
    if (!made) { game_sine_table(rows); made = true; }
    return rows;
}

// One angle's sine and cosine (the first half of 003E1F40's work per angle).
inline void game_sin_cos(float units, float* sn, float* cs) {
    const GameSineRow* t = game_sine_rows();
    const bool negative = units < 0.0f;                  // a NaN is not negative
    float a = std::fabs(units);
    uint32_t bits;
    memcpy(&bits, &a, 4);
    // FIX (A): the game subtracts 65536 until the value is below it, which never ends for infinity or a value too large for the
    // subtraction to change; here a value that does not come down in 2^20 steps reads as 0, as does a NaN.
    int guard = 0;
    while ((int32_t)bits >= 0x47800000) {
        a = a - 65536.0f;
        memcpy(&bits, &a, 4);
        if (++guard > (1 << 20)) { a = 0.0f; break; }
    }
    if (a != a) a = 0.0f;
    const uint32_t whole = (uint32_t)a & 0xFFFFu;       // the conversion truncates; a is below 65536 here
    const float frac = a - (float)whole;
    const GameSineRow& r = t[whole & 0xFF];
    const float ps = frac * r.dsin, pc = frac * r.dcos;
    const float s = r.sin + ps, c = r.cos + pc;
    *sn = negative ? -s : s;
    *cs = c;
}

// The rotation matrix of 003E1F40: m is 3x4 row major (twelve floats), R = Rz * Ry * Rx for angles x, y, z in table units.
// With `zero_translation` set the translation column is zeroed (the function's second argument); else it is left alone.
inline void game_euler_matrix(float x, float y, float z, bool zero_translation, float m[12]) {
    float sA, cA, sB, cB, sC, cC;
    game_sin_cos(x, &sA, &cA);
    game_sin_cos(y, &sB, &cB);
    game_sin_cos(z, &sC, &cC);
    const float a_cC = sA * cC, c_cC = cA * cC, c_sC = cA * sC, a_sC = sA * sC;
    m[0] = cC * cB;
    m[8] = -sB;
    m[4] = sC * cB;
    float p;
    p = a_cC * sB; m[1] = -c_sC + p;
    p = c_sC * sB; m[6] = -a_cC + p;
    p = c_cC * sB; m[2] = a_sC + p;
    p = a_sC * sB; m[5] = c_cC + p;
    m[9] = sA * cB;
    m[10] = cA * cB;
    if (zero_translation) { m[3] = 0; m[7] = 0; m[11] = 0; }
}

// The rotation matrix of a quaternion (x, y, z, w), as 003E1DC8 builds it: normalized by 2 / |q|^2 inside, 3x4 row major, with the
// translation column zeroed when `zero_translation` is set and left alone otherwise.
inline void game_quat_matrix(const float q[4], bool zero_translation, float m[12]) {
    const float a = q[0], b = q[1], c = q[2], d = q[3];
    float n = a * a;
    float t = b * b; n = n + t;
    t = c * c; n = n + t;
    t = d * d; n = n + t;
    const float k = 2.0f / n;
    float s5 = b * k, s7 = a * k, s4 = c * k;
    const float s9 = b * s5, s8a = a * s7, s3a = c * s4, s10 = b * s4;
    s7 = d * s7;
    const float s1 = d * s5;
    s5 = a * s5;
    const float s2a = d * s4, s0a = a * s4;
    const float s11 = s9 + s3a, s12 = s8a + s3a, s9b = s8a + s9;
    const float s8 = s10 - s7;
    const float s7b = s10 + s7;
    const float s3 = s5 - s2a;
    const float s2 = s5 + s2a;
    s4 = s0a + s1;
    s5 = s0a - s1;
    const float r0 = 1.0f - s11, r10 = 1.0f - s12, r6 = 1.0f - s9b;
    m[0] = r0; m[4] = s2; m[5] = r10; m[6] = s8; m[8] = s5; m[9] = s7b; m[10] = r6; m[1] = s3; m[2] = s4;
    if (zero_translation) { m[3] = 0; m[7] = 0; m[11] = 0; }
}

}  // namespace albw_crt

#endif
