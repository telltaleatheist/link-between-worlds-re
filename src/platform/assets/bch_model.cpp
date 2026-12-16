#include "bch_model.h"

#include <algorithm>
#include <cstring>

#include "bch_view.h"

namespace albw_assets {
namespace {
uint32_t le32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
uint32_t le16(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
float u2f(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
float lef(const uint8_t* p) { return u2f(le32(p)); }

const uint32_t kMaxModels = 4096, kMaxMeshes = 65536, kMaxBones = 4096, kMaxSubMeshes = 4096, kMaxShaders = 4096, kMaxIndices = 1u << 24;

// float24 (1 sign, 7 exponent, 16 mantissa) to float; the vertex shader's constants and fixed attributes are written this way.
float f24(uint32_t v) {
    v &= 0xFFFFFF;
    if ((v & 0x7FFFFF) == 0) return (v >> 23) ? -0.0f : 0.0f;
    const uint32_t sign = v >> 23, exp = (v >> 16) & 0x7F, mant = v & 0xFFFF;
    const uint32_t bits = exp == 0x7F ? sign << 31 | 0xFFu << 23 | mant << 7 : sign << 31 | (exp + 64) << 23 | mant << 7;
    return u2f(bits);
}
// Three words hold four float24 values, the last component first.
void f24x4(const uint32_t w[3], float out[4]) {
    out[3] = f24(w[0] >> 8);
    out[2] = f24((w[0] & 0xFF) << 16 | w[1] >> 16);
    out[1] = f24((w[1] & 0xFFFF) << 8 | w[2] >> 24);
    out[0] = f24(w[2] & 0xFFFFFF);
}

struct Uniforms {
    uint32_t index = 0, nbuf = 0, buf[4] = {};
    bool f32 = false;
    float c[16][4] = {};
};
void uniform_write(Uniforms* u, uint32_t reg, uint32_t v) {
    if (reg == 0x2C0) { u->index = v & 0xFF; u->f32 = v >> 31; u->nbuf = 0; return; }
    u->buf[u->nbuf++] = v;
    if (u->nbuf < (u->f32 ? 4u : 3u)) return;
    u->nbuf = 0;
    if (u->index < 16) {
        if (u->f32) for (int k = 0; k < 4; k++) u->c[u->index][3 - k] = u2f(u->buf[k]);
        else f24x4(u->buf, u->c[u->index]);
    }
    u->index++;
}

struct MeshRegs {
    uint32_t fmt_lo = 0, fmt_hi = 0, map_lo = 0, map_hi = 0;
    uint32_t buf_addr[12] = {}, buf_lo[12] = {}, buf_hi[12] = {};
    bool buf_seen[12] = {};
    uint32_t fixed_index = 0, fixed_n = 0, fixed_w[3] = {};
    float fixed_val[12][4] = {};
    Uniforms u;
    uint32_t idx_addr = 0, idx_count = 0, prim = 0;
    std::vector<uint16_t>* unmapped = nullptr;
};

void note_unmapped(MeshRegs* r, uint32_t reg) {
    auto& v = *r->unmapped;
    const uint16_t x = (uint16_t)reg;
    auto it = std::lower_bound(v.begin(), v.end(), x);
    if (it == v.end() || *it != x) v.insert(it, x);
}

void on_register(MeshRegs* m, uint32_t reg, uint32_t v, uint32_t mask) {
    if (reg == 0x201) m->fmt_lo = v;
    else if (reg == 0x202) m->fmt_hi = v;
    else if (reg >= 0x203 && reg < 0x203 + 36) {
        const int k = (int)(reg - 0x203) / 3, s = (int)(reg - 0x203) % 3;
        if (s == 0) { m->buf_addr[k] = v; m->buf_seen[k] = true; }
        else if (s == 1) m->buf_lo[k] = v;
        else m->buf_hi[k] = v;
    } else if (reg == 0x232) { m->fixed_index = v & 0xF; m->fixed_n = 0; }
    else if (reg >= 0x233 && reg <= 0x235) {
        if (m->fixed_n < 3) m->fixed_w[m->fixed_n++] = v;
        if (m->fixed_n == 3) {
            if (m->fixed_index < 12) f24x4(m->fixed_w, m->fixed_val[m->fixed_index]);
            m->fixed_index++;
            m->fixed_n = 0;
        }
    } else if (reg == 0x2BB) m->map_lo = v;
    else if (reg == 0x2BC) m->map_hi = v;
    else if (reg >= 0x2C0 && reg <= 0x2C8) uniform_write(&m->u, reg, v);
    else if (reg == 0x227) m->idx_addr = v;
    else if (reg == 0x228) m->idx_count = v;
    else if (reg == 0x25E) { if (mask & 2) m->prim = (v >> 8) & 3; }
    else note_unmapped(m, reg);
}

// A command list of {first word, header} pairs plus extra words, padded to an even count (as in bch_material).
bool walk(const BchView& v, uint32_t off, uint32_t words, MeshRegs* m) {
    if (words == 0) return true;
    if (!v.has(off, (uint64_t)words * 4)) return false;
    uint32_t i = 0;
    while (i < words) {
        if (i + 2 > words) return false;
        const uint32_t p0 = v.word(off + (uint64_t)i * 4), h = le32(v.data() + off + (uint64_t)i * 4 + 4);
        const uint32_t reg = h & 0xFFFF, mask = (h >> 16) & 0xF, extra = (h >> 20) & 0xFF, cons = h >> 31;
        if (i + 2 + extra > words) return false;
        on_register(m, reg, p0, mask);
        for (uint32_t k = 0; k < extra; k++) on_register(m, cons ? reg + k + 1 : reg, v.word(off + (uint64_t)(i + 2 + k) * 4), mask);
        i += 2 + extra;
        if (i & 1) i++;
    }
    return true;
}

bool name_at(const BchView& v, uint32_t ptr, std::string* out) {
    out->clear();
    return ptr == 0 || v.cstr(ptr, out);
}

// Reads the indices' bounds: the largest value, and whether the bytes are inside the file.
bool scan_indices(const BchView& v, SubMesh* s) {
    const uint64_t bytes = (uint64_t)s->index_count << (s->index_16bit ? 1 : 0);
    if (!v.has(s->index_offset, bytes)) return false;
    const uint8_t* p = v.data() + s->index_offset;
    uint32_t mx = 0;
    for (uint32_t i = 0; i < s->index_count; i++) {
        const uint32_t x = s->index_16bit ? le16(p + 2 * (size_t)i) : p[i];
        if (x > mx) mx = x;
    }
    s->max_index = mx;
    return true;
}

// The end of the section holding file offset `off`. The raw section's stated length can run into the start of the raw-ext section (it does
// in files of the dump), so the raw-ext section is tried first.
uint32_t section_end_for(const BchView& v, uint32_t off, bool* ok) {
    *ok = true;
    if (v.ext_length() && off >= v.ext() && off - v.ext() <= v.ext_length()) return v.ext() + v.ext_length();
    if (off >= v.raw() && off - v.raw() <= v.raw_length()) return v.raw() + v.raw_length();
    *ok = false;
    return 0;
}

BchStatus read_mesh(const BchView& v, uint32_t rec, const uint32_t layers[8], const uint8_t* cull, uint32_t material_count, Mesh* m) {
    if (!v.has(rec, 0x38)) return BchStatus::BadMesh;
    const uint8_t* p = v.data() + rec;
    m->material = (uint16_t)le16(p);
    m->flags = p[2];
    m->node = (uint16_t)le16(p + 4);
    m->priority = p[7];
    for (int k = 0; k < 3; k++) m->center[k] = lef(p + 0x20 + 4 * k);
    m->material_out_of_range = m->material >= material_count;
    for (int l = 0; l < 4; l++) if (rec >= layers[2 * l] && rec < layers[2 * l + 1]) m->layer = (uint8_t)l;
    MeshRegs r;
    r.unmapped = &m->unmapped;
    if (!walk(v, v.word(rec + 8), le32(p + 12), &r)) return BchStatus::BadMesh;
    // attributes: the format register's 4 bits each (type in 0-1, components - 1 in 2-3), the count in 0x202 bits 28-31, the fixed mask
    // in bits 16-27, and the semantic table 0x2BB/0x2BC; scales come from the vertex shader constants c7 and c8
    const uint32_t count = (r.fmt_hi >> 28) + 1, fixed_mask = (r.fmt_hi >> 16) & 0xFFF;
    const uint64_t fmts = (uint64_t)r.fmt_lo | (uint64_t)(r.fmt_hi & 0xFFFF) << 32;
    const uint64_t map = (uint64_t)r.map_lo | (uint64_t)(r.map_hi & 0xFFFF) << 32;
    const float* s0 = r.u.c[7];
    const float* s1 = r.u.c[8];
    const float scales[kAttrSemanticCount] = {s0[0], s0[1], s0[2], s0[3], s1[0], s1[1], s1[2], 1.0f, s1[3], 1, 1, 1, 1, 1, 1, 1};
    for (int k = 0; k < 4; k++) m->position_offset[k] = r.u.c[6][k];
    for (uint32_t i = 0; i < count && i < 12; i++) {
        Attribute a;
        const uint32_t fm = (uint32_t)((fmts >> (4 * i)) & 0xF);
        a.semantic = (uint8_t)((map >> (4 * i)) & 0xF);
        a.type = (uint8_t)(fm & 3);
        a.components = (uint8_t)((fm >> 2) + 1);
        a.fixed = (fixed_mask >> i) & 1;
        a.scale = scales[a.semantic];
        if (a.fixed) {
            memcpy(a.fixed_value, r.fixed_val[i], sizeof a.fixed_value);
            a.components = 4;
            a.type = kTypeF32;
            a.scale = 1.0f;
        } else if (a.scale == 0.0f) {
            a.scale = 1.0f;
        }
        m->attributes.push_back(a);
    }
    // vertex buffers: for each buffer the list of attribute indices (4 bits each; 12 and up are padding of 4 * (n - 11) bytes), the
    // stride in 0x20 bits 16-23 of the third word, the count in bits 28-31
    for (int k = 0; k < 12; k++) {
        if (!r.buf_seen[k] || !(r.buf_hi[k] >> 28)) continue;
        const uint32_t ncomp = r.buf_hi[k] >> 28;
        const uint64_t comps = (uint64_t)r.buf_lo[k] | (uint64_t)(r.buf_hi[k] & 0xFFFF) << 32;
        VertexBuffer b;
        b.offset = r.buf_addr[k] & 0x0FFFFFFF;
        b.stride = (r.buf_hi[k] >> 16) & 0xFF;
        bool ok;
        const uint32_t end = section_end_for(v, b.offset, &ok);
        if (!ok || end > v.size()) return BchStatus::BadMesh;
        b.available = end - b.offset;
        const uint8_t index = (uint8_t)m->buffers.size();
        uint32_t o = 0;
        for (uint32_t j = 0; j < ncomp && j < 16; j++) {
            const uint32_t ci = (uint32_t)((comps >> (4 * j)) & 0xF);
            if (ci >= 12) { o += 4u * (ci - 11); continue; }
            if (ci >= m->attributes.size()) continue;
            Attribute& a = m->attributes[ci];
            if (a.fixed) continue;
            const uint32_t es = a.type == kTypeF32 ? 4 : a.type == kTypeS16 ? 2 : 1;
            a.buffer = index;
            a.in_buffer = true;
            a.offset = (uint16_t)o;
            if (o + es * a.components > b.stride) m->attribute_past_stride = true;
            o += es * a.components;
        }
        m->buffers.push_back(b);
    }
    // sub-meshes
    const uint32_t so = v.word(rec + 0x10), sn = le32(p + 0x14);
    if (sn > kMaxSubMeshes || (sn && !v.has(so, (uint64_t)sn * 0x34))) return BchStatus::BadMesh;
    uint32_t cn = 0, co = 0, cflag = 0;
    if (sn == 0 && cull) {
        // a culling entry lists index buffers directly, with no command list: {address | 16-bit flag, count} each
        co = v.word((uint32_t)(cull - v.data()) + 16);
        cn = le32(cull + 20);
        cflag = le32(cull + 24);
        if (cn > kMaxSubMeshes || (cn && !v.has(co, (uint64_t)cn * 8))) return BchStatus::BadMesh;
    }
    uint32_t max_index = 0;
    bool any = false;
    for (uint32_t i = 0; i < cn; i++) {
        SubMesh s;
        const uint32_t a = v.word(co + 8 * i);
        s.index_16bit = a >> 31;
        s.index_count = le32(v.data() + co + 8 * i + 4);
        s.index_offset = a & 0x0FFFFFFF;
        if (s.index_count > kMaxIndices || !scan_indices(v, &s)) return BchStatus::BadMesh;
        if ((cflag >> 16) != 0xFFFF) { s.skinning = kSkinRigid; s.bone_count = 1; s.bones[0] = (uint16_t)(cflag >> 16); }
        if (s.index_count) { any = true; max_index = std::max(max_index, s.max_index); }
        m->submeshes.push_back(s);
    }
    for (uint32_t i = 0; i < sn; i++) {
        const uint8_t* q = v.data() + so + (size_t)i * 0x34;
        SubMesh s;
        s.skinning = q[0];
        s.bone_count = (uint16_t)std::min<uint32_t>(le16(q + 2), 20);
        for (int b = 0; b < 20; b++) s.bones[b] = (uint16_t)le16(q + 4 + 2 * b);
        MeshRegs sr;
        sr.unmapped = &m->unmapped;
        if (!walk(v, v.word(so + (uint32_t)i * 0x34 + 0x2C), le32(q + 0x30), &sr)) return BchStatus::BadMesh;
        s.primitive = (uint8_t)sr.prim;
        s.index_16bit = sr.idx_addr >> 31;
        s.index_offset = sr.idx_addr & 0x0FFFFFFF;
        s.index_count = sr.idx_count;
        if (s.index_count > kMaxIndices || !scan_indices(v, &s)) return BchStatus::BadMesh;
        if (s.index_count) { any = true; max_index = std::max(max_index, s.max_index); }
        m->submeshes.push_back(s);
    }
    // the vertex count is what the indices reach; the buffers may hold fewer, and then the reach is cut to them and flagged
    m->vertex_count = any ? max_index + 1 : 0;
    if (m->vertex_count) {
        if (m->buffers.empty()) { bool needs = false; for (const Attribute& a : m->attributes) if (!a.fixed) needs = true; if (needs) m->indices_past_buffer = true; }
        for (const VertexBuffer& b : m->buffers) {
            const uint32_t fit = b.stride ? b.available / b.stride : 0;
            if (m->vertex_count > fit) { m->indices_past_buffer = true; m->vertex_count = fit; }
        }
        if (m->buffers.empty() && m->indices_past_buffer) m->vertex_count = 0;
    }
    return BchStatus::Ok;
}

BchStatus read_bones(const BchView& v, uint32_t bo, uint32_t bn, std::vector<Bone>* out) {
    if (bn > kMaxBones || (bn && !v.has(bo, (uint64_t)bn * 0x64))) return BchStatus::BadSkeleton;
    out->resize(bn);
    for (uint32_t i = 0; i < bn; i++) {
        const uint8_t* b = v.data() + bo + (size_t)i * 0x64;
        Bone& bb = (*out)[i];
        bb.flags = le32(b);
        bb.parent = (int16_t)le16(b + 4);
        for (int k = 0; k < 3; k++) { bb.scale[k] = lef(b + 8 + 4 * k); bb.rotation[k] = lef(b + 0x14 + 4 * k); bb.translation[k] = lef(b + 0x20 + 4 * k); }
        for (int k = 0; k < 12; k++) bb.inverse_bind[k] = lef(b + 0x2C + 4 * k);
        if (!name_at(v, v.word(bo + i * 0x64 + 0x5C), &bb.name)) return BchStatus::BadSkeleton;
    }
    // every parent is -1 or a bone of the model, and following the parents from any bone ends: no loops
    for (uint32_t i = 0; i < bn; i++) {
        const int p = (*out)[i].parent;
        if (p < -1 || p >= (int)bn) return BchStatus::BadSkeleton;
    }
    for (uint32_t i = 0; i < bn; i++) {
        uint32_t steps = 0;
        for (int p = (int)i; p != -1; p = (*out)[p].parent) if (++steps > bn) return BchStatus::BadSkeleton;
    }
    return BchStatus::Ok;
}
}  // namespace

BchStatus bch_read_models(const uint8_t* d, size_t n, BchModels* out) {
    *out = BchModels();
    BchView v;
    BchInfo info;
    BchStatus st = v.open(d, n, &info);
    if (st != BchStatus::Ok) return st;
    if (!v.has(v.cont(), 15 * 12) || v.cont_length() < 15 * 12) return BchStatus::BadContents;
    const uint32_t mcount = le32(d + v.cont() + 4), mtable = v.word(v.cont());
    const uint32_t scount = le32(d + v.cont() + 2 * 12 + 4), stable = v.word(v.cont() + 2 * 12);
    if (mcount > kMaxModels || (mcount && !v.has(mtable, (uint64_t)mcount * 4))) return BchStatus::BadContents;
    if (scount > kMaxShaders || (scount && !v.has(stable, (uint64_t)scount * 4))) return BchStatus::BadContents;
    BchModels res;
    res.version = info.version;
    for (uint32_t i = 0; i < scount; i++) {
        const uint32_t so = v.word(stable + (uint64_t)i * 4);
        if (!v.has(so, 0x30)) return BchStatus::BadContents;
        ShaderProgram sp;
        if (!name_at(v, v.word(so + 0x28), &sp.name)) return BchStatus::BadContents;
        sp.program_index = (uint16_t)le16(d + so + 0x20);
        sp.binary_size = le32(d + so + 4);
        sp.binary_offset = v.word(so);
        if (!v.has(sp.binary_offset, sp.binary_size)) return BchStatus::BadContents;
        res.shaders.push_back(std::move(sp));
    }
    for (uint32_t i = 0; i < mcount; i++) {
        const uint32_t mo = v.word(mtable + (uint64_t)i * 4);
        if (!v.has(mo, 0x98)) return BchStatus::BadModel;
        Model md;
        if (!name_at(v, v.word(mo + 0x84), &md.name)) return BchStatus::BadModel;
        for (int k = 0; k < 12; k++) md.world[k] = lef(d + mo + 4 + 4 * k);
        md.material_count = le32(d + mo + 0x38);
        uint32_t layers[8];
        for (int k = 0; k < 8; k++) layers[k] = v.word(mo + 0x48 + 4 * k);
        const uint32_t so = v.word(mo + 0x40), sn = le32(d + mo + 0x44);
        if (sn > kMaxMeshes || (sn && !v.has(so, (uint64_t)sn * 0x38))) return BchStatus::BadModel;
        const uint32_t co = v.word(mo + 0x68), cn_raw = le32(d + mo + 0x6C);
        const uint32_t cn = (cn_raw <= kMaxMeshes && v.has(co, (uint64_t)cn_raw * 0x1C)) ? cn_raw : 0;   // a culling table that does not fit is not used
        md.meshes.resize(sn);
        for (uint32_t k = 0; k < sn; k++) {
            st = read_mesh(v, so + k * 0x38, layers, k < cn ? d + co + (size_t)k * 0x1C : nullptr, md.material_count, &md.meshes[k]);
            if (st != BchStatus::Ok) return st;
        }
        st = read_bones(v, v.word(mo + 0x70), le32(d + mo + 0x74), &md.bones);
        if (st != BchStatus::Ok) return st;
        res.models.push_back(std::move(md));
    }
    *out = std::move(res);
    return BchStatus::Ok;
}

bool read_vertex_attribute(const uint8_t* file, size_t file_size, const Mesh& mesh, const Attribute& a, uint32_t vertex, float out[4]) {
    out[0] = out[1] = out[2] = 0;
    out[3] = 1;
    if (a.fixed) { memcpy(out, a.fixed_value, sizeof a.fixed_value); return true; }
    if (!a.in_buffer || a.buffer >= mesh.buffers.size() || vertex >= mesh.vertex_count) { out[3] = 0; return false; }
    const VertexBuffer& b = mesh.buffers[a.buffer];
    const uint64_t es = a.type == kTypeF32 ? 4 : a.type == kTypeS16 ? 2 : 1;
    const uint64_t at = (uint64_t)b.offset + (uint64_t)vertex * b.stride + a.offset;
    if (at + es * a.components > file_size || (uint64_t)vertex * b.stride + a.offset + es * a.components > b.available) { out[3] = 0; return false; }
    const uint8_t* p = file + at;
    for (int k = 0; k < a.components && k < 4; k++) {
        float x;
        switch (a.type) {
        case kTypeS8: x = (float)(int8_t)p[k]; break;
        case kTypeU8: x = (float)p[k]; break;
        case kTypeS16: x = (float)(int16_t)le16(p + 2 * k); break;
        default: x = lef(p + 4 * k); break;
        }
        out[k] = x * a.scale;
    }
    return true;
}

bool read_index(const uint8_t* file, size_t file_size, const SubMesh& s, uint32_t i, uint32_t* out) {
    if (i >= s.index_count) return false;
    const uint64_t at = (uint64_t)s.index_offset + ((uint64_t)i << (s.index_16bit ? 1 : 0));
    if (at + (s.index_16bit ? 2 : 1) > file_size) return false;
    *out = s.index_16bit ? le16(file + at) : file[at];
    return true;
}

const ShaderProgram* find_shader_program(const BchModels& models, const std::string& ref) {
    for (const ShaderProgram& s : models.shaders) if (s.name == ref) return &s;
    return nullptr;
}

}  // namespace albw_assets
