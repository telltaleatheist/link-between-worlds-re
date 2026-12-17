// Tests of the vertex shader reference (src/platform/gfx/shader): the 24-bit float, the DVLB reader, every instruction, the flow control, the
// limits and the disassembler. Every expected value is worked out by hand in the comments from the rules in shader.h and docs/shader.md; the
// programs are written word by word with the small encoders below, so no game byte is needed.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "../../src/platform/gfx/shader/shader.h"
#include "../native/quiet_faults.h"

using namespace albw_gfx::shader;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

static uint32_t bits(float f) { uint32_t b; memcpy(&b, &f, 4); return b; }
static const float INF = INFINITY;
static const float NAN_ = NAN;
static bool same(float a, float b) { return bits(a) == bits(b) || (a != a && b != b); }   // bit for bit, any NaN for a NaN
static bool is_pos0(float x) { return bits(x) == 0; }
static bool is_neg0(float x) { return bits(x) == 0x80000000u; }

// ---- encoders ---------------------------------------------------------------------------------------------------------------------------

enum Op : uint32_t {
    ADD = 0, DP3, DP4, DPH, DST, EX2, LG2, LIT, MUL, SGE, SLT, FLR, MAX, MIN, RCP, RSQ, MOVA = 0x12, MOV, DPHI = 0x18, DSTI, SGEI, SLTI,
    BREAK = 0x20, NOP, END, BREAKC, CALL, CALLC, CALLU, IFU, IFC, LOOP, EMIT, SETEMIT, JMPC, JMPU, CMP = 0x2E, MADI = 0x30, MAD = 0x38,
};
// Registers as the source fields number them: inputs 0-15, temporaries 16-31, c0 from 32.
static uint32_t V(int i) { return (uint32_t)i; }
static uint32_t R(int i) { return 0x10u + i; }
static uint32_t C(int i) { return 0x20u + i; }
static uint32_t O(int i) { return (uint32_t)i; }          // an output register as a destination
// A destination temporary is R(i) - 0x10 + 0x10 = R(i) too (destinations 0-15 are outputs, 16-31 temporaries).

// An operand descriptor: destination mask (a string of x, y, z, w), then for each source its selectors ("xyzw" for the register as it is) and negation.
static uint32_t sel(const char* s) { uint32_t v = 0; for (int k = 0; k < 4; k++) v = v << 2 | (uint32_t)(strchr("xyzw", s[k]) - "xyzw"); return v; }
static uint32_t desc(const char* mask = "xyzw", const char* s1 = "xyzw", bool n1 = false, const char* s2 = "xyzw", bool n2 = false, const char* s3 = "xyzw", bool n3 = false) {
    uint32_t m = 0;
    for (const char* p = mask; *p; p++) m |= 8u >> (strchr("xyzw", *p) - "xyzw");
    return m | (uint32_t)n1 << 4 | sel(s1) << 5 | (uint32_t)n2 << 13 | sel(s2) << 14 | (uint32_t)n3 << 22 | sel(s3) << 23;
}
static uint32_t arith(Op op, uint32_t dest, uint32_t s1, uint32_t s2, uint32_t d, uint32_t idx = 0) { return op << 26 | dest << 21 | idx << 19 | s1 << 12 | s2 << 7 | d; }
static uint32_t arith_inv(Op op, uint32_t dest, uint32_t s1, uint32_t s2, uint32_t d, uint32_t idx = 0) { return op << 26 | dest << 21 | idx << 19 | s1 << 14 | s2 << 7 | d; }
static uint32_t cmp(uint32_t s1, uint32_t s2, uint32_t opx, uint32_t opy, uint32_t d, uint32_t idx = 0) { return CMP << 26 | opx << 24 | opy << 21 | idx << 19 | s1 << 12 | s2 << 7 | d; }
static uint32_t mad(Op op, uint32_t dest, uint32_t s1, uint32_t s2, uint32_t s3, uint32_t d, uint32_t idx = 0) {
    return op >= MAD ? (op << 26 | dest << 24 | idx << 22 | s1 << 17 | s2 << 10 | s3 << 5 | d) : (op << 26 | dest << 24 | idx << 22 | s1 << 17 | s2 << 12 | s3 << 5 | d);
}
static uint32_t flow(Op op, uint32_t dest, uint32_t num, uint32_t extra = 0) { return op << 26 | extra << 22 | dest << 10 | num; }
static uint32_t cond(uint32_t kind, bool refx, bool refy) { return kind << 22 | (uint32_t)refy << 24 | (uint32_t)refx << 25; }   // 0 or, 1 and, 2 just x, 3 just y
static const uint32_t END_W = END << 26;

struct Prog {
    Program p;
    Prog() { Entry e; p.entries.push_back(e); p.operand_descriptors.push_back(desc()); }   // descriptor 0: everything as it is
    Prog& add(uint32_t w) { p.code.push_back(w); return *this; }
    uint32_t add_desc(uint32_t d) { p.operand_descriptors.push_back(d); return (uint32_t)p.operand_descriptors.size() - 1; }
};

struct Result {
    Vec4 o[kOutputs];
    Status status = Status::Ok;
    RunTrace trace;
    float x(int reg, int c) const { return o[reg].v[c]; }
};
static Vec4 v4(float x, float y, float z, float w) { Vec4 r; r.v[0] = x; r.v[1] = y; r.v[2] = z; r.v[3] = w; return r; }
static Result go(const Prog& pr, const Uniforms& u, std::initializer_list<Vec4> in = {}, RunOptions opt = RunOptions()) {
    Result r;
    Vec4 inputs[kInputs];
    int k = 0;
    for (const Vec4& v : in) if (k < kInputs) inputs[k++] = v;
    r.status = run(pr.p, pr.p.entries[0], u, inputs, r.o, opt, &r.trace);
    return r;
}
static Uniforms uni_c(std::initializer_list<Vec4> cs) {
    Uniforms u;
    int k = 0;
    for (const Vec4& v : cs) u.f[k++] = v;
    return u;
}
static bool vec_is(const Vec4& v, float a, float b, float c, float d) { return same(v.v[0], a) && same(v.v[1], b) && same(v.v[2], c) && same(v.v[3], d); }

// One instruction on v0 (and v1), the result in o0: for the single-instruction tests.
static Vec4 one(uint32_t word, const Vec4& a, const Vec4& b = Vec4(), const Uniforms& u = Uniforms(), Status* st = nullptr) {
    Prog p;
    p.add(word).add(END_W);
    const Result r = go(p, u, {a, b});
    if (st) *st = r.status;
    return r.o[0];
}

// ---- tests -------------------------------------------------------------------------------------------------------------------------------

// The 24-bit float: words, rounding to nearest even, flush below 2^-62, overflow from 2^64, truncation, NaN and the signed zero.
static void test_sh_float24() {
    // from words: exponent bits 16-22 with bias 63, so 63 is 2^0 and 0x3F0000 is 1.0; mantissa 0x8000 is one half more
    CHECK(f24_from_raw(0x3F0000) == 1.0f && f24_from_raw(0xBF0000) == -1.0f && f24_from_raw(0x400000) == 2.0f && f24_from_raw(0x3E0000) == 0.5f, "words of 1, -1, 2 and 0.5");
    CHECK(f24_from_raw(0x3F8000) == 1.5f && f24_from_raw(0x3F0001) == 1.0f + std::ldexp(1.0f, -16), "1.5 and the smallest step above 1");
    CHECK(f24_from_raw(0x010000) == std::ldexp(1.0f, -62), "the smallest normal number is 2^-62");
    CHECK(f24_from_raw(0x7E0000) == std::ldexp(1.0f, 63) && f24_from_raw(0x7EFFFF) == (float)std::ldexp(2.0 - std::ldexp(1.0, -16), 63), "the largest finite number");
    CHECK(is_pos0(f24_from_raw(0x000000)) && is_neg0(f24_from_raw(0x800000)), "zero and negative zero");
    CHECK(is_pos0(f24_from_raw(0x00FFFF)) && is_neg0(f24_from_raw(0x80FFFF)) && is_pos0(f24_from_raw(0x000001)), "a zero exponent with a mantissa is a denormal: zero, with its sign");
    CHECK(f24_from_raw(0x7F0000) == INF && f24_from_raw(0xFF0000) == -INF && std::isnan(f24_from_raw(0x7F0001)) && std::isnan(f24_from_raw(0xFF8000)), "infinities and NaNs");
    // to words: 3.0 is 1.5 * 2^1, so exponent 64 and mantissa 0x8000
    CHECK(f24_to_raw(1.0f) == 0x3F0000 && f24_to_raw(-1.0f) == 0xBF0000 && f24_to_raw(3.0f) == 0x408000 && f24_to_raw(0.0f) == 0 && f24_to_raw(-0.0f) == 0x800000, "words of 1, -1, 3, 0, -0");
    // ties go to the even mantissa: 1 + 2^-17 is half way between 1 and 1 + 2^-16 (mantissa 0 is even), 1 + 3 * 2^-17 between mantissas 1 and 2 (2 is even)
    CHECK(f24_to_raw(1.0f + std::ldexp(1.0f, -17)) == 0x3F0000, "a tie rounds down to an even mantissa");
    CHECK(f24_to_raw(1.0f + 3 * std::ldexp(1.0f, -17)) == 0x3F0002, "a tie rounds up to an even mantissa");
    CHECK(f24_to_raw(1.0f + std::ldexp(1.0f, -17) + std::ldexp(1.0f, -23)) == 0x3F0001, "above a tie rounds up");
    CHECK(f24_to_raw(2.0f - std::ldexp(1.0f, -17)) == 0x400000, "rounding up out of the all-ones mantissa carries into the exponent");
    CHECK(f24_to_raw(std::ldexp(1.0f, 63)) == 0x7E0000 && f24_to_raw(std::ldexp(1.0f, 64)) == 0x7F0000 && f24_to_raw(-std::ldexp(1.0f, 64)) == 0xFF0000, "2^63 is the top exponent, 2^64 an infinity");
    CHECK(f24_to_raw(std::ldexp(1.0f, -62)) == 0x010000 && f24_to_raw(std::ldexp(1.0f, -63)) == 0 && f24_to_raw(-std::ldexp(1.0f, -70)) == 0x800000, "below 2^-62 is a zero with its sign");
    CHECK(f24_to_raw(INF) == 0x7F0000 && f24_to_raw(-INF) == 0xFF0000 && (f24_to_raw(NAN_) & 0x7F8000) == 0x7F8000, "infinities and NaNs go back");
    // f24_round: the same on doubles, in the three modes
    CHECK(f24_round(1.0) == 1.0f && f24_round(1.0 + std::ldexp(1.0, -17)) == 1.0f && f24_round(1.0 + 3 * std::ldexp(1.0, -17)) == 1.0f + std::ldexp(1.0f, -15), "round: ties to even");
    CHECK(f24_round(1.0 + 3 * std::ldexp(1.0, -17), Float24Mode::Truncate) == 1.0f + std::ldexp(1.0f, -16) && f24_round(-(1.0 + 3 * std::ldexp(1.0, -17)), Float24Mode::Truncate) == -(1.0f + std::ldexp(1.0f, -16)), "truncate cuts the magnitude");
    CHECK(f24_round(1.0 + std::ldexp(1.0, -20), Float24Mode::Float32) == 1.0f + std::ldexp(1.0f, -20) && f24_round(1.0 + std::ldexp(1.0, -20)) == 1.0f, "float32 mode keeps what 24 bits drop");
    CHECK(is_pos0(f24_round(std::ldexp(1.0, -63))) && is_neg0(f24_round(-std::ldexp(1.0, -63))) && f24_round(std::ldexp(1.0, -62)) == std::ldexp(1.0f, -62), "flush below 2^-62, sign kept");
    CHECK(f24_round(std::ldexp(1.0, 64)) == INF && f24_round(-std::ldexp(1.0, 70)) == -INF && f24_round(std::ldexp(1.0, 63)) == std::ldexp(1.0f, 63), "overflow to infinity from 2^64");
    CHECK(f24_round(std::ldexp(2.0 - std::ldexp(1.0, -17), 63)) == INF, "rounding up out of the top exponent is an infinity");
    CHECK(std::isnan(f24_round((double)NAN_)) && f24_round((double)INF) == INF && is_neg0(f24_round(-0.0)), "NaN, infinity and negative zero");
    // load_constants brings the file's words in
    Entry e;
    ConstantEntry c;
    c.kind = kConstFloat; c.reg = 5; c.value[0] = 0x3F0000; c.value[1] = 0xBF0000; c.value[2] = 0x408000; c.value[3] = 0x00FFFF;
    e.constants.push_back(c);
    c = ConstantEntry(); c.kind = kConstInt; c.reg = 2; c.value[0] = 7; c.value[1] = 0x1FF; c.value[2] = 0; c.value[3] = 255;
    e.constants.push_back(c);
    c = ConstantEntry(); c.kind = kConstBool; c.reg = 9; c.value[0] = 3;
    e.constants.push_back(c);
    c = ConstantEntry(); c.kind = kConstFloat; c.reg = 96;      // past the registers: dropped
    e.constants.push_back(c);
    Uniforms u;
    u.load_constants(e);
    CHECK(vec_is(u.f[5], 1.0f, -1.0f, 3.0f, 0.0f), "float constants as 24-bit words");
    CHECK(u.i[2][0] == 7 && u.i[2][1] == 0xFF && u.i[2][2] == 0 && u.i[2][3] == 255 && u.b[9], "int constants keep a byte, a bool its low bit");
}

// ADD MUL DP3 DP4 DPH DST MAD and the "inverted" forms DPHI DSTI SLTI SGEI MADI, with hand-worked values.
static void test_sh_arith() {
    const Vec4 a = v4(1, 2, 3, 4), b = v4(5, 6, 7, 8);
    CHECK(vec_is(one(arith(ADD, O(0), V(0), V(1), 0), a, b), 6, 8, 10, 12), "add");
    CHECK(vec_is(one(arith(MUL, O(0), V(0), V(1), 0), a, b), 5, 12, 21, 32), "mul");
    // dp3 is 1*5 + 2*6 + 3*7 = 38, dp4 adds 4*8 = 70, dph takes the first vector's w as 1: 38 + 1*8 = 46; every enabled component gets the sum
    CHECK(vec_is(one(arith(DP3, O(0), V(0), V(1), 0), a, b), 38, 38, 38, 38), "dp3");
    CHECK(vec_is(one(arith(DP4, O(0), V(0), V(1), 0), a, b), 70, 70, 70, 70), "dp4");
    CHECK(vec_is(one(arith(DPH, O(0), V(0), V(1), 0), a, b), 46, 46, 46, 46), "dph");
    // dst: (1, a.y * b.y, a.z, b.w) = (1, 12, 3, 8)
    CHECK(vec_is(one(arith(DST, O(0), V(0), V(1), 0), a, b), 1, 12, 3, 8), "dst");
    // mad: a * b + c = (5, 12, 21, 32) + (1, 1, 1, 1)
    Prog p;
    p.add(mad(MAD, O(0), V(0), V(1), V(2), 0)).add(END_W);
    CHECK(vec_is(go(p, Uniforms(), {a, b, v4(1, 1, 1, 1)}).o[0], 6, 13, 22, 33), "mad");
    // madi has the wide field on the third source, so it can be a uniform: a * b + c2 = (5, 12, 21, 32) + (10, 20, 30, 40)
    Prog q;
    q.add(mad(MADI, O(0), V(0), V(1), C(2), 0)).add(END_W);
    CHECK(vec_is(go(q, uni_c({v4(0, 0, 0, 0), v4(0, 0, 0, 0), v4(10, 20, 30, 40)}), {a, b}).o[0], 15, 32, 51, 72), "madi");
    // the inverted forms: the first source is a narrow field (an input or a temporary), the second may be a uniform
    const Uniforms u = uni_c({v4(2, 2, 2, 2), v4(0.5f, 0.25f, 2, 8)});
    CHECK(vec_is(one(arith_inv(DPHI, O(0), V(0), C(0), 0), a, b, u), 1 * 2 + 2 * 2 + 3 * 2 + 1 * 2, 14, 14, 14), "dphi: 2 + 4 + 6 + 1 * 2 = 14");
    CHECK(vec_is(one(arith_inv(DSTI, O(0), V(0), C(1), 0), a, b, u), 1, 2 * 0.25f, 3, 8), "dsti: (1, 2 * 0.25, 3, 8)");
    CHECK(vec_is(one(arith_inv(SLTI, O(0), V(0), C(0), 0), a, b, u), 1, 0, 0, 0), "slti: 1 < 2, then not");
    CHECK(vec_is(one(arith_inv(SGEI, O(0), V(0), C(0), 0), a, b, u), 0, 1, 1, 1), "sgei");
    // the dot products start from +0, so a lone -0 product comes out +0 (docs/shader.md)
    CHECK(is_pos0(one(arith(DP3, O(0), V(0), V(1), 0), v4(-0.0f, 0, 0, 0), v4(1, 0, 0, 0)).v[0]), "dp3 of a single -0 product is +0");
    // 0 x infinity is 0 and a NaN operand still gives NaN, in mul, in the dot products and in mad
    CHECK(vec_is(one(arith(MUL, O(0), V(0), V(1), 0), v4(0, INF, -INF, NAN_), v4(INF, 0, 0, 0)), 0, 0, 0, NAN_), "mul: 0 x inf = 0, inf x 0 = 0, NaN stays");
    CHECK(vec_is(one(arith(MUL, O(0), V(0), V(1), 0), v4(INF, 2, -0.0f, NAN_), v4(-1, INF, 5, 0)), -INF, INF, -0.0f, NAN_), "mul: inf x -1, 2 x inf, -0 x 5, NaN x 0");
    CHECK(is_pos0(one(arith(DP4, O(0), V(0), V(1), 0), v4(0, 0, 0, 0), v4(INF, 0, 0, 0)).v[0]), "dp4: 0 x inf = 0 inside a dot product");
    Prog m2;
    m2.add(mad(MAD, O(0), V(0), V(1), V(2), 0)).add(END_W);
    CHECK(vec_is(go(m2, Uniforms(), {v4(0, 1, 1, 1), v4(INF, 1, 1, 1), v4(1, 1, 1, 1)}).o[0], 1, 2, 2, 2), "mad: 0 x inf + 1 = 1");
    // add: inf - inf is NaN, and sums round to 24 bits: 1 + 2^-17 is a tie and rounds to 1
    const Vec4 s = one(arith(ADD, O(0), V(0), V(1), 0), v4(INF, 1, 0, -0.0f), v4(-INF, std::ldexp(1.0f, -17), -0.0f, -0.0f));
    CHECK(std::isnan(s.v[0]) && s.v[1] == 1.0f && is_pos0(s.v[2]) && is_neg0(s.v[3]), "add: inf - inf = NaN, a tie rounds to even, 0 + -0 = +0, -0 + -0 = -0");
    // mul rounds to 24 bits: (1 + 2^-16)^2 = 1 + 2^-15 + 2^-32, which rounds to 1 + 2^-15
    CHECK(one(arith(MUL, O(0), V(0), V(1), 0), v4(1.0f + std::ldexp(1.0f, -16), 0, 0, 0), v4(1.0f + std::ldexp(1.0f, -16), 0, 0, 0)).v[0] == 1.0f + std::ldexp(1.0f, -15), "mul rounds to 24 bits");
    // overflow and underflow of the 24-bit range: 2^40 * 2^40 is an infinity, 2^-40 * 2^-40 is a zero (the 32-bit float would keep both)
    CHECK(vec_is(one(arith(MUL, O(0), V(0), V(1), 0), v4(std::ldexp(1.0f, 40), std::ldexp(1.0f, -40), -std::ldexp(1.0f, 40), 1), v4(std::ldexp(1.0f, 40), std::ldexp(1.0f, -40), std::ldexp(1.0f, 40), 1)), INF, 0.0f, -INF, 1), "mul overflows to infinity and flushes to zero");
}

// Swizzles, negation and destination masks, with the sources named by an operand descriptor; and descriptor numbers past the table.
static void test_sh_swizzle_mask() {
    Prog p;
    const uint32_t d1 = p.add_desc(desc("xyzw", "wzyx"));                       // reversed
    const uint32_t d2 = p.add_desc(desc("xw", "xxyy"));                         // write x and w only
    const uint32_t d3 = p.add_desc(desc("yz", "xyzw", true));                   // negated source 1, write y and z
    const uint32_t d4 = p.add_desc(desc("xyzw", "xyzw", false, "wwww", true));  // source 2 negated after the swizzle
    const uint32_t d5 = p.add_desc(desc(""));                                   // no component written
    p.add(arith(MOV, O(0), V(0), 0, d1)).add(arith(MOV, O(1), V(0), 0, d2)).add(arith(MOV, O(2), V(0), 0, d3)).add(arith(ADD, O(3), V(0), V(1), d4)).add(arith(MOV, O(4), V(0), 0, d5)).add(END_W);
    const Result r = go(p, Uniforms(), {v4(1, 2, 3, 4), v4(10, 20, 30, 40)});
    CHECK(vec_is(r.o[0], 4, 3, 2, 1), "wzyx");
    CHECK(vec_is(r.o[1], 1, 0, 0, 2), "xxyy written to x and w only: o1.x = 1, o1.w = 2, the rest untouched (zero)");
    CHECK(vec_is(r.o[2], 0, -2, -3, 0), "negated, written to y and z");
    CHECK(vec_is(r.o[3], 1 - 40, 2 - 40, 3 - 40, 4 - 40), "source 2 w w w w negated");
    CHECK(vec_is(r.o[4], 0, 0, 0, 0), "an empty mask writes nothing");
    // a descriptor number past the table reads as zero: mask empty, nothing written
    Prog q;
    q.add(arith(MOV, O(0), V(0), 0, 100)).add(END_W);
    CHECK(vec_is(go(q, Uniforms(), {v4(1, 2, 3, 4)}).o[0], 0, 0, 0, 0), "descriptor 100 of a one-row table: no write");
    // the destination may be a source: r0 = r0 + r0 reads both before it writes; a temporary is 0x10 + n as a destination
    Prog t;
    t.add(arith(MOV, R(0), V(0), 0, 0)).add(arith(ADD, R(0), R(0), R(0), 0)).add(arith(MOV, O(0), R(0), 0, 0)).add(END_W);
    CHECK(vec_is(go(t, Uniforms(), {v4(1, 2, 3, 4)}).o[0], 2, 4, 6, 8), "r0 = r0 + r0");
    // a source swizzle of a uniform with a negated copy of itself added is zero, with negative zero staying out: x + (-x) = +0
    Prog z;
    const uint32_t dn = z.add_desc(desc("xyzw", "xyzw", false, "xyzw", true));
    z.add(arith(ADD, O(0), C(0), C(0), dn)).add(END_W);
    CHECK(vec_is(go(z, uni_c({v4(1, -2, 0, -0.0f)})).o[0], 0, 0, 0, 0) && is_pos0(go(z, uni_c({v4(1, -2, 0, -0.0f)})).o[0].v[3]), "x + -x is +0");
}

// RCP RSQ EX2 LG2 FLR: one result in every enabled component, from the first component of the source.
static void test_sh_special() {
    auto f = [&](Op op, float x) { return one(arith(op, O(0), V(0), 0, 0), v4(x, 99, 99, 99)); };
    // rcp(4) = 0.25; rcp(3) = 0.333.. = 1.0101010101010101 * 2^-2, so exponent 61, mantissa 0x5555: word 0x3D5555
    CHECK(vec_is(f(RCP, 4), 0.25f, 0.25f, 0.25f, 0.25f), "rcp 4 in every component");
    CHECK(bits(f(RCP, 3).v[2]) == bits(f24_from_raw(0x3D5555)), "rcp 3 rounds to 24 bits");
    CHECK(f(RCP, 0).v[0] == INF && f(RCP, -0.0f).v[0] == -INF && is_pos0(f(RCP, INF).v[0]) && is_neg0(f(RCP, -INF).v[0]) && std::isnan(f(RCP, NAN_).v[0]), "rcp of 0, -0, inf, -inf, NaN");
    CHECK(f(RCP, std::ldexp(1.0f, -62)).v[0] == std::ldexp(1.0f, 62) && f(RCP, -std::ldexp(1.0f, 62)).v[0] == -std::ldexp(1.0f, -62), "rcp across the range");
    // rsq(4) = 0.5; rsq(2) = 0.7071.. = 1.0110101000001010 * 2^-1: exponent 62, mantissa 0x6A0A
    CHECK(f(RSQ, 4).v[3] == 0.5f && f(RSQ, 1).v[0] == 1.0f, "rsq 4 and 1");
    CHECK(bits(f(RSQ, 2).v[1]) == bits(f24_from_raw(0x3E6A0A)), "rsq 2 rounds to 24 bits");
    CHECK(f(RSQ, 0).v[0] == INF && f(RSQ, -0.0f).v[0] == -INF && std::isnan(f(RSQ, -1).v[0]) && is_pos0(f(RSQ, INF).v[0]) && std::isnan(f(RSQ, NAN_).v[0]), "rsq of 0, -0, -1, inf, NaN");
    // ex2: 2^3 = 8, 2^-1 = 0.5, 2^0 = 1, 2^100 is past the range (infinity), 2^-100 is flushed to zero
    CHECK(f(EX2, 3).v[0] == 8.0f && f(EX2, -1).v[0] == 0.5f && f(EX2, 0).v[0] == 1.0f && f(EX2, 0.5f).v[0] == f24_round(std::sqrt(2.0)), "ex2 3, -1, 0, 0.5");
    CHECK(f(EX2, 100).v[0] == INF && is_pos0(f(EX2, -100).v[0]) && f(EX2, INF).v[0] == INF && is_pos0(f(EX2, -INF).v[0]) && std::isnan(f(EX2, NAN_).v[0]), "ex2 out of range and specials");
    CHECK(f(EX2, 63).v[0] == std::ldexp(1.0f, 63) && f(EX2, 64).v[0] == INF && f(EX2, -62).v[0] == std::ldexp(1.0f, -62) && is_pos0(f(EX2, -63).v[0]), "ex2 at the edges of the range");
    // lg2: log2(8) = 3, log2(1) = 0, log2(0.5) = -1; log2(3) = 1.1000.. : exponent 63, mantissa 0x95C0
    CHECK(f(LG2, 8).v[0] == 3.0f && is_pos0(f(LG2, 1).v[0]) && f(LG2, 0.5f).v[0] == -1.0f, "lg2 8, 1, 0.5");
    CHECK(bits(f(LG2, 3).v[0]) == bits(f24_from_raw(0x3F95C0)), "lg2 3 rounds to 24 bits");
    CHECK(f(LG2, 0).v[0] == -INF && std::isnan(f(LG2, -1).v[0]) && f(LG2, INF).v[0] == INF && f(LG2, -0.0f).v[0] == -INF, "lg2 of 0, -1, inf, -0");
    // flr works on each component: floor(2.75) = 2, floor(-2.25) = -3, floor(-0.0) = -0, floor(3) = 3
    CHECK(vec_is(one(arith(FLR, O(0), V(0), 0, 0), v4(2.75f, -2.25f, -0.0f, 3)), 2, -3, -0.0f, 3), "flr");
    CHECK(vec_is(one(arith(FLR, O(0), V(0), 0, 0), v4(-0.5f, INF, -INF, NAN_)), -1, INF, -INF, NAN_), "flr of -0.5, inf, -inf, NaN");
}

// SLT SGE MAX MIN and CMP, with NaN: a compare with a NaN is false.
static void test_sh_compare() {
    const Vec4 a = v4(1, 2, NAN_, 0), b = v4(2, 2, 0, NAN_);
    CHECK(vec_is(one(arith(SLT, O(0), V(0), V(1), 0), a, b), 1, 0, 0, 0), "slt: 1 < 2, 2 < 2, NaN < 0, 0 < NaN");
    CHECK(vec_is(one(arith(SGE, O(0), V(0), V(1), 0), a, b), 0, 1, 0, 0), "sge: 1 >= 2, 2 >= 2, NaN >= 0, 0 >= NaN");
    // max(a, b) is "a > b ? a : b", min(a, b) is "a < b ? a : b": a NaN as the first operand gives the second, as the second gives itself
    CHECK(vec_is(one(arith(MAX, O(0), V(0), V(1), 0), a, b), 2, 2, 0, NAN_), "max: 2, 2 (equal gives the second), max(NaN, 0) = 0, max(0, NaN) = NaN");
    CHECK(vec_is(one(arith(MIN, O(0), V(0), V(1), 0), a, b), 1, 2, 0, NAN_), "min: 1, 2, min(NaN, 0) = 0, min(0, NaN) = NaN");
    // max(-0, +0): -0 > +0 is false, so the second (+0); max(+0, -0): +0 > -0 is false, so the second (-0)
    CHECK(is_pos0(one(arith(MAX, O(0), V(0), V(1), 0), v4(-0.0f, 0, 0, 0), v4(0.0f, 0, 0, 0)).v[0]) && is_neg0(one(arith(MAX, O(0), V(0), V(1), 0), v4(0.0f, 0, 0, 0), v4(-0.0f, 0, 0, 0)).v[0]), "max of the two zeros gives the second");
    // cmp: only x and y are compared, each with its own operation: 0 ==, 1 !=, 2 <, 3 <=, 4 >, 5 >=; 6 and 7 leave the code as it was
    const Vec4 l = v4(3, 5, 0, 0), r = v4(3, 4, 0, 0);
    const bool want[6][2] = {{true, false}, {false, true}, {false, false}, {true, false}, {false, true}, {true, true}};   // 3 op 3, 5 op 4
    for (uint32_t k = 0; k < 6; k++) {
        Prog p;
        p.add(cmp(V(0), V(1), k, k, 0)).add(END_W);
        const Result res = go(p, Uniforms(), {l, r});
        CHECK(res.trace.cc[0] == want[k][0] && res.trace.cc[1] == want[k][1], "cmp operation");
    }
    Prog q;     // x with <, y with >=: (3 < 3, 5 >= 4)
    q.add(cmp(V(0), V(1), 2, 5, 0)).add(END_W);
    CHECK(!go(q, Uniforms(), {l, r}).trace.cc[0] && go(q, Uniforms(), {l, r}).trace.cc[1], "cmp x and y have their own operations");
    Prog n;     // NaN: every comparison but != is false
    n.add(cmp(V(0), V(1), 1, 0, 0)).add(END_W);
    const Result rn = go(n, Uniforms(), {v4(NAN_, NAN_, 0, 0), v4(NAN_, 1, 0, 0)});
    CHECK(rn.trace.cc[0] && !rn.trace.cc[1], "cmp: NaN != NaN, NaN == 1 is false");
    Prog h;     // first set the code to (true, true), then compare with the unknown operations 6 and 7: unchanged
    h.add(cmp(V(0), V(0), 0, 0, 0)).add(cmp(V(0), V(1), 6, 7, 0)).add(END_W);
    const Result rh = go(h, Uniforms(), {l, v4(9, 9, 9, 9)});
    CHECK(rh.trace.cc[0] && rh.trace.cc[1], "cmp with operations 6 and 7 leaves the code (hardware question)");
    // the second compare's opcode bit 0 is ignored: 0x2F is cmp too
    Prog o;      // the x operation's top bit is the opcode's low bit: x with >= (5) makes the opcode field 0x2F
    o.add(cmp(V(0), V(1), 5, 0, 0)).add(END_W);
    CHECK((o.p.code[0] >> 26) == 0x2F && go(o, Uniforms(), {l, r}).trace.cc[0] && !go(o, Uniforms(), {l, r}).trace.cc[1], "opcode 0x2F is cmp: 3 >= 3 true, 5 == 4 false");
}

// MOVA and indexing the uniforms by a0.x, a0.y and aL: truncation, the range of an offset, the wrap past the registers.
static void test_sh_address() {
    Uniforms u;
    for (int i = 0; i < kFloatUniforms; i++) u.f[i] = v4((float)i, 0, 0, 0);
    auto at = [&](float x, float y, int c, uint32_t sel_) {     // mova a0.xy from (x, y), then mov o0, c[c + a<sel>]
        Prog p;
        const uint32_t dxy = p.add_desc(desc("xy"));
        p.add(arith(MOVA, 0, V(0), 0, dxy)).add(arith(MOV, O(0), C(c), 0, 0, sel_)).add(END_W);
        const Result r = go(p, u, {v4(x, y, 0, 0)});
        return r;
    };
    CHECK(at(2.9f, 0, 10, 1).o[0].v[0] == 12.0f && at(2.9f, 0, 10, 1).trace.a[0] == 2, "mova truncates 2.9 to 2");
    CHECK(at(-2.9f, 0, 10, 1).o[0].v[0] == 8.0f && at(-2.9f, 0, 10, 1).trace.a[0] == -2, "mova truncates -2.9 to -2");
    CHECK(at(0, 3, 10, 2).o[0].v[0] == 13.0f && at(0, 3, 10, 2).trace.a[1] == 3, "a0.y indexes by selector 2");
    CHECK(at(1, 3, 10, 0).o[0].v[0] == 10.0f, "selector 0 does not index");
    CHECK(vec_is(at(127, 0, 0, 1).o[0], 1, 1, 1, 1) && vec_is(at(100, 0, 0, 1).o[0], 1, 1, 1, 1), "c0 + 127 and c0 + 100 are past c95: ones");
    // an offset outside -128..127 counts as 0
    CHECK(at(200, 0, 10, 1).o[0].v[0] == 10.0f && at(-200, 0, 10, 1).o[0].v[0] == 10.0f && at(1e10f, 0, 10, 1).o[0].v[0] == 10.0f && at(-1e10f, 0, 10, 1).o[0].v[0] == 10.0f && at(NAN_, 0, 10, 1).o[0].v[0] == 10.0f, "an offset past the 8-bit range reads as zero");
    CHECK(at(-128, 0, 90, 1).o[0].v[0] == 90.0f, "an offset of -128 is in range: c90 - 128 wraps modulo 128 back to c90");
    // an index past c95 is all ones; below c0 it wraps through 127 (also past c95); the index is taken modulo 128
    CHECK(vec_is(at(10, 0, 90, 1).o[0], 1, 1, 1, 1), "c90 + 10 = 100 is past c95: ones");
    CHECK(at(5, 0, 90, 1).o[0].v[0] == 95.0f && vec_is(at(6, 0, 90, 1).o[0], 1, 1, 1, 1), "c90 + 5 = c95, c90 + 6 is past it");
    CHECK(at(-5, 0, 5, 1).o[0].v[0] == 0.0f && vec_is(at(-6, 0, 5, 1).o[0], 1, 1, 1, 1), "c5 - 5 = c0, c5 - 6 wraps to 127: ones");
    // a source that is an input or a temporary ignores the address register
    Prog p;
    const uint32_t dxy = p.add_desc(desc("xy"));
    p.add(arith(MOVA, 0, V(0), 0, dxy)).add(arith(MOV, O(0), V(1), 0, 0, 1)).add(END_W);
    CHECK(vec_is(go(p, u, {v4(3, 0, 0, 0), v4(7, 8, 9, 10)}).o[0], 7, 8, 9, 10), "an input is not indexed");
    // mova obeys the destination mask and takes the swizzled source: mask x only leaves a0.y as it was
    Prog q;
    const uint32_t dqxy = q.add_desc(desc("xy")), dy = q.add_desc(desc("y", "yyyy"));
    q.add(arith(MOVA, 0, V(0), 0, dqxy)).add(arith(MOVA, 0, V(1), 0, dy)).add(END_W);
    CHECK(go(q, u, {v4(4, 6, 0, 0), v4(9, 9, 9, 9)}).trace.a[0] == 4 && go(q, u, {v4(4, 6, 0, 0), v4(9, 9, 9, 9)}).trace.a[1] == 9, "mova y with a yyyy swizzle writes a0.y only (from v1.y)");
    // indexing the second source of an inverted form, and the third of madi
    Prog s;
    const uint32_t dsx = s.add_desc(desc("xy"));
    s.add(arith(MOVA, 0, V(0), 0, dsx)).add(arith_inv(SLTI, O(0), V(1), C(20), 0, 1)).add(END_W);
    // a0.x = 3 makes c20 into c23 = (23, 0, 0, 0): 22.5 < 23 is true and every other component is not (without the index c20 = 20 gives 0 everywhere)
    CHECK(vec_is(go(s, u, {v4(3, 0, 0, 0), v4(22.5f, 22.5f, 24.5f, 0)}).o[0], 1, 0, 0, 0), "slti indexes its second source");
}

// IFU, IFC, JMPU, JMPC: the layouts and the else part.
static void test_sh_if() {
    const Vec4 A = v4(1, 1, 1, 1), B = v4(2, 2, 2, 2);
    // ifu b0, else at 3, two instructions in the else part:  then = 1 2, else = 3 4
    auto ifu = [&](bool b0) {
        Prog p;
        p.add(flow(IFU, 3, 2, 0)).add(arith(MOV, O(0), C(0), 0, 0)).add(arith(MOV, O(1), C(0), 0, 0)).add(arith(MOV, O(0), C(1), 0, 0)).add(arith(MOV, O(1), C(1), 0, 0)).add(arith(MOV, O(2), C(0), 0, 0)).add(END_W);
        Uniforms u = uni_c({A, B});
        u.b[0] = b0;
        return go(p, u);
    };
    Result t = ifu(true), f = ifu(false);
    CHECK(vec_is(t.o[0], 1, 1, 1, 1) && vec_is(t.o[1], 1, 1, 1, 1) && vec_is(t.o[2], 1, 1, 1, 1), "ifu true: the then part runs, the else part is skipped, the code after runs");
    CHECK(vec_is(f.o[0], 2, 2, 2, 2) && vec_is(f.o[1], 2, 2, 2, 2) && vec_is(f.o[2], 1, 1, 1, 1), "ifu false: the else part runs, the code after runs");
    CHECK(t.trace.instructions == 5 && f.trace.instructions == 5, "five instructions run either way");
    CHECK(t.trace.max_if_depth == 1 && f.trace.max_if_depth == 0, "the stack depth reached");
    // an if with no else part (zero instructions): false jumps over the then part
    Prog q;
    q.add(flow(IFU, 2, 0, 3)).add(arith(MOV, O(0), C(1), 0, 0)).add(arith(MOV, O(1), C(1), 0, 0)).add(END_W);
    Uniforms u = uni_c({A, B});
    CHECK(vec_is(go(q, u).o[0], 0, 0, 0, 0), "ifu b3 false with no else: the then part is skipped");
    u.b[3] = true;
    CHECK(vec_is(go(q, u).o[0], 2, 2, 2, 2), "ifu b3 true: the then part runs");
    // ifc on the code: cmp sets (x, y) = (1 < 2, 3 < 2) = (true, false); the conditions: or, and, just x, just y, with each reference value
    auto ifc = [&](uint32_t c) {
        Prog p;
        p.add(cmp(V(0), V(1), 2, 2, 0)).add(flow(IFC, 4, 0, c >> 22)).add(arith(MOV, O(0), C(1), 0, 0)).add(arith(MOV, O(1), C(1), 0, 0)).add(END_W);
        // the cmp's own bits sit in 24-26 and 21-23; ifc's condition is patched in below
        p.p.code[1] = IFC << 26 | c | 4u << 10;
        return go(p, uni_c({A, B}), {v4(1, 3, 0, 0), v4(2, 2, 0, 0)});
    };
    // with (x, y) = (true, false): or(refx = 1, refy = 1) = true || false = true
    CHECK(vec_is(ifc(cond(0, true, true)).o[0], 2, 2, 2, 2) && vec_is(ifc(cond(0, false, false)).o[0], 2, 2, 2, 2), "ifc or: (x == 1) || (y == 1) and (x == 0) || (y == 0)");
    CHECK(vec_is(ifc(cond(0, false, true)).o[0], 0, 0, 0, 0), "ifc or: (x == 0) || (y == 1) is false");
    CHECK(vec_is(ifc(cond(1, true, false)).o[0], 2, 2, 2, 2) && vec_is(ifc(cond(1, true, true)).o[0], 0, 0, 0, 0), "ifc and: (1, 0) true, (1, 1) false");
    CHECK(vec_is(ifc(cond(2, true, true)).o[0], 2, 2, 2, 2) && vec_is(ifc(cond(2, false, false)).o[0], 0, 0, 0, 0), "ifc just x");
    CHECK(vec_is(ifc(cond(3, true, true)).o[0], 0, 0, 0, 0) && vec_is(ifc(cond(3, true, false)).o[0], 2, 2, 2, 2), "ifc just y");
    // nested: two ifu, depth 2; the inner else is reached through the outer then part
    Prog n;
    n.add(flow(IFU, 7, 1, 0)).add(flow(IFU, 4, 1, 1)).add(arith(MOV, O(0), C(0), 0, 0)).add(NOP << 26 | 0).add(arith(MOV, O(0), C(1), 0, 0)).add(NOP << 26).add(NOP << 26)
        .add(arith(MOV, O(1), C(1), 0, 0)).add(END_W);
    // layout: 0 ifu b0 (else 7, one instruction at 7); 1 ifu b1 (else 4, one instruction at 4); 2 mov o0 c0; 3 nop; 4 mov o0 c1 (inner else); 5 nop; 6 nop; 7 mov o1 c1 (outer else)
    Uniforms nu = uni_c({A, B});
    nu.b[0] = true; nu.b[1] = true;
    Result n1 = go(n, nu);
    CHECK(vec_is(n1.o[0], 1, 1, 1, 1) && vec_is(n1.o[1], 0, 0, 0, 0) && n1.trace.max_if_depth == 2, "both true: the inner then part, nothing else");
    nu.b[1] = false;
    Result n2 = go(n, nu);
    CHECK(vec_is(n2.o[0], 2, 2, 2, 2) && vec_is(n2.o[1], 0, 0, 0, 0), "outer true, inner false: the inner else part (a jump to 4 is not an else end)");
    nu.b[0] = false;
    Result n3 = go(n, nu);
    CHECK(vec_is(n3.o[0], 0, 0, 0, 0) && vec_is(n3.o[1], 2, 2, 2, 2), "outer false: the outer else part");
    // jmpu: jumps when the bool equals !(count & 1): count 0 jumps on true, count 1 on false
    auto jmpu = [&](uint32_t cnt, bool b) {
        Prog p;
        p.add(flow(JMPU, 3, cnt, 0)).add(arith(MOV, O(0), C(1), 0, 0)).add(END_W).add(arith(MOV, O(1), C(1), 0, 0)).add(END_W);
        Uniforms u = uni_c({A, B});
        u.b[0] = b;
        return go(p, u);
    };
    CHECK(vec_is(jmpu(0, true).o[0], 0, 0, 0, 0) && vec_is(jmpu(0, true).o[1], 2, 2, 2, 2), "jmpu count 0 jumps on true");
    CHECK(vec_is(jmpu(0, false).o[0], 2, 2, 2, 2) && vec_is(jmpu(0, false).o[1], 0, 0, 0, 0), "jmpu count 0 falls through on false");
    CHECK(vec_is(jmpu(1, false).o[1], 2, 2, 2, 2) && vec_is(jmpu(1, true).o[0], 2, 2, 2, 2), "jmpu count 1 jumps on false");
    // jmpc by the code: cmp 1 < 2 sets x true; jump when x == 1 (just x)
    Prog jc;
    jc.add(cmp(V(0), V(1), 2, 2, 0)).add(0).add(arith(MOV, O(0), C(1), 0, 0)).add(END_W).add(arith(MOV, O(1), C(1), 0, 0)).add(END_W);
    jc.p.code[1] = JMPC << 26 | cond(2, true, false) | 4u << 10;
    Result rj = go(jc, uni_c({A, B}), {v4(1, 1, 0, 0), v4(2, 2, 0, 0)});
    CHECK(vec_is(rj.o[0], 0, 0, 0, 0) && vec_is(rj.o[1], 2, 2, 2, 2), "jmpc just x with x true jumps");
    jc.p.code[1] = JMPC << 26 | cond(2, false, false) | 4u << 10;
    rj = go(jc, uni_c({A, B}), {v4(1, 1, 0, 0), v4(2, 2, 0, 0)});
    CHECK(vec_is(rj.o[0], 2, 2, 2, 2) && vec_is(rj.o[1], 0, 0, 0, 0), "jmpc just x == 0 with x true falls through");
}

// CALL, CALLC, CALLU: the body is `count` instructions from the target; the return is to the instruction after the call.
static void test_sh_call() {
    const Vec4 A = v4(1, 1, 1, 1), B = v4(2, 2, 2, 2);
    // 0 call 4, 1 instruction; 1 mov o1 c1; 2 end; 3 nop; 4 mov o0 c0 (the body)
    Prog p;
    p.add(flow(CALL, 4, 1)).add(arith(MOV, O(1), C(1), 0, 0)).add(END_W).add(NOP << 26).add(arith(MOV, O(0), C(0), 0, 0));
    Result r = go(p, uni_c({A, B}));
    CHECK(vec_is(r.o[0], 1, 1, 1, 1) && vec_is(r.o[1], 2, 2, 2, 2) && r.trace.max_call_depth == 1, "call runs the body and returns to the next instruction");
    // a body of two instructions, then the return
    Prog q;
    q.add(flow(CALL, 4, 2)).add(arith(MOV, O(2), C(1), 0, 0)).add(END_W).add(NOP << 26).add(arith(MOV, O(0), C(0), 0, 0)).add(arith(MOV, O(1), C(0), 0, 0));
    Result rq = go(q, uni_c({A, B}));
    CHECK(vec_is(rq.o[0], 1, 1, 1, 1) && vec_is(rq.o[1], 1, 1, 1, 1) && vec_is(rq.o[2], 2, 2, 2, 2), "a two-instruction body");
    // callu on b2; callc on the code
    auto callu = [&](bool b) {
        Prog p;
        p.add(flow(CALLU, 3, 1, 2)).add(arith(MOV, O(1), C(1), 0, 0)).add(END_W).add(arith(MOV, O(0), C(0), 0, 0));
        Uniforms u = uni_c({A, B});
        u.b[2] = b;
        return go(p, u);
    };
    CHECK(vec_is(callu(true).o[0], 1, 1, 1, 1) && vec_is(callu(true).o[1], 2, 2, 2, 2), "callu true");
    CHECK(vec_is(callu(false).o[0], 0, 0, 0, 0) && vec_is(callu(false).o[1], 2, 2, 2, 2), "callu false: skipped, the code after runs");
    auto callc = [&](uint32_t c) {
        Prog p;
        p.add(cmp(V(0), V(1), 2, 2, 0)).add(IFC << 26).add(arith(MOV, O(1), C(1), 0, 0)).add(END_W).add(arith(MOV, O(0), C(0), 0, 0));
        p.p.code[1] = CALLC << 26 | c | 4u << 10 | 1u;
        return go(p, uni_c({A, B}), {v4(1, 3, 0, 0), v4(2, 2, 0, 0)});     // x true, y false
    };
    CHECK(vec_is(callc(cond(2, true, false)).o[0], 1, 1, 1, 1) && vec_is(callc(cond(3, true, false)).o[0], 1, 1, 1, 1) && vec_is(callc(cond(3, true, true)).o[0], 0, 0, 0, 0), "callc by the code");
    // two calls nested: the outer body is one call instruction then one mov; the inner body one mov
    // 0 call 4 (3 instructions: 4, 5, 6); 1 mov o3; 2 end; 3 nop; 4 call 7 (1 instruction); 5 mov o1; 6 mov o2; 7 mov o0
    Prog n;
    n.add(flow(CALL, 4, 3)).add(arith(MOV, O(3), C(1), 0, 0)).add(END_W).add(NOP << 26).add(flow(CALL, 7, 1)).add(arith(MOV, O(1), C(1), 0, 0)).add(arith(MOV, O(2), C(1), 0, 0)).add(arith(MOV, O(0), C(0), 0, 0));
    Result rn = go(n, uni_c({A, B}));
    CHECK(vec_is(rn.o[0], 1, 1, 1, 1) && vec_is(rn.o[1], 2, 2, 2, 2) && vec_is(rn.o[2], 2, 2, 2, 2) && vec_is(rn.o[3], 2, 2, 2, 2) && rn.trace.max_call_depth == 2, "nested calls");
    // a call whose body ends exactly where the caller's body ends: both scopes close on that instruction, the inner return first
    // 0 call 3 (3 instructions: 3, 4, 5); 1 mov o3; 2 end; 3 mov o1; 4 call 5 (1 instruction); 5 mov o0 (the end of both bodies)
    Prog e;
    e.add(flow(CALL, 3, 3)).add(arith(MOV, O(3), C(1), 0, 0)).add(END_W).add(arith(MOV, O(1), C(1), 0, 0)).add(flow(CALL, 5, 1)).add(arith(MOV, O(0), C(0), 0, 0));
    Result re = go(e, uni_c({A, B}));
    CHECK(vec_is(re.o[0], 1, 1, 1, 1) && vec_is(re.o[1], 2, 2, 2, 2) && vec_is(re.o[3], 2, 2, 2, 2), "the inner and the outer body end together");
    // Calls that are the last instruction of the call around them end on the same instruction. Three of them close together and the code returns
    // to the first call's next instruction (1: mov o3). Four close together and the fourth does not move the counter (the hardware bug the
    // sources note): the counter keeps the third return address (8), so the code runs on from inside the outer body and never reaches 1.
    //  0 call 4 (4 instructions: 4-7, end 8)  1 mov o3  2 end  3 nop  4-6 nop  7 call 8 (3: 8-10, end 11)  8-9 nop  10 call 11 (2: 11-12, end 13)
    //  11 mov o0  12 mov o1 (the three-deep form) or call 13 (1: 13, end 14) then 13 mov o1 (the four-deep form)  then end
    Prog three;
    three.add(flow(CALL, 4, 4)).add(arith(MOV, O(3), C(1), 0, 0)).add(END_W).add(NOP << 26).add(NOP << 26).add(NOP << 26).add(NOP << 26).add(flow(CALL, 8, 3))
        .add(NOP << 26).add(NOP << 26).add(flow(CALL, 11, 2)).add(arith(MOV, O(0), C(0), 0, 0)).add(arith(MOV, O(1), C(0), 0, 0)).add(END_W);
    Result r3 = go(three, uni_c({A, B}));
    CHECK(r3.status == Status::Ok && r3.trace.max_call_depth == 3 && vec_is(r3.o[3], 2, 2, 2, 2) && vec_is(r3.o[0], 1, 1, 1, 1), "three scopes end together: the return is to the first call");
    Prog four;
    four.add(flow(CALL, 4, 4)).add(arith(MOV, O(3), C(1), 0, 0)).add(END_W).add(NOP << 26).add(NOP << 26).add(NOP << 26).add(NOP << 26).add(flow(CALL, 8, 3))
        .add(NOP << 26).add(NOP << 26).add(flow(CALL, 11, 2)).add(arith(MOV, O(0), C(0), 0, 0)).add(flow(CALL, 13, 1)).add(arith(MOV, O(1), C(0), 0, 0)).add(END_W);
    Result r4 = go(four, uni_c({A, B}));
    CHECK(r4.status == Status::Ok && r4.trace.max_call_depth == 4 && vec_is(r4.o[3], 0, 0, 0, 0) && vec_is(r4.o[1], 1, 1, 1, 1), "four scopes end together: the last pop leaves the counter at the third return address");
}

// LOOP: the count, aL, the step, BREAK and BREAKC, and what aL is after a nested loop.
static void test_sh_loop() {
    // i0 = (x = 2, y = 5, z = 1): three iterations, aL = 5, 6, 7; the body adds c[9 + aL - 5]... here c4[aL] = c9, c10, c11 into r0.x
    Uniforms u;
    for (int i = 0; i < kFloatUniforms; i++) u.f[i] = v4(0, 0, 0, 0);
    u.f[9] = v4(1, 0, 0, 0); u.f[10] = v4(2, 0, 0, 0); u.f[11] = v4(4, 0, 0, 0); u.f[12] = v4(8, 0, 0, 0);
    u.i[0][0] = 2; u.i[0][1] = 5; u.i[0][2] = 1;
    // 0 loop i0 ... last instruction 2; 1 add r0 r0 c4[aL]; 2 nop; 3 mov o0 r0; 4 end
    Prog p;
    p.add(flow(LOOP, 2, 0, 0)).add(arith(ADD, R(0), C(4), R(0), 0, 3)).add(NOP << 26).add(arith(MOV, O(0), R(0), 0, 0)).add(END_W);
    Result r = go(p, u);
    CHECK(vec_is(r.o[0], 7, 0, 0, 0), "three iterations add c9 + c10 + c11 = 1 + 2 + 4");
    CHECK(r.trace.a[2] == 8 && r.trace.max_loop_depth == 1 && r.trace.instructions == 1 + 3 * 2 + 2, "aL is stepped after every pass; 1 + 3 * 2 + 2 instructions");
    // a count of 0 is one pass; a step of 2
    u.i[0][0] = 0; u.i[0][2] = 2;
    Result r1 = go(p, u);
    CHECK(vec_is(r1.o[0], 1, 0, 0, 0) && r1.trace.a[2] == 7, "x = 0 is one pass, aL steps by 2");
    // break: the loop ends at once and the code after the loop runs; breakc on the code does the same
    u.i[0][0] = 5; u.i[0][2] = 1;
    // 0 loop; 1 add; 2 break; 3 mov o0 r0 (the instruction after the body: the body's last instruction is 2); 4 end
    Prog b;
    b.add(flow(LOOP, 2, 0, 0)).add(arith(ADD, R(0), C(4), R(0), 0, 3)).add(BREAK << 26).add(arith(MOV, O(0), R(0), 0, 0)).add(END_W);
    Result rb = go(b, u);
    CHECK(vec_is(rb.o[0], 1, 0, 0, 0) && rb.trace.max_loop_depth == 1, "break after the first pass");
    Prog bc;
    bc.add(cmp(C(4), C(4), 0, 0, 0)).add(flow(LOOP, 3, 0, 0)).add(arith(ADD, R(0), C(4), R(0), 0, 3)).add(BREAKC << 26 | cond(2, false, false)).add(arith(MOV, O(0), R(0), 0, 0)).add(END_W);
    // the cmp makes x true; breakc just x with refx = 0 is false, so the loop runs all six passes: 1 + 2 + 4 + 8 + 0 + 0
    Result rc = go(bc, u);
    CHECK(vec_is(rc.o[0], 15, 0, 0, 0), "breakc false: all six passes (c9 to c14 = 1 + 2 + 4 + 8)");
    bc.p.code[3] = BREAKC << 26 | cond(2, true, false);
    Result rd = go(bc, u);
    CHECK(vec_is(rd.o[0], 1, 0, 0, 0), "breakc true: out after the first pass");
    // a break with no loop open does nothing
    Prog nb;
    nb.add(BREAK << 26).add(arith(MOV, O(0), C(9), 0, 0)).add(END_W);
    CHECK(vec_is(go(nb, u).o[0], 1, 0, 0, 0), "break outside a loop is ignored");
    // nested loops: the outer (x = 1, y = 10, z = 1) holds the inner (x = 1, y = 20, z = 1); at the end of the inner loop aL is put back to the
    // value it was saved with, which is the inner loop's own first value (the Azahar behavior, docs/shader.md question 5)
    u.i[0][0] = 1; u.i[0][1] = 10; u.i[0][2] = 1;
    u.i[1][0] = 1; u.i[1][1] = 20; u.i[1][2] = 1;
    // 0 loop i0 to 3; 1 loop i1 to 2; 2 mov r1 c0[aL]  (r1.x = aL-th register); 3 nop; 4 end
    for (int i = 0; i < 40; i++) u.f[i] = v4((float)i, 0, 0, 0);
    Prog nl;
    nl.add(flow(LOOP, 3, 0, 0)).add(flow(LOOP, 2, 0, 1)).add(arith(MOV, R(1), C(0), 0, 0, 3)).add(NOP << 26).add(END_W);
    Result rn = go(nl, u);
    CHECK(rn.trace.max_loop_depth == 2, "nested depth 2");
    // outer: aL was 0, becomes 10. Inner: saves 10, aL = 20; two passes step it to 22; the loop ends and puts back 10 (a loop surrounds it).
    // The outer's pass ends: 10 + 1 = 11, again the inner loop (saves 11, ends back at 11); the outer's last pass ends: 12, and as the only loop
    // left it keeps what it has.
    CHECK(rn.trace.a[2] == 12, "aL after nested loops: the inner loop restores the outer's value, the outer keeps its own end value");
}

// Everything the run refuses: stack depths, budget, running off the code, instructions this unit lacks, a geometry entry.
static void test_sh_limits() {
    const Uniforms u;
    Prog calls;     // 0 call 2 (2 instructions); 1 end; 2 call 2 ...: it calls itself
    calls.add(flow(CALL, 2, 2)).add(END_W).add(flow(CALL, 2, 2)).add(NOP << 26);
    Result r = go(calls, u);
    CHECK(r.status == Status::StackOverflow && r.trace.max_call_depth == 4, "a fifth nested call overflows the stack of four");
    Prog ifs;       // nine nested true ifs: the stack holds eight
    Uniforms bu;
    bu.b[0] = true;
    for (int i = 0; i < 9; i++) ifs.add(flow(IFU, 30, 0, 0));
    ifs.add(END_W);
    CHECK(go(ifs, bu).status == Status::StackOverflow && go(ifs, bu).trace.max_if_depth == 8, "a ninth nested if overflows the stack of eight");
    Prog ok8;
    for (int i = 0; i < 8; i++) ok8.add(flow(IFU, 30, 0, 0));
    ok8.add(END_W);
    CHECK(go(ok8, bu).status == Status::Ok, "eight nested ifs are fine (the code ends before any else address)");
    Prog loops;     // five nested loops: the stack holds four
    for (int i = 0; i < 5; i++) loops.add(flow(LOOP, 30, 0, 0));
    loops.add(END_W);
    CHECK(go(loops, u).status == Status::StackOverflow && go(loops, u).trace.max_loop_depth == 4, "a fifth nested loop overflows");
    Prog spin;      // jmpu b0 to itself
    spin.add(flow(JMPU, 0, 0, 0)).add(END_W);
    RunOptions few;
    few.max_instructions = 100;
    Result rs = go(spin, bu, {}, few);
    CHECK(rs.status == Status::BudgetExceeded && rs.trace.instructions == 100, "an endless loop is cut at the budget");
    CHECK(go(spin, u).status == Status::Ok, "the same jump not taken ends");
    Prog off;       // no end
    off.add(NOP << 26).add(NOP << 26);
    CHECK(go(off, u).status == Status::PcOutOfRange, "running past the code");
    Prog jump;
    jump.add(flow(JMPU, 100, 0, 0));
    CHECK(go(jump, bu).status == Status::PcOutOfRange, "a jump past the code");
    for (uint32_t op : {0x10u, 0x11u, 0x14u, 0x15u, 0x16u, 0x17u, 0x1Cu, 0x1Du, 0x1Eu, 0x1Fu}) {
        Prog x;
        x.add(op << 26).add(END_W);
        CHECK(go(x, u).status == Status::UnknownOpcode, "an opcode this unit does not have");
    }
    for (uint32_t op : {(uint32_t)LIT, (uint32_t)EMIT, (uint32_t)SETEMIT}) {
        Prog x;
        x.add(op << 26).add(END_W);
        CHECK(go(x, u).status == Status::Unsupported, "lit, emit and setemit are not run");
    }
    Prog g;
    g.p.entries[0].geometry = true;
    g.add(END_W);
    CHECK(go(g, u).status == Status::NotVertex, "a geometry entry is not run");
    Prog fine;      // an entry that starts mid-code: main = 1
    fine.p.entries[0].main_offset = 1;
    fine.add(arith(MOV, O(0), C(0), 0, 0)).add(arith(MOV, O(1), C(0), 0, 0)).add(END_W);
    Result rf = go(fine, uni_c({v4(1, 2, 3, 4)}));
    CHECK(vec_is(rf.o[0], 0, 0, 0, 0) && vec_is(rf.o[1], 1, 2, 3, 4), "the run starts at the entry's main");
    // outputs hold what was written before a refusal
    Prog part;
    part.add(arith(MOV, O(0), C(0), 0, 0)).add(0x10u << 26);
    Result rp = go(part, uni_c({v4(1, 2, 3, 4)}));
    CHECK(rp.status == Status::UnknownOpcode && vec_is(rp.o[0], 1, 2, 3, 4), "outputs keep what was written");
}

// The three modes of the arithmetic on one sum and one product.
static void test_sh_modes() {
    // 1 + 3 * 2^-17 is a tie between mantissas 1 and 2: round to nearest even takes 2, truncation 1, float32 keeps it all
    Prog p;
    p.add(arith(ADD, O(0), V(0), V(1), 0)).add(arith(MUL, O(1), V(0), V(1), 0)).add(END_W);
    const float a = 1.0f + std::ldexp(1.0f, -16);                       // an exact 24-bit value
    const float b = std::ldexp(1.0f, -17) + std::ldexp(1.0f, -16);      // 3 * 2^-17, also exact
    RunOptions round_, trunc_, f32_;
    trunc_.mode = Float24Mode::Truncate;
    f32_.mode = Float24Mode::Float32;
    // a + b = 1 + 2^-16 + 3 * 2^-17 = 1 + 5 * 2^-17: mantissa 2.5 steps of 2^-16: a tie between 2 and 3 -> even 2 (round), truncation 2, float32 exact
    const Result r1 = go(p, Uniforms(), {v4(a, 0, 0, 0), v4(b, 0, 0, 0)}, round_);
    const Result r2 = go(p, Uniforms(), {v4(a, 0, 0, 0), v4(b, 0, 0, 0)}, trunc_);
    const Result r3 = go(p, Uniforms(), {v4(a, 0, 0, 0), v4(b, 0, 0, 0)}, f32_);
    CHECK(r1.o[0].v[0] == 1.0f + 2 * std::ldexp(1.0f, -16), "round: a tie goes to the even mantissa 2");
    CHECK(r2.o[0].v[0] == 1.0f + 2 * std::ldexp(1.0f, -16), "truncate: mantissa 2");
    CHECK(r3.o[0].v[0] == 1.0f + 5 * std::ldexp(1.0f, -17), "float32: the exact sum");
    // (1 + 2^-10)^2 = 1 + 2^-9 + 2^-20: the tail is below the 24-bit mantissa's last step (2^-16) but not the 32-bit float's (2^-23)
    const float k = 1.0f + std::ldexp(1.0f, -10);
    const Result m1 = go(p, Uniforms(), {v4(k, 0, 0, 0), v4(k, 0, 0, 0)}, round_), m2 = go(p, Uniforms(), {v4(k, 0, 0, 0), v4(k, 0, 0, 0)}, trunc_), m3 = go(p, Uniforms(), {v4(k, 0, 0, 0), v4(k, 0, 0, 0)}, f32_);
    CHECK(m1.o[1].v[0] == 1.0f + std::ldexp(1.0f, -9) && m2.o[1].v[0] == 1.0f + std::ldexp(1.0f, -9), "round and truncate: the product's tail is dropped");
    CHECK(m3.o[1].v[0] == 1.0f + std::ldexp(1.0f, -9) + std::ldexp(1.0f, -20), "float32: the product's tail is kept");
    // truncation differs from rounding where the dropped part is over a half: 1 + 2^-16 + 2^-17 * 1.5 -> use 1 + 2^-16 + 3 * 2^-18... : 1.75 steps
    Prog q;
    q.add(arith(ADD, O(0), V(0), V(1), 0)).add(END_W);
    const float c = std::ldexp(1.0f, -17) + std::ldexp(1.0f, -18);       // 3 * 2^-18
    CHECK(go(q, Uniforms(), {v4(1.0f, 0, 0, 0), v4(c, 0, 0, 0)}, round_).o[0].v[0] == 1.0f + std::ldexp(1.0f, -16) && go(q, Uniforms(), {v4(1.0f, 0, 0, 0), v4(c, 0, 0, 0)}, trunc_).o[0].v[0] == 1.0f,
          "1 + 0.75 steps: round gives one step up, truncate none");
    // the mode reaches the special functions too: rcp(3)
    Prog s;
    s.add(arith(RCP, O(0), V(0), 0, 0)).add(END_W);
    CHECK(go(s, Uniforms(), {v4(3, 0, 0, 0)}, round_).o[0].v[0] == f24_from_raw(0x3D5555) && go(s, Uniforms(), {v4(3, 0, 0, 0)}, f32_).o[0].v[0] == 1.0f / 3.0f, "rcp 3 in two modes");
}

// ---- the container ----------------------------------------------------------------------------------------------------------------------

static void put32(std::vector<uint8_t>& b, uint32_t v) { for (int k = 0; k < 4; k++) b.push_back((uint8_t)(v >> (8 * k))); }
static void set32(std::vector<uint8_t>& b, size_t at, uint32_t v) { for (int k = 0; k < 4; k++) b[at + k] = (uint8_t)(v >> (8 * k)); }

// A made-up DVLB: two entries sharing one DVLP. Entry 0 is a vertex shader with constants, labels, outputs and uniforms; entry 1 a geometry shader.
static std::vector<uint8_t> make_dvlb() {
    std::vector<uint8_t> b;
    b.insert(b.end(), {'D', 'V', 'L', 'B'});
    put32(b, 2);
    const size_t offs = b.size();
    put32(b, 0); put32(b, 0);
    b.insert(b.end(), {'D', 'V', 'L', 'P'});
    put32(b, 0x0D02);
    put32(b, 0x28);                  // code at +0x28
    put32(b, 3);                     // three words
    put32(b, 0x28 + 12);             // operand descriptors after the code
    put32(b, 2);                     // two rows
    put32(b, 0); put32(b, 0); put32(b, 0); put32(b, 0);   // the rest of the 0x28-byte header
    put32(b, 0x12345678); put32(b, 0x9ABCDEF0); put32(b, END_W);
    put32(b, 0xAAAA5555); put32(b, 0xFFFFFFFF); put32(b, 0x1B7); put32(b, 0xFFFFFFFF);
    for (int e = 0; e < 2; e++) {
        set32(b, offs + 4 * e, (uint32_t)b.size());
        const size_t at = b.size();
        b.insert(b.end(), {'D', 'V', 'L', 'E'});
        b.push_back(0x02); b.push_back(0x0D);       // version
        b.push_back(e == 1 ? 1 : 0);                 // type
        b.push_back(0);
        put32(b, e == 1 ? 1 : 0);                    // main
        put32(b, 3);                                 // end
        put32(b, 0x11111111); put32(b, 0x22222222);
        // tables, each right after the header: constants (1 row 0x14), labels (1 row 0x10), outputs (2 rows 8), uniforms (1 row 8), symbols
        const uint32_t k_off = 0x40, l_off = k_off + 0x14, o_off = l_off + 0x10, u_off = o_off + 16, s_off = u_off + 8;
        b.resize(at + 0x40 + 0x14 + 0x10 + 16 + 8 + 12, 0);
        auto w = [&](size_t off, uint32_t v) { set32(b, at + off, v); };
        w(0x18, k_off); w(0x1C, 1); w(0x20, l_off); w(0x24, 1); w(0x28, o_off); w(0x2C, 2); w(0x30, u_off); w(0x34, 1); w(0x38, s_off); w(0x3C, 12);
        w(k_off, 2 | 7u << 16); w(k_off + 4, 0x3F0000); w(k_off + 8, 0xBF0000); w(k_off + 12, 0x408000); w(k_off + 16, 0x000000);   // a float constant for c7
        w(l_off, 5); w(l_off + 4, 2); w(l_off + 8, 0); w(l_off + 12, 0);                                   // label 5 at word 2, named "foo"
        w(o_off, 0 | 0u << 16); w(o_off + 4, 0xF); w(o_off + 8, 2 | 3u << 16); w(o_off + 12, 0x3);       // position in o0 (xyzw), color in o3 (xy)
        w(u_off, 4); w(u_off + 4, 0x10 | 0x13u << 16);                                                     // "bar" is c0 to c3
        const char sym[12] = {'f', 'o', 'o', 0, 'b', 'a', 'r', 0, 0, 0, 0, 0};
        memcpy(&b[at + s_off], sym, 12);
        w(l_off + 12, 0);                                                                                   // label name offset 0: "foo"
    }
    return b;
}

static void test_sh_reader() {
    const std::vector<uint8_t> f = make_dvlb();
    Program p;
    CHECK(read_dvlb(f.data(), f.size(), &p) == Status::Ok, "the made-up file reads");
    CHECK(p.version == 0x0D02 && p.code.size() == 3 && p.code[0] == 0x12345678 && p.code[1] == 0x9ABCDEF0 && p.code[2] == END_W, "the code words");
    CHECK(p.operand_descriptors.size() == 2 && p.operand_descriptors[0] == 0xAAAA5555 && p.operand_descriptors[1] == 0x1B7, "the descriptors: the first word of each row");
    CHECK(p.entries.size() == 2 && !p.entries[0].geometry && p.entries[1].geometry && p.has_geometry_entry(), "two entries, the second a geometry shader");
    const Entry& e = p.entries[0];
    CHECK(e.main_offset == 0 && e.end_offset == 3 && p.entries[1].main_offset == 1 && e.header_word_10 == 0x11111111 && e.header_word_14 == 0x22222222, "entry points and the undecoded words");
    CHECK(e.constants.size() == 1 && e.constants[0].kind == kConstFloat && e.constants[0].reg == 7 && e.constants[0].value[0] == 0x3F0000 && e.constants[0].value[2] == 0x408000, "a float constant for c7");
    CHECK(e.labels.size() == 1 && e.labels[0].id == 5 && e.labels[0].offset == 2 && e.labels[0].name == "foo", "a label and its name");
    CHECK(e.outputs.size() == 2 && e.outputs[0].type == kOutPosition && e.outputs[0].reg == 0 && e.outputs[0].mask == 0xF && e.outputs[1].type == kOutColor && e.outputs[1].reg == 3 && e.outputs[1].mask == 0x3, "the output map");
    CHECK(e.uniforms.size() == 1 && e.uniforms[0].name == "bar" && e.uniforms[0].reg_start == 0x10 && e.uniforms[0].reg_end == 0x13, "a uniform symbol: c0 to c3");
    Uniforms u;
    u.load_constants(e);
    CHECK(vec_is(u.f[7], 1, -1, 3, 0), "the constant lands in c7");
    // truncations: every prefix of the file is refused, never read past
    bool all = true;
    for (size_t n = 0; n < f.size(); n++) { Program q; if (read_dvlb(f.data(), n, &q) == Status::Ok) all = false; if (!q.code.empty() || !q.entries.empty()) all = false; }
    CHECK(all, "every shorter prefix is refused and leaves the result empty");
    // damage: each field of the headers made hostile in turn
    auto bad = [&](size_t at, uint32_t v, Status want, const char* what) {
        std::vector<uint8_t> g = f;
        set32(g, at, v);
        Program q;
        const Status st = read_dvlb(g.data(), g.size(), &q);
        CHECK(st == want && q.code.empty() && q.entries.empty(), what);
    };
    const size_t dvlp = 8 + 8;
    bad(0, 0x424C5645, Status::BadMagic, "DVLB magic");
    bad(4, 65, Status::TooMany, "more entries than the limit");
    bad(4, 0xFFFFFFFF, Status::TooMany, "an absurd entry count");
    bad(4, 3, Status::BadMagic, "a count that moves the DVLP: no magic where it now is");
    bad(dvlp, 0x504C5645, Status::BadMagic, "DVLP magic");
    bad(dvlp + 8, 0xFFFFFFF0u, Status::BadOffset, "the code offset past the data");
    bad(dvlp + 12, 0xFFFFFFFF, Status::TooMany, "more code words than the instruction memory");
    bad(dvlp + 12, 4000, Status::BadOffset, "code words that do not fit");
    bad(dvlp + 16, 0xFFFFFFF0u, Status::BadOffset, "the descriptor table past the data");
    bad(dvlp + 20, 5000, Status::TooMany, "more descriptors than the limit");
    bad(8, 0x7FFFFFFF, Status::TooShort, "an entry offset past the data");
    bad(8, 0xFFFFFFFF, Status::TooShort, "an entry offset at the very end of the address space");
}


static void test_sh_disasm() {
    Prog p;
    const uint32_t d1 = p.add_desc(desc("xyz", "xyzw", false, "xxyy"));
    const uint32_t d2 = p.add_desc(desc("xyzw", "wzyx", true));
    p.add(arith(MUL, O(2), C(5), R(3), d1, 1)).add(arith(MOV, R(1), V(4), 0, d2)).add(mad(MAD, O(0), V(0), C(7), R(2), 0, 2)).add(arith(DP4, O(1), C(0), V(1), 0)).add(END_W);
    CHECK(disassemble_instruction(p.p, 0) == "mul o2.xyz, c5[a0.x], r3.xxyy", "mul with an address register and a swizzle");
    CHECK(disassemble_instruction(p.p, 1) == "mov r1, -v4.wzyx", "mov with a negated reversed source");
    CHECK(disassemble_instruction(p.p, 2) == "mad o0, v0, c7[a0.y], r2", "mad");
    CHECK(disassemble_instruction(p.p, 3) == "dp4 o1, c0, v1", "dp4");
    CHECK(disassemble_instruction(p.p, 4) == "end", "end");
    Prog f;
    f.add(flow(IFC, 5, 2, cond(1, true, false) >> 22)).add(0);
    f.p.code[0] = IFC << 26 | cond(1, true, false) | 5u << 10 | 2u;
    f.add(flow(CALL, 0x22, 152)).add(flow(LOOP, 9, 0, 2)).add(flow(JMPU, 0x40, 1, 3)).add(cmp(V(0), V(1), 2, 5, 0)).add(arith(MOVA, 0, V(0), 0, f.add_desc(desc("xy"))));
    CHECK(disassemble_instruction(f.p, 0) == "ifc cc.x && !cc.y, else 0x005, 2", "ifc");
    CHECK(disassemble_instruction(f.p, 2) == "call 0x022, 152", "call");
    CHECK(disassemble_instruction(f.p, 3) == "loop i2, last 0x009", "loop");
    CHECK(disassemble_instruction(f.p, 4) == "jmpu !b3, 0x040", "jmpu with the inverted bit");
    CHECK(disassemble_instruction(f.p, 5) == "cmp v0, v1, lt, ge", "cmp");
    CHECK(disassemble_instruction(f.p, 6) == "mova a0.xy, v0", "mova");
    Prog w;
    w.add(0x40000000u);
    CHECK(disassemble_instruction(w.p, 0) == ".word 0x40000000" && disassemble_instruction(w.p, 9) == "?", "an unknown opcode and an offset past the code");
    const std::string all = disassemble(p.p);
    CHECK(all.find("entry 0 main:") == 0 && all.find("  000  ") != std::string::npos && all.find("mul o2.xyz") != std::string::npos, "the whole listing");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct { const char* name; void (*fn)(); } all[] = {
        {"sh_float24", test_sh_float24}, {"sh_arith", test_sh_arith}, {"sh_swizzle_mask", test_sh_swizzle_mask}, {"sh_special", test_sh_special},
        {"sh_compare", test_sh_compare}, {"sh_address", test_sh_address}, {"sh_if", test_sh_if}, {"sh_call", test_sh_call}, {"sh_loop", test_sh_loop},
        {"sh_limits", test_sh_limits}, {"sh_modes", test_sh_modes}, {"sh_reader", test_sh_reader}, {"sh_disasm", test_sh_disasm},
    };
    int ran = 0;
    for (auto& t : all) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) if (!strcmp(argv[i], t.name)) want = true;
        if (!want) continue;
        int before = g_failed;
        t.fn();
        ran++;
        printf("%s %s\n", g_failed == before ? "PASS" : "FAIL", t.name);
    }
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed || !ran ? 1 : 0;
}
