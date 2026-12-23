#include "bch_lists.h"

#include <algorithm>
#include <cstring>
#include <map>

#include "bch_model.h"
#include "../ctr/le_bytes.h"

namespace albw_assets {
namespace {
using albw_ctr::le32;

const uint32_t kMaxModels = 4096, kMaxRecords = 65536, kMaxGroups = 4096, kMaxTableEntries = 65536;
const uint16_t kStageBase[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};

float u2f(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
// float24 (1 sign, 7 exponent, 16 mantissa) to float; the vertex shader's constants and fixed attributes can be written this way.
float f24(uint32_t v) {
    v &= 0xFFFFFF;
    if ((v & 0x7FFFFF) == 0) return (v >> 23) ? -0.0f : 0.0f;
    const uint32_t sign = v >> 23, exp = (v >> 16) & 0x7F, mant = v & 0xFFFF;
    const uint32_t bits = exp == 0x7F ? sign << 31 | 0xFFu << 23 | mant << 7 : sign << 31 | (exp + 64) << 23 | mant << 7;
    return u2f(bits);
}

uint32_t enabled(uint8_t mask) {
    uint32_t m = 0;
    for (int b = 0; b < 4; b++) if (mask >> b & 1) m |= 0xFFu << (8 * b);
    return m;
}

// Rows of four numbers written through `first` (the number of the next row; with `wide`, bit 31 says they come as 32-bit floats) and the
// registers after it to `last`: four words, or three with four float24 in them, the last number first. False when one is left unfinished.
bool take_rows(const std::vector<RegisterWrite>& writes, uint16_t first, uint16_t last, bool wide, std::vector<NumberedRow>* out) {
    uint32_t number = 0, n = 0, w[4] = {};
    bool f32 = false, whole = true;
    for (const RegisterWrite& r : writes) {
        if (r.reg < first || r.reg > last) continue;
        if (r.reg == first) {
            whole = whole && n == 0;
            number = r.value & 0xFF;
            f32 = wide && r.value >> 31;
            n = 0;
            continue;
        }
        w[n++] = r.value;
        if (n < (f32 ? 4u : 3u)) continue;
        n = 0;
        NumberedRow row;
        row.number = (uint8_t)number++;
        if (f32) {
            for (int k = 0; k < 4; k++) row.v[3 - k] = u2f(w[k]);
        } else {
            row.v[3] = f24(w[0] >> 8);
            row.v[2] = f24((w[0] & 0xFF) << 16 | w[1] >> 16);
            row.v[1] = f24((w[1] & 0xFFFF) << 8 | w[2] >> 24);
            row.v[0] = f24(w[2] & 0xFFFFFF);
        }
        out->push_back(row);
    }
    return whole && n == 0;
}

struct Folded {
    const FoldedRegisters& regs;
    FoldedRegisters::const_iterator find(uint16_t r) const {
        const auto it = std::lower_bound(regs.begin(), regs.end(), r, [](const std::pair<uint16_t, uint32_t>& a, uint16_t x) { return a.first < x; });
        return it != regs.end() && it->first == r ? it : regs.end();
    }
    bool has(uint16_t r) const { return find(r) != regs.end(); }
    uint32_t operator[](uint16_t r) const { const auto it = find(r); return it == regs.end() ? 0 : it->second; }
};
}  // namespace

bool read_commands(const BchView& v, uint32_t off, uint32_t words, bool whole, uint32_t* budget, std::vector<RegisterWrite>* out) {
    if (words == 0) return true;
    if (!v.has(off, (uint64_t)words * 4) || (whole && words & 1)) return false;
    uint32_t i = 0;
    while (i + 1 < words) {
        const uint32_t h = le32(v.data() + off + (uint64_t)i * 4 + 4);
        const uint32_t reg = h & 0xFFFF, extra = (h >> 20) & 0xFF, cons = h >> 31;
        if (i + 2 + extra > words) return false;
        if (budget) {
            if (*budget < extra + 1) return false;
            *budget -= extra + 1;
        }
        for (uint32_t k = 0; k <= extra; k++) {
            RegisterWrite w;
            w.at = off + 4 * (k == 0 ? i : i + 1 + k);
            w.reg = (uint16_t)(cons ? reg + k : reg);
            w.mask = (uint8_t)((h >> 16) & 0xF);
            w.value = v.word(w.at);
            out->push_back(w);
        }
        i += 2 + extra;
        if (i & 1) i++;
    }
    return true;
}

FoldedRegisters fold(const std::vector<RegisterWrite>& writes) {
    FoldedRegisters regs;
    for (const RegisterWrite& w : writes) {
        if (w.mask == 0) continue;
        auto it = std::lower_bound(regs.begin(), regs.end(), w.reg, [](const std::pair<uint16_t, uint32_t>& a, uint16_t r) { return a.first < r; });
        if (it == regs.end() || it->first != w.reg) it = regs.insert(it, {w.reg, 0});
        const uint32_t m = enabled(w.mask);
        it->second = (it->second & ~m) | (w.value & m);
    }
    return regs;
}

void take_surface(const FoldedRegisters& regs, SurfaceSettings* m) {
    const Folded R{regs};
    if (R.has(0x40)) m->cull = (uint8_t)(R[0x40] & 3);
    if (R.has(0x80)) { m->texture_enable = (uint8_t)(R[0x80] & 7); m->texture2_uses_coord1 = (R[0x80] >> 13) & 1; }
    const uint16_t border[3] = {0x81, 0x91, 0x99}, param[3] = {0x83, 0x93, 0x9B};
    for (int k = 0; k < 3; k++) {
        m->border_register[k] = R[border[k]];
        m->texture_param[k] = R[param[k]];
        m->texture_param_seen[k] = R.has(param[k]);
    }
    const uint16_t usize[3] = {0x82, 0x92, 0x9A}, ulod[3] = {0x84, 0x94, 0x9C}, uaddr[3] = {0x85, 0x95, 0x9D}, ufmt[3] = {0x8E, 0x96, 0x9E};
    for (int k = 0; k < 3; k++) { m->unit_size[k] = R[usize[k]]; m->unit_lod[k] = R[ulod[k]]; m->unit_address[k] = R[uaddr[k]]; m->unit_format[k] = R[ufmt[k]]; }
    for (int k = 0; k < 4; k++) m->framebuffer_access[k] = (uint8_t)R[(uint16_t)(0x112 + k)];
    m->fragment_lighting = R[0x8F] & 1;
    for (int s = 0; s < 6; s++) for (int k = 0; k < 5; k++) m->combiner_words[s][k] = R[(uint16_t)(kStageBase[s] + k)];
    m->combiner_buffer_register = R[0xE0];
    m->combiner_color_register = R[0xFD];
    m->combiner = albw_gfx::CombinerConfig::from_registers(m->combiner_words, m->combiner_buffer_register, m->combiner_color_register);
    if (R.has(0x100)) m->blend_enable = (R[0x100] >> 8) & 1;
    if (R.has(0x101)) {
        const uint32_t v = R[0x101];
        m->blend_equation_rgb = v & 7; m->blend_equation_alpha = (v >> 8) & 7;
        m->blend_src_rgb = (v >> 16) & 0xF; m->blend_dst_rgb = (v >> 20) & 0xF; m->blend_src_alpha = (v >> 24) & 0xF; m->blend_dst_alpha = (v >> 28) & 0xF;
    }
    m->logic_op = R[0x102] & 0xF;
    m->blend_color = R[0x103];
    if (R.has(0x104)) { const uint32_t v = R[0x104]; m->alpha_test = v & 1; m->alpha_func = (v >> 4) & 7; m->alpha_ref = (uint8_t)(v >> 8); }
    if (R.has(0x105)) {
        const uint32_t v = R[0x105];
        m->stencil_test = v & 1; m->stencil_func = (v >> 4) & 7; m->stencil_write_mask = (uint8_t)(v >> 8);
        m->stencil_ref = (uint8_t)(v >> 16); m->stencil_mask = (uint8_t)(v >> 24);
    }
    if (R.has(0x106)) { const uint32_t v = R[0x106]; m->stencil_fail = v & 7; m->stencil_zfail = (v >> 4) & 7; m->stencil_zpass = (v >> 8) & 7; }
    if (R.has(0x107)) {
        const uint32_t v = R[0x107];
        m->depth_test = v & 1; m->depth_func = (v >> 4) & 7; m->color_write_mask = (v >> 8) & 0xF; m->depth_write = (v >> 12) & 1;
    }
}

void take_inputs(const std::vector<RegisterWrite>& writes, VertexInputs* out) {
    const FoldedRegisters regs = fold(writes);
    const Folded R{regs};
    take_rows(writes, 0x2C0, 0x2C8, true, &out->rows);
    take_rows(writes, 0x232, 0x235, false, &out->fixed);
    // attributes: the format register's 4 bits each (type in 0-1, components - 1 in 2-3), the count in 0x202 bits 28-31, the fixed mask
    // in bits 16-27, and the semantic table 0x2BB/0x2BC
    const uint32_t hi = R[0x202], count = (hi >> 28) + 1, fixed_mask = (hi >> 16) & 0xFFF;
    const uint64_t fmts = (uint64_t)R[0x201] | (uint64_t)(hi & 0xFFFF) << 32;
    const uint64_t map = (uint64_t)R[0x2BB] | (uint64_t)(R[0x2BC] & 0xFFFF) << 32;
    for (uint32_t i = 0; i < count && i < 12; i++) {
        Attribute a;
        const uint32_t fm = (uint32_t)((fmts >> (4 * i)) & 0xF);
        a.semantic = (uint8_t)((map >> (4 * i)) & 0xF);
        a.type = (uint8_t)(fm & 3);
        a.components = (uint8_t)((fm >> 2) + 1);
        a.fixed = (fixed_mask >> i) & 1;
        if (a.fixed) {
            a.components = 4;
            a.type = kTypeF32;
            a.fixed_value[3] = 0;
            for (const NumberedRow& row : out->fixed) if ((row.number & 0xF) == i) std::copy(row.v, row.v + 4, a.fixed_value);
        }
        out->attributes.push_back(a);
    }
    // vertex buffers: for each buffer the list of attribute indices (4 bits each; 12 and up are padding of 4 * (n - 11) bytes), the
    // stride in bits 16-23 of the third word, the count in bits 28-31
    for (uint16_t k = 0; k < 12; k++) {
        const uint32_t last = R[(uint16_t)(0x205 + 3 * k)], ncomp = last >> 28;
        if (!R.has((uint16_t)(0x203 + 3 * k)) || !ncomp) continue;
        const uint64_t comps = (uint64_t)R[(uint16_t)(0x204 + 3 * k)] | (uint64_t)(last & 0xFFFF) << 32;
        VertexBuffer b;
        b.offset = R[(uint16_t)(0x203 + 3 * k)] & 0x0FFFFFFF;
        b.stride = (last >> 16) & 0xFF;
        const uint8_t index = (uint8_t)out->buffers.size();
        uint32_t o = 0;
        for (uint32_t j = 0; j < ncomp; j++) {
            const uint32_t ci = (uint32_t)((comps >> (4 * j)) & 0xF);
            if (ci >= 12) { out->off_alignment |= o % 4 != 0; o += 4u * (ci - 11); continue; }
            if (ci >= out->attributes.size()) continue;
            Attribute& a = out->attributes[ci];
            if (a.fixed) continue;
            const uint32_t es = a.type == kTypeF32 ? 4 : a.type == kTypeS16 ? 2 : 1;
            a.buffer = index;
            a.in_buffer = true;
            a.offset = (uint16_t)o;
            out->off_alignment |= o % es != 0;
            if (o + es * a.components > b.stride) out->past_stride = true;
            o += es * a.components;
        }
        out->buffers.push_back(b);
    }
}

void take_indices(const std::vector<RegisterWrite>& writes, IndexList* out) {
    const FoldedRegisters regs = fold(writes);
    const Folded R{regs};
    out->offset = R[0x227] & 0x0FFFFFFF;
    out->halves = R[0x227] >> 31;
    out->count = R[0x228];
    out->primitive = (R[0x25E] >> 8) & 3;
    out->switches = (uint16_t)R[0x2B0];
}

// ---- Every list of a file ----------------------------------------------------------------------------------------------------------------

namespace {
// What a kind of list is known to write: a register, with which of its bytes, and which bits can be on.
struct Known {
    uint16_t first, last;
    uint8_t mask;
    uint32_t bits;
    bool always;   // in every list of the kind
};
const uint32_t kAny = 0xFFFFFFFF;
const Known kSurface[] = {
    {0x40, 0x40, 0xF, 3, true},
    {0xC0, 0xC0, 0xF, 0x0FFF0FFF, true}, {0xC1, 0xC1, 0xF, 0x00777FFF, true}, {0xC2, 0xC2, 0xF, 0x000F000F, true}, {0xC3, 0xC3, 0xF, kAny, true}, {0xC4, 0xC4, 0xF, 0x00030003, true},
    {0xC8, 0xC8, 0xF, 0x0FFF0FFF, true}, {0xC9, 0xC9, 0xF, 0x00777FFF, true}, {0xCA, 0xCA, 0xF, 0x000F000F, true}, {0xCB, 0xCB, 0xF, kAny, true}, {0xCC, 0xCC, 0xF, 0x00030003, true},
    {0xD0, 0xD0, 0xF, 0x0FFF0FFF, true}, {0xD1, 0xD1, 0xF, 0x00777FFF, true}, {0xD2, 0xD2, 0xF, 0x000F000F, true}, {0xD3, 0xD3, 0xF, kAny, true}, {0xD4, 0xD4, 0xF, 0x00030003, true},
    {0xD8, 0xD8, 0xF, 0x0FFF0FFF, true}, {0xD9, 0xD9, 0xF, 0x00777FFF, true}, {0xDA, 0xDA, 0xF, 0x000F000F, true}, {0xDB, 0xDB, 0xF, kAny, true}, {0xDC, 0xDC, 0xF, 0x00030003, true},
    {0xF0, 0xF0, 0xF, 0x0FFF0FFF, true}, {0xF1, 0xF1, 0xF, 0x00777FFF, true}, {0xF2, 0xF2, 0xF, 0x000F000F, true}, {0xF3, 0xF3, 0xF, kAny, true}, {0xF4, 0xF4, 0xF, 0x00030003, true},
    {0xF8, 0xF8, 0xF, 0x0FFF0FFF, true}, {0xF9, 0xF9, 0xF, 0x00777FFF, true}, {0xFA, 0xFA, 0xF, 0x000F000F, true}, {0xFB, 0xFB, 0xF, kAny, true}, {0xFC, 0xFC, 0xF, 0x00030003, true},
    {0xE0, 0xE0, 2, 0xFF00, true}, {0xFD, 0xFD, 0xF, kAny, true},
    {0x100, 0x100, 3, 0x100, true}, {0x101, 0x101, 0xF, 0xFFFF0707, true}, {0x102, 0x102, 0xF, 0xF, false}, {0x103, 0x103, 0xF, kAny, false},
    {0x104, 0x104, 3, 0xFF71, true}, {0x105, 0x105, 0xF, 0xFFFFFF71, true}, {0x106, 0x106, 0xF, 0x777, true}, {0x107, 0x107, 0xF, 0x1F71, true},
    {0x110, 0x111, 0xF, 1, true}, {0x112, 0x113, 1, 0xF, true}, {0x114, 0x115, 1, 3, true}, {0x23D, 0x23D, 0xF, 1, true}, {0x2C0, 0x2C8, 0xF, kAny, false},
};
// One that uses no texture, and one that does; bits 12 and 16 of the first register say nothing of the picture.
const Known kNoTextures[] = {{0x80, 0x80, 0xF, 0x13000, true}, {0x23D, 0x23D, 0xF, 1, true}};
const Known kTextures[] = {
    {0x80, 0x80, 0xF, 0x13007, true}, {0x81, 0x82, 0xF, 0, true}, {0x83, 0x83, 0xF, 0x30007720, true}, {0x84, 0x85, 0xF, 0, true}, {0x8E, 0x8E, 0xF, 0xF, true},
    {0x91, 0x92, 0xF, 0, true}, {0x93, 0x93, 0xF, 0x7720, true}, {0x94, 0x95, 0xF, 0, true}, {0x96, 0x96, 0xF, 0xF, true},
    {0x99, 0x9A, 0xF, 0, true}, {0x9B, 0x9B, 0xF, 0x7720, true}, {0x9C, 0x9D, 0xF, 0, true}, {0x9E, 0x9E, 0xF, 0xF, true}, {0x23D, 0x23D, 0xF, 1, true},
};
// A texture put in unit k, whose registers start at kUnits[k].
constexpr uint16_t kUnits[3] = {0x82, 0x92, 0x9A}, kUnitFormats[3] = {0x8E, 0x96, 0x9E};
const Known kTexture[3][5] = {
    {{0x82, 0x82, 0xF, 0x07FF07FF, true}, {0x84, 0x84, 4, 0x000F0000, true}, {0x85, 0x85, 0xF, kAny, true}, {0x8E, 0x8E, 0xF, 0xF, true}, {0x23D, 0x23D, 0xF, 1, true}},
    {{0x92, 0x92, 0xF, 0x07FF07FF, true}, {0x94, 0x94, 4, 0x000F0000, true}, {0x95, 0x95, 0xF, kAny, true}, {0x96, 0x96, 0xF, 0xF, true}, {0x23D, 0x23D, 0xF, 1, true}},
    {{0x9A, 0x9A, 0xF, 0x07FF07FF, true}, {0x9C, 0x9C, 4, 0x000F0000, true}, {0x9D, 0x9D, 0xF, kAny, true}, {0x9E, 0x9E, 0xF, 0xF, true}, {0x23D, 0x23D, 0xF, 1, true}},
};
const Known kInputs[] = {
    {0x200, 0x200, 0xF, kAny, true}, {0x201, 0x202, 0xF, kAny, true}, {0x203, 0x205, 0xF, kAny, true}, {0x232, 0x235, 0xF, kAny, false}, {0x23D, 0x23D, 0xF, 1, true},
    {0x242, 0x242, 1, 0xF, true}, {0x2B9, 0x2B9, 0xB, 0xA000000F, true}, {0x2BB, 0x2BB, 0xF, kAny, true}, {0x2BC, 0x2BC, 0xF, 0xFFFF, true}, {0x2C0, 0x2C8, 0xF, kAny, false},
};
const Known kInputsEnd[] = {{0x203, 0x226, 0xF, 0, false}, {0x232, 0x235, 0xF, kAny, false}, {0x23D, 0x23D, 0xF, 1, true}};
const Known kIndices[] = {
    {0x227, 0x227, 0xF, kAny, true}, {0x228, 0x228, 0xF, kAny, true}, {0x22F, 0x22F, 0xF, 1, true}, {0x231, 0x231, 0xF, 1, true}, {0x23D, 0x23D, 0xF, 1, true},
    {0x245, 0x245, 1, 1, true}, {0x25E, 0x25E, 8, 0, true}, {0x25F, 0x25F, 0xF, 1, true}, {0x2B0, 0x2B0, 0xF, 0x7FFFFFFF, true},
};
const Known kLightTable[] = {{0x1C8, 0x1C8, 0xF, 0x00FFFFFF, true}, {0x23D, 0x23D, 0xF, 1, true}};

template <size_t N>
const char* unknown(const std::vector<RegisterWrite>& writes, const Known (&known)[N]) {
    bool seen[N] = {};
    for (size_t i = 0; i < writes.size(); i++) {
        const RegisterWrite& w = writes[i];
        if (w.mask == 0) continue;
        const Known* k = std::find_if(known, known + N, [&](const Known& x) { return w.reg >= x.first && w.reg <= x.last; });
        if (k == known + N) return "a register such a list isn't known to write";
        if (k->mask != w.mask) return "a register written in part, or whole where it is known in part";
        if (w.value & enabled(w.mask) & ~k->bits) return "bits such a list isn't known to have";
        if (w.reg == 0x23D && std::any_of(writes.begin() + (ptrdiff_t)i + 1, writes.end(), [](const RegisterWrite& x) { return x.mask != 0; }))
            return "something after its end";
        seen[k - known] = true;
    }
    for (size_t i = 0; i < N; i++) if (known[i].always && !seen[i]) return "a register every such list writes is missing";
    return nullptr;
}

// Where a word that names something in the data or its extension says it is.
bool in_data(const BchView& v, const std::vector<RegisterWrite>& writes, uint16_t reg, bool halves, InData* out) {
    for (const RegisterWrite& w : writes) {
        if (w.reg != reg) continue;
        const int t = v.relocation(w.at);
        const bool data = t == 6 || t == 7 || t == 8, ext = t == 11 || t == 12 || t == 13;
        if ((!data && !ext) || (t == 7 || t == 12) != halves) return false;
        *out = {ext, le32(v.data() + w.at)};
    }
    return true;
}

const char* take(const BchView&, const std::vector<RegisterWrite>& w, SurfaceList* s) {
    if (const char* why = unknown(w, kSurface)) return why;
    const FoldedRegisters regs = fold(w);
    const Folded R{regs};
    take_surface(regs, &s->settings);
    s->has_logic_op = R.has(0x102);
    s->has_blend_color = R.has(0x103);
    const SurfaceSettings& m = s->settings;
    if (m.cull > 2) return "a way to cull the hardware doesn't have";
    if (m.blend_equation_rgb > 4 || m.blend_equation_alpha > 4 || std::max({m.blend_src_rgb, m.blend_dst_rgb, m.blend_src_alpha, m.blend_dst_alpha}) > 14)
        return "a way to blend the hardware doesn't have";
    for (int k = 0; k < 2; k++) if (m.framebuffer_access[k] != 0 && m.framebuffer_access[k] != 0xF) return "only some of the color buffer's parts read or written";
    if (!take_rows(w, 0x2C0, 0x2C8, true, &s->rows)) return "a constant left unfinished";
    for (const NumberedRow& r : s->rows) if (r.number >= 96) return "a constant the shader doesn't have";
    return nullptr;
}
const char* take(const BchView&, const std::vector<RegisterWrite>& w, TexturesList* s) {
    const FoldedRegisters regs = fold(w);
    const Folded R{regs};
    const bool any = std::any_of(w.begin(), w.end(), [](const RegisterWrite& x) { return x.reg == 0x80 && x.mask && x.value & 7; });
    if (const char* why = any ? unknown(w, kTextures) : unknown(w, kNoTextures)) return why;
    s->second_place_for_third = R[0x80] >> 13 & 1;
    for (int k = 0; any && k < 3; k++) {
        const uint32_t how = R[uint16_t(kUnits[k] + 1)], format = R[kUnitFormats[k]];
        if (format >= (uint32_t)albw_gfx::kTexFormatCount) return "a format the hardware doesn't have";
        s->on[k] = R[0x80] >> k & 1;
        s->units.push_back({uint8_t(how >> 28), uint8_t(how >> 12 & 7), uint8_t(how >> 8 & 7), albw_gfx::TexFormat(format)});
        if (s->units.back().s > 3 || s->units.back().t > 3) return "a way to repeat a texture the hardware doesn't have";
    }
    return nullptr;
}
const char* take(const BchView& v, const std::vector<RegisterWrite>& w, InputsList* s) {
    if (const char* why = unknown(w, kInputs)) return why;
    VertexInputs& in = s->inputs;
    take_inputs(w, &in);
    std::vector<NumberedRow> rows;
    if (!take_rows(w, 0x2C0, 0x2C8, true, &rows) || !take_rows(w, 0x232, 0x235, false, &rows)) return "a constant left unfinished";
    const FoldedRegisters regs = fold(w);
    const Folded R{regs};
    const uint32_t count = (R[0x202] >> 28) + 1;
    if (count > 12 || R[0x242] != count - 1 || R[0x2B9] != (0xA0000000 | (count - 1))) return "counts of the attributes that differ";
    for (const NumberedRow& r : in.rows) if (r.number >= 96) return "a constant the shader doesn't have";
    for (const NumberedRow& r : in.fixed) if (r.number >= count) return "a value for an attribute there isn't";
    uint32_t semantics = 0;
    for (size_t i = 0; i < in.attributes.size(); i++) {
        const Attribute& a = in.attributes[i];
        if (a.semantic >= 12 || semantics >> a.semantic & 1) return "an input there isn't, or one given twice";
        semantics |= 1u << a.semantic;
        if (a.fixed && std::none_of(in.fixed.begin(), in.fixed.end(), [&](const NumberedRow& r) { return r.number == i; })) return "a fixed attribute with no value";
    }
    if (in.off_alignment) return "an attribute or a gap off its own alignment";
    if (in.buffers.size() != 1) return "no vertices";
    for (const RegisterWrite& r : w) if (r.reg == 0x200 && v.relocation(r.at) != 14) return "vertices not counted from where they are in every file";
    if (!in_data(v, w, 0x203, false, &s->vertices)) return "vertices that aren't in the file's data";
    return nullptr;
}
const char* take(const BchView& v, const std::vector<RegisterWrite>& w, IndicesList* s) {
    if (const char* why = unknown(w, kIndices)) return why;
    take_indices(w, &s->draw);
    if (std::count_if(w.begin(), w.end(), [](const RegisterWrite& r) { return r.reg == 0x22F; }) != 1) return "more than one draw";
    if (!in_data(v, w, 0x227, s->draw.halves, &s->indices)) return "indices that aren't in the file's data";
    return nullptr;
}
const char* take(const BchView&, const std::vector<RegisterWrite>& w, LightTableList* s) {
    if (const char* why = unknown(w, kLightTable)) return why;
    for (const RegisterWrite& r : w) {
        if (r.reg != 0x1C8 || !r.mask) continue;
        const int size = (int)(r.value >> 12 & 0x7FF);
        s->steps.push_back({(int16_t)(r.value & 0xFFF), (int16_t)(r.value >> 23 & 1 ? -size : size)});
    }
    return s->steps.size() == 256 ? nullptr : "another number of steps than 256";
}
const char* take(const BchView& v, const std::vector<RegisterWrite>& w, TextureList* s) {
    if (const char* why = unknown(w, kTexture[s->unit])) return why;
    const FoldedRegisters regs = fold(w);
    const Folded R{regs};
    const uint16_t at = kUnits[s->unit];
    s->width = uint16_t(R[at] >> 16);
    s->height = uint16_t(R[at] & 0xFFFF);
    s->last_level = uint8_t(R[at + 2] >> 16);
    const uint32_t format = R[kUnitFormats[s->unit]];
    if (format >= (uint32_t)albw_gfx::kTexFormatCount) return "a format the hardware doesn't have";
    s->format = albw_gfx::TexFormat(format);
    for (const RegisterWrite& r : w) {
        if (r.reg != at + 3) continue;
        const int t = v.relocation(r.at);
        if (t != 5 && t != 10) return "an image that isn't in the file's data";
        s->image = {t == 10, le32(v.data() + r.at)};
    }
    return nullptr;
}
// `inputs`: what opened the mesh, or null.
const char* take_end(const std::vector<RegisterWrite>& w, const InputsList* inputs, InputsEndList* s) {
    if (const char* why = unknown(w, kInputsEnd)) return why;
    const FoldedRegisters regs = fold(w);
    const Folded R{regs};
    if (!inputs || inputs->not_known) return "what opens the mesh isn't known";
    for (uint16_t k = 0; k < 12; k++) if (!R.has((uint16_t)(0x205 + 3 * k))) return "a buffer that isn't let go";
    std::vector<NumberedRow> rows;
    if (!take_rows(w, 0x232, 0x235, false, &rows)) return "a constant left unfinished";
    const std::vector<Attribute>& attributes = inputs->inputs.attributes;
    for (const Attribute& a : attributes) if (a.fixed) s->still_fixed.push_back(a.semantic);
    for (NumberedRow r : rows) {   // one for a place past the attributes is read by nothing: what opens a mesh gives all it reads
        if (r.number >= attributes.size()) continue;
        r.number = attributes[r.number].semantic;
        s->values.push_back(r);
    }
    return nullptr;
}

class Reader {
public:
    Reader(const BchView& v, BchLists* out) : v_(v), out_(out) {}

    // The list whose pointer is at `pointer` and its length in words after it. False when it doesn't fit the file.
    template <typename List, typename Take>
    bool list(uint32_t pointer, std::vector<List>* to, Take take, size_t* which = nullptr) {
        if (!v_.has(pointer, 8)) return false;
        const uint32_t off = v_.word(pointer), words = le32(v_.data() + pointer + 4);
        if (v_.relocation(pointer) != 2 || !words) return true;   // no list
        const auto known = seen_.find({to, off});
        if (known != seen_.end()) {
            if (which) *which = known->second;
            return true;
        }
        std::vector<RegisterWrite> writes;
        if (!read_commands(v_, off, words, false, nullptr, &writes)) return false;
        List l;
        l.not_known = take(writes, &l);
        l.at = off - v_.commands();
        seen_[{to, off}] = to->size();
        if (which) *which = to->size();
        to->push_back(std::move(l));
        return true;
    }
    template <typename List>
    bool list(uint32_t pointer, std::vector<List>* to) {
        return list(pointer, to, [&](const std::vector<RegisterWrite>& w, List* l) { return take(v_, w, l); });
    }

    bool model(uint32_t mo) {
        if (!v_.has(mo, 0x98)) return false;
        const uint32_t mt = v_.word(mo + 0x34), mn = le32(v_.data() + mo + 0x38), st = v_.word(mo + 0x40), sn = le32(v_.data() + mo + 0x44);
        if (mn > kMaxRecords || sn > kMaxRecords || (mn && !v_.has(mt, (uint64_t)mn * 0x2C)) || (sn && !v_.has(st, (uint64_t)sn * 0x38))) return false;
        for (uint32_t i = 0; i < mn; i++) {
            const uint32_t rec = mt + i * 0x2C, params = v_.word(rec);
            if (!list(rec + 0x10, &out_->textures) || (params && !list(params + 0xC8, &out_->surfaces))) return false;
        }
        for (uint32_t i = 0; i < sn; i++) {
            const uint32_t rec = st + i * 0x38, groups = v_.word(rec + 0x10), gn = le32(v_.data() + rec + 0x14);
            size_t opens = SIZE_MAX;
            if (!list(rec + 8, &out_->inputs, [&](const std::vector<RegisterWrite>& w, InputsList* l) { return take(v_, w, l); }, &opens)) return false;
            if (!list(rec + 0x18, &out_->ends, [&](const std::vector<RegisterWrite>& w, InputsEndList* l) {
                    return take_end(w, opens < out_->inputs.size() ? &out_->inputs[opens] : nullptr, l);
                })) return false;
            if (gn > kMaxGroups || (gn && !v_.has(groups, (uint64_t)gn * 0x34))) return false;
            for (uint32_t g = 0; g < gn; g++) if (!list(groups + g * 0x34 + 0x2C, &out_->indices)) return false;
        }
        return true;
    }
    bool texture(uint32_t record) {
        for (uint8_t unit = 0; unit < 3; unit++)
            if (!list(record + 8 * unit, &out_->units, [&](const std::vector<RegisterWrite>& w, TextureList* l) {
                    l->unit = unit;
                    return take(v_, w, l);
                })) return false;
        return true;
    }
    bool tables(uint32_t record) {
        if (!v_.has(record, 8)) return false;
        const uint32_t entries = v_.word(record), n = le32(v_.data() + record + 4) & 0x0FFFFFFF;
        if (n > kMaxTableEntries || (n && !v_.has(entries, (uint64_t)n * 0x10))) return false;
        for (uint32_t i = 0; i < n; i++) if (!list(entries + i * 0x10 + 4, &out_->light_tables)) return false;
        return true;
    }

private:
    const BchView& v_;
    BchLists* out_;
    std::map<std::pair<const void*, uint32_t>, size_t> seen_;   // by kind and place: its number among those of its kind
};
}  // namespace

bool bch_read_lists(const uint8_t* d, size_t n, BchLists* out) {
    *out = BchLists();
    BchView v;
    BchInfo info;
    if (v.open(d, n, &info) != BchStatus::Ok || info.version != 0x21 || v.cont_length() < 15 * 12) return false;
    BchLists res;
    Reader r(v, &res);
    const auto each = [&](uint32_t at, bool (Reader::*read)(uint32_t)) {
        const uint32_t table = v.word(v.cont() + at), count = le32(d + v.cont() + at + 4);
        if (count > kMaxModels || (count && !v.has(table, (uint64_t)count * 4))) return false;
        for (uint32_t i = 0; i < count; i++) if (!(r.*read)(v.word(table + (uint64_t)i * 4))) return false;
        return true;
    };
    if (!each(0, &Reader::model) || !each(0x30, &Reader::tables) || !each(0x24, &Reader::texture)) return false;
    *out = std::move(res);
    return true;
}

}  // namespace albw_assets
