#include "bch_anim.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

#include "../../crt/game_sine.h"
#include "bch_view.h"

namespace albw_assets {
namespace {
uint32_t le32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
uint32_t le16(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
float u2f(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
float lef(const uint8_t* p) { return u2f(le32(p)); }

const uint32_t kMaxAnimations = 4096, kMaxElements = 4096, kMaxCurves = 1u << 20;

// Bytes per key of each (interpolation, quantization) pair this reader knows; 0 for the rest.
uint32_t key_stride(uint8_t interp, uint8_t quant) {
    if (interp == kCurveHermite) {
        static const uint32_t s[6] = {16, 8, 6, 12, 6, 4};
        return quant < 6 ? s[quant] : 0;
    }
    if (interp == kCurveStep || interp == kCurveLinear) return quant == kQuantStepLinear64 ? 8 : quant == kQuantStepLinear32 ? 4 : 0;
    return 0;
}

bool parse_curve(const BchView& v, uint32_t at, Curve* c) {
    *c = Curve();
    if (!v.has(at, 0x24)) return false;
    const uint8_t* p = v.data() + at;
    c->start = lef(p); c->end = lef(p + 4);
    c->pre = p[8]; c->post = p[9];
    // Two forms are stored. The usual one holds everything in 0x24 bytes. The other (27 animations of the dump) has a 0x14-byte head,
    // {start, end, repeat modes and number, a pointer, 1}, and the pointer leads to a 0x20-byte record {start, end, type and key count,
    // 1 / length, value scale, value offset, frame scale, keys}. The head is told by its word at +0x10 being the integer 1.
    const uint32_t ptr = v.word(at + 0xC);
    if (le32(p + 0x10) == 1 && v.has(ptr, 0x20)) {
        const uint8_t* q = v.data() + ptr;
        c->interp = q[8]; c->quant = q[9];
        c->key_count = (uint16_t)le16(q + 10);
        c->index_scale = lef(q + 12); c->value_scale = lef(q + 16); c->value_offset = lef(q + 20); c->frame_scale = lef(q + 24);
        c->keys = v.word(ptr + 0x1C);
    } else {
        c->interp = p[0xC]; c->quant = p[0xD];
        c->key_count = (uint16_t)le16(p + 0xE);
        c->value_scale = lef(p + 0x10); c->value_offset = lef(p + 0x14); c->frame_scale = lef(p + 0x18); c->index_scale = lef(p + 0x1C);
        c->keys = v.word(at + 0x20);
    }
    const uint32_t stride = key_stride(c->interp, c->quant);
    c->valid = stride && c->key_count && v.has(c->keys, (uint64_t)c->key_count * stride);
    return true;
}

// One decoded key: its frame, value and slopes (the slope entering it, and the slope leaving it).
struct Key { float t, v, in, out; };

Key decode_key(const uint8_t* p, const Curve& c) {
    Key k = {0, 0, 0, 0};
    const float fs = c.frame_scale, off = c.value_offset, sc = c.value_scale;
    if (c.interp == kCurveHermite) {
        switch (c.quant) {
        case kQuantHermite128: k.t = lef(p); k.v = lef(p + 4); k.in = lef(p + 8); k.out = lef(p + 12); break;
        case kQuantHermite64: {
            const uint32_t w = le32(p);
            k.t = (float)(w & 0xFFF) * fs; k.v = off + (float)(w >> 12) * sc;
            k.in = (float)(int16_t)le16(p + 4) * 0.00390625f; k.out = (float)(int16_t)le16(p + 6) * 0.00390625f;
            break;
        }
        case kQuantHermite48:
            k.t = (float)p[0] * fs; k.v = off + (float)(p[1] + (p[2] << 8)) * sc;
            k.in = (float)((int)p[3] + ((int)(int8_t)(uint8_t)(p[4] << 4) * 16)) * 0.03125f;
            k.out = (float)((int)(int8_t)p[5] * 16 + (p[4] >> 4)) * 0.03125f;
            break;
        case kQuantUnified96: k.t = lef(p); k.v = lef(p + 4); k.in = k.out = lef(p + 8); break;
        case kQuantUnified48:
            k.t = ((float)le16(p) * 0.03125f) * fs; k.v = off + (float)le16(p + 2) * sc;
            k.in = k.out = (float)(int16_t)le16(p + 4) * 0.00390625f;
            break;
        default:  // kQuantUnified32
            k.t = (float)p[0] * fs; k.v = off + (float)(p[1] + ((p[2] & 0xF) << 8)) * sc;
            k.in = k.out = (float)((int)(int8_t)p[3] * 16 + (p[2] >> 4)) * 0.03125f;
            break;
        }
    } else if (c.quant == kQuantStepLinear64) {
        k.t = lef(p); k.v = lef(p + 4);
    } else {
        const uint32_t w = le32(p);
        k.t = (float)(w & 0xFFF) * fs; k.v = off + (float)(w >> 12) * sc;
    }
    return k;
}

// The cubic Hermite blend of the game's routine (0x003E1A24), in its order of operations.
float hermite(float v0, float m0, float v1, float m1, float dt, float len) {
    const float t = dt / len;
    const float s7 = t * 2.0f - 3.0f;
    const float tm1 = t - 1.0f;
    const float s3 = t * m1;
    const float t2 = t * t;
    const float s6 = (v0 - v1) * s7;
    float s1 = tm1 * m0;
    const float s2 = dt * tm1;
    float r = v0 + s6 * t2;
    s1 = s1 + s3;
    r = r + s2 * s1;
    return r;
}

// The frame wrapped by the curve's repeat modes (0x00566F70): before the start by `pre`, from the end on by `post`.
float repeat_frame(float start, float end, uint8_t pre, uint8_t post, float f) {
    uint8_t mode;
    if (start > f) mode = pre;
    else if (end > f) return f;
    else mode = post;
    if (mode == kRepeatHold) return start > f ? start : end;
    if (mode != kRepeatWrap && mode != kRepeatMirror) return f;
    const float len = end - start;
    const float n = floorf((f - start) / len);
    if (!(fabsf(n) < 2147483648.0f)) return f;   // a length of zero or a frame far outside: the game's conversion would saturate
    const int ni = (int)n;
    const float r = f - (float)ni * len;
    if (mode == kRepeatWrap || !(ni & 1)) return r;
    return (start + end) - r;
}
}  // namespace

bool evaluate_curve(const uint8_t* file, size_t file_size, const Curve& c, float frame, float* out) {
    *out = 0;
    if (!c.valid) return false;
    const uint32_t stride = key_stride(c.interp, c.quant);
    if ((uint64_t)c.keys + (uint64_t)c.key_count * stride > file_size) return false;
    const float t = repeat_frame(c.start, c.end, c.pre, c.post, frame) - c.start;
    const uint32_t n = c.key_count;
    auto key = [&](uint32_t i) { return decode_key(file + c.keys + (size_t)i * stride, c); };
    uint32_t k;
    if (key(0).t > t) k = 0;
    else if (key(n - 1).t <= t) k = n - 1;
    else {
        uint32_t lo = 0, hi = n - 1;                // key(lo).t <= t < key(hi).t
        while (hi - lo > 1) { const uint32_t mid = lo + (hi - lo) / 2; if (key(mid).t <= t) lo = mid; else hi = mid; }
        k = lo;
    }
    const Key a = key(k);
    if (a.t == t || k == n - 1) { *out = a.v; return true; }
    if (c.interp == kCurveStep) { *out = a.v; return true; }
    const Key b = key(k + 1);
    if (c.interp == kCurveLinear) {
        const float u = (t - a.t) / (b.t - a.t);
        const float w = 1.0f - u;
        *out = a.v * w + b.v * u;
        return true;
    }
    *out = hermite(a.v, a.out, b.v, b.in, t - a.t, b.t - a.t);
    return true;
}

namespace {
bool name_at(const BchView& v, uint32_t ptr, std::string* out) {
    out->clear();
    return ptr == 0 || v.cstr(ptr, out);
}

struct CurveBook {
    std::map<uint32_t, int32_t> index;
    uint32_t* total;
};
int32_t add_curve(const BchView& v, uint32_t at, Animation* a, CurveBook* cb, bool* ok) {
    auto it = cb->index.find(at);
    if (it != cb->index.end()) return it->second;
    if (*cb->total >= kMaxCurves) { *ok = false; return -1; }
    Curve c;
    parse_curve(v, at, &c);
    ++*cb->total;
    if (!c.valid) a->invalid_curves++;
    a->curves.push_back(c);
    const int32_t i = (int32_t)a->curves.size() - 1;
    cb->index[at] = i;
    return i;
}

// A slot: `absent` says the flags mark it absent; bit `const_bit` says the word is a constant float; else the word points at a curve
// (zero: no curve, which reads as absent).
void read_slot(const BchView& v, uint32_t word_at, uint32_t flags, bool absent, int const_bit, Slot* s, Animation* a, CurveBook* cb, bool* ok) {
    const uint32_t w = v.word(word_at);
    if (absent) { s->state = kSlotAbsent; return; }
    if ((flags >> const_bit) & 1) { s->state = kSlotConstant; s->constant = u2f(w); return; }
    if (w == 0) { s->state = kSlotAbsent; return; }
    s->state = kSlotCurve;
    s->curve = add_curve(v, w, a, cb, ok);
}

// A baked curve record at `at`: it needs `entries` of `stride` bytes for the frames its range reaches (the values at floor(t) and the
// next one).
bool read_baked(const BchView& v, uint32_t at, uint32_t stride, Baked* b) {
    *b = Baked();
    if (!v.has(at, 0x10)) return false;
    const uint8_t* p = v.data() + at;
    b->start = lef(p); b->end = lef(p + 4); b->pre = p[8]; b->post = p[9];
    b->data = v.word(at + 0xC);
    const float len = b->end - b->start;
    if (!(len >= 0.0f && len < 16777216.0f)) return true;
    const uint32_t whole = (uint32_t)len;
    const uint32_t entries = whole + ((float)whole == len ? 1 : 2);
    b->valid = v.has(b->data, (uint64_t)entries * stride);
    return true;
}

// A part of a primitive-7 element: `absent` and `constant` are the flags' bits for it; the word is a pointer either way.
void read_part7(const BchView& v, uint32_t word_at, bool absent, bool constant, uint32_t floats, Part7* p) {
    *p = Part7();
    const uint32_t w = v.word(word_at);
    if (absent) return;
    if (constant) {
        if (!v.has(w, floats * 4)) return;
        for (uint32_t i = 0; i < floats; i++) p->constant[i] = lef(v.data() + w + 4 * i);
        p->state = kSlotConstant;
        return;
    }
    read_baked(v, w, floats * 4, &p->curve);
    p->state = kSlotCurve;
}

BchStatus read_elements(const BchView& v, uint32_t tp, uint32_t n, Animation* a, CurveBook* cb) {
    if (n > kMaxElements || (n && !v.has(tp, (uint64_t)n * 4))) return BchStatus::BadAnimation;
    bool ok = true;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t eo = v.word(tp + 4 * i);
        if (!v.has(eo, 12)) return BchStatus::BadAnimation;
        Element e;
        if (!name_at(v, v.word(eo), &e.name)) return BchStatus::BadAnimation;
        const uint32_t type = le32(v.data() + eo + 4);
        e.target = (uint16_t)(type & 0xFFFF); e.primitive = (uint16_t)(type >> 16);
        e.flags = le32(v.data() + eo + 8);
        const uint32_t f = e.flags;
        if ((a->kind == kAnimSkeletal || a->kind == kAnimCamera) && e.primitive == 4) {
            // Nine slots (USA 00690ADC). A group is absent as a whole when any of its three bits is set: scale 0x70000, rotation
            // 0x380000, translation 0x1c00000.
            if (!v.has(eo, 0x30)) return BchStatus::BadAnimation;
            e.slot_count = 9;
            static const int cbit[9] = {6, 7, 8, 9, 10, 11, 13, 14, 15};
            const bool gone[3] = {(f & 0x70000) != 0, (f & 0x380000) != 0, (f & 0x1c00000) != 0};
            for (int s = 0; s < 9; s++) read_slot(v, eo + 12 + 4 * s, f, gone[s / 3], cbit[s], &e.slots[s], a, cb, &ok);
            e.supported = true;
        } else if (a->kind == kAnimSkeletal && e.primitive == 7) {
            // A baked transform (USA 005680A0): scale, rotation and translation words at +0xC, +0x10, +0x14, each a pointer.
            if (!v.has(eo, 0x18)) return BchStatus::BadAnimation;
            read_part7(v, eo + 0xC, (f & 0x20) != 0, (f & 4) != 0, 3, &e.scale7);
            read_part7(v, eo + 0x10, (f & 0x10) != 0, (f & 2) != 0, 4, &e.rotation7);
            read_part7(v, eo + 0x14, (f & 8) != 0, (f & 1) != 0, 3, &e.translation7);
            e.supported = true;
        } else if (a->kind == kAnimVisibility && e.primitive == 8) {
            // One bit a frame (USA 00567F40): +8 start, +0xC end, +0x10 repeat modes, +0x14 the bits, +0x18 their number.
            if (!v.has(eo, 0x1C)) return BchStatus::BadAnimation;
            const uint8_t* p = v.data() + eo;
            e.visibility.start = lef(p + 8); e.visibility.end = lef(p + 12);
            e.visibility.pre = p[0x10]; e.visibility.post = p[0x11];
            e.visibility.data = v.word(eo + 0x14);
            e.visibility_bits = le32(p + 0x18);
            e.visibility.valid = e.visibility_bits > 0 && e.visibility_bits <= (1u << 24) && v.has(e.visibility.data, (e.visibility_bits + 7) / 8);
            e.supported = true;
        } else if (a->kind == kAnimMaterial || a->kind == kAnimCamera) {
            const uint32_t slots = e.primitive == 0 || e.primitive == 6 ? 1 : e.primitive == 2 ? 2 : e.primitive == 3 ? 3 : e.primitive == 5 ? 4 : 0;
            if (slots && !(a->kind == kAnimCamera && (e.primitive == 6 || e.primitive == 2 || e.primitive == 5))) {
                if (!v.has(eo, 12 + 4 * slots)) return BchStatus::BadAnimation;
                e.slot_count = (uint8_t)slots;
                // Bit i says slot i is a constant, bit 8 + i that it is absent (USA 00690240, 006911F4, 00691234).
                for (uint32_t s = 0; s < slots; s++) read_slot(v, eo + 12 + 4 * s, f, ((f >> (8 + s)) & 1) != 0, (int)s, &e.slots[s], a, cb, &ok);
                e.supported = true;
            }
        }
        if (!ok) return BchStatus::BadAnimation;
        if (!e.supported) a->unsupported_elements++;
        a->elements.push_back(std::move(e));
    }
    return BchStatus::Ok;
}
}  // namespace

BchStatus bch_read_animations(const uint8_t* d, size_t n, BchAnimations* out) {
    *out = BchAnimations();
    BchView v;
    BchInfo info;
    BchStatus st = v.open(d, n, &info);
    if (st != BchStatus::Ok) return st;
    if (!v.has(v.cont(), 15 * 12) || v.cont_length() < 15 * 12) return BchStatus::BadContents;
    BchAnimations res;
    res.version = info.version;
    uint32_t total_curves = 0;
    static const int sections[4] = {8, 9, 10, 12};
    static const uint8_t kinds[4] = {kAnimSkeletal, kAnimMaterial, kAnimVisibility, kAnimCamera};
    for (int si = 0; si < 4; si++) {
        const uint32_t base = v.cont() + (uint32_t)sections[si] * 12;
        const uint32_t count = le32(d + base + 4), table = v.word(base);
        if (count > kMaxAnimations || (count && !v.has(table, (uint64_t)count * 4))) return BchStatus::BadContents;
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t ao = v.word(table + 4 * i);
            if (!v.has(ao, 0x18)) return BchStatus::BadAnimation;
            Animation a;
            a.kind = kinds[si];
            if (!name_at(v, v.word(ao), &a.name)) return BchStatus::BadAnimation;
            a.flags = (uint16_t)le16(d + ao + 4);
            a.loops = a.flags & 1;
            a.frame_count = lef(d + ao + 8);
            a.declared_elements = le32(d + ao + 0x10);
            memcpy(a.camera_bytes, d + ao + 0x18, v.has(ao, 0x24) ? 12 : 0);
            {
                CurveBook cb;
                cb.total = &total_curves;
                st = read_elements(v, v.word(ao + 0xC), a.declared_elements, &a, &cb);
                if (st != BchStatus::Ok) return st;
            }
            res.animations.push_back(std::move(a));
        }
    }
    *out = std::move(res);
    return BchStatus::Ok;
}

bool evaluate_element(const uint8_t* file, size_t file_size, const Animation& a, const Element& e, float frame, float out[9]) {
    for (int i = 0; i < 9; i++) out[i] = 0;
    if (!e.supported) return false;
    bool ok = true;
    for (int s = 0; s < e.slot_count; s++) {
        const Slot& sl = e.slots[s];
        if (sl.state == kSlotConstant) out[s] = sl.constant;
        else if (sl.state == kSlotCurve) {
            float x = 0;
            if (sl.curve < 0 || (size_t)sl.curve >= a.curves.size() || !evaluate_curve(file, file_size, a.curves[sl.curve], frame, &x)) ok = false;
            out[s] = x;
        }
    }
    return ok;
}

namespace {
// One baked curve at `frame` (USA 0068FD18 for three floats, 0068FC18 for four): the repeat modes, then the value of the whole frame
// below, or a blend of that and the next by the fraction.
bool evaluate_baked(const uint8_t* file, size_t file_size, const Baked& b, float frame, uint32_t comps, float* out) {
    for (uint32_t i = 0; i < comps; i++) out[i] = 0;
    if (!b.valid) return false;
    const float f = repeat_frame(b.start, b.end, b.pre, b.post, frame);
    const float t = f - b.start;
    const uint32_t i = t > 0.0f ? (t >= 4294967296.0f ? 0xFFFFFFFFu : (uint32_t)t) : 0;
    const float frac = t - (float)i;
    const uint64_t stride = comps * 4;
    auto at = [&](uint64_t index, uint32_t c) -> float {
        const uint64_t off = (uint64_t)b.data + index * stride + 4 * c;
        return off + 4 <= file_size ? lef(file + off) : 0.0f;
    };
    bool fits = (uint64_t)b.data + ((uint64_t)i + 1) * stride <= file_size;
    if (frac == 0.0f) {
        for (uint32_t c = 0; c < comps; c++) out[c] = at(i, c);
        return fits || (uint64_t)b.data + ((uint64_t)i + 1) * stride <= file_size;
    }
    fits = (uint64_t)b.data + ((uint64_t)i + 2) * stride <= file_size;
    if (b.end == t) {
        for (uint32_t c = 0; c < comps; c++) out[c] = at((uint64_t)i + 1, c);
        return fits;
    }
    for (uint32_t c = 0; c < comps; c++) {
        const float x = at(i, c);
        const float d = at((uint64_t)i + 1, c) - x;
        const float m = frac * d;
        out[c] = x + m;
    }
    return fits;
}
}  // namespace

bool evaluate_element7(const uint8_t* file, size_t file_size, const Element& e, float frame, bool has[3], float scale[3], float quat[4], float trans[3]) {
    has[0] = has[1] = has[2] = false;
    for (int i = 0; i < 3; i++) { scale[i] = 0; trans[i] = 0; }
    for (int i = 0; i < 4; i++) quat[i] = 0;
    if (!e.supported || e.primitive != 7) return false;
    bool ok = true;
    auto part = [&](const Part7& p, uint32_t comps, float* out, bool* h) {
        if (p.state == kSlotAbsent) return;
        *h = true;
        if (p.state == kSlotConstant) { for (uint32_t i = 0; i < comps; i++) out[i] = p.constant[i]; return; }
        if (!evaluate_baked(file, file_size, p.curve, frame, comps, out)) ok = false;
    };
    part(e.scale7, 3, scale, &has[0]);
    part(e.rotation7, 4, quat, &has[1]);
    part(e.translation7, 3, trans, &has[2]);
    return ok;
}

bool evaluate_visibility(const uint8_t* file, size_t file_size, const Element& e, float frame, bool* visible) {
    *visible = false;
    if (!e.supported || e.primitive != 8 || !e.visibility.valid) return false;
    const Baked& b = e.visibility;
    uint32_t idx;
    if (e.visibility_bits == 1) idx = 0;
    else {
        const float f = repeat_frame(b.start, b.end, b.pre, b.post, frame);
        const float t = f - b.start;
        if (b.end == t) idx = e.visibility_bits - 1;
        else idx = t > 0.0f ? (t >= 4294967296.0f ? 0xFFFFFFFFu : (uint32_t)t) : 0;
    }
    if (idx >= e.visibility_bits) return false;
    const uint64_t off = (uint64_t)b.data + (idx >> 3);
    if (off >= file_size) return false;
    *visible = (file[off] >> (idx & 7)) & 1;
    return true;
}

float camera_frame(const Animation& a, float frame) {
    const float len = a.frame_count;
    float t = frame;
    if (a.loops) {
        if (0.0f > t) {
            const float n = floorf(-t / len) + 1.0f;
            t = t + n * len;
        }
        return fmodf(t, len);
    }
    if (len < t) t = len;
    if (t < 0.0f) t = 0.0f;
    return t;
}

bool evaluate_camera(const uint8_t* file, size_t file_size, const Animation& a, float frame, CameraValues* out) {
    *out = CameraValues();
    if (a.kind != kAnimCamera) return false;
    out->mode = a.camera_bytes[0];
    const float f = camera_frame(a, frame);
    out->frame = f;
    bool ok = true;
    for (int c = 0; c < 8; c++) {
        const uint8_t idx = a.camera_bytes[2 + c];
        if (idx == 0xFF) continue;
        CameraChannel& ch = out->channel[c];
        if (idx >= a.elements.size() || !a.elements[idx].supported) { ok = false; continue; }
        const Element& e = a.elements[idx];
        ch.present = true; ch.element = idx; ch.slots = e.slot_count;
        for (int s = 0; s < e.slot_count; s++) ch.set[s] = e.slots[s].state != kSlotAbsent;
        if (!evaluate_element(file, file_size, a, e, f, ch.v)) ok = false;
    }
    return ok;
}

Mat34 compose_transform(const float s[3], const float r[3], const float t[3]) {
    // The game turns radians into table units (multiplying by 0x4222F983) and builds the rotation from its own sine table
    // (003E1F40); the scale is kept apart from the rotation there, here it multiplies the columns.
    const float k = 40.7436638f;
    float R[12] = {0};
    albw_crt::game_euler_matrix(r[0] * k, r[1] * k, r[2] * k, true, R);
    Mat34 m;
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) m.m[row * 4 + col] = R[row * 4 + col] * s[col];
        m.m[row * 4 + 3] = t[row];
    }
    return m;
}

Mat34 multiply(const Mat34& a, const Mat34& b) {
    Mat34 r;
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 4; col++) {
            float x = a.m[row * 4 + 0] * b.m[0 * 4 + col] + a.m[row * 4 + 1] * b.m[1 * 4 + col] + a.m[row * 4 + 2] * b.m[2 * 4 + col];
            if (col == 3) x += a.m[row * 4 + 3];
            r.m[row * 4 + col] = x;
        }
    }
    return r;
}

bool pose(const Model& skel, const uint8_t* file, size_t file_size, const Animation& a, float frame, Pose* out) {
    *out = Pose();
    const size_t nb = skel.bones.size();
    if (!nb) return false;
    float f = frame;
    if (a.loops && a.frame_count > 0) {
        f = fmodf(f, a.frame_count);
        if (f < 0) f += a.frame_count;
    } else {
        f = std::min(std::max(f, 0.0f), a.frame_count);
    }
    out->local.resize(nb); out->world.resize(nb); out->skin.resize(nb); out->animated.assign(nb, 0);
    for (size_t i = 0; i < nb; i++) out->local[i] = compose_transform(skel.bones[i].scale, skel.bones[i].rotation, skel.bones[i].translation);
    for (const Element& e : a.elements) {
        if (!e.supported || (e.slot_count != 9 && e.primitive != 7)) continue;
        size_t bi = nb;
        for (size_t i = 0; i < nb; i++) if (skel.bones[i].name == e.name) { bi = i; break; }
        if (bi == nb) { out->unmatched++; continue; }
        if (e.primitive == 7) {
            // scale and translation as stored; the rotation from the quaternion by the game's routine; a part not present keeps the bind pose
            bool has[3];
            float sc[3], q[4], tr[3];
            evaluate_element7(file, file_size, e, f, has, sc, q, tr);
            const Bone& bind = skel.bones[bi];
            float R[12] = {0};
            if (has[1]) albw_crt::game_quat_matrix(q, true, R);
            else albw_crt::game_euler_matrix(bind.rotation[0] * 40.7436638f, bind.rotation[1] * 40.7436638f, bind.rotation[2] * 40.7436638f, true, R);
            Mat34 m;
            for (int row = 0; row < 3; row++) {
                for (int col = 0; col < 3; col++) m.m[row * 4 + col] = R[row * 4 + col] * (has[0] ? sc[col] : bind.scale[col]);
                m.m[row * 4 + 3] = has[2] ? tr[row] : bind.translation[row];
            }
            out->local[bi] = m;
            out->animated[bi] = 1;
            continue;
        }
        float v[9];
        evaluate_element(file, file_size, a, e, f, v);
        // An absent slot leaves the destination as it is (USA 00690ADC); the destination starts as the bind pose, as read here.
        const Bone& bind = skel.bones[bi];
        float s[3], r[3], t[3];
        for (int k = 0; k < 3; k++) {
            s[k] = e.slots[k].state != kSlotAbsent ? v[k] : bind.scale[k];
            r[k] = e.slots[3 + k].state != kSlotAbsent ? v[3 + k] : bind.rotation[k];
            t[k] = e.slots[6 + k].state != kSlotAbsent ? v[6 + k] : bind.translation[k];
        }
        out->local[bi] = compose_transform(s, r, t);
        out->animated[bi] = 1;
    }
    // world = parent world * local; parents are acyclic (checked when the model was read) but may come after their children
    std::vector<uint8_t> done(nb, 0);
    for (size_t i = 0; i < nb; i++) {
        size_t chain[4097];
        size_t depth = 0;
        for (int j = (int)i; j != -1 && !done[j] && depth < 4097; j = skel.bones[j].parent) chain[depth++] = (size_t)j;
        while (depth) {
            const size_t j = chain[--depth];
            const int p = skel.bones[j].parent;
            out->world[j] = p >= 0 && p < (int)nb ? multiply(out->world[p], out->local[j]) : out->local[j];
            done[j] = 1;
        }
    }
    for (size_t i = 0; i < nb; i++) {
        Mat34 inv;
        memcpy(inv.m, skel.bones[i].inverse_bind, sizeof inv.m);
        out->skin[i] = multiply(out->world[i], inv);
    }
    return true;
}

}  // namespace albw_assets
