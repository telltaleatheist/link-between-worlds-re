// The float library's tables (arm_mathf.h), computed by our code from their formulas with exact integer arithmetic,
// once, on first use: none of the game's bytes is copied here. tests/differential/test_mathf.py (mathf_tables) compares
// every word with the player's code.bin (docs/arm-arithmetic.md, "The float library's tables").
//
// The arithmetic is fixed point on 320 bits (64 whole, 256 fractional), truncated at each step; every value is then
// rounded once to a float, to nearest with ties to even, in integers. Each table's last bits sit far above the
// truncation's error, and the test is exhaustive: every word of every table.
#ifndef ALBW_CRT_ARM_MATHF_TABLES_H
#define ALBW_CRT_ARM_MATHF_TABLES_H

#include <stdint.h>

namespace albw_crt {
namespace mathf_tables {

constexpr int kLimbs = 10;      // 32-bit limbs, least significant first
constexpr int kFraction = 8;    // of them below the point

struct Fix {
    uint32_t w[kLimbs];
};

inline Fix fixZero() {
    Fix r = {};
    return r;
}
inline Fix fixInt(uint32_t n) {
    Fix r = fixZero();
    r.w[kFraction] = n;
    return r;
}
inline bool isZero(const Fix& a) {
    for (int i = 0; i < kLimbs; ++i)
        if (a.w[i]) return false;
    return true;
}
inline int cmp(const Fix& a, const Fix& b) {
    for (int i = kLimbs - 1; i >= 0; --i)
        if (a.w[i] != b.w[i]) return a.w[i] < b.w[i] ? -1 : 1;
    return 0;
}
inline Fix add(const Fix& a, const Fix& b) {
    Fix r;
    uint64_t carry = 0;
    for (int i = 0; i < kLimbs; ++i) {
        const uint64_t t = uint64_t(a.w[i]) + b.w[i] + carry;
        r.w[i] = uint32_t(t);
        carry = t >> 32;
    }
    return r;
}
// a - b, for a >= b.
inline Fix sub(const Fix& a, const Fix& b) {
    Fix r;
    uint64_t borrow = 0;
    for (int i = 0; i < kLimbs; ++i) {
        const uint64_t t = uint64_t(a.w[i]) - b.w[i] - borrow;
        r.w[i] = uint32_t(t);
        borrow = (t >> 32) & 1;
    }
    return r;
}
inline Fix mulSmall(const Fix& a, uint32_t m) {
    Fix r;
    uint64_t carry = 0;
    for (int i = 0; i < kLimbs; ++i) {
        const uint64_t t = uint64_t(a.w[i]) * m + carry;
        r.w[i] = uint32_t(t);
        carry = t >> 32;
    }
    return r;
}
inline Fix divSmall(const Fix& a, uint32_t d) {
    Fix r;
    uint64_t rem = 0;
    for (int i = kLimbs - 1; i >= 0; --i) {
        const uint64_t t = (rem << 32) | a.w[i];
        r.w[i] = uint32_t(t / d);
        rem = t % d;
    }
    return r;
}
inline bool bit(const Fix& a, int i) { return i >= 0 && i < kLimbs * 32 && ((a.w[i >> 5] >> (i & 31)) & 1); }
inline void setBit(Fix* a, int i) { a->w[i >> 5] |= 1u << (i & 31); }
inline Fix shl(const Fix& a, int n) {
    Fix r = fixZero();
    for (int i = kLimbs * 32 - 1; i >= n; --i)
        if (bit(a, i - n)) setBit(&r, i);
    return r;
}
inline Fix shr(const Fix& a, int n) {
    Fix r = fixZero();
    for (int i = 0; i + n < kLimbs * 32; ++i)
        if (bit(a, i + n)) setBit(&r, i);
    return r;
}
// a * b, truncated.
inline Fix mul(const Fix& a, const Fix& b) {
    uint32_t p[2 * kLimbs] = {};
    for (int i = 0; i < kLimbs; ++i) {
        uint64_t carry = 0;
        for (int j = 0; j < kLimbs; ++j) {
            const uint64_t t = uint64_t(p[i + j]) + uint64_t(a.w[i]) * b.w[j] + carry;
            p[i + j] = uint32_t(t);
            carry = t >> 32;
        }
        p[i + kLimbs] = uint32_t(carry);
    }
    Fix r;
    for (int i = 0; i < kLimbs; ++i)
        r.w[i] = p[i + kFraction];
    return r;
}
// a / b, truncated, by long division a bit at a time.
inline Fix div(const Fix& a, const Fix& b) {
    const int bits = (kLimbs + kFraction) * 32;   // a moved up by the fraction's bits
    Fix q = fixZero(), rem = fixZero();
    for (int i = bits - 1; i >= 0; --i) {
        rem = shl(rem, 1);
        const int from = i - kFraction * 32;
        if (bit(a, from)) setBit(&rem, 0);
        if (cmp(rem, b) >= 0) {
            rem = sub(rem, b);
            if (i < kLimbs * 32) setBit(&q, i);
        }
    }
    return q;
}
// sqrt(a), truncated, a bit at a time from the top.
inline Fix sqrtFix(const Fix& a) {
    Fix y = fixZero();
    for (int i = kFraction * 32 + 16; i >= 0; --i) {
        Fix t = y;
        setBit(&t, i);
        if (cmp(mul(t, t), a) <= 0) y = t;
    }
    return y;
}
// atan(1/n) by its series.
inline Fix atanInverse(uint32_t n) {
    Fix power = divSmall(fixInt(1), n);
    Fix sum = power;
    for (uint32_t k = 1;; ++k) {
        power = divSmall(power, n * n);
        if (isZero(power)) break;
        const Fix term = divSmall(power, 2 * k + 1);
        sum = (k & 1) ? sub(sum, term) : add(sum, term);
    }
    return sum;
}
// A positive value rounded to a float's bits, to nearest with ties to even (the values here are all normal).
inline uint32_t toFloatBits(const Fix& a, bool negative) {
    int top = kLimbs * 32 - 1;
    while (top >= 0 && !bit(a, top))
        --top;
    if (top < 0) return 0;
    int exponent = top - kFraction * 32;
    uint32_t m = 0;
    for (int i = 0; i < 24; ++i)
        m = (m << 1) | (bit(a, top - i) ? 1u : 0u);
    const bool guard = bit(a, top - 24);
    bool sticky = false;
    for (int i = top - 25; i >= 0 && !sticky; --i)
        sticky = bit(a, i);
    if (guard && (sticky || (m & 1))) {
        if (++m == (1u << 24)) {
            m >>= 1;
            ++exponent;
        }
    }
    return (negative ? 0x80000000u : 0u) | (uint32_t(exponent + 127) << 23) | (m & 0x7FFFFFu);
}
// A normal float's exact value.
inline Fix fromFloatBits(uint32_t b) {
    const int exponent = int((b >> 23) & 0xFF) - 127;
    Fix r = fixZero();
    r.w[0] = (b & 0x7FFFFFu) | 0x800000u;
    return shl(r, kFraction * 32 + exponent - 23);
}
// a - b's float bits, signed.
inline uint32_t differenceBits(const Fix& a, const Fix& b) {
    return cmp(a, b) >= 0 ? toFloatBits(sub(a, b), false) : toFloatBits(sub(b, a), true);
}

struct Tables {
    uint32_t twoOverPi[8];   // 0x006C3A04
    uint32_t log2[16][2];    // 0x006C388C
    uint32_t exp2High[16];   // 0x006C390C
    uint32_t exp2Low[16];    // 0x006C394C
    uint32_t exp2[16];       // 0x006C398C
};

inline Tables compute() {
    Tables t = {};
    // 2/pi's binary digits, 32 at a time after a zero word: pi by Machin's formula, 16 atan(1/5) - 4 atan(1/239).
    const Fix pi = sub(mulSmall(atanInverse(5), 16), mulSmall(atanInverse(239), 4));
    const Fix twoOverPi = div(fixInt(2), pi);
    t.twoOverPi[0] = twoOverPi.w[kFraction];
    for (int k = 1; k < 8; ++k)
        t.twoOverPi[k] = twoOverPi.w[kFraction - k];

    // 2^(i/16) rounded to a float; its high part is that float with the 12 low bits cleared, and its low part the
    // rest of the exact value, rounded.
    Fix root = fixInt(2);
    for (int k = 0; k < 4; ++k)
        root = sqrtFix(root);
    Fix v = fixInt(1);
    for (int i = 0; i < 16; ++i) {
        t.exp2[i] = toFloatBits(v, false);
        t.exp2High[i] = t.exp2[i] & ~0xFFFu;
        t.exp2Low[i] = i == 0 ? 0u : differenceBits(v, fromFloatBits(t.exp2High[i]));
        v = mul(v, root);
    }

    // 16 log2(1 + i/16): the rule that reproduces the table is a high part of the nearest multiple of 1/256 (ties up)
    // and a low part of the rest, rounded. log2 a bit at a time: square, and halve when 2 or more.
    for (int i = 1; i < 16; ++i) {
        Fix y = divSmall(fixInt(16 + uint32_t(i)), 16);
        Fix log2 = fixZero();
        for (int k = 1; k <= 160; ++k) {
            y = mul(y, y);
            if (cmp(y, fixInt(2)) >= 0) {
                y = shr(y, 1);
                setBit(&log2, kFraction * 32 - k);
            }
        }
        const Fix value = shl(log2, 4);
        Fix half = fixZero();
        setBit(&half, kFraction * 32 - 9);
        const uint32_t steps = shl(add(value, half), 8).w[kFraction];   // floor(value * 256 + 1/2)
        const Fix high = shr(fixInt(steps), 8);
        t.log2[i][0] = toFloatBits(high, false);
        t.log2[i][1] = differenceBits(value, high);
    }
    return t;
}

inline const Tables& tables() {
    static const Tables t = compute();
    return t;
}

}  // namespace mathf_tables
}  // namespace albw_crt

#endif
