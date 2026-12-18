// The C library's float sine, cosine, tangent and power, as the game's code has them (armcc's mathlib,
// docs/arm-arithmetic.md, "The float library"): USA 0x0059163C sinf, 0x005909A0 cosf, 0x00591804 tanf, 0x005919C4
// their reduction of large arguments, 0x00590EC8 powf with its tail at 0x00591550.
//
// Every step is the VFP's, in the code's order: a multiply-add (VMLA, VMLS) is a product rounded and then a sum rounded,
// never fused (build with -ffp-contract=off); every product goes through albw_f32_mul_fz, so a result under the
// smallest normal is a zero on x86-64 too; the 3DS's float mode (flush-to-zero, default NaN) must be set on the
// calling thread (arm_float.h). The constants and tables are the code's own, with their addresses.
//
// The original sets the C library's errno (0x007A9140, through 0x00100986) on a domain or range error: game_errno().
// FIX (A): it also calls 0x005919B4 on an underflow, which only sets the FPSCR's sticky underflow flag; nothing in the
// game reads the FPSCR's flags, so that call has no counterpart (docs/fixes.md).
#ifndef ALBW_CRT_ARM_MATHF_H
#define ALBW_CRT_ARM_MATHF_H

#include <stdint.h>

#include "arm_float.h"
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

// 0x006C3A04: 2/pi's bits, a zero word first, as far as the largest float needs.
static const uint32_t kTwoOverPi[8] = {0x00000000u, 0xA2F9836Eu, 0x4E441529u, 0xFC2757D1u,
                                       0xF534DDC0u, 0xDB629599u, 0x3C439041u, 0xFE5163ABu};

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
    const uint32_t* t = kTwoOverPi + (at >> 5);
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

// 0x00590EC8's tables. 0x006C388C: 16 log2(1 + i/16), as a high part with 12 low bits clear and the rest.
static const uint32_t kLog2Table[16][2] = {
    {0x00000000u, 0x00000000u}, {0x3FB30000u, 0x3A7DBEB2u}, {0x402E0000u, 0x3851CFDFu}, {0x407E0000u, 0xBAFA51BFu},
    {0x40A4E000u, 0xBAC3DA19u}, {0x40C8E000u, 0xB98AEDC2u}, {0x40EB4000u, 0xBA2C1FCDu}, {0x41061000u, 0xBAFAFF2Au},
    {0x4115C000u, 0x37D1CFDFu}, {0x4124D000u, 0x3A70979Au}, {0x41335000u, 0x368E4789u}, {0x41414000u, 0x389D5BE7u},
    {0x414EB000u, 0xB9980AC0u}, {0x415BA000u, 0x3A948F55u}, {0x41683000u, 0xBAC092DAu}, {0x41744000u, 0x3AC6B362u}};
// 2^(i/16): 0x006C390C with 12 low bits clear, 0x006C394C what that leaves, 0x006C398C rounded to a float.
static const uint32_t kExp2High[16] = {0x3F800000u, 0x3F85A000u, 0x3F8B9000u, 0x3F91C000u, 0x3F983000u, 0x3F9EF000u,
                                       0x3FA5F000u, 0x3FAD5000u, 0x3FB50000u, 0x3FBD0000u, 0x3FC56000u, 0x3FCE2000u,
                                       0x3FD74000u, 0x3FE0C000u, 0x3FEAC000u, 0x3FF52000u};
static const uint32_t kExp2Low[16] = {0x00000000u, 0x39AC367Du, 0x39383C7Du, 0x38F4DCEBu, 0x397E0A32u, 0x39264C12u,
                                      0x39ED6A9Bu, 0x3983EEA4u, 0x391E667Fu, 0x398A39F6u, 0x3965422Bu, 0x391182A4u,
                                      0x391F995Bu, 0x39CDEEC3u, 0x37C6E7DDu, 0x392FA2A5u};
static const uint32_t kExp2[16] = {0x3F800000u, 0x3F85AAC3u, 0x3F8B95C2u, 0x3F91C3D3u, 0x3F9837F0u, 0x3F9EF532u,
                                   0x3FA5FED7u, 0x3FAD583Fu, 0x3FB504F3u, 0x3FBD08A4u, 0x3FC5672Au, 0x3FCE248Cu,
                                   0x3FD744FDu, 0x3FE0CCDFu, 0x3FEAC0C7u, 0x3FF5257Du};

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
        const float tHi = F(kLog2Table[i][0]), tLo = F(kLog2Table[i][1]);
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
    const float frac = mla(F(kExp2Low[j]), F(kExp2[j]), p);
    float result = frac + F(kExp2High[j]);   // s17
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
        return signedLike(mul(F(0x70000000u), F(0x70000000u)), sign);   // 2^93 squared: infinity
    return signedLike(zero, sign);   // 0x005919B4's tiny square, flushed: zero
}

}  // namespace albw_crt

#endif
