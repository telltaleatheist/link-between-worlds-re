// The C library's float sine, cosine, tangent, power, exponential and arc tangent, as the game's code has them (armcc's mathlib,
// docs/arm-arithmetic.md, "The float library"): USA 0x0059163C sinf, 0x005909A0 cosf, 0x00591804 tanf, 0x005919C4
// their reduction of large arguments, 0x00590EC8 powf with its tail at 0x00591550, 0x00590B1C expf,
// 0x0059069C atan2f, 0x00590570 acosf, 0x00601AA0 the square root that sets errno.
//
// Every step is the VFP's, in the code's order: a multiply-add (VMLA, VMLS) is a product rounded and then a sum rounded,
// never fused (build with -ffp-contract=off); every product goes through albw_f32_mul_fz, so a result under the
// smallest normal is a zero on x86-64 too; the 3DS's float mode (flush-to-zero, default NaN) must be set on the
// calling thread (arm_float.h). The constants are the code's own, with their addresses; the tables are computed from
// their formulas (arm_mathf_tables.h).
//
// The original sets the C library's errno (0x007A9140, through 0x00100986) on a domain or range error: game_errno().
// FIX (A): it also calls 0x005919B4 on an underflow, which only sets the FPSCR's sticky underflow flag; nothing in the
// game reads the FPSCR's flags, so that call has no counterpart (docs/fixes.md).
#ifndef ALBW_CRT_ARM_MATHF_H
#define ALBW_CRT_ARM_MATHF_H

#include <stdint.h>

#include "arm_float.h"
#include "arm_mathf_tables.h"
#include "arm_mul_fz.h"

namespace albw_crt {

// The C library's errno (0x007A9140): 1 EDOM, 2 ERANGE, as armcc's library numbers them.
inline int& game_errno() {
    static int e = 0;
    return e;
}

namespace mathf_detail {

inline float F(uint32_t b) { return albw_f32_from_bits(b); }
inline uint32_t B(float x) { return albw_f32_bits(x); }
inline float mul(float a, float b) { return albw_f32_mul_fz(a, b); }
inline float mla(float acc, float a, float b) { return acc + mul(a, b); }   // VMLA
inline float mls(float acc, float a, float b) { return acc - mul(a, b); }   // VMLS
// The code's split of a float into a high part with 12 low bits clear, rounded at bit 11: (bits + 0x800) & ~0xFFF.
inline float hi12(float x) { return F((B(x) + 0x800u) & ~0xFFFu); }
inline float defaultNan() { return F(0x7FC00000u); }   // 0/0 under default NaN
// ARM's shift by a register: 32 gives 0.
inline uint32_t shr(uint32_t v, uint32_t n) { return n >= 32 ? 0 : v >> n; }

// x reduced by multiples of pi/2 for |x| from 12867.6 (0x46490E49) up, and the quadrant; -1 for infinity and NaN,
// which are returned as they are.
// 0x005919C4
inline float reduceLarge(float x, int32_t* quadrant) {
    const uint32_t ux = B(x);
    if (0xFF000000u <= (ux << 1)) {
        *quadrant = -1;
        return x;
    }
    const uint32_t mant = 0x80000000u | (ux << 8);
    const int32_t at = static_cast<int32_t>((ux << 1) >> 24) - 0x78;
    const uint32_t sh = static_cast<uint32_t>(at) & 31;
    const uint32_t* t = mathf_tables::tables().twoOverPi + (at >> 5);   // 2/pi's bits, 0x006C3A04
    const uint32_t w0 = (t[0] << sh) | shr(t[1], 32 - sh);
    const uint32_t w1 = (t[1] << sh) | shr(t[2], 32 - sh);
    const uint32_t w2 = (t[2] << sh) | shr(t[3], 32 - sh);
    const uint64_t p0 = static_cast<uint64_t>(w0) * mant;
    const uint64_t p1 = static_cast<uint64_t>(w1) * mant;
    const uint64_t p2 = static_cast<uint64_t>(w2) * mant;
    // The three products summed at their places: the top word, the middle and the low.
    const uint64_t low = (p2 >> 32) + static_cast<uint32_t>(p1);
    const uint32_t r3 = static_cast<uint32_t>(low);
    const uint64_t mid = (p1 >> 32) + static_cast<uint32_t>(p0) + (low >> 32);
    const uint32_t ip = static_cast<uint32_t>(mid);
    const uint32_t top = static_cast<uint32_t>(p0 >> 32) + static_cast<uint32_t>(mid >> 32);
    uint32_t q = (top + 0x20) >> 6;
    const float lowf = static_cast<float>(r3);                                            // VCVT.F32.U32
    const float topf = static_cast<float>(static_cast<int32_t>((top << 26) | ((ip >> 19) << 13)));   // .S32
    const float midf = mul(static_cast<float>(ip << 13), F(0x36000000u));                 // 2^-19
    const float lows = mul(lowf, F(0x2C800000u));                                         // 2^-38
    const float h = hi12((topf + midf) + lows);
    const float l = lows - ((h - topf) - midf);
    float r = mul(h, F(0x29FDAA22u));
    r = mla(r, l, F(0x2FC90FDBu));
    r = mla(r, h, F(0x2FC90000u));
    if (ux & 0x80000000u) {
        q = 0x10000000u - q;
        r = -r;
    }
    *quadrant = static_cast<int32_t>(q);
    return r;
}

// The reduction sinf, cosf and tanf start with: r in [-pi/4, pi/4] and the quadrant, or -1 for |x| under 2^-12 (r is
// x) and for infinity and NaN.
inline float reduce(float x, int32_t* quadrant) {
    const uint32_t ux = B(x);
    if ((ux << 1) < 0x7E921FB6u) {   // |x| below pi/4
        *quadrant = (ux << 1) < 0x73000000u ? -1 : 0;
        return x;
    }
    if ((ux & 0x7FFFFFFFu) >= 0x46490E49u)
        return reduceLarge(x, quadrant);
    // k = x * 2/pi rounded to a whole number by adding and taking away 2^23, then four parts of pi/2 taken away.
    const float big = F(0x4B000000u);
    const float s = mul(x, F(0x3F22F983u));
    float k;
    if (ux & 0x80000000u)
        k = (s - big) + big;
    else
        k = (s + big) - big;
    *quadrant = albw_f32_to_s32(k) & 3;
    float r = mls(x, k, F(0x3FC90000u));
    r = mls(r, k, F(0x39FDA000u));
    r = mls(r, k, F(0x33A22000u));
    r = mls(r, k, F(0x2C34611Au));
    return r;
}

inline float sinPoly(float r) {
    const float r2 = mul(r, r);
    float p = mls(F(0x3C0882DAu), r2, F(0x394C6D33u));
    p = mla(F(0xBE2AAAA0u), r2, p);
    return mla(r, r, mul(p, r2));
}

inline float cosPoly(float r) {
    const float r2 = mul(r, r);
    float p = mla(F(0x3D2A9FCAu), r2, F(0xBAB23AB9u));
    p = mla(F(0xBEFFFFDDu), r2, p);
    return mla(F(0x3F800000u), r2, p);
}

// y's kind for the special cases: 0 not a whole number, 1 odd, 2 even (infinity counts as even).
inline int wholeKind(uint32_t uy) {
    const uint32_t e = (uy << 1) >> 24;
    if (e < 0x7F)
        return 0;
    if (e >= 0x97)
        return 2;
    const uint32_t unit = 1u << (0x96 - e);
    if ((unit - 1) & uy)
        return 0;
    return (uy & unit) ? 1 : 2;
}

inline float signedLike(float magnitude, float sign) { return F((B(magnitude) & 0x7FFFFFFFu) | (B(sign) & 0x80000000u)); }

// 0x00591014: x is a zero, an infinity or a NaN, or y is an infinity or a NaN.
inline float powSpecial(float x, float y) {
    const uint32_t ux = B(x), uy = B(y);
    const uint32_t ax = ux & 0x7FFFFFFFu, ay = uy & 0x7FFFFFFFu;
    if (ax - 0x7F800001u < 0x3FFFFFu || ay - 0x7F800001u < 0x3FFFFFu)   // a signalling NaN
        return albw_f32_canon(x + y);
    if (ux == 0x3F800000u || (uy << 1) == 0)
        return F(0x3F800000u);
    if (ax > 0x7F800000u || ay > 0x7F800000u)
        return albw_f32_canon(x + y);
    if (ux == 0x7F800000u)
        return (uy & 0x80000000u) ? F(0) : F(0x7F800000u);
    const int kind = wholeKind(uy);
    const bool yNeg = (uy & 0x80000000u) != 0;
    if (ux == 0xFF800000u) {
        if (yNeg)
            return kind == 1 ? F(0x80000000u) : F(0);
        return kind == 1 ? F(0xFF800000u) : F(0x7F800000u);
    }
    if (ux == 0) {
        if (!yNeg)
            return F(0);
        game_errno() = 2;
        return F(0x3F800000u) / F(0);
    }
    if (ux == 0x80000000u) {
        if (uy == 0x7F800000u)
            return F(0);
        if (uy != 0xFF800000u && !yNeg)
            return kind == 1 ? F(0x80000000u) : F(0);
        game_errno() = 2;
        if (uy != 0xFF800000u && kind == 1)
            return F(0x3F800000u) / x;   // -infinity
        return F(0x3F800000u) / F(0);
    }
    if (ux == 0xBF800000u)
        return F(0x3F800000u);
    const int big = (ux << 1) >= 0x7F000000u ? 1 : 0;   // |x| at least 1
    const int up = yNeg ? 0 : 1;
    return big != up ? F(0) : F(0x7F800000u);
}

}  // namespace mathf_detail

// 0x0059163C
inline float sinf(float x) {
    using namespace mathf_detail;
    int32_t q;
    const float r = reduce(x, &q);
    if (q < 0) {
        const uint32_t b = B(r) << 1;
        if (b > 0xFF000000u)
            return albw_f32_canon(r + r);   // NaN
        if (b == 0xFF000000u) {
            game_errno() = 1;
            return defaultNan();
        }
        return r;   // |x| under 2^-12: x itself, a denormal too (0x0058FBFC finds it; 0x005919B4 only flags it)
    }
    const float v = (q & 1) ? cosPoly(r) : sinPoly(r);
    return (q & 2) ? -v : v;
}

// 0x00591804
inline float tanf(float x) {
    using namespace mathf_detail;
    int32_t q;
    const float r = reduce(x, &q);
    if (q < 0) {
        const uint32_t b = B(r) << 1;
        if (b > 0xFF000000u)
            return albw_f32_canon(r + r);
        if (b == 0xFF000000u) {
            game_errno() = 1;
            return defaultNan();
        }
        return r;
    }
    const float r2 = mul(r, r);
    float p = mla(F(0x3B066D0Cu), r2, F(0x3C22E9BBu));
    p = mla(F(0x3CCE768Au), r2, p);
    p = mla(F(0x3D59B5ACu), r2, p);
    p = mla(F(0x3E08A135u), r2, p);
    p = mla(F(0x3EAAAA29u), r2, p);
    const float t = mla(r, r, mul(p, r2));
    return (q & 1) ? F(0xBF800000u) / t : t;   // an odd quadrant: -1/tan
}

// 0x005909A0
inline float cosf(float x) {
    using namespace mathf_detail;
    int32_t q;
    const float r = reduce(x, &q);
    if (q < 0) {
        const uint32_t b = B(r) << 1;
        if (b > 0xFF000000u)
            return albw_f32_canon(r + r);
        if (b < 0xFF000000u)
            return F(0x3F800000u);
        game_errno() = 1;
        return defaultNan();
    }
    if (q & 1) {
        const float v = sinPoly(r);
        return (q & 2) ? v : -v;
    }
    const float v = cosPoly(r);
    return (q & 2) ? -v : v;
}

// 0x00601AA0: the square root; of a number under 0, errno 1 (EDOM) and the default NaN.
inline float sqrtf_edom(float x) {
    const float r = albw_f32_canon(__builtin_sqrtf(x));
    if (r != r && x == x)
        game_errno() = 1;
    return r;
}

// 0x00590570: the arc cosine. Up to a half a polynomial in x, past it one in the root of (1 - |x|) / 2; under 2^-25 it is pi/2.
// Past 1 either way, errno 1 and the default NaN.
inline float acosf(float x) {
    using namespace mathf_detail;
    const uint32_t a = B(x) << 1;
    if (a - 0x66000000u > 0x19000000u) {
        if (a < 0x66000000u)
            return F(0x3FC90FDB);
        if (a > 0xFF000000u)
            return albw_f32_canon(x + x);
        game_errno() = 1;
        return defaultNan();
    }
    float z, s, whole = 0.0f, rest = 0.0f;
    if (a <= 0x7E000000u) {
        z = mul(x, x);
        whole = F(0x3FC90000);   // pi/2 in two parts
        rest = F(0x39FDAA22);
        s = x;
    } else {
        z = mul(1.0f - __builtin_fabsf(x), 0.5f);
        s = sqrtf_edom(z);
        if (B(x) & 0x80000000u) {
            s = -s;
            whole = F(0x40490000);   // pi in two parts
            rest = F(0x3A7DAA22);
        }
        s = mul(s, -2.0f);
    }
    const float tail = rest - s;
    float p = mla(F(0x3CD88AC7), z, F(0x3D1CFE24));
    p = mla(F(0x3D38671E), z, p);
    p = mla(F(0x3D99931B), z, p);
    p = mla(F(0x3E2AAAAF), z, p);
    return mls(tail, mul(s, z), p) + whole;
}

// 0x00590EC8, with its tail at 0x00591550
inline float powf(float x, float y) {
    using namespace mathf_detail;
    const float one = F(0x3F800000u), zero = F(0);
    float sign = one;      // s16
    int32_t extra = 0;     // r2: powers of two taken out of a denormal x
    uint32_t ux = B(x);
    const uint32_t uyIn = B(y);
    const uint32_t yKey = 0x2000000u + (uyIn << 1);   // under 0x40000000: y tiny, zero, huge, infinite or NaN
    bool special = false;
    if (ux - 0x800000u < 0x7F000000u && yKey >= 0x40000000u) {
        // x a positive normal, y an ordinary number: straight on
    } else {
        bool toNegative = true;   // 0x00590F18
        if (yKey < 0x40000000u) {
            // 0x00590FC0
            if (yKey < 0x2000000u) {
                if (yKey >= 0x1000000u) {
                    special = true;   // y infinite or NaN
                    toNegative = false;
                } else {
                    y = F(uyIn - 0x800000u);   // the largest exponent: y halved
                }
            } else if ((uyIn << 1) >= 0x01000000u) {   // not zero (a denormal compares as zero, FZ)
                y = F((uyIn & 0x80000000u) | 0x1F800000u);   // a tiny y as +-2^-64
            } else {
                const uint32_t b = ux << 1;
                if (b != 0 && b < 0xFF000000u)
                    return one;   // y zero, x finite and not zero
            }
        }
        if (toNegative) {
            // 0x00590F18
            bool negative = false;
            if (ux + 0x7F800000u < 0x7F000000u) {
                negative = true;   // a negative normal
            } else if ((ux << 1) != 0 && (ux << 1) < 0x1000000u) {
                // 0x00590F94: a denormal x scaled by 2^27, meant to make it normal; flush-to-zero reads the denormal
                // as a zero, so x becomes a zero of its sign and the 27 stays taken out (docs/discoveries.md)
                extra = -27;
                x = mul(x, F(0x4D000000u));
                ux = B(x);
                negative = (ux & 0x80000000u) != 0;
            } else if (ux - 0x800000u >= 0x7F000000u) {
                special = true;   // a zero, an infinity or a NaN
            }
            if (negative) {
                // 0x00590F28: x negative: y must be whole, and odd makes the result negative
                x = F(ux & 0x7FFFFFFFu);
                ux = B(x);
                const uint32_t uy = B(y);
                const uint32_t e = (uy << 1) >> 24;
                if (e < 0x97) {
                    if (e < 0x7F) {
                        game_errno() = 1;
                        return defaultNan();
                    }
                    const uint32_t unit = 1u << (0x96 - e);
                    if ((unit - 1) & uy) {
                        game_errno() = 1;
                        return defaultNan();
                    }
                    if (uy & unit)
                        sign = F(0xBF800000u);
                }
            }
        }
    }
    if (special)
        return powSpecial(x, y);

    // 0x005911F8: log2(x) * 16 as a high part and a low part
    float hi, lo;
    const float half = F(0x3F000000u);
    float third = F(0x3EAAAAABu);
    if (ux + 0xC0801000u <= 0x2000u) {
        // x within about 2^-12 of 1
        const float t = albw_f32_from_f64(albw_f64_from_f32(x) - 1.0);
        third = mls(third, t, F(0x3E800000u));
        float p = mls(half, t, third);
        const float t2 = -mul(mul(t, t), p);   // VNMUL
        const float a = mul(t, F(0x41B8B000u));
        float b = mul(t, F(0xBB389AD4u));
        b = mla(b, t2, F(0x41B8AA3Bu));
        hi = hi12(a + b);
        lo = (a - hi) + b;
    } else {
        const uint32_t top = (ux + 0x40000u) >> 19;
        const uint32_t i = top & 0xF;
        const int32_t e = static_cast<int32_t>((top << 20) >> 24) - 0x7F;
        const float c = mla(one, static_cast<float>(static_cast<int32_t>(i)), F(0x3D800000u));   // 1 + i/16
        const float m = F(ux - (static_cast<uint32_t>(e) << 23));
        const int32_t exponent = e + extra;
        const float sum = m + c;
        float diff = m - c;
        const float sumHi = hi12(sum);
        const float sumLo = (c - sumHi) + m;
        const float inv = one / sum;
        const float uHi = hi12(mul(diff, inv));
        diff = mls(diff, uHi, sumHi);
        diff = mls(diff, uHi, sumLo);
        const float uLo = mul(diff, inv);
        float u2 = uHi + uLo;
        u2 = mul(u2, u2);
        third = mla(third, u2, F(0x3E4CE27Eu));
        const float poly = mul(third, u2);
        const float a = mul(uHi, one);
        float b = mul(uLo, one);
        b = mla(b, poly, uHi + uLo);
        float h = hi12(a + b);
        b = (a - h) + b;
        const float a2 = mul(h, F(0x4238B000u));
        float b2 = mul(h, F(0xBBB89AD4u));
        b2 = mla(b2, b, F(0x4238AA3Bu));
        const float h2 = hi12(a2 + b2);
        const float l2 = (a2 - h2) + b2;
        const uint32_t* row = mathf_tables::tables().log2[i];   // 16 log2(1 + i/16), 0x006C388C
        const float tHi = F(row[0]), tLo = F(row[1]);
        const float ef = static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(exponent) << 4));
        hi = hi12((((l2 + tLo) + h2) + tHi) + ef);
        lo = l2 - ((((hi - ef) - tHi) - h2) - tLo);
    }

    // 0x005913D0: times y, split the same way
    const float yHi = hi12(y);
    const float yLo = y - yHi;
    const float pHi = mul(hi, yHi);
    float pLo = mul(hi, yLo);
    pLo = mla(pLo, lo, yHi + yLo);
    const float s = hi12(pHi + pLo);
    const float rest = (pHi - s) + pLo;
    const float whole = s + rest;
    const float bias = whole < zero ? F(0xBF000000u) : half;   // VCMPE: a NaN is not below
    const int32_t n = albw_f32_to_s32(bias + whole);
    const float scaleExp = static_cast<float>(n >> 4);
    const int32_t j = n & 15;
    const float f = (s - static_cast<float>(n)) + rest;
    float p = mla(F(0x3A75FFC9u), f, F(0x376359FCu));
    p = mla(F(0x3D317218u), f, p);
    p = mul(p, f);
    const mathf_tables::Tables& e = mathf_tables::tables();   // 2^(j/16): 0x006C398C, its parts 0x006C390C, 0x006C394C
    const float frac = mla(F(e.exp2Low[j]), F(e.exp2[j]), p);
    float result = frac + F(e.exp2High[j]);   // s17
    const float absExp = albw_f32_from_bits(B(scaleExp) & 0x7FFFFFFFu);
    if (!(absExp >= F(0x42FC0000u)) && absExp == absExp) {   // under 126 (VCMPE, HS: unordered goes to the tail)
        const uint32_t two = albw_f32_to_u32(mul(scaleExp + F(0x42FE0000u), F(0x4B000000u)));   // 0x00691F18
        return albw_f32_canon(mul(F(two), mul(sign, result)));   // NaN when y * log2(x) overflowed (below)
    }
    // 0x00591550: two steps of scaling, or an overflow or underflow outright
    bool overflow;
    if (absExp >= F(0x43400000u) || absExp != absExp) {   // 192
        overflow = scaleExp >= zero || scaleExp != scaleExp;
    } else {
        const int32_t k = albw_f32_to_s32(scaleExp);
        const int32_t halfK = static_cast<int32_t>(static_cast<uint32_t>(k) + (static_cast<uint32_t>(k) >> 31)) >> 1;
        const int32_t rem = k - halfK;
        const float first = mul(F((static_cast<uint32_t>(halfK) << 23) + 0x3F800000u), mul(sign, result));
        result = mul(first, F((static_cast<uint32_t>(rem) << 23) + 0x3F800000u));
        const uint32_t b = B(result) << 1;
        if (b != 0xFF000000u && b != 0)
            return result;   // a denormal cannot come out of a product under flush-to-zero (0x0058FBFC, 0x005919B4)
        overflow = b == 0xFF000000u;
    }
    game_errno() = 2;
    if (overflow)
        return signedLike(mul(F(0x70000000u), F(0x70000000u)), sign);   // 2^97 squared: infinity
    return signedLike(zero, sign);   // 0x005919B4's tiny square, flushed: zero
}

// 0x00590B1C: e to the x. x is n quarters of ln 2 and a rest, the rest's part from a polynomial and the quarters' from the powers of
// 2^(1/4), which are every fourth of powf's (0x006C385C, 0x006C386C, 0x006C387C hold them again); the whole twos go into the exponent,
// in two steps for |x| from 84 to 104. Under 2^-24 it is 1. Past 104, or where the two steps overflow or come to nothing, errno is 2
// (ERANGE).
inline float expf(float x) {
    using namespace mathf_detail;
    const uint32_t twice = B(x) << 1;
    const bool negative = (B(x) & 0x80000000u) != 0;
    const float infinite = F(0x7F800000u);   // the original squares 2^97 for it, and 2^-95 for a zero (0x005919B4)
    if (twice >= 0xFF000000u)
        return B(x) == 0xFF800000u ? 0.0f : albw_f32_canon(x + x);
    if (twice < 0x67000000u)
        return 1.0f;
    if (twice > 0x85A00000u) {
        game_errno() = 2;
        return negative ? 0.0f : infinite;
    }
    const bool twoSteps = twice > 0x85500000u;
    const int32_t n = albw_f32_to_s32(mla(negative ? -0.5f : 0.5f, x, F(0x40B8AA3Bu)));   // 4 / ln 2
    const float quarters = float(n);
    float r = mls(x, quarters, F(0x3E317000u));   // ln 2 / 4 in two parts
    r = mls(r, quarters, F(0x3705FDF4u));
    float p = mla(F(0x3E2ABB12u), r, F(0x3D2ABB12u));
    p = mla(F(0x3EFFFFFFu), r, p);
    p = mla(F(0x3F7FFFFFu), r, p);
    p = mul(p, r);
    const mathf_tables::Tables& t = mathf_tables::tables();
    const int k = 4 * (n & 3);
    const float value = mla(F(t.exp2Low[k]), F(t.exp2[k]), p) + F(t.exp2High[k]);
    const int32_t twos = n >> 2;
    const auto power = [](int32_t e) { return F(0x3F800000u + (uint32_t(e) << 23)); };
    if (!twoSteps)
        return mul(power(twos), value);
    const int32_t half = (twos + (twos < 0 ? 1 : 0)) >> 1;
    const float result = mul(power(twos - half), mul(power(half), value));
    if (B(result) == 0 || B(result) == 0x7F800000u)
        game_errno() = 2;
    return result;   // never a denormal under flush-to-zero (0x0058FBFC)
}

namespace mathf_detail {

// 0x00691F88: the remainder of x by y to the nearest (IEEE remainder: x - n y with n the nearest whole number, ties to
// even), on the bit patterns, with its special cases (0x00692084 through the C library's case table 0x00114D80, whose
// word for this function is 0x3EFFFFED). The result is exact; one that would be denormal is +0.
inline uint32_t remainderBits(uint32_t x, uint32_t y) {
    const uint32_t ax = x << 1, ay = y << 1;
    if ((~ay & 0xFF000000u) == 0 || (~ax & 0xFF000000u) == 0) {   // an infinity or a NaN (0x00692084)
        if (ay > 0xFF000000u || ax > 0xFF000000u)
            return 0x7FC00000u;                                   // a NaN: the default NaN
        if (ax == 0xFF000000u)
            return 0x7FC00000u;                                   // x infinite
        return ax < 0x01000000u && ax != 0 ? 0u : x;              // y infinite: x, a denormal flushed to +0
    }
    uint32_t ey = (y >> 7) & 0xFF0000u;                           // y's exponent, <<16
    if (x & 0x80000000u)
        ey |= 5u;                                                 // bit 0: the result's sign; bit 2: x's
    int32_t ex = int32_t((x >> 7) & 0xFF0000u);
    if (ex == 0 || (ey & 0xFF0000u) == 0) {                       // 0x00692090: a zero or denormal
        if ((ey & 0xFF0000u) == 0)
            return 0x7FC00000u;                                   // y zero or denormal: the default NaN
        return (x & 0x7FFFFFFFu) ? 0u : x;                        // x denormal: +0; x zero: itself
    }
    uint32_t mx = 0x80000000u | (x << 8), my = 0x80000000u | (y << 8);
    uint32_t r3 = ey - 0x10000u;
    while (ex > int32_t(r3)) {                                    // 0x00691FC4: one bit of the quotient a step
        r3 &= ~2u;
        if (mx >= 0x80000000u) {
            const uint32_t d = mx - my;
            r3 |= 2u;
            if (int32_t(d) < 0) {
                mx = 0u - d;
                r3 ^= 1u;
            } else {
                mx = d;
            }
        }
        mx <<= 1;
        ex -= 0x10000;
    }
    // 0x00691FF4: past half of y, take y less it (a tie goes by the last quotient bit)
    if (!((ex >> 16) < (int32_t(r3) >> 16)) && mx >= my && (mx != my || (r3 & 2u))) {
        mx = 0u - (mx - (my << 1));
        r3 ^= 1u;
    }
    // 0x00692018: normalized and packed
    const bool top = (mx & 0x80000000u) != 0;
    mx <<= 1;
    if (!top) {
        if (mx & 0x80000000u) {                                   // 0x00692060
            ex -= 0x10000;
            mx <<= 1;
        } else if (mx == 0) {
            return (r3 << 29) & 0x80000000u;                      // 0x00692048: a zero with x's sign
        } else {                                                  // 0x00692028
            const int k = __builtin_clz(mx) + 1;
            mx = k >= 32 ? 0u : mx << k;
            ex -= k << 16;
        }
    }
    if (ex <= 0)
        return 0u;                                                // 0x00692038: too small: +0
    return (uint32_t(ex) << 7) | (mx >> 9) | (r3 << 31);
}

}  // namespace mathf_detail

// 0x00590DEC: the remainder of x by y with x's sign. An infinite x or a zero y gives the default NaN and errno 1 (EDOM),
// unless the other is a NaN. A result whose sign differs from x's (the remainder's own rounding, or a +0 from a denormal
// or a remainder too small) has y's size taken from it, toward x's sign.
inline float fmodf(float x, float y) {
    using namespace mathf_detail;
    const uint32_t bx = B(x), by = B(y);
    const bool nan = (bx & 0x7FFFFFFFu) > 0x7F800000u || (by & 0x7FFFFFFFu) > 0x7F800000u;
    if (!nan && ((bx << 1) == 0xFF000000u || (by << 1) == 0)) {
        game_errno() = 1;
        return defaultNan();                                      // 0x00590EB4: 0/0
    }
    const uint32_t r = remainderBits(bx, by);
    if (((r >> 23) & 0xFFu) == 0xFFu)
        return F(r);
    if ((bx & 0x80000000u) == (r & 0x80000000u))
        return F(r);
    return F(r) - F((r & 0x80000000u) | (by & 0x7FFFFFFFu));
}

// 0x0059069C: the angle of (x, y), from -pi to pi. NaNs give the default NaN. A zero pair takes x as an infinity of its
// sign, two infinities become ones, an infinite y or a zero x makes y infinite and x a zero, each keeping its sign; a
// pair with an exponent under 0x18 or over 0xFC is scaled by 2^32 or 2^-32 when both lie on the same side of 0x80. Past
// 27 binades apart the answer is +-pi/2, or y / x (or +-pi with a negative x) the other way. Otherwise the smaller over
// the larger, less a half when they are close in size (atan(1/2) added back in two parts), through the polynomial.
// No errno.
inline float atan2f(float y, float x) {
    using namespace mathf_detail;
    uint32_t by = B(y), bx = B(x);
    auto inRange = [](uint32_t b) { return uint32_t(0xE8000000u + (b << 1)) < 0xE5000000u; };
    if (!(inRange(by) && inRange(bx))) {
        if ((by << 1) > 0xFF000000u || (bx << 1) > 0xFF000000u)
            return albw_f32_canon(y + x);   // 0x005906D0
        if (((by | bx) << 1) == 0) {
            bx |= 0x7F800000u;
        } else if ((by << 1) == 0xFF000000u && (bx << 1) == 0xFF000000u) {
            by &= ~0x40000000u;
            bx &= ~0x40000000u;
        } else if ((by << 1) == 0xFF000000u || (bx << 1) == 0) {
            by |= 0x7F800000u;
            bx &= 0x80000000u;
        } else if ((((bx << 1) ^ (by << 1)) & 0x80000000u) == 0) {
            const float scale = int32_t(bx << 1) >= 0 ? F(0x4F800000u) : F(0x2F800000u);   // 2^32, 2^-32
            by = B(mul(F(by), scale));
            bx = B(mul(F(bx), scale));
        }
        y = F(by);
        x = F(bx);
    }
    const int32_t apart = int32_t((by << 1) >> 24) - int32_t((bx << 1) >> 24);   // 0x00590750
    if (apart > 27)
        return (by & 0x80000000u) ? F(0xBFC90FDBu) : F(0x3FC90FDBu);
    if (apart < -26) {
        if (bx & 0x80000000u)
            return (by & 0x80000000u) ? F(0xC0490FDBu) : F(0x40490FDBu);
        return y / x;   // 0x005907A0 (its underflow call, 0x005919B4: the header's FIX (A))
    }
    float num, den, hi, lo;
    uint32_t bn, bd;
    if ((by << 1) > (bx << 1)) {   // 0x005907C8: |y| the larger: pi/2 less atan(x / y)
        num = x;
        den = -y;
        bn = bx;
        bd = by ^ 0x80000000u;
        hi = (by & 0x80000000u) ? F(0xBFC90000u) : F(0x3FC90000u);
        lo = (by & 0x80000000u) ? F(0xB9FDAA22u) : F(0x39FDAA22u);
    } else {                       // 0x00590840: |x| the larger: atan(y / x), and pi with a negative x
        num = y;
        den = x;
        bn = by;
        bd = bx;
        if (!(bx & 0x80000000u)) {
            hi = lo = F(0);
        } else {
            hi = (by & 0x80000000u) ? F(0xC0490000u) : F(0x40490000u);
            lo = (by & 0x80000000u) ? F(0xBA7DAA22u) : F(0x3A7DAA22u);
        }
    }
    float t;
    if (((bd - bn) << 1) >= 0x1000000u) {
        t = num / den;   // 0x00590868
    } else {             // 0x00590804: close in size: atan(t) = atan(1/2) + atan((t - 1/2) / (1 + t/2))
        const bool differ = ((bn ^ bd) & 0x80000000u) != 0;
        const float half = differ ? F(0xBF000000u) : F(0x3F000000u);
        if (differ) {
            lo = lo - F(0x37CE0AC3u);
            hi = hi - F(0x3EED6000u);
        } else {
            lo = lo + F(0x37CE0AC3u);
            hi = hi + F(0x3EED6000u);
        }
        t = mls(num, half, den) / mla(den, num, half);
    }
    const float z = mul(t, t);   // 0x0059086C
    float p = mla(F(0x3DD5B88Fu), z, F(0xBD65AD2Du));
    const float tz = mul(t, z);
    p = mla(F(0xBE11B50Fu), z, p);
    p = mla(F(0x3E4CC861u), z, p);
    p = mla(F(0xBEAAAAA8u), z, p);
    return (mla(lo, tz, p) + t) + hi;
}

}  // namespace albw_crt

#endif
