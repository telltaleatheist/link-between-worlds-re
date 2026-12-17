// Tests of the BCH model reader (src/platform/assets/bch_model). Every file here is made from nothing by the builder below (no game
// bytes), in the file's order with every pointer stored as an offset in its section plus a relocation entry, so the reader's relocation
// handling is part of every test. Expected values are worked out by hand in the comments from the layout in docs/models.md.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../src/platform/assets/bch_model.h"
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

using namespace albw_assets;
typedef std::vector<uint8_t> Bytes;

static void p32(Bytes& b, size_t o, uint32_t v) { for (int i = 0; i < 4; i++) b[o + i] = (uint8_t)(v >> (8 * i)); }
static void p16(Bytes& b, size_t o, uint32_t v) { b[o] = (uint8_t)v; b[o + 1] = (uint8_t)(v >> 8); }
static uint32_t f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

// ------------------------------------------------------------------------------------------------------------ builder

// Sections a pointer can point into (the relocation target numbers of the format): 0 contents, 1 strings, 2 commands, 4 raw,
// 7 raw with the 16-bit-index bit set.
enum { TC = 0, TS = 1, TCMD = 2, TRAW = 4, TRAW16 = 7 };

struct Cmd {
    uint16_t reg = 0;
    uint8_t mask = 0xF;
    std::vector<uint32_t> words;
    bool consecutive = false;
    int reloc_word = -1, reloc_target = TRAW;   // when >= 0: words[reloc_word] is a pointer into that section (stored as an offset)
};
static Cmd W(uint16_t reg, uint32_t v, uint8_t mask = 0xF) { Cmd c; c.reg = reg; c.mask = mask; c.words = {v}; return c; }

struct Blob { std::vector<uint32_t> words; std::vector<std::pair<size_t, int>> relocs; };
static Blob encode(const std::vector<Cmd>& cmds) {
    Blob b;
    for (const Cmd& c : cmds) {
        const size_t at = b.words.size();
        const uint32_t extra = (uint32_t)c.words.size() - 1;
        b.words.push_back(c.words[0]);
        b.words.push_back(c.reg | (uint32_t)c.mask << 16 | extra << 20 | (c.consecutive ? 0x80000000u : 0));
        for (size_t i = 1; i < c.words.size(); i++) b.words.push_back(c.words[i]);
        if (c.reloc_word >= 0) b.relocs.push_back({at + (c.reloc_word == 0 ? 0 : 1 + (size_t)c.reloc_word), c.reloc_target});
        if (b.words.size() & 1) b.words.push_back(0);
    }
    return b;
}

struct VBuf {                       // one vertex buffer of a mesh
    uint32_t data_offset = 0;       // offset in the raw section
    uint32_t stride = 32;
    std::vector<uint8_t> comps;     // attribute indices, or 12 and up for padding of 4 * (n - 11) bytes
};
struct SubSpec {
    uint8_t skinning = 0, primitive = 0;
    bool idx16 = false;
    std::vector<uint16_t> palette;
    std::vector<uint32_t> indices;
    bool use_primitive_register = true;
    uint32_t count_override = 0xFFFFFFFF;
    int blob_words_delta = 0;
};
struct AttrSpec { uint8_t semantic, type, components; bool fixed; uint32_t fixed_words[3]; };
struct MeshSpec {
    uint16_t material = 0; uint8_t flags = 0, priority = 0; uint16_t node = 0;
    float center[3] = {0, 0, 0};
    std::vector<AttrSpec> attrs;
    std::vector<VBuf> buffers;
    float c6[4] = {0, 0, 0, 0}, c7[4] = {1, 1, 1, 1}, c8[4] = {1, 1, 1, 1};
    std::vector<SubSpec> subs;
    // a culling-list entry instead of sub-meshes
    bool cull_entry = false; std::vector<std::pair<uint32_t, bool>> cull_lists; std::vector<std::vector<uint32_t>> cull_data; uint32_t cull_flag = 0xFFFFFFFF;
    std::vector<Cmd> extra_cmds;
    int blob_words_delta = 0;     // added to the stored length of the mesh's command list
    uint32_t cull_count_override = 0xFFFFFFFF;
};
struct BoneSpec { uint32_t flags = 0; int16_t parent = -1; float scale[3] = {1, 1, 1}, rot[3] = {0, 0, 0}, trans[3] = {0, 0, 0}; float inv[12] = {}; std::string name; };
struct ModelSpec {
    std::string name = "model";
    float world[12] = {};
    uint32_t material_count = 1;
    std::vector<MeshSpec> meshes;
    std::vector<BoneSpec> bones;
    int layer1_mesh = -1;
};
struct ShaderSpec { std::string name; uint16_t index = 0; uint32_t size = 16; };
struct FileSpec {
    uint8_t version = 0x21;
    std::vector<ModelSpec> models;
    std::vector<ShaderSpec> shaders;
    Bytes raw_prefix;                        // raw bytes placed first in the raw section (vertex data is addressed from the start of the section)
    uint32_t model_count_override = 0xFFFFFFFF;
    uint32_t mesh_count_override = 0xFFFFFFFF, bone_count_override = 0xFFFFFFFF, sub_count_override = 0xFFFFFFFF;
    uint32_t mesh_table_override = 0xFFFFFFFF, bone_table_override = 0xFFFFFFFF;
    uint32_t shader_count_override = 0xFFFFFFFF;
    uint32_t pad_after_subtable = 0;         // zero bytes after the first mesh's sub-mesh table (so a table of lying length still lies inside the file)
    uint32_t extra_raw = 0;                  // bytes added to the raw section after the data
};

struct Builder {
    Bytes cont, str, cmd, raw;
    struct R { int src; size_t at; int tgt; };   // src 0 contents, 2 commands
    std::vector<R> rel;
    void grow(Bytes& b, size_t n) { if (b.size() < n) b.resize(n, 0); }
    uint32_t add_str(const std::string& s) {
        if (str.empty()) str.push_back(0);
        const uint32_t o = (uint32_t)str.size();
        str.insert(str.end(), s.begin(), s.end()); str.push_back(0);
        return o;
    }
    uint32_t add_cmd(const Blob& b) {
        while (cmd.size() & 7) cmd.push_back(0);
        const uint32_t o = (uint32_t)cmd.size();
        for (uint32_t v : b.words) for (int i = 0; i < 4; i++) cmd.push_back((uint8_t)(v >> (8 * i)));
        for (const auto& r : b.relocs) rel.push_back({2, o + r.first * 4, r.second});
        return o;
    }
    void ptr(size_t at, int tgt, uint32_t off) { grow(cont, at + 4); p32(cont, at, off); rel.push_back({0, at, tgt}); }
    void u32(size_t at, uint32_t v) { grow(cont, at + 4); p32(cont, at, v); }
    void u16(size_t at, uint32_t v) { grow(cont, at + 2); p16(cont, at, v); }
    void u8(size_t at, uint32_t v) { grow(cont, at + 1); cont[at] = (uint8_t)v; }
    size_t alloc(size_t n) { size_t o = (cont.size() + 3) & ~(size_t)3; grow(cont, o + n); return o; }
};

static Bytes build(const FileSpec& fs) {
    Builder B;
    const bool v21 = fs.version == 0x21;
    B.grow(B.cont, 15 * 12);
    B.raw = fs.raw_prefix;
    // shaders (content section 2)
    const size_t stable = B.alloc(4 * fs.shaders.size());
    for (size_t i = 0; i < fs.shaders.size(); i++) {
        const size_t so = B.alloc(0x30);
        B.ptr(stable + 4 * i, TC, (uint32_t)so);
        const uint32_t bin = (uint32_t)B.raw.size();
        B.raw.insert(B.raw.end(), fs.shaders[i].size, (uint8_t)(0xD0 + i));
        B.ptr(so, TRAW, bin);
        B.u32(so + 4, fs.shaders[i].size);
        B.u16(so + 0x20, fs.shaders[i].index);
        B.ptr(so + 0x28, TS, B.add_str(fs.shaders[i].name));
    }
    B.ptr(2 * 12, TC, (uint32_t)stable);
    B.u32(2 * 12 + 4, fs.shader_count_override != 0xFFFFFFFF ? fs.shader_count_override : (uint32_t)fs.shaders.size());
    const size_t mtable = B.alloc(4 * fs.models.size());
    for (size_t mi = 0; mi < fs.models.size(); mi++) {
        const ModelSpec& ms = fs.models[mi];
        const size_t mo = B.alloc(0x98);
        B.ptr(mtable + 4 * mi, TC, (uint32_t)mo);
        B.ptr(mo + 0x84, TS, B.add_str(ms.name));
        for (int k = 0; k < 12; k++) B.u32(mo + 4 + 4 * k, f2u(ms.world[k]));
        B.u32(mo + 0x38, ms.material_count);
        const size_t mesh_table = B.alloc(0x38 * (ms.meshes.empty() ? 1 : ms.meshes.size()));
        B.ptr(mo + 0x40, TC, fs.mesh_table_override != 0xFFFFFFFF ? fs.mesh_table_override : (uint32_t)mesh_table);
        B.u32(mo + 0x44, fs.mesh_count_override != 0xFFFFFFFF ? fs.mesh_count_override : (uint32_t)ms.meshes.size());
        size_t cull_table = 0; bool any_cull = false;
        for (const MeshSpec& m : ms.meshes) any_cull = any_cull || m.cull_entry;
        if (any_cull) { cull_table = B.alloc(0x1C * ms.meshes.size()); B.ptr(mo + 0x68, TC, (uint32_t)cull_table); B.u32(mo + 0x6C, (uint32_t)ms.meshes.size()); }
        for (size_t k = 0; k < ms.meshes.size(); k++) {
            const MeshSpec& m = ms.meshes[k];
            const size_t r = mesh_table + 0x38 * k;
            if ((int)k == ms.layer1_mesh) { B.ptr(mo + 0x48 + 8, TC, (uint32_t)r); B.ptr(mo + 0x48 + 12, TC, (uint32_t)(r + 0x38)); }
            B.u16(r, m.material); B.u8(r + 2, m.flags); B.u16(r + 4, m.node); B.u8(r + 7, m.priority);
            for (int j = 0; j < 3; j++) B.u32(r + 0x20 + 4 * j, f2u(m.center[j]));
            // the mesh command list
            std::vector<Cmd> cmds;
            uint64_t fmts = 0, map = 0; uint32_t fixed_mask = 0;
            for (size_t i = 0; i < m.attrs.size(); i++) {
                fmts |= (uint64_t)((m.attrs[i].type & 3) | ((m.attrs[i].components - 1) << 2)) << (4 * i);
                map |= (uint64_t)m.attrs[i].semantic << (4 * i);
                if (m.attrs[i].fixed) fixed_mask |= 1u << i;
            }
            cmds.push_back(W(0x201, (uint32_t)fmts));
            cmds.push_back(W(0x202, ((uint32_t)(fmts >> 32) & 0xFFFF) | fixed_mask << 16 | ((uint32_t)m.attrs.size() - 1) << 28));
            for (size_t b = 0; b < m.buffers.size(); b++) {
                uint64_t comps = 0;
                for (size_t j = 0; j < m.buffers[b].comps.size(); j++) comps |= (uint64_t)m.buffers[b].comps[j] << (4 * j);
                Cmd a = W((uint16_t)(0x203 + 3 * b), m.buffers[b].data_offset); a.reloc_word = 0; a.reloc_target = TRAW;
                cmds.push_back(a);
                cmds.push_back(W((uint16_t)(0x204 + 3 * b), (uint32_t)comps));
                cmds.push_back(W((uint16_t)(0x205 + 3 * b), ((uint32_t)(comps >> 32) & 0xFFFF) | m.buffers[b].stride << 16 | (uint32_t)m.buffers[b].comps.size() << 28));
            }
            for (size_t i = 0; i < m.attrs.size(); i++) if (m.attrs[i].fixed) {
                cmds.push_back(W(0x232, (uint32_t)i));
                Cmd f; f.reg = 0x233; f.consecutive = true; f.words = {m.attrs[i].fixed_words[0], m.attrs[i].fixed_words[1], m.attrs[i].fixed_words[2]};
                cmds.push_back(f);
            }
            cmds.push_back(W(0x2BB, (uint32_t)map)); cmds.push_back(W(0x2BC, (uint32_t)(map >> 32) & 0xFFFF));
            // the shader constants c6, c7, c8 as 32-bit floats: index word with bit 31 set, then four words (w, z, y, x order)
            const float* cs[3] = {m.c6, m.c7, m.c8};
            for (int c = 0; c < 3; c++) {
                cmds.push_back(W(0x2C0, 0x80000000u | (uint32_t)(6 + c)));
                Cmd d; d.reg = 0x2C1; d.words = {f2u(cs[c][3]), f2u(cs[c][2]), f2u(cs[c][1]), f2u(cs[c][0])};
                cmds.push_back(d);
            }
            for (const Cmd& e : m.extra_cmds) cmds.push_back(e);
            Blob mb = encode(cmds);
            B.ptr(r + 8, TCMD, B.add_cmd(mb)); B.u32(r + 12, (uint32_t)((int)mb.words.size() + m.blob_words_delta));
            // sub-meshes
            const size_t sub_table = B.alloc(0x34 * (m.subs.empty() ? 1 : m.subs.size()));
            B.ptr(r + 0x10, TC, (uint32_t)sub_table);
            if (k == 0 && fs.pad_after_subtable) B.grow(B.cont, B.cont.size() + fs.pad_after_subtable);
            B.u32(r + 0x14, fs.sub_count_override != 0xFFFFFFFF ? fs.sub_count_override : (uint32_t)m.subs.size());
            for (size_t s = 0; s < m.subs.size(); s++) {
                const SubSpec& sb = m.subs[s];
                const size_t q = sub_table + 0x34 * s;
                B.u8(q, sb.skinning); B.u16(q + 2, (uint32_t)sb.palette.size());
                for (size_t j = 0; j < sb.palette.size(); j++) B.u16(q + 4 + 2 * j, sb.palette[j]);
                // the index data goes in the raw section, after what is there
                while (B.raw.size() & 3) B.raw.push_back(0);
                const uint32_t io = (uint32_t)B.raw.size();
                for (uint32_t x : sb.indices) { B.raw.push_back((uint8_t)x); if (sb.idx16) B.raw.push_back((uint8_t)(x >> 8)); }
                std::vector<Cmd> sc;
                Cmd a = W(0x227, io); a.reloc_word = 0; a.reloc_target = sb.idx16 ? TRAW16 : TRAW; sc.push_back(a);
                sc.push_back(W(0x228, sb.count_override != 0xFFFFFFFF ? sb.count_override : (uint32_t)sb.indices.size()));
                if (sb.use_primitive_register) sc.push_back(W(0x25E, (uint32_t)sb.primitive << 8, 2));
                Blob blob = encode(sc);
                B.ptr(q + 0x2C, TCMD, B.add_cmd(blob)); B.u32(q + 0x30, (uint32_t)((int)blob.words.size() + sb.blob_words_delta));
            }
            if (m.cull_entry) {
                const size_t ce = cull_table + 0x1C * k;
                const size_t list = B.alloc(8 * m.cull_lists.size());
                B.ptr(ce + 16, TC, (uint32_t)list); B.u32(ce + 20, m.cull_count_override != 0xFFFFFFFF ? m.cull_count_override : (uint32_t)m.cull_lists.size()); B.u32(ce + 24, m.cull_flag);
                for (size_t j = 0; j < m.cull_lists.size(); j++) {
                    while (B.raw.size() & 3) B.raw.push_back(0);
                    const uint32_t io = (uint32_t)B.raw.size();
                    for (uint32_t x : m.cull_data[j]) { B.raw.push_back((uint8_t)x); if (m.cull_lists[j].second) B.raw.push_back((uint8_t)(x >> 8)); }
                    B.ptr(list + 8 * j, m.cull_lists[j].second ? TRAW16 : TRAW, io);
                    B.u32(list + 8 * j + 4, (uint32_t)m.cull_data[j].size());
                }
            }
        }
        const size_t bt = B.alloc(0x64 * (ms.bones.empty() ? 1 : ms.bones.size()));
        B.ptr(mo + 0x70, TC, fs.bone_table_override != 0xFFFFFFFF ? fs.bone_table_override : (uint32_t)bt);
        B.u32(mo + 0x74, fs.bone_count_override != 0xFFFFFFFF ? fs.bone_count_override : (uint32_t)ms.bones.size());
        for (size_t i = 0; i < ms.bones.size(); i++) {
            const BoneSpec& b = ms.bones[i]; const size_t o = bt + 0x64 * i;
            B.u32(o, b.flags); B.u16(o + 4, (uint16_t)b.parent);
            for (int k = 0; k < 3; k++) { B.u32(o + 8 + 4 * k, f2u(b.scale[k])); B.u32(o + 0x14 + 4 * k, f2u(b.rot[k])); B.u32(o + 0x20 + 4 * k, f2u(b.trans[k])); }
            for (int k = 0; k < 12; k++) B.u32(o + 0x2C + 4 * k, f2u(b.inv[k]));
            B.ptr(o + 0x5C, TS, B.add_str(b.name));
        }
    }
    B.ptr(0, TC, (uint32_t)mtable);
    B.u32(4, fs.model_count_override != 0xFFFFFFFF ? fs.model_count_override : (uint32_t)fs.models.size());
    B.raw.resize(B.raw.size() + fs.extra_raw, 0);
    // sections
    const size_t hsize = v21 ? 0x44 : 0x3C;
    for (Bytes* s : {&B.cmd, &B.str, &B.cont, &B.raw}) while (s->size() & 3) s->push_back(0);
    if (B.str.empty()) B.str.assign(4, 0);
    const size_t cont = hsize, str = cont + B.cont.size(), cmd = str + B.str.size(), raw = cmd + B.cmd.size(), rel = raw + B.raw.size();
    Bytes rl;
    for (const Builder::R& r : B.rel) {
        const uint32_t loc = r.tgt == TS ? (uint32_t)r.at : (uint32_t)(r.at / 4);
        const uint32_t e = loc | (uint32_t)r.tgt << 25 | (uint32_t)r.src << 29;
        Bytes t(4); p32(t, 0, e); rl.insert(rl.end(), t.begin(), t.end());
    }
    Bytes f(rel + rl.size(), 0);
    memcpy(&f[0], "BCH", 4);
    f[4] = fs.version; f[5] = fs.version; p16(f, 6, 1);
    if (v21) {
        p32(f, 8, (uint32_t)cont); p32(f, 12, (uint32_t)str); p32(f, 16, (uint32_t)cmd); p32(f, 20, (uint32_t)raw); p32(f, 24, (uint32_t)rel); p32(f, 28, (uint32_t)rel);
        p32(f, 32, (uint32_t)B.cont.size()); p32(f, 36, (uint32_t)B.str.size()); p32(f, 40, (uint32_t)B.cmd.size()); p32(f, 44, (uint32_t)B.raw.size()); p32(f, 48, 0); p32(f, 52, (uint32_t)rl.size());
    } else {
        p32(f, 8, (uint32_t)cont); p32(f, 12, (uint32_t)str); p32(f, 16, (uint32_t)cmd); p32(f, 20, (uint32_t)raw); p32(f, 24, (uint32_t)rel);
        p32(f, 28, (uint32_t)B.cont.size()); p32(f, 32, (uint32_t)B.str.size()); p32(f, 36, (uint32_t)B.cmd.size()); p32(f, 40, (uint32_t)B.raw.size()); p32(f, 44, (uint32_t)rl.size());
    }
    memcpy(&f[cont], B.cont.data(), B.cont.size());
    memcpy(&f[str], B.str.data(), B.str.size());
    memcpy(&f[cmd], B.cmd.data(), B.cmd.size());
    memcpy(&f[raw], B.raw.data(), B.raw.size());
    memcpy(&f[rel], rl.data(), rl.size());
    return f;
}

static BchStatus read(const Bytes& b, BchModels* out) { return bch_read_models(b.data(), b.size(), out); }

// ------------------------------------------------------------------------------------------------------------ a full model

// Fixed tangent (attribute 7 of the mesh, semantic 2): the constant (1.0, 2.0, -0.5, 4.0). A float24 is 1 sign bit, 7 exponent bits
// (bias 63) and 16 mantissa bits: 1.0 = 0x3F0000, 2.0 = 0x400000, -0.5 = 0xBE0000, 4.0 = 0x410000. Three words hold the four, last
// component first: w0 = w3(24) << 8 | z(24) >> 16 = 0x410000BE, w1 = z(low 16) << 16 | y(24) >> 8 = 0x00004000, w2 = y(low 8) << 24 | x(24) = 0x003F0000.
static const uint32_t kTangentWords[3] = {0x410000BE, 0x00004000, 0x003F0000};

// One buffer of 32-byte vertices. Layout (no alignment: the GPU takes the bytes in order):
//   0: position   s16 x3 (6 bytes)      scale c7.x = 0.5
//   6: normal     s8  x3 (3)            scale c7.y = 0.25
//   9: color      u8  x4 (4)            scale c7.w = 0.5
//   13: four bytes of padding (a component entry of 12)
//   17: texcoord0 f32 x2 (8)            scale c8.x = 0 (unset: reads as 1)
//   25: texcoord1 u8  x2 (2)            scale c8.y = 0.125
//   27: bone index u8 x1                scale 1
//   28: bone weight u8 x1               scale c8.w = 0.5
//   29..31 unused; stride 32. Attribute 7 is the fixed tangent and is in no buffer.
static MeshSpec full_mesh() {
    MeshSpec m;
    m.material = 3; m.flags = 0x11; m.priority = 5; m.node = 9; m.center[0] = 1.5f; m.center[1] = -2.5f; m.center[2] = 8.0f;
    m.attrs = {{kAttrPosition, kTypeS16, 3, false, {}}, {kAttrNormal, kTypeS8, 3, false, {}}, {kAttrColor, kTypeU8, 4, false, {}},
               {kAttrTexcoord0, kTypeF32, 2, false, {}}, {kAttrTexcoord1, kTypeU8, 2, false, {}}, {kAttrBoneIndex, kTypeU8, 1, false, {}},
               {kAttrBoneWeight, kTypeU8, 1, false, {}}, {kAttrTangent, kTypeF32, 4, true, {kTangentWords[0], kTangentWords[1], kTangentWords[2]}}};
    VBuf b; b.data_offset = 0; b.stride = 32; b.comps = {0, 1, 2, 12, 3, 4, 5, 6};
    m.buffers = {b};
    m.c6[0] = 10; m.c6[1] = 20; m.c6[2] = 30; m.c6[3] = 0;
    m.c7[0] = 0.5f; m.c7[1] = 0.25f; m.c7[2] = 0.75f; m.c7[3] = 0.5f;
    m.c8[0] = 0; m.c8[1] = 0.125f; m.c8[2] = 2; m.c8[3] = 0.5f;
    SubSpec s0; s0.skinning = 0; s0.primitive = kPrimTriangles; s0.idx16 = true; s0.indices = {0, 1, 2, 2, 1, 0};
    SubSpec s1; s1.skinning = kSkinSmooth; s1.primitive = kPrimStrip; s1.idx16 = false; s1.palette = {7, 9}; s1.indices = {0, 1, 2, 1};
    SubSpec s2; s2.skinning = kSkinRigid; s2.primitive = kPrimFan; s2.idx16 = false; s2.palette = {3}; s2.indices = {2, 1, 0};
    m.subs = {s0, s1, s2};
    return m;
}
static Bytes vertex_data() {
    // three vertices; vertex v is built from v so that every value is easy to follow
    Bytes d(3 * 32, 0);
    for (int v = 0; v < 3; v++) {
        uint8_t* p = &d[(size_t)v * 32];
        const int16_t pos[3] = {(int16_t)(-2 + 10 * v), 4, (int16_t)(1000 - 500 * v)};
        for (int k = 0; k < 3; k++) { p[2 * k] = (uint8_t)pos[k]; p[2 * k + 1] = (uint8_t)((uint16_t)pos[k] >> 8); }
        const int8_t nrm[3] = {127, -128, (int8_t)(64 - 32 * v)};
        for (int k = 0; k < 3; k++) p[6 + k] = (uint8_t)nrm[k];
        const uint8_t col[4] = {255, 128, (uint8_t)(10 * v), 64};
        for (int k = 0; k < 4; k++) p[9 + k] = col[k];
        const float uv[2] = {0.25f * (v + 1), -2.5f};
        for (int k = 0; k < 2; k++) { uint32_t u = f2u(uv[k]); for (int j = 0; j < 4; j++) p[17 + 4 * k + j] = (uint8_t)(u >> (8 * j)); }
        p[25] = (uint8_t)(8 * (v + 1)); p[26] = 16;
        p[27] = (uint8_t)(5 + v); p[28] = (uint8_t)(200 - 100 * v);
    }
    return d;
}

static FileSpec full_file() {
    FileSpec fs;
    fs.raw_prefix = vertex_data();
    ModelSpec ms; ms.name = "tri"; ms.material_count = 4; ms.layer1_mesh = 0;
    for (int k = 0; k < 12; k++) ms.world[k] = (float)(k + 1);
    ms.meshes = {full_mesh()};
    BoneSpec root; root.name = "root"; root.flags = 3; root.scale[0] = 2; root.rot[1] = 0.5f; root.trans[2] = -4; for (int k = 0; k < 12; k++) root.inv[k] = (float)k * 0.5f;
    BoneSpec child; child.name = "child"; child.parent = 0; child.trans[0] = 7.5f;
    ms.bones = {root, child};
    fs.models = {ms};
    fs.shaders = {{"0@DefaultShader", 0, 16}, {"2@DefaultShader-rs-nl", 2, 32}};
    return fs;
}

static void check_vertex(const Bytes& f, const Mesh& m, uint32_t v, const char* what) {
    float o[4];
    // vertex v: position s16 (-2 + 10v, 4, 1000 - 500v) x 0.5; normal s8 (127, -128, 64 - 32v) x 0.25; color u8 (255, 128, 10v, 64) x 0.5
    // texcoord0 (0.25 (v+1), -2.5); texcoord1 u8 (8 (v+1), 16) x 0.125; bone index 5 + v; weight u8 (200 - 100v) x 0.5
    const float px = (-2 + 10 * (int)v) * 0.5f, pz = (1000 - 500 * (int)v) * 0.5f;
    CHECK(read_vertex_attribute(f.data(), f.size(), m, m.attributes[0], v, o) && o[0] == px && o[1] == 2.0f && o[2] == pz && o[3] == 1.0f, what);
    CHECK(read_vertex_attribute(f.data(), f.size(), m, m.attributes[1], v, o) && o[0] == 31.75f && o[1] == -32.0f && o[2] == (64 - 32 * (int)v) * 0.25f, "normal: signed bytes times 0.25");
    CHECK(read_vertex_attribute(f.data(), f.size(), m, m.attributes[2], v, o) && o[0] == 127.5f && o[1] == 64.0f && o[2] == 5.0f * v && o[3] == 32.0f, "color: unsigned bytes times 0.5");
    CHECK(read_vertex_attribute(f.data(), f.size(), m, m.attributes[3], v, o) && o[0] == 0.25f * (v + 1) && o[1] == -2.5f && o[2] == 0 && o[3] == 1, "texcoord 0: floats, scale unset = 1, missing components 0 and w 1");
    CHECK(read_vertex_attribute(f.data(), f.size(), m, m.attributes[4], v, o) && o[0] == (float)(v + 1) && o[1] == 2.0f, "texcoord 1: unsigned bytes times 0.125");
    CHECK(read_vertex_attribute(f.data(), f.size(), m, m.attributes[5], v, o) && o[0] == (float)(5 + v), "bone index");
    CHECK(read_vertex_attribute(f.data(), f.size(), m, m.attributes[6], v, o) && o[0] == (200 - 100 * (int)v) * 0.5f, "bone weight: times 0.5");
}

static void test_full_model() {
    FileSpec fs = full_file();
    Bytes f = build(fs);
    BchModels out;
    CHECK(read(f, &out) == BchStatus::Ok, "the file reads");
    CHECK(out.version == 0x21 && out.models.size() == 1 && out.shaders.size() == 2, "one model, two shader programs");
    if (out.models.size() != 1 || out.models[0].meshes.size() != 1) return;
    const Model& md = out.models[0];
    CHECK(md.name == "tri" && md.material_count == 4, "name and material count");
    for (int k = 0; k < 12; k++) CHECK(md.world[k] == (float)(k + 1), "the model's transform");
    const Mesh& m = md.meshes[0];
    CHECK(m.material == 3 && m.flags == 0x11 && m.priority == 5 && m.node == 9, "mesh material, flags, priority, node");
    CHECK(m.center[0] == 1.5f && m.center[1] == -2.5f && m.center[2] == 8.0f, "mesh center");
    CHECK(m.layer == 1, "the mesh lies in the second layer range");
    CHECK(!m.material_out_of_range && !m.indices_past_buffer && !m.attribute_past_stride && m.unmapped.empty(), "no flags");
    CHECK(m.position_offset[0] == 10 && m.position_offset[1] == 20 && m.position_offset[2] == 30, "c6, the position offset");
    CHECK(m.attributes.size() == 8 && m.buffers.size() == 1, "eight attributes, one buffer");
    CHECK(m.buffers[0].stride == 32 && m.buffers[0].offset > 0 && m.buffers[0].available >= 96, "the buffer");
    const uint8_t sem[8] = {kAttrPosition, kAttrNormal, kAttrColor, kAttrTexcoord0, kAttrTexcoord1, kAttrBoneIndex, kAttrBoneWeight, kAttrTangent};
    const uint8_t typ[7] = {kTypeS16, kTypeS8, kTypeU8, kTypeF32, kTypeU8, kTypeU8, kTypeU8};
    const uint8_t cmp[7] = {3, 3, 4, 2, 2, 1, 1};
    const uint16_t off[7] = {0, 6, 9, 17, 25, 27, 28};
    for (int i = 0; i < 8; i++) CHECK(m.attributes[i].semantic == sem[i], "attribute semantics in format order");
    for (int i = 0; i < 7; i++) CHECK(m.attributes[i].type == typ[i] && m.attributes[i].components == cmp[i] && m.attributes[i].offset == off[i] && !m.attributes[i].fixed && m.attributes[i].in_buffer, "types, component counts and byte offsets (no alignment, the padding entry skips 4 bytes)");
    CHECK(m.attributes[0].scale == 0.5f && m.attributes[1].scale == 0.25f && m.attributes[2].scale == 0.5f && m.attributes[3].scale == 1.0f && m.attributes[4].scale == 0.125f && m.attributes[5].scale == 1.0f && m.attributes[6].scale == 0.5f, "scales: c7 for position, normal, color; c8 for texcoords and weight; 0 reads as 1; bone index 1");
    CHECK(m.attributes[7].fixed && !m.attributes[7].in_buffer && m.attributes[7].components == 4 && m.attributes[7].type == kTypeF32, "the tangent is fixed");
    CHECK(m.attributes[7].fixed_value[0] == 1.0f && m.attributes[7].fixed_value[1] == 2.0f && m.attributes[7].fixed_value[2] == -0.5f && m.attributes[7].fixed_value[3] == 4.0f, "the fixed value decodes from three float24 words");
    // the sub-meshes
    CHECK(m.submeshes.size() == 3, "three sub-meshes");
    if (m.submeshes.size() == 3) {
        const SubMesh& a = m.submeshes[0]; const SubMesh& b = m.submeshes[1]; const SubMesh& c = m.submeshes[2];
        CHECK(a.primitive == kPrimTriangles && a.index_16bit && a.index_count == 6 && a.skinning == kSkinNone && a.bone_count == 0 && a.max_index == 2, "sub-mesh 0: triangles, 16-bit, 6 indices");
        CHECK(b.primitive == kPrimStrip && !b.index_16bit && b.index_count == 4 && b.skinning == kSkinSmooth && b.bone_count == 2 && b.bones[0] == 7 && b.bones[1] == 9, "sub-mesh 1: strip, 8-bit, smooth, palette 7 and 9");
        CHECK(c.primitive == kPrimFan && !c.index_16bit && c.index_count == 3 && c.skinning == kSkinRigid && c.bone_count == 1 && c.bones[0] == 3, "sub-mesh 2: fan, rigid, palette 3");
        const uint32_t want0[6] = {0, 1, 2, 2, 1, 0}, want1[4] = {0, 1, 2, 1}, want2[3] = {2, 1, 0};
        bool ok = true; uint32_t x;
        for (uint32_t i = 0; i < 6; i++) ok = ok && read_index(f.data(), f.size(), a, i, &x) && x == want0[i];
        for (uint32_t i = 0; i < 4; i++) ok = ok && read_index(f.data(), f.size(), b, i, &x) && x == want1[i];
        for (uint32_t i = 0; i < 3; i++) ok = ok && read_index(f.data(), f.size(), c, i, &x) && x == want2[i];
        CHECK(ok, "the indices read back, 16-bit and 8-bit");
        CHECK(!read_index(f.data(), f.size(), a, 6, &x) && !read_index(f.data(), f.size(), b, 4, &x), "an index past the count is refused");
    }
    CHECK(m.vertex_count == 3, "three vertices: the largest index plus one");
    for (uint32_t v = 0; v < 3; v++) check_vertex(f, m, v, "position: signed shorts times 0.5");
    float o[4];
    CHECK(read_vertex_attribute(f.data(), f.size(), m, m.attributes[7], 2, o) && o[0] == 1.0f && o[3] == 4.0f, "a fixed attribute reads as its constant for any vertex");
    CHECK(!read_vertex_attribute(f.data(), f.size(), m, m.attributes[0], 3, o) && o[0] == 0 && o[3] == 0, "vertex 3 is not inside the vertex data");
    // bones
    CHECK(md.bones.size() == 2, "two bones");
    if (md.bones.size() == 2) {
        const Bone& r = md.bones[0]; const Bone& c = md.bones[1];
        CHECK(r.name == "root" && r.flags == 3 && r.parent == -1 && r.scale[0] == 2 && r.scale[1] == 1 && r.rotation[1] == 0.5f && r.translation[2] == -4, "the root bone");
        bool inv = true; for (int k = 0; k < 12; k++) inv = inv && r.inverse_bind[k] == (float)k * 0.5f;
        CHECK(inv, "its inverse bind matrix");
        CHECK(c.name == "child" && c.parent == 0 && c.translation[0] == 7.5f, "the child bone");
    }
    // shaders
    CHECK(out.shaders[0].name == "0@DefaultShader" && out.shaders[0].program_index == 0 && out.shaders[0].binary_size == 16 && out.shaders[1].name == "2@DefaultShader-rs-nl" && out.shaders[1].program_index == 2 && out.shaders[1].binary_size == 32, "the shader programs");
    const ShaderProgram* sp = find_shader_program(out, "2@DefaultShader-rs-nl");
    CHECK(sp && sp->program_index == 2 && !find_shader_program(out, "2@DefaultShader") && !find_shader_program(out, "9@DefaultShader-nl") && find_shader_program(out, "0@DefaultShader") == &out.shaders[0], "a material's shader name finds the program of exactly that name, not a shorter one");
    // the old record layout has no effect on models: a 0x20 file reads the same
    fs.version = 0x20;
    BchModels o20;
    CHECK(read(build(fs), &o20) == BchStatus::Ok && o20.models.size() == 1 && o20.models[0].meshes[0].vertex_count == 3 && o20.version == 0x20, "a version 0x20 file reads");
}

static void test_culling_list() {
    // a mesh with no sub-meshes whose model has a culling entry: the index lists are in the entry; a flag word whose high half is not 0xFFFF
    // binds the lists to that bone (rigid)
    FileSpec fs = full_file();
    MeshSpec& m = fs.models[0].meshes[0];
    m.subs.clear(); m.cull_entry = true; m.cull_lists = {{0, true}, {0, false}}; m.cull_data = {{0, 1, 2}, {2, 1, 0, 1}}; m.cull_flag = 0x00050000;
    BchModels out;
    CHECK(read(build(fs), &out) == BchStatus::Ok, "reads");
    const Mesh& r = out.models[0].meshes[0];
    CHECK(r.submeshes.size() == 2 && r.submeshes[0].index_16bit && r.submeshes[0].index_count == 3 && !r.submeshes[1].index_16bit && r.submeshes[1].index_count == 4, "the culling lists become sub-meshes");
    CHECK(r.submeshes[0].skinning == kSkinRigid && r.submeshes[0].bone_count == 1 && r.submeshes[0].bones[0] == 5, "a flag word with a bone in its high half binds them rigidly to it");
    m.cull_flag = 0xFFFF0000;
    CHECK(read(build(fs), &out) == BchStatus::Ok && out.models[0].meshes[0].submeshes[0].skinning == kSkinNone, "0xFFFF there means no bone");
}

static void test_primitive_register() {
    // a sub-mesh whose command list never writes the primitive register is a triangle list; a write that does not enable byte 1 does not count
    FileSpec fs = full_file();
    fs.models[0].meshes[0].subs[1].use_primitive_register = false;
    BchModels out;
    CHECK(read(build(fs), &out) == BchStatus::Ok && out.models[0].meshes[0].submeshes[1].primitive == kPrimTriangles, "no primitive write: triangles");
    // an unknown register in a mesh list is kept in `unmapped`, once
    fs = full_file();
    fs.models[0].meshes[0].extra_cmds = {W(0x1C0, 5), W(0x1C0, 6), W(0x23D, 1)};
    CHECK(read(build(fs), &out) == BchStatus::Ok && out.models[0].meshes[0].unmapped.size() == 2 && out.models[0].meshes[0].unmapped[0] == 0x1C0 && out.models[0].meshes[0].unmapped[1] == 0x23D, "registers nothing here takes are listed once each, sorted");
    // two vertex buffers: the second has its own stride and offsets; attributes name their buffer
    fs = full_file();
    MeshSpec& m = fs.models[0].meshes[0];
    VBuf b0; b0.data_offset = 0; b0.stride = 32; b0.comps = {0, 1, 2, 12};
    VBuf b1; b1.data_offset = 0; b1.stride = 32; b1.comps = {3, 4, 5, 6};
    m.buffers = {b0, b1};
    CHECK(read(build(fs), &out) == BchStatus::Ok, "two buffers read");
    const Mesh& r = out.models[0].meshes[0];
    CHECK(r.buffers.size() == 2 && r.attributes[0].buffer == 0 && r.attributes[3].buffer == 1 && r.attributes[3].offset == 0 && r.attributes[4].offset == 8 && r.attributes[6].offset == 11, "attributes carry their buffer and the offset inside it");
}

// ------------------------------------------------------------------------------------------------------------ hostile files

static void test_hostile() {
    BchModels out;
    const FileSpec base = full_file();
    CHECK(read(build(base), &out) == BchStatus::Ok, "the base file reads");
    { FileSpec f = base; f.model_count_override = 0x7FFFFFFF; CHECK(read(build(f), &out) == BchStatus::BadContents && out.models.empty(), "a model count that does not fit"); }
    { FileSpec f = base; f.shader_count_override = 0x7FFFFFFF; CHECK(read(build(f), &out) == BchStatus::BadContents, "a shader count that does not fit"); }
    { FileSpec f = base; f.mesh_count_override = 0x7FFFFFFF; CHECK(read(build(f), &out) == BchStatus::BadModel, "a mesh count that does not fit"); }
    { FileSpec f = base; f.mesh_table_override = 0x7FFFFFF0; CHECK(read(build(f), &out) == BchStatus::BadModel, "a mesh table outside the file"); }
    { FileSpec f = base; f.sub_count_override = 0x7FFFFFFF; CHECK(read(build(f), &out) == BchStatus::BadMesh, "a sub-mesh count that does not fit"); }
    { FileSpec f = base; f.sub_count_override = 4097; f.pad_after_subtable = 4097 * 0x34 + 0x100; CHECK(read(build(f), &out) == BchStatus::BadMesh, "4,097 sub-meshes in a table that fits the file (over the cap)"); }
    { FileSpec f = base; f.models[0].meshes[0].subs[1].count_override = (1u << 24) + 1; f.extra_raw = (1u << 24) + 0x1000; CHECK(read(build(f), &out) == BchStatus::BadMesh, "16,777,217 indices in bytes that fit the file (over the cap)"); }
    { FileSpec f = base; f.sub_count_override = 4097; CHECK(read(build(f), &out) == BchStatus::BadMesh, "more than 4,096 sub-meshes"); }
    { FileSpec f = base; f.bone_count_override = 0x7FFFFFFF; CHECK(read(build(f), &out) == BchStatus::BadSkeleton, "a bone count that does not fit"); }
    { FileSpec f = base; f.bone_table_override = 0x7FFFFFF0; CHECK(read(build(f), &out) == BchStatus::BadSkeleton, "a bone table outside the file"); }
    // bone parents
    { FileSpec f = base; f.models[0].bones[0].parent = 1; CHECK(read(build(f), &out) == BchStatus::BadSkeleton && out.models.empty(), "two bones that are each other's parent"); }
    { FileSpec f = base; f.models[0].bones[1].parent = 1; CHECK(read(build(f), &out) == BchStatus::BadSkeleton, "a bone that is its own parent"); }
    { FileSpec f = base; f.models[0].bones[1].parent = 2; CHECK(read(build(f), &out) == BchStatus::BadSkeleton, "a parent past the last bone"); }
    { FileSpec f = base; f.models[0].bones[1].parent = -2; CHECK(read(build(f), &out) == BchStatus::BadSkeleton, "a negative parent other than -1"); }
    { FileSpec f = base; f.models[0].bones[0].parent = 1; f.models[0].bones[1].parent = -1; CHECK(read(build(f), &out) == BchStatus::Ok, "a parent that comes after its child is not a loop"); }
    { FileSpec f = base; BoneSpec b; b.name = "c"; b.parent = 1; f.models[0].bones.push_back(b); f.models[0].bones[0].parent = 2; CHECK(read(build(f), &out) == BchStatus::BadSkeleton, "a loop of three"); }
    // command lists
    { FileSpec f = base; f.models[0].meshes[0].subs[0].blob_words_delta = 0x100000; CHECK(read(build(f), &out) == BchStatus::BadMesh, "a sub-mesh list longer than the file"); }
    { FileSpec f = base; f.models[0].meshes[0].subs[0].blob_words_delta = -3; CHECK(read(build(f), &out) == BchStatus::BadMesh, "a sub-mesh list whose command runs past its length"); }
    // indices and buffers
    { FileSpec f = base; f.models[0].meshes[0].blob_words_delta = -2; CHECK(read(build(f), &out) == BchStatus::BadMesh, "a mesh list whose last command's data runs past its length"); }
    { FileSpec f = base; f.models[0].meshes[0].subs.clear(); MeshSpec& m = f.models[0].meshes[0]; m.cull_entry = true; m.cull_lists = {{0, false}}; m.cull_data = {{0, 1, 2}}; m.cull_count_override = 2;
      CHECK(read(build(f), &out) == BchStatus::BadMesh || out.models[0].meshes[0].submeshes.size() == 2, "a culling list count that does not match is read or refused, never past the table"); }
    { FileSpec f = base; f.models[0].meshes[0].subs.clear(); MeshSpec& m = f.models[0].meshes[0]; m.cull_entry = true; m.cull_lists = {{0, false}}; m.cull_data = {{0, 1, 2}}; m.cull_count_override = 0x7FFFFFFF;
      CHECK(read(build(f), &out) == BchStatus::BadMesh, "a culling list count that does not fit the file"); }
    { FileSpec f = base; f.models[0].meshes[0].subs.clear(); MeshSpec& m = f.models[0].meshes[0]; m.cull_entry = true; m.cull_lists = {{0, false}}; m.cull_count_override = 4097;
      m.cull_data = {{0, 1, 2}}; f.pad_after_subtable = 0; CHECK(read(build(f), &out) == BchStatus::BadMesh, "4,097 culling lists in a table that runs past the file"); }
    { FileSpec f = base; f.models[0].meshes[0].subs.clear(); MeshSpec& m = f.models[0].meshes[0]; m.cull_entry = true; m.cull_lists = {{0, false}}; m.cull_data = {std::vector<uint32_t>((1u << 24) + 1, 1)};
      CHECK(read(build(f), &out) == BchStatus::BadMesh, "16,777,217 indices in a culling list (over the cap)"); }
    { FileSpec f = base; f.models[0].meshes[0].subs[0].count_override = 0x7FFFFFF; CHECK(read(build(f), &out) == BchStatus::BadMesh, "an index count whose bytes do not fit the file"); }
    { FileSpec f = base; f.models[0].meshes[0].subs[0].count_override = 0x2000000; CHECK(read(build(f), &out) == BchStatus::BadMesh, "more than 16 million indices"); }
    { FileSpec f = base; f.models[0].meshes[0].buffers[0].data_offset = 0x7FFFFFF; CHECK(read(build(f), &out) == BchStatus::BadMesh, "a vertex buffer outside the sections"); }
    // an index past the vertex data is flagged, never read: the largest index is 200 and the raw section ends long before 201 vertices
    { FileSpec f = base; f.models[0].meshes[0].subs[0].indices = {0, 1, 200}; Bytes b = build(f);
      CHECK(read(b, &out) == BchStatus::Ok, "reads");
      const Mesh& m = out.models[0].meshes[0]; float o[4];
      CHECK(m.indices_past_buffer && m.vertex_count < 201, "flagged, and the vertex count is cut to what the buffer holds");
      CHECK(!read_vertex_attribute(b.data(), b.size(), m, m.attributes[0], 200, o) && o[0] == 0 && !read_vertex_attribute(b.data(), b.size(), m, m.attributes[0], m.vertex_count, o), "vertices past the data are refused");
      CHECK(m.vertex_count >= 3 && read_vertex_attribute(b.data(), b.size(), m, m.attributes[0], 2, o), "vertices before it still read"); }
    // an attribute that does not fit the stride is flagged
    { FileSpec f = base; f.models[0].meshes[0].buffers[0].stride = 20; CHECK(read(build(f), &out) == BchStatus::Ok && out.models[0].meshes[0].attribute_past_stride, "an attribute past its stride is flagged"); }
    // a material index past the model's materials is flagged
    { FileSpec f = base; f.models[0].meshes[0].material = 4; CHECK(read(build(f), &out) == BchStatus::Ok && out.models[0].meshes[0].material_out_of_range, "a material index past the count is flagged"); }
    // every prefix, and every byte replaced: no crash, and a refusal leaves nothing behind
    { Bytes f = build(base); int bad = 0, leaked = 0;
      for (size_t n = 0; n < f.size(); n++) { BchModels o; if (bch_read_models(f.data(), n, &o) != BchStatus::Ok) { bad++; if (!o.models.empty() || !o.shaders.empty()) leaked++; } }
      CHECK(bad > 0 && leaked == 0, "every shorter prefix is refused or reads, and a refusal clears the result");
      for (size_t i = 0; i < f.size(); i++) for (uint8_t v : {0x00, 0xFF, 0x80}) {
          Bytes g = f; g[i] = v; BchModels o; const BchStatus s = read(g, &o);
          if (s != BchStatus::Ok && (!o.models.empty() || !o.shaders.empty())) leaked++;
          if (s == BchStatus::Ok) for (const Model& md : o.models) for (const Mesh& m : md.meshes) for (const Attribute& a : m.attributes) { float x[4]; for (uint32_t vtx = 0; vtx < std::min<uint32_t>(m.vertex_count, 4); vtx++) read_vertex_attribute(g.data(), g.size(), m, a, vtx, x); }
      }
      CHECK(leaked == 0, "damaging any byte never crashes, never reads past the file, and never leaves a half-read result"); }
    { Bytes tiny(3, 0); BchModels o; CHECK(bch_read_models(tiny.data(), tiny.size(), &o) == BchStatus::TooShort, "three bytes"); }
    { Bytes f = build(base); f[4] = 8; BchModels o; CHECK(read(f, &o) == BchStatus::BadVersion, "version 8 is refused"); }
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"full_model", test_full_model},
        {"culling_list", test_culling_list},
        {"primitive_register", test_primitive_register},
        {"hostile", test_hostile},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("model_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
