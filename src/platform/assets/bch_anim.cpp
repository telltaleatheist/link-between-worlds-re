#include "bch_anim.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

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
float repeat_frame(const Curve& c, float f) {
    const float start = c.start, end = c.end;
    uint8_t mode;
    if (start > f) mode = c.pre;
    else if (end > f) return f;
    else mode = c.post;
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
    const float t = repeat_frame(c, frame) - c.start;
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

// Slot `i` of an element: bit `absent_bit + i` of the flags says absent, bit `const_bit + i` says the word is a constant float; else
// the word points at a curve (zero: no curve, which reads as absent).
void read_slot(const BchView& v, uint32_t word_at, uint32_t flags, int absent_bit, int const_bit, Slot* s, Animation* a, CurveBook* cb, bool* ok) {
    const uint32_t w = v.word(word_at);
    if ((flags >> absent_bit) & 1) { s->state = kSlotAbsent; return; }
    if ((flags >> const_bit) & 1) { s->state = kSlotConstant; s->constant = u2f(w); return; }
    if (w == 0) { s->state = kSlotAbsent; return; }
    s->state = kSlotCurve;
    s->curve = add_curve(v, w, a, cb, ok);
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
        if (a->kind == kAnimSkeletal && type == 0x00040000) {
            if (!v.has(eo, 0x30)) return BchStatus::BadAnimation;
            e.slot_count = 9;
            static const int cbit[9] = {6, 7, 8, 9, 10, 11, 13, 14, 15};
            for (int s = 0; s < 9; s++) read_slot(v, eo + 12 + 4 * s, e.flags, 16 + s, cbit[s], &e.slots[s], a, cb, &ok);
            e.supported = true;
        } else if (a->kind == kAnimMaterial) {
            const uint32_t slots = e.primitive == 0 || e.primitive == 6 ? 1 : e.primitive == 2 ? 2 : e.primitive == 5 ? 4 : 0;
            if (slots) {
                if (!v.has(eo, 12 + 4 * slots)) return BchStatus::BadAnimation;
                e.slot_count = (uint8_t)slots;
                for (uint32_t s = 0; s < slots; s++) read_slot(v, eo + 12 + 4 * s, e.flags, (int)s, 8 + (int)s, &e.slots[s], a, cb, &ok);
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
            if (a.kind == kAnimSkeletal || a.kind == kAnimMaterial) {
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

Mat34 compose_transform(const float s[3], const float r[3], const float t[3]) {
    const float sx = sinf(r[0]), cx = cosf(r[0]), sy = sinf(r[1]), cy = cosf(r[1]), sz = sinf(r[2]), cz = cosf(r[2]);
    // R = Rz * Ry * Rx
    const float R[9] = {cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx,
                        sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx,
                        -sy,     cy * sx,                cy * cx};
    Mat34 m;
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) m.m[row * 4 + col] = R[row * 3 + col] * s[col];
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
        if (!e.supported || e.slot_count != 9) continue;
        size_t bi = nb;
        for (size_t i = 0; i < nb; i++) if (skel.bones[i].name == e.name) { bi = i; break; }
        if (bi == nb) { out->unmatched++; continue; }
        float v[9];
        evaluate_element(file, file_size, a, e, f, v);
        // an absent slot is the identity: scale 1, rotation 0, translation 0
        float s[3] = {1, 1, 1}, r[3] = {0, 0, 0}, t[3] = {0, 0, 0};
        for (int k = 0; k < 3; k++) {
            if (e.slots[k].state != kSlotAbsent) s[k] = v[k];
            if (e.slots[3 + k].state != kSlotAbsent) r[k] = v[3 + k];
            if (e.slots[6 + k].state != kSlotAbsent) t[k] = v[6 + k];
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
