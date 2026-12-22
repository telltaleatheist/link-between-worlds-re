// Where the host's flush-to-zero parts from the 3DS's, with made-up operands (docs/arm-arithmetic.md, "Flush to zero after
// rounding"). Everything expected here is worked out in integers: a float is a 24-bit significand and an exponent, so a
// product is m1 * m2 * 2^e exactly, and FLT_MIN is 2^47 * 2^-173. No file of the game's is read.
//   flush_edge_cli products | quotients | squares     one line of counts each
//   flush_edge_cli constants <bits>...                for each: how many significands land in the gap
//   flush_edge_cli eval < pairs of words              the host's a * b, albw_f32_mul_fz(a, b), a / b
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../../src/crt/arm_mul_fz.h"

#if defined(__clang__) || defined(__GNUC__)
#define ALBW_NOINLINE __attribute__((noinline))
#else
#define ALBW_NOINLINE __declspec(noinline)
#endif

namespace {

constexpr uint32_t kOne = 1u << 23, kEnd = 1u << 24;   // the significands: kOne <= m < kEnd
constexpr uint64_t kSmallest = 1ull << 47;             // FLT_MIN, in units of 2^-173
constexpr uint64_t kGap = 1ull << 22;                  // SSE gives FLT_MIN for a product up to this much short of it: 2^-151
constexpr uint32_t kFltMin = 0x00800000u;

// Each operation in a function of its own, so none moves across the call that sets the mode.
ALBW_NOINLINE uint32_t times(uint32_t a, uint32_t b) {
    volatile float x = albw_f32_from_bits(a), y = albw_f32_from_bits(b);
    return albw_f32_bits(x * y);
}
ALBW_NOINLINE uint32_t helper(uint32_t a, uint32_t b) { return albw_f32_bits(albw_f32_mul_fz(albw_f32_from_bits(a), albw_f32_from_bits(b))); }
ALBW_NOINLINE uint32_t over(uint32_t a, uint32_t b) {
    volatile float x = albw_f32_from_bits(a), y = albw_f32_from_bits(b);
    return albw_f32_bits(x / y);
}
ALBW_NOINLINE void enter_mode() { albw_float_mode_set(); }

// m * 2^(exponent - 150), the float with that exponent field.
uint32_t make(uint32_t m, uint32_t exponent, uint32_t sign = 0) { return sign << 31 | exponent << 23 | (m & (kOne - 1)); }

// The VFP's product when it is m1 * m2 * 2^-173, near FLT_MIN: 0 below it, else rounded to nearest, ties to even.
uint32_t vfp_product(uint64_t p) {
    if (p < kSmallest) return 0;
    const uint64_t rest = p & (kEnd - 1), whole = p >> 24;
    return kFltMin + (uint32_t)(whole - kOne) + (rest > kOne || (rest == kOne && (whole & 1)) ? 1 : 0);
}

#if defined(__x86_64__) || defined(_M_X64)
constexpr bool kFlushesAfterRounding = true;
#else
constexpr bool kFlushesAfterRounding = false;
#endif

// For every significand, its three products nearest under FLT_MIN and the two nearest from it up, both signs, at three
// pairs of exponents. gap: products the plain multiply gets differently from the VFP; stray: any it gets otherwise than
// this host is known to (the gap on x86-64, nowhere on ARM64); helper: any the helper gets differently from the VFP.
int products() {
    uint64_t tried = 0, gap = 0, stray = 0, wrong = 0;
    for (uint32_t m1 = kOne; m1 < kEnd; m1++) {
        const uint64_t under = (kSmallest - 1) / m1;
        for (int step = -2; step <= 2; step++) {
            const uint64_t m2 = under + step;
            if (m2 < kOne || m2 >= kEnd) continue;
            const uint64_t p = m1 * m2;
            const uint32_t e = m1 % 3 == 0 ? 1u : m1 % 3 == 1 ? 60u : 126u, sign = m1 >> 3 & 1;
            const uint32_t a = make(m1, e), b = make((uint32_t)m2, 127u - e, sign);
            const uint32_t want = vfp_product(p) | sign << 31, plain = times(a, b);
            const bool in_gap = p < kSmallest && kSmallest - p <= kGap;
            const uint32_t known = kFlushesAfterRounding && in_gap ? (kFltMin | sign << 31) : want;
            tried++;
            gap += plain != want;
            stray += plain != known;
            wrong += helper(a, b) != want;
        }
    }
    // Powers of two: their product is exact, FLT_MIN itself (kept) or half of it (a zero).
    for (uint32_t e = 1; e <= 127; e++)
        for (uint32_t half = 0; half <= 1; half++) {
            const uint32_t a = make(kOne, e), b = make(kOne, 128u - e - half), want = half ? 0 : kFltMin;
            tried++;
            stray += times(a, b) != want;
            wrong += helper(a, b) != want;
        }
    std::printf("products %" PRIu64 " gap %" PRIu64 " stray %" PRIu64 " helper %" PRIu64 "\n", tried, gap, stray, wrong);
    return stray || wrong;
}

// For every divisor's significand, the three quotients nearest under FLT_MIN, at three scales: all of them 0. a / b is
// (ma / mb) * 2^(ea - eb), and with ma < mb it is FLT_MIN * ma / mb when ea - eb is -126.
int quotients() {
    uint64_t tried = 0, wrong = 0;
    for (uint32_t mb = kOne + 1; mb < kEnd; mb++)
        for (uint32_t ma = mb - 1; ma >= kOne && ma + 3 >= mb; ma--) {
            const uint32_t ea = mb % 3 == 0 ? 1u : mb % 3 == 1 ? 50u : 128u;
            tried++;
            wrong += over(make(ma, ea), make(mb, ea + 126u)) != 0;
        }
    std::printf("quotients %" PRIu64 " not_flushed %" PRIu64 "\n", tried, wrong);
    return wrong != 0;
}

// Every float whose square is within a factor of 4 of FLT_MIN: x = m * 2^(e - 150), so x * x is m * m * 2^(2e - 300).
int squares() {
    uint64_t tried = 0, wrong = 0;
    for (uint32_t e = 62; e <= 65; e++)
        for (uint32_t m = kOne; m < kEnd; m++) {
            const uint64_t p = (uint64_t)m * m;                  // in units of 2^(2e - 300); FLT_MIN is 2^(174 - 2e) of them
            const bool under = p < 1ull << (174 - 2 * e);
            const uint32_t got = times(make(m, e), make(m, e));
            tried++;
            wrong += (got == 0) != under;
        }
    std::printf("squares %" PRIu64 " wrong %" PRIu64 "\n", tried, wrong);
    return wrong != 0;
}

// For each constant, the significands whose product with it falls in the gap, by integers and by running them.
int constants(int n, char** words) {
    int bad = 0;
    for (int i = 0; i < n; i++) {
        const uint32_t c = (uint32_t)std::strtoul(words[i], nullptr, 16), field = c >> 23 & 0xFF, mc = kOne | (c & (kOne - 1));
        uint64_t gap = 0, ran = 0;
        if (field < 127)
            for (uint32_t m = kOne; m < kEnd; m++) {
                const uint64_t p = (uint64_t)m * mc;
                gap += p < kSmallest && kSmallest - p <= kGap;
                const uint32_t x = make(m, 127u - field);
                ran += times(c, x) != ((p < kSmallest ? 0 : vfp_product(p)) | (c & 0x80000000u));
            }
        const uint64_t expect = kFlushesAfterRounding ? gap : 0;
        bad |= ran != expect;
        std::printf("constant %08X gap %" PRIu64 " ran_as_expected %d\n", c, gap, ran == expect);
    }
    return bad;
}

int eval() {
    unsigned a, b;
    while (std::scanf("%x %x", &a, &b) == 2) std::printf("%08X %08X %08X\n", times(a, b), helper(a, b), over(a, b));
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    enter_mode();
    if (argc > 1 && !std::strcmp(argv[1], "products")) return products();
    if (argc > 1 && !std::strcmp(argv[1], "quotients")) return quotients();
    if (argc > 1 && !std::strcmp(argv[1], "squares")) return squares();
    if (argc > 2 && !std::strcmp(argv[1], "constants")) return constants(argc - 2, argv + 2);
    if (argc > 1 && !std::strcmp(argv[1], "eval")) return eval();
    std::fprintf(stderr, "flush_edge_cli products | quotients | squares | constants <bits>... | eval\n");
    return 2;
}
