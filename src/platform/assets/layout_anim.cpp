#include "layout_anim.h"

#include <cmath>
#include <cstring>

namespace albw_assets {

const char* anim_status_text(AnimStatus s) {
    switch (s) {
        case AnimStatus::Ok: return "ok";
        case AnimStatus::TooShort: return "shorter than a header";
        case AnimStatus::BadMagic: return "not an animation file";
        case AnimStatus::BadByteOrder: return "byte-order mark is not little-endian";
        case AnimStatus::BadHeader: return "bad header size";
        case AnimStatus::BadSize: return "the file size field is not the file size";
        case AnimStatus::TooManyBlocks: return "too many blocks";
        case AnimStatus::BadBlock: return "a block's size does not fit";
        case AnimStatus::BadTarget: return "a target, tag or entry table runs past its block";
        case AnimStatus::BadCurve: return "a curve is of an unknown type or runs past its block";
        case AnimStatus::TooMany: return "too many targets or keys";
    }
    return "?";
}

namespace {

struct Blk {
    const uint8_t* p;
    size_t n;
};
bool has(const Blk& b, size_t off, size_t len) { return off <= b.n && len <= b.n - off; }
uint16_t u16(const Blk& b, size_t o) { return (uint16_t)(b.p[o] | (b.p[o + 1] << 8)); }
uint32_t u32(const Blk& b, size_t o) { return (uint32_t)u16(b, o) | ((uint32_t)u16(b, o + 2) << 16); }
float f32(const Blk& b, size_t o) {
    uint32_t v = u32(b, o);
    float f;
    memcpy(&f, &v, 4);
    return f;
}
std::string fixed_name(const uint8_t* p, size_t n) {
    size_t k = 0;
    while (k < n && p[k]) k++;
    return std::string((const char*)p, k);
}

AnimStatus read_pai1(Blk b, Anim* a) {
    if (!has(b, 8, 12)) return AnimStatus::BadBlock;
    a->frame_size = u16(b, 8);
    a->loops = (u16(b, 10) & 1) != 0;
    uint32_t nfiles = u16(b, 12), ntargets = u16(b, 14), table = u32(b, 16);
    if (!has(b, 20, 4 * (size_t)nfiles)) return AnimStatus::BadTarget;
    for (uint32_t i = 0; i < nfiles; i++) {
        uint32_t fo = u32(b, 20 + 4 * i);
        size_t at = 20 + (size_t)fo;
        if (at < 8 || at >= b.n) return AnimStatus::BadTarget;
        size_t e = at;
        while (e < b.n && b.p[e]) e++;
        if (e >= b.n) return AnimStatus::BadTarget;
        a->textures.push_back(std::string((const char*)b.p + at, e - at));
    }
    if (ntargets > kMaxAnimTargets) return AnimStatus::TooMany;
    if (!has(b, table, 4 * (size_t)ntargets)) return AnimStatus::BadTarget;
    size_t keys_total = 0;
    for (uint32_t i = 0; i < ntargets; i++) {
        size_t o = u32(b, table + 4 * (size_t)i);
        if (!has(b, o, 32)) return AnimStatus::BadTarget;
        AnimTarget t;
        t.name = fixed_name(b.p + o, 28);
        uint32_t ntags = b.p[o + 28];
        t.material = b.p[o + 29] == 1;
        if (!has(b, o + 32, 4 * (size_t)ntags)) return AnimStatus::BadTarget;
        for (uint32_t k = 0; k < ntags; k++) {
            size_t to = o + u32(b, o + 32 + 4 * (size_t)k);
            if (!has(b, to, 8)) return AnimStatus::BadTarget;
            AnimTag tag;
            memcpy(tag.id, b.p + to, 4);
            uint32_t nent = b.p[to + 4];
            if (!has(b, to + 8, 4 * (size_t)nent)) return AnimStatus::BadTarget;
            for (uint32_t j = 0; j < nent; j++) {
                size_t eo = to + u32(b, to + 8 + 4 * (size_t)j);
                if (!has(b, eo, 12)) return AnimStatus::BadTarget;
                AnimCurve c;
                c.index = b.p[eo];
                c.target = b.p[eo + 1];
                uint8_t ct = b.p[eo + 2];
                if (ct != 1 && ct != 2) return AnimStatus::BadCurve;
                c.type = (CurveType)ct;
                uint32_t nkeys = u16(b, eo + 4);
                size_t ko = eo + u32(b, eo + 8);
                size_t stride = ct == 2 ? 12 : 8;
                if (!has(b, ko, stride * nkeys)) return AnimStatus::BadCurve;
                keys_total += nkeys;
                if (keys_total > kMaxAnimKeys) return AnimStatus::TooMany;
                for (uint32_t q = 0; q < nkeys; q++) {
                    AnimKey key;
                    key.frame = f32(b, ko + stride * q);
                    if (ct == 2) {
                        key.value = f32(b, ko + stride * q + 4);
                        key.slope = f32(b, ko + stride * q + 8);
                        if (!std::isfinite(key.value) || !std::isfinite(key.slope)) return AnimStatus::BadCurve;
                    } else {
                        key.value = (float)u16(b, ko + stride * q + 4);
                    }
                    if (!std::isfinite(key.frame)) return AnimStatus::BadCurve;
                    c.keys.push_back(key);
                }
                tag.curves.push_back(c);
            }
            t.tags.push_back(tag);
        }
        a->targets.push_back(t);
    }
    return AnimStatus::Ok;
}

}  // namespace

AnimStatus anim_parse(const uint8_t* d, size_t n, Anim* out) {
    *out = Anim();
    AnimStatus st = [&]() -> AnimStatus {
        if (!d || n < 0x14) return AnimStatus::TooShort;
        if (memcmp(d, "FLAN", 4) != 0) return AnimStatus::BadMagic;
        if (d[4] != 0xFF || d[5] != 0xFE) return AnimStatus::BadByteOrder;
        Blk whole{d, n};
        uint32_t hsize = u16(whole, 6), size = u32(whole, 12), count = u16(whole, 16);
        out->version = u32(whole, 8);
        if (hsize < 0x14 || hsize > n) return AnimStatus::BadHeader;
        if (size != n) return AnimStatus::BadSize;
        if (count > 20000) return AnimStatus::TooManyBlocks;
        size_t pos = hsize;
        for (uint32_t i = 0; i < count; i++) {
            if (pos + 8 > n) return AnimStatus::BadBlock;
            uint32_t bsize = u32(whole, pos + 4);
            if (bsize < 8 || bsize > n - pos) return AnimStatus::BadBlock;
            Blk b{d + pos, bsize};
            pos += bsize;
            if (memcmp(b.p, "pat1", 4) == 0) {
                if (!has(b, 8, 18)) return AnimStatus::BadBlock;
                uint32_t ngroups = u16(b, 10), noff = u32(b, 12), goff = u32(b, 16);
                out->start = (int16_t)u16(b, 20);
                out->end = (int16_t)u16(b, 22);
                if (noff) {
                    if (noff < 8 || noff >= b.n) return AnimStatus::BadBlock;
                    size_t e = noff;
                    while (e < b.n && b.p[e]) e++;
                    if (e >= b.n) return AnimStatus::BadBlock;
                    out->name = std::string((const char*)b.p + noff, e - noff);
                }
                if (!has(b, goff, 28 * (size_t)ngroups)) return AnimStatus::BadBlock;
                for (uint32_t g = 0; g < ngroups; g++) out->groups.push_back(fixed_name(b.p + goff + 28 * (size_t)g, 24));
            } else if (memcmp(b.p, "pai1", 4) == 0) {
                AnimStatus s = read_pai1(b, out);
                if (s != AnimStatus::Ok) return s;
            }
        }
        return AnimStatus::Ok;
    }();
    if (st != AnimStatus::Ok) *out = Anim();
    return st;
}

// ---- curves ----

float curve_value(const AnimCurve& c, float frame) {
    const std::vector<AnimKey>& k = c.keys;
    const int n = (int)k.size();
    if (n == 0) return 0.0f;
    const bool hermite = c.type == CurveType::Hermite;
    // before the first key (and the only key): the first value; after the last: the last value
    if (n == 1 || frame <= k[0].frame) return k[0].value;
    if (k[(size_t)n - 1].frame <= frame) return k[(size_t)n - 1].value;
    // the bracketing keys: low < high, as the game's binary search finds them (a frame equal to a key's frame goes to the earlier gap)
    int low = 0, high = n - 1;
    while (low != high - 1 && low != high) {
        int mid = (low + high) / 2;
        bool go_high = hermite ? (frame <= k[(size_t)mid].frame) : (k[(size_t)mid].frame > frame);
        if (go_high) high = mid; else low = mid;
    }
    const AnimKey& lo = k[(size_t)low];
    const AnimKey& hi = k[(size_t)high];
    const float near = frame - hi.frame;
    if (near > -0.001f && near < 0.001f) {
        // on a key: its value; with another key at the same frame after it, that one's
        if (hermite && high < n - 1 && hi.frame == k[(size_t)high + 1].frame) return k[(size_t)high + 1].value;
        return hi.value;
    }
    if (!hermite) return lo.value;
    // 0x003FF800: the cubic Hermite basis in the order the VFP code works it, so the rounding is the same
    const float dt = hi.frame - lo.frame;
    const float x = frame - lo.frame;
    const float inv = 1.0f / dt;
    const float x2 = x * x;
    volatile float a = x2 * inv;             // x^2 / dt
    volatile float b = a * inv;              // x^2 / dt^2
    volatile float cc = x * b;               // x^3 / dt^2
    volatile float d = cc * inv;             // x^3 / dt^3
    volatile float h2 = (cc - a * 2.0f) + x;           // the slope-0 weight (times dt): t^3 - 2t^2 + t
    volatile float h3 = cc - a;                         // the slope-1 weight: t^3 - t^2
    volatile float h0 = (d * 2.0f - b * 3.0f) + 1.0f;   // 2t^3 - 3t^2 + 1
    volatile float h1 = d * -2.0f + b * 3.0f;           // -2t^3 + 3t^2
    float r = h0 * lo.value;
    r = r + hi.value * h1;
    r = r + lo.slope * h2;
    r = r + hi.slope * h3;
    return r;
}

float anim_frame(const Anim& a, float frame) {
    const float fs = (float)a.frame_size;
    if (!(frame == frame)) return 0.0f;
    if (a.loops) {
        if (fs <= 0) return 0.0f;
        float r = std::fmod(frame, fs);
        if (r < 0) r += fs;
        return r;
    }
    if (frame < 0) return 0.0f;
    return frame > fs ? fs : frame;
}

// ---- applying ----

static uint8_t to_byte(float v) {          // 0x003FE97C and 0x003FE5D8: (v + 0.5) clamped to 0..255, then truncated
    const float a = v + 0.5f;
    return a <= 0.0f ? 0 : a >= 255.0f ? 255 : (uint8_t)a;
}

void apply_anim(Layout* layout, const Anim& anim, float frame, ApplyReport* rep) {
    if (rep) *rep = ApplyReport();
    for (const AnimTarget& t : anim.targets) {
        if (t.material) {
            // The material tag walker 0x003FE8C8: FLMC bytes of the black (targets 0-3) and white (4-7) colors, FLTS floats of a texture
            // transform (index, then translate x y, rotate, scale x y), FLTP the texture a map shows (a step value into the animation's
            // own list), FLAC the alpha reference (0 to 1), FLFS the font shadow bytes. FLIM (indirect) is read and not applied.
            bool any = false, found = false;
            for (LayoutMaterial& m : layout->materials) {
                if (m.name != t.name) continue;
                found = true;
                for (const AnimTag& tag : t.tags) {
                    const bool mc = memcmp(tag.id, "FLMC", 4) == 0, ts = memcmp(tag.id, "FLTS", 4) == 0, tp = memcmp(tag.id, "FLTP", 4) == 0,
                               ac = memcmp(tag.id, "FLAC", 4) == 0, fs = memcmp(tag.id, "FLFS", 4) == 0;
                    if (!mc && !ts && !tp && !ac && !fs) continue;
                    for (const AnimCurve& c : tag.curves) {
                        const float v = curve_value(c, frame);
                        if (mc && c.target < 8) {
                            LayoutRgba& col = c.target < 4 ? m.black : m.white;
                            uint8_t* ch[4] = {&col.r, &col.g, &col.b, &col.a};
                            *ch[c.target & 3] = to_byte(v);
                            if (rep) rep->material_colors++;
                            any = true;
                        } else if (ts && c.index < m.srts.size() && c.target < 5) {
                            LayoutTexSrt& sr = m.srts[c.index];
                            float* f[5] = {&sr.translate[0], &sr.translate[1], &sr.rotate, &sr.scale[0], &sr.scale[1]};
                            *f[c.target] = v;
                            if (rep) rep->texture_transforms++;
                            any = true;
                        } else if (tp && c.index < m.textures.size()) {
                            const size_t k = (size_t)v;
                            if (k < anim.textures.size()) {
                                m.textures[c.index] = anim.textures[k];
                                if (rep) rep->texture_patterns++;
                                any = true;
                            }
                        } else if (ac) {
                            m.alpha_ref = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
                            if (rep) rep->alpha_refs++;
                            any = true;
                        } else if (fs && c.target < 8) {
                            m.shadow[c.target] = to_byte(v);
                            any = true;
                        }
                    }
                }
            }
            if (rep) {
                if (!found) rep->unmatched_materials++;
                if (any) rep->materials_posed++;
                rep->skipped_tags += 0;
            }
            continue;
        }
        int idx = layout->find_pane(t.name);
        if (idx < 0) {
            if (rep) rep->unmatched++;
            continue;
        }
        LayoutPane& p = layout->panes[(size_t)idx];
        if (rep) rep->panes_posed++;
        for (const AnimTag& tag : t.tags) {
            bool pa = memcmp(tag.id, "FLPA", 4) == 0, vi = memcmp(tag.id, "FLVI", 4) == 0, vc = memcmp(tag.id, "FLVC", 4) == 0;
            if (!pa && !vi && !vc) {
                if (rep) rep->skipped_tags++;
                continue;
            }
            for (const AnimCurve& c : tag.curves) {
                float v = curve_value(c, frame);
                if (pa) {
                    if (c.target <= 2) p.translate[c.target] = v;
                    else if (c.target <= 5) p.rotate[c.target - 3] = v;
                    else if (c.target <= 7) p.scale[c.target - 6] = v;
                    else if (c.target <= 9) p.size[c.target - 8] = v;
                } else if (vi) {
                    if (c.target == 0) p.visible = v != 0.0f;
                } else if (vc && c.target == 16) {
                    p.alpha = to_byte(v);
                } else if (vc && c.target < 16) {
                    // 0x003FE3A8 passes (target, byte) to the pane's own setter; the corner order below (top left, top right, bottom
                    // left, bottom right, red to alpha in each) is the file's pic1 order, the setter itself was not read.
                    LayoutRgba* corners = p.kind == PaneKind::Window ? p.window.content.color : p.quad.color;
                    LayoutRgba& col = corners[c.target >> 2];
                    uint8_t* ch[4] = {&col.r, &col.g, &col.b, &col.a};
                    *ch[c.target & 3] = to_byte(v);
                    if (rep) rep->vertex_colors++;
                }
            }
        }
    }
}

}  // namespace albw_assets
