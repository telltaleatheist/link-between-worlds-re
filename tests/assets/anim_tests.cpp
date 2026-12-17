// Tests of the BCH animation reader (src/platform/assets/bch_anim). Every file is made from nothing by the builder below (no game
// bytes), with every pointer stored as an offset in its section plus a relocation entry, so the reader's relocation handling is part of
// every test. Expected values are worked out by hand in the comments from the layout in docs/animations.md.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "../../src/platform/assets/bch_anim.h"
#include "../native/quiet_faults.h"

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)
static bool near_(float a, float b, float tol = 1e-5f) { return std::fabs(a - b) <= tol; }

using namespace albw_assets;
typedef std::vector<uint8_t> Bytes;

static void p32(Bytes& b, size_t o, uint32_t v) { for (int i = 0; i < 4; i++) b[o + i] = (uint8_t)(v >> (8 * i)); }
static void p16(Bytes& b, size_t o, uint32_t v) { b[o] = (uint8_t)v; b[o + 1] = (uint8_t)(v >> 8); }
static uint32_t f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

// ------------------------------------------------------------------------------------------------------------ builder

enum { TC = 0, TS = 1, TRAW = 4 };   // relocation targets: contents, strings, raw

struct CurveSpec {
    float start = 0, end = 4;
    uint8_t pre = 0, post = 0;
    uint16_t index = 0;
    uint8_t interp = kCurveHermite, quant = kQuantUnified96;
    int count = -1;                     // -1: the number of keys by the encoding's stride
    float scale = 1, offset = 0, frame_scale = 1, index_scale = 0.25f;
    Bytes keys;
    bool wrapper = false;               // the 0x14-byte head and 0x20-byte record form
    uint32_t keys_override = 0xFFFFFFFF;
};
struct SlotSpec { char kind = 'a'; float constant = 0; int curve = -1; };   // 'a' absent, 'c' constant, 'v' curve
struct Builder;
struct ElemSpec {
    std::function<void(Builder&, size_t)> fill;   // writes the element's own words from +0xC on (type and flags are set by the spec)
    std::string name;
    uint32_t type = 0x00040000;         // low half: target; high half: primitive
    int slots = 9;
    std::vector<SlotSpec> s;
    bool skeletal = true;
    uint32_t flags_override = 0xFFFFFFFF;
};
struct AnimSpec {
    std::string name = "anim";
    int section = 8;                    // 8 skeletal, 9 material, 10 visibility, 12 camera
    uint16_t flags = 0;
    float frames = 4;
    std::vector<ElemSpec> elems;
    std::vector<CurveSpec> curves;
    uint32_t declared_elems = 0xFFFFFFFF;
    uint32_t elem_table_override = 0xFFFFFFFF;
    Bytes cam;                          // header bytes from +0x18 (camera animations)
};
struct FileSpec {
    uint8_t version = 0x21;
    std::vector<AnimSpec> anims;
    uint32_t count_override[16];
    uint32_t pad_cont = 0;              // zero bytes at the end of the contents (so a table of lying length still lies inside the file)
    FileSpec() { for (auto& c : count_override) c = 0xFFFFFFFF; }
};

struct Builder {
    Bytes cont, str, raw;
    struct R { size_t at; int tgt; };
    std::vector<R> rel;
    void grow(Bytes& b, size_t n) { if (b.size() < n) b.resize(n, 0); }
    uint32_t add_str(const std::string& s) {
        if (str.empty()) str.push_back(0);
        const uint32_t o = (uint32_t)str.size();
        str.insert(str.end(), s.begin(), s.end()); str.push_back(0);
        return o;
    }
    void ptr(size_t at, int tgt, uint32_t off) { grow(cont, at + 4); p32(cont, at, off); rel.push_back({at, tgt}); }
    void u32(size_t at, uint32_t v) { grow(cont, at + 4); p32(cont, at, v); }
    void u16(size_t at, uint32_t v) { grow(cont, at + 2); p16(cont, at, v); }
    size_t alloc(size_t n) { size_t o = (cont.size() + 3) & ~(size_t)3; grow(cont, o + n); return o; }
    uint32_t add_raw(const Bytes& b) { while (raw.size() & 3) raw.push_back(0); const uint32_t o = (uint32_t)raw.size(); raw.insert(raw.end(), b.begin(), b.end()); return o; }
};

static uint32_t stride_of(const CurveSpec& c) {
    if (c.interp == kCurveHermite) { static const uint32_t s[6] = {16, 8, 6, 12, 6, 4}; return c.quant < 6 ? s[c.quant] : 4; }
    return c.quant == kQuantStepLinear64 ? 8 : 4;
}

static Bytes build(const FileSpec& fs) {
    Builder B;
    B.grow(B.cont, 15 * 12);
    const int secs[4] = {8, 9, 10, 12};
    for (int si = 0; si < 4; si++) {
        std::vector<const AnimSpec*> list;
        for (const AnimSpec& a : fs.anims) if (a.section == secs[si]) list.push_back(&a);
        if (list.empty() && fs.count_override[secs[si]] == 0xFFFFFFFF) continue;
        const size_t table = B.alloc(4 * std::max<size_t>(list.size(), 1));
        for (size_t ai = 0; ai < list.size(); ai++) {
            const AnimSpec& a = *list[ai];
            const size_t ao = B.alloc(0x24);
            for (size_t q = 0; q < a.cam.size() && q < 12; q++) B.cont[ao + 0x18 + q] = a.cam[q];
            B.ptr(table + 4 * ai, TC, (uint32_t)ao);
            B.ptr(ao, TS, B.add_str(a.name));
            B.u16(ao + 4, a.flags);
            B.u32(ao + 8, f2u(a.frames));
            B.u32(ao + 0x10, a.declared_elems != 0xFFFFFFFF ? a.declared_elems : (uint32_t)a.elems.size());
            // curves
            std::vector<size_t> curve_at;
            for (const CurveSpec& c : a.curves) {
                const uint32_t stride = stride_of(c);
                while (B.raw.size() & 3) B.raw.push_back(0);
                const uint32_t ko = (uint32_t)B.raw.size();
                B.raw.insert(B.raw.end(), c.keys.begin(), c.keys.end());
                const uint32_t count = c.count >= 0 ? (uint32_t)c.count : (uint32_t)(c.keys.size() / stride);
                const uint32_t keys_ptr = c.keys_override != 0xFFFFFFFF ? c.keys_override : ko;
                if (!c.wrapper) {
                    const size_t co = B.alloc(0x24);
                    B.u32(co, f2u(c.start)); B.u32(co + 4, f2u(c.end));
                    B.cont[co + 8] = c.pre; B.cont[co + 9] = c.post; B.u16(co + 10, c.index);
                    B.cont[co + 12] = c.interp; B.cont[co + 13] = c.quant; B.u16(co + 14, count);
                    B.u32(co + 0x10, f2u(c.scale)); B.u32(co + 0x14, f2u(c.offset)); B.u32(co + 0x18, f2u(c.frame_scale)); B.u32(co + 0x1C, f2u(c.index_scale));
                    B.ptr(co + 0x20, TRAW, keys_ptr);
                    curve_at.push_back(co);
                } else {
                    const size_t rec = B.alloc(0x20);
                    B.u32(rec, f2u(c.start)); B.u32(rec + 4, f2u(c.end));
                    B.cont[rec + 8] = c.interp; B.cont[rec + 9] = c.quant; B.u16(rec + 10, count);
                    B.u32(rec + 12, f2u(c.index_scale)); B.u32(rec + 16, f2u(c.scale)); B.u32(rec + 20, f2u(c.offset)); B.u32(rec + 24, f2u(c.frame_scale));
                    B.ptr(rec + 0x1C, TRAW, keys_ptr);
                    const size_t head = B.alloc(0x24);
                    B.u32(head, f2u(c.start)); B.u32(head + 4, f2u(c.end));
                    B.cont[head + 8] = c.pre; B.cont[head + 9] = c.post; B.u16(head + 10, c.index);
                    B.ptr(head + 0xC, TC, (uint32_t)rec);
                    B.u32(head + 0x10, 1);
                    curve_at.push_back(head);
                }
            }
            // elements
            const size_t etab = B.alloc(4 * std::max<size_t>(a.elems.size(), 1));
            B.ptr(ao + 0xC, TC, a.elem_table_override != 0xFFFFFFFF ? a.elem_table_override : (uint32_t)etab);
            for (size_t ei = 0; ei < a.elems.size(); ei++) {
                const ElemSpec& e = a.elems[ei];
                const size_t eo = B.alloc(12 + 4 * 9);
                B.ptr(etab + 4 * ei, TC, (uint32_t)eo);
                B.ptr(eo, TS, B.add_str(e.name));
                B.u32(eo + 4, e.type);
                if (e.fill) { B.u32(eo + 8, e.flags_override == 0xFFFFFFFF ? 0 : e.flags_override); e.fill(B, eo); continue; }
                uint32_t flags = 0;
                static const int cbit[9] = {6, 7, 8, 9, 10, 11, 13, 14, 15};
                for (int k = 0; k < e.slots; k++) {
                    SlotSpec s = k < (int)e.s.size() ? e.s[k] : SlotSpec();
                    const int ab = e.skeletal ? 16 + k : 8 + k, cb = e.skeletal ? cbit[k] : k;
                    if (s.kind == 'a') { flags |= 1u << ab; }
                    else if (s.kind == 'c') { flags |= 1u << cb; B.u32(eo + 12 + 4 * k, f2u(s.constant)); }
                    else B.ptr(eo + 12 + 4 * k, TC, (uint32_t)curve_at[s.curve]);
                }
                B.u32(eo + 8, e.flags_override != 0xFFFFFFFF ? e.flags_override : flags);
            }
        }
        const size_t base = (size_t)secs[si] * 12;
        B.ptr(base, TC, (uint32_t)table);
        B.u32(base + 4, fs.count_override[secs[si]] != 0xFFFFFFFF ? fs.count_override[secs[si]] : (uint32_t)list.size());
    }
    B.grow(B.cont, B.cont.size() + fs.pad_cont);
    const bool v21 = fs.version == 0x21;
    const size_t hsize = v21 ? 0x44 : 0x3C;
    for (Bytes* s : {&B.str, &B.cont, &B.raw}) while (s->size() & 3) s->push_back(0);
    if (B.str.empty()) B.str.assign(4, 0);
    if (B.raw.empty()) B.raw.assign(4, 0);
    const size_t cont = hsize, str = cont + B.cont.size(), cmd = str + B.str.size(), raw = cmd, rel = raw + B.raw.size();
    Bytes rl;
    for (const Builder::R& r : B.rel) {
        const uint32_t loc = r.tgt == TS ? (uint32_t)r.at : (uint32_t)(r.at / 4);
        const uint32_t e = loc | (uint32_t)r.tgt << 25;
        Bytes t(4); p32(t, 0, e); rl.insert(rl.end(), t.begin(), t.end());
    }
    Bytes f(rel + rl.size(), 0);
    memcpy(&f[0], "BCH", 4);
    f[4] = fs.version; f[5] = fs.version; p16(f, 6, 1);
    if (v21) {
        p32(f, 8, (uint32_t)cont); p32(f, 12, (uint32_t)str); p32(f, 16, (uint32_t)cmd); p32(f, 20, (uint32_t)raw); p32(f, 24, (uint32_t)rel); p32(f, 28, (uint32_t)rel);
        p32(f, 32, (uint32_t)B.cont.size()); p32(f, 36, (uint32_t)B.str.size()); p32(f, 40, 0); p32(f, 44, (uint32_t)B.raw.size()); p32(f, 48, 0); p32(f, 52, (uint32_t)rl.size());
    } else {
        p32(f, 8, (uint32_t)cont); p32(f, 12, (uint32_t)str); p32(f, 16, (uint32_t)cmd); p32(f, 20, (uint32_t)raw); p32(f, 24, (uint32_t)rel);
        p32(f, 28, (uint32_t)B.cont.size()); p32(f, 32, (uint32_t)B.str.size()); p32(f, 36, 0); p32(f, 40, (uint32_t)B.raw.size()); p32(f, 44, (uint32_t)rl.size());
    }
    memcpy(&f[cont], B.cont.data(), B.cont.size());
    memcpy(&f[str], B.str.data(), B.str.size());
    memcpy(&f[raw], B.raw.data(), B.raw.size());
    memcpy(&f[rel], rl.data(), rl.size());
    return f;
}

// ------------------------------------------------------------------------------------------------------------ key helpers

static void put32(Bytes& b, uint32_t v) { for (int i = 0; i < 4; i++) b.push_back((uint8_t)(v >> (8 * i))); }
static void put16(Bytes& b, uint32_t v) { b.push_back((uint8_t)v); b.push_back((uint8_t)(v >> 8)); }
static void putf(Bytes& b, float f) { put32(b, f2u(f)); }

// A one-element material animation (one float, primitive 0) around a single curve.
static FileSpec one_curve(const CurveSpec& c, float frames = 8) {
    FileSpec fs;
    AnimSpec a; a.section = 9; a.frames = frames; a.curves = {c};
    ElemSpec e; e.name = "m"; e.type = 0x00000014; e.skeletal = false; e.slots = 1; e.s = {{'v', 0, 0}};
    a.elems = {e};
    fs.anims = {a};
    return fs;
}
// The value of the curve in a one-curve file at `frame`; -1000 when anything failed.
static float eval(const CurveSpec& c, float frame, bool* valid = nullptr) {
    const Bytes f = build(one_curve(c));
    BchAnimations out;
    if (bch_read_animations(f.data(), f.size(), &out) != BchStatus::Ok || out.animations.size() != 1 || out.animations[0].curves.size() != 1) return -1000;
    float v = -1000;
    const bool ok = evaluate_curve(f.data(), f.size(), out.animations[0].curves[0], frame, &v);
    if (valid) *valid = ok;
    return v;
}

// Two keys, frames 0 and 4, values 1 and 9, slopes 3 at both ends (out of the first, into the second; the others 0 or 3 as the
// encoding allows): worked by hand with u = t/4, v0 + (v1 - v0)(3 - 2u)u^2 + dt (u - 1)^2 m0 + dt (u - 1) u m1:
//   t = 1: 1 + 8 * 2.5 * 0.0625 + 1 * 0.5625 * 3 + 1 * (-0.75)(0.25) * 3 = 1 + 1.25 + 1.6875 - 0.5625 = 3.375
//   t = 2: 1 + 8 * 2 * 0.25 + 2 * 0.25 * 3 + 2 * (-0.5)(0.5) * 3 = 1 + 4 + 1.5 - 1.5 = 5
// and at the first key's frame 1, at the last key's frame 9, past it 9, before it (frame start - 1, held) 1.
static void check_two_keys(CurveSpec c, const char* what) {
    char msg[96];
    snprintf(msg, sizeof msg, "%s at 1", what); CHECK(eval(c, 1) == 3.375f, msg);
    snprintf(msg, sizeof msg, "%s at 2", what); CHECK(eval(c, 2) == 5.0f, msg);
    snprintf(msg, sizeof msg, "%s at the first key", what); CHECK(eval(c, 0) == 1.0f, msg);
    snprintf(msg, sizeof msg, "%s at the last key", what); CHECK(eval(c, 4) == 9.0f, msg);
    snprintf(msg, sizeof msg, "%s past the end (held)", what); CHECK(eval(c, 6) == 9.0f, msg);
    snprintf(msg, sizeof msg, "%s before the start (held)", what); CHECK(eval(c, -3) == 1.0f, msg);
}

static void test_hermite_encodings() {
    CurveSpec c; c.interp = kCurveHermite;
    // 0: floats {frame, value, in, out}
    c.quant = kQuantHermite128; c.keys.clear();
    putf(c.keys, 0); putf(c.keys, 1); putf(c.keys, 0); putf(c.keys, 3);
    putf(c.keys, 4); putf(c.keys, 9); putf(c.keys, 3); putf(c.keys, 0);
    check_two_keys(c, "hermite 128");
    // 1: word {frame 12 bits, value 20 bits} and two 16-bit slopes over 256. Frame scale 1, value = -1 + q * 0.25: q 8 -> 1, q 40 -> 9
    c.quant = kQuantHermite64; c.keys.clear(); c.scale = 0.25f; c.offset = -1; c.frame_scale = 1;
    put32(c.keys, 0u | 8u << 12); put16(c.keys, 0); put16(c.keys, 768);
    put32(c.keys, 4u | 40u << 12); put16(c.keys, 768); put16(c.keys, 0);
    check_two_keys(c, "hermite 64");
    // 2: byte frame, 16-bit value, two 12-bit slopes over 32 (3 = 96). value = q * 0.125: 8 -> 1, 72 -> 9
    c.quant = kQuantHermite48; c.keys.clear(); c.scale = 0.125f; c.offset = 0;
    c.keys = {0, 8, 0, 0, 0x00, 6,       // key 0: in 0, out = 6 * 16 + 0 = 96
              4, 72, 0, 96, 0x00, 0};    // key 1: in = 96 + 0 << 8, out 0
    check_two_keys(c, "hermite 48");
    // the same with negative slopes: out of key 0 = -96 (byte 5 = 0xFA, high nibble of byte 4 = 0), in of key 1 = -2 (12 bits 0xFFE:
    // byte 3 = 0xFE, low nibble of byte 4 = 0xF) -> -2 / 32 = -0.0625. t = 2: 5 + 2 * 0.25 * (-3) + 2 * (-0.5)(0.5)(-0.0625) = 3.53125
    c.keys = {0, 8, 0, 0, 0x00, 0xFA,
              4, 72, 0, 0xFE, 0x0F, 0};
    CHECK(eval(c, 2) == 3.53125f, "hermite 48 with negative slopes");
    // the nibbles of byte 4: low = high bits of in-slope, high = low bits of out-slope. Out of key 0 = 0 * 16 + 6 = 6 -> 0.1875:
    // t = 2: 5 + 2 * 0.25 * 0.1875 = 5.09375
    c.keys = {0, 8, 0, 0, 0x60, 0,
              4, 72, 0, 0, 0x00, 0};
    CHECK(near_(eval(c, 2), 5.09375f), "hermite 48: the high nibble of byte 4 belongs to the out-slope");
    // 3: floats {frame, value, slope}, one slope for both sides
    c.quant = kQuantUnified96; c.keys.clear(); c.scale = 1; c.offset = 0;
    putf(c.keys, 0); putf(c.keys, 1); putf(c.keys, 3);
    putf(c.keys, 4); putf(c.keys, 9); putf(c.keys, 3);
    check_two_keys(c, "hermite 96");
    // 4: 16-bit frame (over 32), 16-bit value, 16-bit slope (over 256): frame 128 -> 4, value q * 0.125, slope 768 -> 3
    c.quant = kQuantUnified48; c.keys.clear(); c.scale = 0.125f;
    put16(c.keys, 0); put16(c.keys, 8); put16(c.keys, 768);
    put16(c.keys, 128); put16(c.keys, 72); put16(c.keys, 768);
    check_two_keys(c, "hermite unified 48");
    // 5: byte frame, 12-bit value, 12-bit slope over 32: byte 2 = value high nibble | slope low nibble << 4, byte 3 = slope >> 4 (96 = 0x060)
    c.quant = kQuantUnified32; c.keys = {0, 8, 0x00, 6, 4, 72, 0x00, 6};
    check_two_keys(c, "hermite unified 32");
    // byte 2's high nibble is the low 4 bits of the slope: key 0 slope = 0 * 16 + 3 = 3 -> 0.09375; t = 2: 5 + 0.5 * 0.09375 = 5.046875
    c.keys = {0, 8, 0x30, 0, 4, 72, 0x00, 0};
    CHECK(near_(eval(c, 2), 5.046875f), "hermite unified 32: the high nibble of byte 2 is part of the slope");
    // a frame scale: frames 0 and 4 stored as 0 and 2 with a scale of 2
    c.quant = kQuantUnified32; c.frame_scale = 2; c.keys = {0, 8, 0x00, 6, 2, 72, 0x00, 6};
    CHECK(eval(c, 2) == 5.0f && eval(c, 1) == 3.375f, "frame scale 2 doubles the stored frames");
}

static void test_linear_step() {
    CurveSpec c;
    // linear 64: floats {frame, value}; keys (0, 1) and (4, 9): t = 1 -> 3, t = 2 -> 5, extrapolates before the first key
    c.interp = kCurveLinear; c.quant = kQuantStepLinear64; putf(c.keys, 0); putf(c.keys, 1); putf(c.keys, 4); putf(c.keys, 9);
    CHECK(eval(c, 1) == 3.0f && eval(c, 2) == 5.0f && eval(c, 0) == 1.0f && eval(c, 4) == 9.0f && eval(c, 5) == 9.0f, "linear 64");
    // landing on a key gives that key's value even when the next one is not a number
    CurveSpec nn; nn.interp = kCurveLinear; nn.quant = kQuantStepLinear64; putf(nn.keys, 0); putf(nn.keys, 1); putf(nn.keys, 4); putf(nn.keys, NAN);
    CHECK(eval(nn, 0) == 1.0f, "a frame on a key is that key's value, not a blend with the next");
    // before the first key: keys at frames 2 and 6 with values 2 and 6, frame 0 is not held: u = -0.5, 2 * 1.5 + 6 * (-0.5) = 0
    CurveSpec e; e.interp = kCurveLinear; e.quant = kQuantStepLinear64; e.start = 0; e.end = 8;
    putf(e.keys, 2); putf(e.keys, 2); putf(e.keys, 6); putf(e.keys, 6);
    CHECK(eval(e, 0) == 0.0f && eval(e, 4) == 4.0f, "a frame before the first key extrapolates (as the game does)");
    // linear 32: word {frame 12 bits, value 20 bits}; frame scale 2, value scale 0.25, offset 1: (0, q 0) -> (0, 1); (2 * 2 = 4, q 32) -> (4, 9)
    CurveSpec l; l.interp = kCurveLinear; l.quant = kQuantStepLinear32; l.frame_scale = 2; l.scale = 0.25f; l.offset = 1;
    put32(l.keys, 0u); put32(l.keys, 2u | 32u << 12);
    CHECK(eval(l, 1) == 3.0f && eval(l, 3) == 7.0f, "linear 32");
    // step 64 and 32: the value of the key at or before the frame
    CurveSpec s; s.interp = kCurveStep; s.quant = kQuantStepLinear64; putf(s.keys, 0); putf(s.keys, 1); putf(s.keys, 2); putf(s.keys, 5); putf(s.keys, 4); putf(s.keys, 9);
    CHECK(eval(s, 0) == 1.0f && eval(s, 1.9f) == 1.0f && eval(s, 2) == 5.0f && eval(s, 3.99f) == 5.0f && eval(s, 4) == 9.0f && eval(s, 100) == 9.0f, "step 64");
    CurveSpec t; t.interp = kCurveStep; t.quant = kQuantStepLinear32; t.scale = 1; t.offset = 0;
    put32(t.keys, 0u | 7u << 12); put32(t.keys, 2u | 8u << 12);
    CHECK(eval(t, 1) == 7.0f && eval(t, 2) == 8.0f, "step 32");
    // one key: its value everywhere
    CurveSpec o; o.interp = kCurveLinear; o.quant = kQuantStepLinear64; putf(o.keys, 1); putf(o.keys, 6);
    CHECK(eval(o, -5) == 6.0f && eval(o, 1) == 6.0f && eval(o, 3) == 6.0f, "a curve with one key");
    // many keys: the search finds the right pair (keys at 0, 1, 2 ... 9 with value = 10 * frame)
    CurveSpec m; m.interp = kCurveLinear; m.quant = kQuantStepLinear64; m.end = 9;
    for (int i = 0; i < 10; i++) { putf(m.keys, (float)i); putf(m.keys, 10.0f * i); }
    CHECK(eval(m, 0.5f) == 5.0f && eval(m, 6.25f) == 62.5f && eval(m, 8.5f) == 85.0f, "keys found among ten");
}

static void test_repeat() {
    // linear 64, start 2, end 6, keys (0, 0) and (4, 8): the value is 2 * (frame - 2) inside; keys are relative to the start
    CurveSpec c; c.start = 2; c.end = 6; c.interp = kCurveLinear; c.quant = kQuantStepLinear64;
    putf(c.keys, 0); putf(c.keys, 0); putf(c.keys, 4); putf(c.keys, 8);
    CHECK(eval(c, 3) == 2.0f && eval(c, 2) == 0.0f, "inside, relative to the start");
    CHECK(eval(c, 0) == 0.0f && eval(c, 9) == 8.0f, "held before and after");
    c.post = kRepeatWrap; c.pre = kRepeatWrap;
    // 7: n = floor(5/4) = 1, 7 - 4 = 3 -> 2. 6: the end wraps to the start -> 0. 0: n = floor(-0.5) = -1, 0 + 4 = 4 -> 4
    CHECK(eval(c, 7) == 2.0f && eval(c, 6) == 0.0f && eval(c, 0) == 4.0f && eval(c, 11) == 2.0f, "wrap");
    c.post = kRepeatMirror; c.pre = kRepeatMirror;
    // 7: n = 1 odd: r = 3, (2 + 6) - 3 = 5 -> 6. 10: n = 2: r = 2 -> 0. 0: n = -1 odd: r = 4, 8 - 4 = 4 -> 4
    CHECK(eval(c, 7) == 6.0f && eval(c, 10) == 0.0f && eval(c, 0) == 4.0f, "mirror");
    c.pre = 3;
    CHECK(eval(c, 0) == -4.0f, "an unknown repeat mode leaves the frame alone, so the first pair extrapolates (the game's behavior)");
}

static void test_wrapper_form() {
    // the form with a 0x14-byte head and a 0x20-byte record gives the same values
    CurveSpec c; c.interp = kCurveHermite; c.quant = kQuantUnified96;
    putf(c.keys, 0); putf(c.keys, 1); putf(c.keys, 3); putf(c.keys, 4); putf(c.keys, 9); putf(c.keys, 3);
    c.wrapper = true;
    CHECK(eval(c, 1) == 3.375f && eval(c, 2) == 5.0f && eval(c, 5) == 9.0f, "the two-part form reads like the one-part form");
    const Bytes f = build(one_curve(c)); BchAnimations out;
    CHECK(bch_read_animations(f.data(), f.size(), &out) == BchStatus::Ok && out.animations[0].curves[0].valid && out.animations[0].invalid_curves == 0, "and is valid");
}

static void test_elements() {
    // a skeletal element: scale (1, curve, absent), rotation (const 0.5, absent, absent), translation (curve, const -2, absent)
    FileSpec fs;
    AnimSpec a; a.section = 8; a.frames = 4; a.flags = 1;
    CurveSpec c1; c1.interp = kCurveLinear; c1.quant = kQuantStepLinear64; putf(c1.keys, 0); putf(c1.keys, 1); putf(c1.keys, 4); putf(c1.keys, 5);   // 1 + t
    CurveSpec c2; c2.interp = kCurveStep; c2.quant = kQuantStepLinear64; putf(c2.keys, 0); putf(c2.keys, 10); putf(c2.keys, 2); putf(c2.keys, 20);  // 10, 20 from 2
    a.curves = {c1, c2};
    ElemSpec e; e.name = "bone";
    e.s = {{'c', 1}, {'v', 0, 0}, {'c', 1}, {'c', 0.5f}, {'c', 0}, {'c', 0}, {'v', 0, 1}, {'c', -2}, {'c', 3}};
    ElemSpec grp; grp.name = "group"; grp.s = {{'a'}, {'c', 9}, {'c', 9}, {'c', 7}, {'c', 7}, {'c', 7}, {'a'}, {'a'}, {'a'}};
    a.elems = {e, grp};
    fs.anims = {a};
    const Bytes f = build(fs);
    BchAnimations out;
    CHECK(bch_read_animations(f.data(), f.size(), &out) == BchStatus::Ok && out.animations.size() == 1, "reads");
    if (out.animations.size() != 1) return;
    const Animation& an = out.animations[0];
    CHECK(an.name == "anim" && an.kind == kAnimSkeletal && an.loops && an.frame_count == 4 && an.elements.size() == 2 && an.curves.size() == 2, "header");
    const Element& el = an.elements[0];
    CHECK(el.name == "bone" && el.supported && el.slot_count == 9 && el.slots[0].state == kSlotConstant && el.slots[1].state == kSlotCurve && el.slots[2].state == kSlotConstant && el.slots[6].state == kSlotCurve && el.slots[8].state == kSlotConstant, "slot states");
    // one absent bit makes its whole group absent (scale 0x70000, rotation 0x380000, translation 0x1c00000)
    { const Element& gr = an.elements[1]; CHECK(gr.slots[0].state == kSlotAbsent && gr.slots[1].state == kSlotAbsent && gr.slots[2].state == kSlotAbsent && gr.slots[3].state == kSlotConstant && gr.slots[6].state == kSlotAbsent && gr.slots[8].state == kSlotAbsent, "an absent slot makes its group of three absent"); }
    float v[9];
    CHECK(evaluate_element(f.data(), f.size(), an, el, 3, v), "evaluates");
    CHECK(v[0] == 1.0f && v[1] == 4.0f && v[2] == 1.0f && v[3] == 0.5f && v[4] == 0.0f && v[6] == 20.0f && v[7] == -2.0f && v[8] == 3.0f, "constants as stored, curves at frame 3 (1 + 3, step 20)");
    CHECK(evaluate_element(f.data(), f.size(), an, el, 1, v) && v[1] == 2.0f && v[6] == 10.0f, "frame 1: 1 + 1, step 10");
    // a type this reader does not know is kept, flagged, with no slots
    fs.anims[0].elems[0].type = 0x00090000;
    const Bytes g = build(fs);
    CHECK(bch_read_animations(g.data(), g.size(), &out) == BchStatus::Ok && out.animations[0].unsupported_elements == 1 && !out.animations[0].elements[0].supported, "an unknown element type is flagged");
    CHECK(!evaluate_element(g.data(), g.size(), out.animations[0], out.animations[0].elements[0], 0, v), "and does not evaluate");
    // material elements: primitive 2 has two slots, primitive 5 four; bits 0.. say absent, bits 8.. constant
    FileSpec m;
    AnimSpec ma; ma.section = 9; ma.frames = 2;
    ma.curves = {c1};
    ElemSpec color; color.name = "mat"; color.skeletal = false; color.type = 0x00050002; color.slots = 4;
    color.s = {{'c', 0.25f}, {'c', 0.5f}, {'c', 0.75f}, {'v', 0, 0}};
    ElemSpec uv; uv.name = "mat"; uv.skeletal = false; uv.type = 0x00020015; uv.slots = 2; uv.s = {{'a'}, {'c', 3}};
    ma.elems = {color, uv};
    m.anims = {ma};
    const Bytes h = build(m);
    BchAnimations mo;
    CHECK(bch_read_animations(h.data(), h.size(), &mo) == BchStatus::Ok && mo.animations.size() == 1 && mo.animations[0].kind == kAnimMaterial && mo.animations[0].elements.size() == 2, "a material animation reads");
    if (mo.animations.size() == 1 && mo.animations[0].elements.size() == 2) {
        const Animation& x = mo.animations[0];
        CHECK(x.elements[0].slot_count == 4 && x.elements[0].target == 2 && x.elements[0].primitive == 5 && x.elements[1].slot_count == 2 && x.elements[1].target == 0x15 && x.elements[1].primitive == 2, "slot counts by primitive");
        CHECK(evaluate_element(h.data(), h.size(), x, x.elements[0], 2, v) && v[0] == 0.25f && v[1] == 0.5f && v[2] == 0.75f && v[3] == 3.0f, "a color: three constants and a curve (1 + 2)");
        CHECK(evaluate_element(h.data(), h.size(), x, x.elements[1], 0, v) && v[0] == 0.0f && v[1] == 3.0f, "a texture shift: absent, constant");
    }
}

// ---- the baked transform (primitive 7), visibility and camera elements

static Bytes floats(std::initializer_list<float> l) { Bytes b; for (float f : l) putf(b, f); return b; }

// A baked curve record at `at`: start, end, repeat modes, the values' offset.
static void baked_record(Builder& B, size_t at, float start, float end, uint8_t pre, uint8_t post, const Bytes& values) {
    B.u32(at, f2u(start)); B.u32(at + 4, f2u(end)); B.cont[at + 8] = pre; B.cont[at + 9] = post;
    B.ptr(at + 0xC, TRAW, B.add_raw(values));
}

static void test_baked_transform() {
    FileSpec fs;
    AnimSpec a; a.section = 8; a.frames = 2;
    ElemSpec e; e.name = "arm"; e.type = 0x00070000; e.flags_override = 0x20 | 1;   // scale absent; rotation a curve; translation a constant
    e.fill = [](Builder& B, size_t eo) {
        const size_t rec = B.alloc(0x10);
        const float h = 0.70710678f;
        // frame 0: no turn; frame 1: a quarter turn about z; frame 2: none
        baked_record(B, rec, 0, 2, 0, 0, floats({0, 0, 0, 1, 0, 0, h, h, 0, 0, 0, 1}));
        B.ptr(eo + 0x10, TC, (uint32_t)rec);
        B.ptr(eo + 0x14, TRAW, B.add_raw(floats({1, 2, 3})));
    };
    a.elems = {e};
    fs.anims = {a};
    const Bytes f = build(fs);
    BchAnimations out;
    CHECK(bch_read_animations(f.data(), f.size(), &out) == BchStatus::Ok && out.animations.size() == 1 && out.animations[0].elements.size() == 1, "reads");
    if (out.animations.size() != 1) return;
    const Animation& an = out.animations[0];
    const Element& el = an.elements[0];
    CHECK(el.supported && el.primitive == 7 && el.scale7.state == kSlotAbsent && el.rotation7.state == kSlotCurve && el.rotation7.curve.valid && el.translation7.state == kSlotConstant, "parts");
    bool has[3]; float sc[3], q[4], tr[3];
    CHECK(evaluate_element7(f.data(), f.size(), el, 1, has, sc, q, tr) && !has[0] && has[1] && has[2], "evaluates, scale absent");
    CHECK(q[0] == 0 && q[1] == 0 && near_(q[2], 0.70710678f) && near_(q[3], 0.70710678f) && tr[0] == 1 && tr[1] == 2 && tr[2] == 3, "a whole frame is its own value; the constant as stored");
    // frame 0.5: the blend of frames 0 and 1: (0, 0, h/2, (1 + h)/2)
    CHECK(evaluate_element7(f.data(), f.size(), el, 0.5f, has, sc, q, tr) && near_(q[2], 0.35355339f) && near_(q[3], 0.85355339f), "half way between two frames");
    // past the end: held at the last frame
    CHECK(evaluate_element7(f.data(), f.size(), el, 7, has, sc, q, tr) && q[2] == 0 && q[3] == 1, "held past the end");
    Model sk;
    Bone b; b.name = "arm"; b.scale[0] = b.scale[1] = b.scale[2] = 2;
    sk.bones.push_back(b);
    Pose p;
    CHECK(pose(sk, f.data(), f.size(), an, 0.5f, &p) && p.animated[0], "posed");
    // a 45 degree turn about z, scaled by the bind scale 2 (the scale is absent), put at (1, 2, 3)
    const float* l = p.local[0].m;
    CHECK(near_(l[0], 1.41421356f, 1e-5f) && near_(l[4], 1.41421356f, 1e-5f) && near_(l[1], -1.41421356f, 1e-5f) && near_(l[5], 1.41421356f, 1e-5f) && near_(l[10], 2) && near_(l[3], 1) && near_(l[7], 2) && near_(l[11], 3), "the pose uses the quaternion, the bind scale and the constant translation");
    // data that does not fit: kept, not valid
    FileSpec bad = fs;
    bad.anims[0].elems[0].fill = [](Builder& B, size_t eo) {
        const size_t rec = B.alloc(0x10);
        baked_record(B, rec, 0, 100000, 0, 0, floats({0, 0, 0, 1}));
        B.ptr(eo + 0x10, TC, (uint32_t)rec);
        B.ptr(eo + 0x14, TRAW, B.add_raw(floats({1, 2, 3})));
    };
    const Bytes g = build(bad);
    CHECK(bch_read_animations(g.data(), g.size(), &out) == BchStatus::Ok && !out.animations[0].elements[0].rotation7.curve.valid, "a range the values do not cover is not valid");
    CHECK(!evaluate_element7(g.data(), g.size(), out.animations[0].elements[0], 3, has, sc, q, tr), "and does not evaluate");
    // a constant rotation and translation: flags 0x20 (scale absent), 2 (rotation constant), 1 (translation constant)
    FileSpec con = fs;
    con.anims[0].elems[0].flags_override = 0x20 | 2 | 1;
    con.anims[0].elems[0].fill = [](Builder& B, size_t eo) { B.ptr(eo + 0x10, TRAW, B.add_raw(floats({0, 0, 0.70710678f, 0.70710678f}))); B.ptr(eo + 0x14, TRAW, B.add_raw(floats({7, 8, 9}))); };
    const Bytes ck = build(con);
    CHECK(bch_read_animations(ck.data(), ck.size(), &out) == BchStatus::Ok && out.animations[0].elements[0].rotation7.state == kSlotConstant && near_(out.animations[0].elements[0].rotation7.constant[2], 0.70710678f) && out.animations[0].elements[0].translation7.state == kSlotConstant && out.animations[0].elements[0].translation7.constant[2] == 9, "constants are pointers to three or four floats");
    // a vector curve (translation) with a fractional end: the value past the last whole frame
    FileSpec vec;
    AnimSpec va; va.section = 8; va.frames = 3;
    ElemSpec ve; ve.name = "arm"; ve.type = 0x00070000; ve.flags_override = 0x20 | 0x10;   // translation a curve of three floats a frame
    ve.fill = [](Builder& B, size_t eo) {
        const size_t rec = B.alloc(0x10);
        baked_record(B, rec, 0, 2.5f, 0, 0, floats({0, 0, 0, 10, 20, 30, 20, 40, 60, 30, 60, 90}));
        B.ptr(eo + 0x14, TC, (uint32_t)rec);
    };
    va.elems = {ve}; vec.anims = {va};
    const Bytes h = build(vec);
    CHECK(bch_read_animations(h.data(), h.size(), &out) == BchStatus::Ok && out.animations[0].elements[0].translation7.curve.valid, "the values to the next whole frame past a fractional end");
    CHECK(evaluate_element7(h.data(), h.size(), out.animations[0].elements[0], 1.25f, has, sc, q, tr) && tr[0] == 12.5f && tr[1] == 25.0f && tr[2] == 37.5f, "1.25: a quarter of the way from 10, 20, 30 to 20, 40, 60");
    CHECK(evaluate_element7(h.data(), h.size(), out.animations[0].elements[0], 2.5f, has, sc, q, tr) && tr[0] == 30.0f, "the frame at the range's end reads the next value (USA 0068FD18)");
}

static void test_visibility() {
    FileSpec fs;
    AnimSpec a; a.section = 10; a.frames = 10;
    auto make = [](const char* name, uint32_t target, float end, uint32_t count, const Bytes& bits, uint8_t post) {
        ElemSpec e; e.name = name; e.type = 0x00080000 | target;
        e.fill = [=](Builder& B, size_t eo) {
            B.u32(eo + 8, f2u(0)); B.u32(eo + 12, f2u(end)); B.cont[eo + 0x10] = 0; B.cont[eo + 0x11] = post; B.u16(eo + 0x12, 0xFFFF);
            B.ptr(eo + 0x14, TRAW, B.add_raw(bits));
            B.u32(eo + 0x18, count);
        };
        return e;
    };
    // ten frames, shown at 0, 1, 4, 5, 7 and 9: bits 0xB3 (frames 0 to 7), 0x02 (8 and 9)
    ElemSpec shown = make("mesh_a", 0x2f, 9, 10, {0xB3, 0x02}, 0);
    ElemSpec wrap = make("mesh_b", 0x2f, 9, 10, {0xB3, 0x02}, 1);
    ElemSpec on = make("mesh_c", 0x2f, 0, 1, {0x01}, 0), off = make("mesh_d", 0x30, 0, 1, {0x00}, 0);
    a.elems = {shown, wrap, on, off};
    fs.anims = {a};
    const Bytes f = build(fs);
    BchAnimations out;
    CHECK(bch_read_animations(f.data(), f.size(), &out) == BchStatus::Ok && out.animations.size() == 1 && out.animations[0].kind == kAnimVisibility && out.animations[0].elements.size() == 4, "reads");
    if (out.animations.size() != 1 || out.animations[0].elements.size() != 4) return;
    const Animation& an = out.animations[0];
    CHECK(an.elements[0].target == 0x2f && an.elements[3].target == 0x30 && an.elements[0].visibility_bits == 10 && an.unsupported_elements == 0, "targets and bit counts");
    const bool want[10] = {1, 1, 0, 0, 1, 1, 0, 1, 0, 1};
    bool vis;
    int bad = 0;
    for (int i = 0; i < 10; i++) if (!evaluate_visibility(f.data(), f.size(), an.elements[0], (float)i, &vis) || vis != (bool)want[i]) bad++;
    CHECK(bad == 0, "each frame's bit");
    CHECK(evaluate_visibility(f.data(), f.size(), an.elements[0], 1.9f, &vis) && vis, "a fraction takes the frame below");
    CHECK(evaluate_visibility(f.data(), f.size(), an.elements[0], 4.9f, &vis) && vis && evaluate_visibility(f.data(), f.size(), an.elements[0], 6.9f, &vis) && !vis, "and again");
    CHECK(evaluate_visibility(f.data(), f.size(), an.elements[0], 50, &vis) && vis && evaluate_visibility(f.data(), f.size(), an.elements[0], -5, &vis) && vis, "held after the end (the last bit, shown) and before the start (the first)");
    CHECK(evaluate_visibility(f.data(), f.size(), an.elements[1], 9, &vis) && vis && evaluate_visibility(f.data(), f.size(), an.elements[1], 10, &vis) && vis && evaluate_visibility(f.data(), f.size(), an.elements[1], 13.5f, &vis) && vis, "wrapping: frame 9 is frame 0 again, 13.5 is 4.5");
    CHECK(evaluate_visibility(f.data(), f.size(), an.elements[1], 12, &vis) && !vis, "wrapping: frame 12 is frame 3");
    CHECK(evaluate_visibility(f.data(), f.size(), an.elements[2], 123, &vis) && vis && evaluate_visibility(f.data(), f.size(), an.elements[3], 0, &vis) && !vis, "one bit is a constant");
    // bits that do not fit
    FileSpec bad2 = fs; bad2.anims[0].elems.resize(1);
    bad2.anims[0].elems[0].fill = [](Builder& B, size_t eo) {
        B.u32(eo + 12, f2u(9)); B.ptr(eo + 0x14, TRAW, B.add_raw({0xFF})); B.u32(eo + 0x18, 100000);
    };
    const Bytes g = build(bad2);
    CHECK(bch_read_animations(g.data(), g.size(), &out) == BchStatus::Ok && !out.animations[0].elements[0].visibility.valid && !evaluate_visibility(g.data(), g.size(), out.animations[0].elements[0], 0, &vis), "bits past the file are not valid");
    // a range longer than the bits: the last frames read nothing
    FileSpec lie = fs; lie.anims[0].elems.resize(1);
    lie.anims[0].elems[0].fill = [](Builder& B, size_t eo) {
        B.u32(eo + 12, f2u(500)); B.ptr(eo + 0x14, TRAW, B.add_raw({0xFF, 0xFF})); B.u32(eo + 0x18, 10);
    };
    const Bytes l = build(lie);
    CHECK(bch_read_animations(l.data(), l.size(), &out) == BchStatus::Ok && evaluate_visibility(l.data(), l.size(), out.animations[0].elements[0], 9, &vis) && vis && !evaluate_visibility(l.data(), l.size(), out.animations[0].elements[0], 40, &vis), "a frame past the bits is refused, not read");
}

static void test_camera() {
    FileSpec fs;
    AnimSpec a; a.section = 12; a.frames = 4; a.flags = 1;
    a.cam = {0, 0, 0, 1, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 2, 0, 0};          // mode 0; element 0 at +0x1a, 1 at +0x1b, 2 at +0x21
    CurveSpec x; x.interp = kCurveLinear; x.quant = kQuantStepLinear64; putf(x.keys, 0); putf(x.keys, 10); putf(x.keys, 4); putf(x.keys, 50);   // 10 + 10 t
    CurveSpec fov; fov.interp = kCurveLinear; fov.quant = kQuantStepLinear64; putf(fov.keys, 0); putf(fov.keys, 0.5f); putf(fov.keys, 4); putf(fov.keys, 1.5f);
    a.curves = {x, fov};
    ElemSpec pos; pos.name = ""; pos.type = 0x00040025; pos.s = {{'a'}, {'a'}, {'a'}, {'a'}, {'a'}, {'a'}, {'v', 0, 0}, {'c', 2}, {'c', 3}};
    ElemSpec target; target.name = ""; target.type = 0x00030026; target.skeletal = false; target.slots = 3; target.s = {{'c', 4}, {'c', 5}, {'a'}};
    ElemSpec lens; lens.name = ""; lens.type = 0x0000002c; lens.skeletal = false; lens.slots = 1; lens.s = {{'v', 0, 1}};
    a.elems = {pos, target, lens};
    fs.anims = {a};
    const Bytes f = build(fs);
    BchAnimations out;
    CHECK(bch_read_animations(f.data(), f.size(), &out) == BchStatus::Ok && out.animations.size() == 1 && out.animations[0].kind == kAnimCamera && out.animations[0].elements.size() == 3 && out.animations[0].unsupported_elements == 0, "reads");
    if (out.animations.size() != 1) return;
    const Animation& an = out.animations[0];
    CHECK(an.camera_bytes[3] == 1 && an.camera_bytes[9] == 2, "the header bytes");
    CameraValues cv;
    CHECK(evaluate_camera(f.data(), f.size(), an, 2, &cv) && cv.mode == 0 && cv.frame == 2, "evaluates at frame 2");
    const CameraChannel& p = cv.channel[0];
    CHECK(p.present && p.slots == 9 && !p.set[0] && p.set[6] && p.v[6] == 30 && p.v[7] == 2 && p.v[8] == 3, "the position: translation slots, the curve at 2 is 30");
    const CameraChannel& t = cv.channel[1];
    CHECK(t.present && t.slots == 3 && t.v[0] == 4 && t.v[1] == 5 && t.set[0] && t.set[1] && !t.set[2], "the point looked at: two set, one left to the game");
    CHECK(!cv.channel[2].present && cv.channel[7].present && cv.channel[7].slots == 1 && cv.channel[7].v[0] == 1.0f, "no roll; the field of view at 2 is 1");
    // the frame: looping wraps, else holds in [0, frames]
    CHECK(camera_frame(an, 6) == 2.0f && camera_frame(an, -1) == 3.0f && camera_frame(an, 4) == 0.0f && camera_frame(an, -4) == 0.0f && camera_frame(an, 0.5f) == 0.5f, "looping frames");
    fs.anims[0].flags = 0;
    const Bytes g = build(fs);
    CHECK(bch_read_animations(g.data(), g.size(), &out) == BchStatus::Ok && camera_frame(out.animations[0], 9) == 4.0f && camera_frame(out.animations[0], -2) == 0.0f && camera_frame(out.animations[0], 4) == 4.0f, "held frames");
    // an element index past the list is reported, the rest still evaluated
    fs.anims[0].cam[2] = 9;
    const Bytes h = build(fs);
    CHECK(bch_read_animations(h.data(), h.size(), &out) == BchStatus::Ok && !evaluate_camera(h.data(), h.size(), out.animations[0], 1, &cv) && cv.channel[1].present, "a bad element index");
    BchAnimations mat;
    CHECK(!evaluate_camera(f.data(), f.size(), Animation(), 0, &cv), "only a camera animation evaluates");
}

static Mat34 ident() { Mat34 m = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}}; return m; }
static Mat34 shift(float x, float y, float z) { Mat34 m = ident(); m.m[3] = x; m.m[7] = y; m.m[11] = z; return m; }

static void test_pose() {
    // a chain of three bones, each at x + 1, 2 and 3 from its parent in the bind pose
    Model sk;
    for (int i = 0; i < 3; i++) {
        Bone b; b.name = i == 0 ? "root" : i == 1 ? "mid" : "tip"; b.parent = (int16_t)(i - 1);
        b.translation[0] = (float)(i + 1);
        sk.bones.push_back(b);
    }
    // inverse binds: the bind world of bone i is T(1), T(3), T(6): the inverses are T(-1), T(-3), T(-6)
    const float inv_x[3] = {-1, -3, -6};
    for (int i = 0; i < 3; i++) { Mat34 m = shift(inv_x[i], 0, 0); memcpy(sk.bones[i].inverse_bind, m.m, sizeof m.m); }
    // the animation, 4 frames: "mid" turns a quarter about z and slides from x 2 to x 4 (a linear curve, frames 0 to 4); "tip" is scaled
    // by 2 and put at x 1; nothing names "root" (it keeps its bind pose) and one element names a bone that does not exist
    FileSpec fs;
    AnimSpec a; a.section = 8; a.frames = 4;
    CurveSpec slide; slide.interp = kCurveLinear; slide.quant = kQuantStepLinear64; putf(slide.keys, 0); putf(slide.keys, 2); putf(slide.keys, 4); putf(slide.keys, 4);
    a.curves = {slide};
    const float quarter = 1.57079632679f;
    ElemSpec mid; mid.name = "mid"; mid.s = {{'a'}, {'a'}, {'a'}, {'c', 0}, {'c', 0}, {'c', quarter}, {'v', 0, 0}, {'c', 0}, {'c', 0}};
    ElemSpec tip; tip.name = "tip"; tip.s = {{'c', 2}, {'c', 2}, {'c', 2}, {'a'}, {'a'}, {'a'}, {'c', 1}, {'c', 0}, {'c', 0}};
    ElemSpec ghost; ghost.name = "ghost"; ghost.s = {{'a'}};
    a.elems = {mid, tip, ghost};
    fs.anims = {a};
    const Bytes f = build(fs);
    BchAnimations out;
    CHECK(bch_read_animations(f.data(), f.size(), &out) == BchStatus::Ok, "reads");
    const Animation& an = out.animations[0];
    Pose p;
    CHECK(pose(sk, f.data(), f.size(), an, 2, &p) && p.local.size() == 3 && p.world.size() == 3 && p.skin.size() == 3, "poses");
    CHECK(p.unmatched == 1 && !p.animated[0] && p.animated[1] && p.animated[2], "the root keeps its bind pose; the ghost matches nothing");
    // at frame 2: mid's x = 3, rotation z 90 degrees: local = [[0,-1,0,3],[1,0,0,0],[0,0,1,0]]
    const float* l1 = p.local[1].m;
    CHECK(near_(l1[0], 0) && near_(l1[1], -1) && near_(l1[3], 3) && near_(l1[4], 1) && near_(l1[5], 0) && near_(l1[10], 1), "mid's local transform");
    // world 0 = T(1). world 1 = T(1) * local1: translation (4, 0, 0), same rotation
    const float* w1 = p.world[1].m;
    CHECK(near_(w1[0], 0) && near_(w1[1], -1) && near_(w1[3], 4) && near_(w1[4], 1) && near_(w1[7], 0), "mid's world transform");
    // tip local: scale 2, translation (1, 0, 0). world 2 = world1 * local2: rotation = Rz90 * 2 = [[0,-2,0],[2,0,0],[0,0,2]];
    // translation = world1 rotation * (1, 0, 0) + (4, 0, 0) = (0, 1, 0) + (4, 0, 0) = (4, 1, 0)
    const float* w2 = p.world[2].m;
    CHECK(near_(w2[0], 0) && near_(w2[1], -2) && near_(w2[4], 2) && near_(w2[5], 0) && near_(w2[10], 2) && near_(w2[3], 4) && near_(w2[7], 1) && near_(w2[11], 0), "tip's world transform (scale 2)");
    // the root's world is its bind translation
    CHECK(near_(p.world[0].m[3], 1) && near_(p.world[0].m[0], 1), "the root's world");
    // skinning = world * inverse bind. root: T(1) * T(-1) = identity. mid: world1 * T(-3): rotation Rz90, translation = Rz90 * (-3, 0, 0) + (4, 0, 0) = (0, -3, 0) + (4, 0, 0) = (4, -3, 0)
    CHECK(near_(p.skin[0].m[3], 0) && near_(p.skin[0].m[0], 1), "the root's skinning matrix is the identity at its bind pose");
    const float* k1 = p.skin[1].m;
    CHECK(near_(k1[0], 0) && near_(k1[1], -1) && near_(k1[3], 4) && near_(k1[4], 1) && near_(k1[7], -3), "mid's skinning matrix");
    // tip: world2 * T(-6): translation = R2 * (-6, 0, 0) + (4, 1, 0) = (0, -12, 0) + (4, 1, 0) = (4, -11, 0)
    CHECK(near_(p.skin[2].m[3], 4) && near_(p.skin[2].m[7], -11) && near_(p.skin[2].m[1], -2), "tip's skinning matrix");
    // frame 0: mid at x 2 with the same turn; frame 4 (the end) x 4
    CHECK(pose(sk, f.data(), f.size(), an, 0, &p) && near_(p.local[1].m[3], 2), "frame 0");
    CHECK(pose(sk, f.data(), f.size(), an, 4, &p) && near_(p.local[1].m[3], 4), "the last frame");
    // a frame past the end: held when the animation does not loop (flags 0), wrapped when it does (flags bit 0)
    CHECK(pose(sk, f.data(), f.size(), an, 6, &p) && near_(p.local[1].m[3], 4), "past the end, held");
    CHECK(pose(sk, f.data(), f.size(), an, -3, &p) && near_(p.local[1].m[3], 2), "before the start, held");
    fs.anims[0].flags = 1;
    const Bytes g = build(fs);
    CHECK(bch_read_animations(g.data(), g.size(), &out) == BchStatus::Ok && out.animations[0].loops, "a looping animation");
    CHECK(pose(sk, g.data(), g.size(), out.animations[0], 6, &p) && near_(p.local[1].m[3], 3), "frame 6 of a 4-frame loop is frame 2");
    CHECK(pose(sk, g.data(), g.size(), out.animations[0], -1, &p) && near_(p.local[1].m[3], 3.5f), "frame -1 of the loop is frame 3");
    // an empty skeleton cannot be posed; a parent listed after its child is still posed right
    Model empty; CHECK(!pose(empty, g.data(), g.size(), out.animations[0], 0, &p) && p.local.empty(), "no bones");
    Model rev = sk;
    std::swap(rev.bones[0], rev.bones[2]);       // tip first: parents are now 1 and 0 and 2 -> fix them by hand
    rev.bones[0].parent = 1; rev.bones[1].parent = 2; rev.bones[2].parent = -1;
    CHECK(pose(rev, g.data(), g.size(), out.animations[0], 2, &p) && near_(p.world[2].m[3], 1) && near_(p.world[1].m[3], 4) && near_(p.world[0].m[3], 4), "bones in any order: parents are posed first");
}

static void test_pose_sine() {
    // A turn of 0.3 radians about z is 12.2231 units of the game's table: row 12 and 0.2231 of the way to row 13, sin = 0.29550454 and
    // cos = 0.95528668 (the true values are 0.29552021 and 0.95533649: the game's table is 1.6e-5 and 5e-5 off).
    // The bone's bind scale is 2 and its bind translation (5, 6, 7): the animation leaves both absent, so they stay.
    Model sk; Bone b; b.name = "bone"; b.scale[0] = b.scale[1] = b.scale[2] = 2; b.translation[0] = 5; b.translation[1] = 6; b.translation[2] = 7; sk.bones.push_back(b);
    FileSpec fs; AnimSpec a; a.section = 8; a.frames = 1;
    ElemSpec e; e.name = "bone"; e.s = {{'a'}, {'a'}, {'a'}, {'c', 0}, {'c', 0}, {'c', 0.3f}, {'a'}, {'a'}, {'a'}};
    a.elems = {e}; fs.anims = {a};
    const Bytes f = build(fs); BchAnimations out; Pose p;
    CHECK(bch_read_animations(f.data(), f.size(), &out) == BchStatus::Ok && pose(sk, f.data(), f.size(), out.animations[0], 0, &p), "poses");
    const float* l = p.local[0].m;
    CHECK(near_(l[0], 2 * 0.95528668f, 4e-7f) && near_(l[4], 2 * 0.29550454f, 4e-7f) && near_(l[1], -2 * 0.29550454f, 4e-7f) && near_(l[5], 2 * 0.95528668f, 4e-7f), "the rotation comes from the game's sine table, scaled by the bind scale");
    CHECK(l[3] == 5 && l[7] == 6 && l[11] == 7 && l[10] == 2, "absent scale and translation keep the bind pose");
    // angles the game's reduction cannot finish (infinity, NaN, too large to change by subtracting) read as 0: FIX (A)
    for (float bad : {INFINITY, -INFINITY, NAN, 1e30f}) {
        FileSpec g = fs; g.anims[0].elems[0].s[3] = {'c', bad};
        const Bytes gb = build(g);
        BchAnimations o2; Pose p2;
        CHECK(bch_read_animations(gb.data(), gb.size(), &o2) == BchStatus::Ok && pose(sk, gb.data(), gb.size(), o2.animations[0], 0, &p2) && std::isfinite(p2.local[0].m[0]) && std::isfinite(p2.local[0].m[5]), "an angle that cannot be reduced does not hang or poison the pose");
    }
}

static void test_hostile() {
    // a file with every kind of animation, and a wrapper curve
    FileSpec base;
    AnimSpec a; a.section = 8; a.frames = 4;
    CurveSpec c; c.interp = kCurveHermite; c.quant = kQuantUnified96; putf(c.keys, 0); putf(c.keys, 1); putf(c.keys, 3); putf(c.keys, 4); putf(c.keys, 9); putf(c.keys, 3);
    CurveSpec w = c; w.wrapper = true;
    a.curves = {c, w};
    ElemSpec e; e.name = "b"; e.s = {{'v', 0, 0}, {'v', 0, 1}, {'c', 1}, {'a'}, {'a'}, {'a'}, {'a'}, {'a'}, {'a'}};
    a.elems = {e};
    AnimSpec m = a; m.section = 9; m.elems[0].skeletal = false; m.elems[0].type = 0x00050001; m.elems[0].slots = 4;
    AnimSpec v = a; v.section = 10; v.elems.clear(); v.curves.clear();
    AnimSpec cam = a; cam.section = 12; cam.elems.clear(); cam.curves.clear();
    base.anims = {a, m, v, cam};
    BchAnimations out;
    CHECK(bch_read_animations(build(base).data(), build(base).size(), &out) == BchStatus::Ok && out.animations.size() == 4, "the base file reads");
    CHECK(out.animations[2].kind == kAnimVisibility && out.animations[3].kind == kAnimCamera && out.animations[2].elements.empty(), "visibility and camera animations keep their headers");
    { FileSpec f = base; f.anims[0].declared_elems = 0x7FFFFFFF; Bytes b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::BadAnimation && out.animations.empty(), "an element count that does not fit"); }
    { FileSpec f = base; const ElemSpec one = f.anims[0].elems[0]; f.anims[0].elems.assign(4097, one); Bytes b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::BadAnimation, "4,097 real elements are over the cap");
      f.anims[0].elems.resize(4096); b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::Ok && out.animations[0].elements.size() == 4096, "4,096 are read"); }
    { FileSpec f = base; f.anims[0].declared_elems = 4097; f.pad_cont = 4097 * 4 + 64; f.anims[0].elem_table_override = 0; Bytes b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::BadAnimation, "more than 4,096 elements (over the cap, in a table that fits)"); }
    { FileSpec f = base; f.anims[0].elem_table_override = 0x7FFFFFF0; Bytes b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::BadAnimation, "an element table outside the file"); }
    { FileSpec f = base; f.count_override[8] = 0x7FFFFFFF; Bytes b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::BadContents, "an animation count that does not fit"); }
    { FileSpec f = base; f.count_override[8] = 4097; f.pad_cont = 4097 * 4 + 64; Bytes b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::BadContents, "more than 4,096 animations"); }
    // curves that do not fit are kept and flagged, and evaluate to 0
    { FileSpec f = base; f.anims[0].curves[0].count = 9999; Bytes b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::Ok && out.animations[0].invalid_curves == 1 && !out.animations[0].curves[0].valid, "a key count that runs past the file");
      float x = 7; CHECK(!evaluate_curve(b.data(), b.size(), out.animations[0].curves[0], 1, &x) && x == 0, "such a curve gives 0 and says so"); }
    { FileSpec f = base; f.anims[0].curves[0].count = 0; Bytes b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::Ok && out.animations[0].invalid_curves == 1, "a curve with no keys"); }
    { FileSpec f = base; f.anims[0].curves[0].quant = 6; Bytes b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::Ok && out.animations[0].invalid_curves == 1, "an encoding this reader does not know (hermite with the step/linear 64 layout)"); }
    { FileSpec f = base; f.anims[0].curves[0].keys_override = 0x7FFFFFF; Bytes b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::Ok && out.animations[0].invalid_curves == 1, "a key pointer outside the file"); }
    // the same curve used by two elements is one curve
    { FileSpec f = base; f.anims[0].elems[0].s[1] = {'v', 0, 0}; Bytes b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::Ok && out.animations[0].curves.size() == 1, "a curve two slots share is read once"); }
    // keys that are NaN and infinite and a length of zero: no crash, whatever the value
    { CurveSpec n; n.interp = kCurveHermite; n.quant = kQuantUnified96; putf(n.keys, 0); putf(n.keys, NAN); putf(n.keys, INFINITY); putf(n.keys, 0); putf(n.keys, 5); putf(n.keys, 0);
      (void)eval(n, 0.5f); n.start = 3; n.end = 3; n.pre = kRepeatWrap; n.post = kRepeatMirror; (void)eval(n, 3); (void)eval(n, 100); CHECK(true, "nan, infinity and a zero-length range do not crash"); }
    // every prefix, and every byte replaced: no crash, and a refusal leaves nothing behind
    { Bytes b = build(base); int bad = 0, leaked = 0;
      for (size_t n = 0; n < b.size(); n++) { BchAnimations o; if (bch_read_animations(b.data(), n, &o) != BchStatus::Ok) { bad++; if (!o.animations.empty()) leaked++; } }
      CHECK(bad > 0 && leaked == 0, "every shorter prefix is refused or reads, and a refusal clears the result");
      for (size_t i = 0; i < b.size(); i++) for (uint8_t x : {0x00, 0xFF, 0x80}) {
          Bytes g = b; g[i] = x; BchAnimations o; const BchStatus s = bch_read_animations(g.data(), g.size(), &o);
          if (s != BchStatus::Ok && !o.animations.empty()) leaked++;
          if (s == BchStatus::Ok) for (const Animation& an : o.animations) {
              float t[9]; for (const Element& el : an.elements) { evaluate_element(g.data(), g.size(), an, el, 1.5f, t); evaluate_element(g.data(), g.size(), an, el, -1e9f, t); evaluate_element(g.data(), g.size(), an, el, 1e9f, t); }
          }
      }
      CHECK(leaked == 0, "damaging any byte never crashes, never reads past the file, and never leaves a half-read result"); }
    // a file with a baked transform, visibility bits and a camera: every prefix and every damaged byte, elements evaluated at odd frames
    { FileSpec sp;
      AnimSpec ba; ba.section = 8; ba.frames = 2;
      ElemSpec be; be.name = "arm"; be.type = 0x00070000; be.flags_override = 0;
      be.fill = [](Builder& B, size_t eo) {
          const size_t r1 = B.alloc(0x10), r2 = B.alloc(0x10), r3 = B.alloc(0x10);
          baked_record(B, r1, 0, 2, 1, 2, floats({1, 1, 1, 1, 1, 1, 2, 2, 2}));
          baked_record(B, r2, 0, 2, 0, 0, floats({0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 0, 1}));
          baked_record(B, r3, 0, 2.5f, 1, 1, floats({0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3}));
          B.ptr(eo + 0xC, TC, (uint32_t)r1); B.ptr(eo + 0x10, TC, (uint32_t)r2); B.ptr(eo + 0x14, TC, (uint32_t)r3);
      };
      ba.elems = {be};
      AnimSpec va; va.section = 10; va.frames = 10;
      ElemSpec ve; ve.name = "m"; ve.type = 0x0008002f;
      ve.fill = [](Builder& B, size_t eo) { B.u32(eo + 12, f2u(9)); B.cont[eo + 0x11] = 1; B.ptr(eo + 0x14, TRAW, B.add_raw({0xB3, 0})); B.u32(eo + 0x18, 10); };
      va.elems = {ve};
      AnimSpec ca; ca.section = 12; ca.frames = 4; ca.flags = 1; ca.cam = {0, 0, 0, 1, 2, 0xFF, 0xFF, 0xFF, 0xFF, 2, 0, 0};
      ElemSpec ce; ce.name = ""; ce.type = 0x00040025; ce.s = {{'a'}, {'a'}, {'a'}, {'a'}, {'a'}, {'a'}, {'c', 1}, {'c', 2}, {'c', 3}};
      ElemSpec ce2; ce2.name = ""; ce2.type = 0x00030026; ce2.skeletal = false; ce2.slots = 3; ce2.s = {{'c', 4}, {'c', 5}, {'a'}};
      ElemSpec ce3; ce3.name = ""; ce3.type = 0x0000002c; ce3.skeletal = false; ce3.slots = 1; ce3.s = {{'c', 6}};
      ca.elems = {ce, ce2, ce3};
      sp.anims = {ba, va, ca};
      Bytes b = build(sp);
      BchAnimations o;
      CHECK(bch_read_animations(b.data(), b.size(), &o) == BchStatus::Ok && o.animations.size() == 3, "the special file reads");
      int leaked = 0;
      auto touch = [&](const Bytes& g, const BchAnimations& oo) {
          for (const Animation& an : oo.animations) {
              for (const Element& el : an.elements) {
                  bool has[3]; float sc[3], q[4], tr[3], t9[9]; bool vis;
                  for (float fr : {0.0f, 1.5f, -3.0f, 1e9f, -1e9f, 2.5f}) { evaluate_element7(g.data(), g.size(), el, fr, has, sc, q, tr); evaluate_visibility(g.data(), g.size(), el, fr, &vis); evaluate_element(g.data(), g.size(), an, el, fr, t9); }
              }
              CameraValues cv; evaluate_camera(g.data(), g.size(), an, 2.5f, &cv); evaluate_camera(g.data(), g.size(), an, -1e9f, &cv);
          }
      };
      touch(b, o);
      for (size_t n = 0; n < b.size(); n++) { BchAnimations x; if (bch_read_animations(b.data(), n, &x) != BchStatus::Ok && !x.animations.empty()) leaked++; }
      for (size_t i = 0; i < b.size(); i++) for (uint8_t v : {0x00, 0xFF, 0x80, 0x7F}) {
          Bytes g = b; g[i] = v; BchAnimations x;
          const BchStatus st = bch_read_animations(g.data(), g.size(), &x);
          if (st != BchStatus::Ok) { if (!x.animations.empty()) leaked++; }
          else touch(g, x);
      }
      CHECK(leaked == 0, "damaging any byte of a file with baked, visibility and camera elements never crashes or leaves a half result"); }
    { Bytes tiny(3, 0); BchAnimations o; CHECK(bch_read_animations(tiny.data(), tiny.size(), &o) == BchStatus::TooShort, "three bytes"); }
    { Bytes b = build(base); b[4] = 8; BchAnimations o; CHECK(bch_read_animations(b.data(), b.size(), &o) == BchStatus::BadVersion, "version 8 is refused"); }
    { FileSpec f = base; f.version = 0x20; Bytes b = build(f); CHECK(bch_read_animations(b.data(), b.size(), &out) == BchStatus::Ok && out.version == 0x20 && out.animations.size() == 4, "a version 0x20 file reads"); }
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"hermite_encodings", test_hermite_encodings},
        {"linear_step", test_linear_step},
        {"repeat", test_repeat},
        {"wrapper_form", test_wrapper_form},
        {"elements", test_elements},
        {"pose", test_pose},
        {"pose_sine", test_pose_sine},
        {"baked_transform", test_baked_transform},
        {"visibility", test_visibility},
        {"camera", test_camera},
        {"hostile", test_hostile},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("anim_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
