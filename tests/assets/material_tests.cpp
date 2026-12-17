// Tests of the BCH material reader (src/platform/assets/bch_material). Every file here is made from nothing by the builder below (no
// game bytes). The builder writes the file as the converter does, in the file's order, with every pointer stored as an offset in its
// section plus a relocation entry, so the reader's relocation handling is part of every test. Expected values are worked out by hand
// in the comments from the layout in docs/materials.md.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../../src/platform/assets/bch_material.h"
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

// One command: `words` written from `reg` (all to the same register, or consecutive registers), under `mask`.
struct Cmd {
    uint16_t reg = 0;
    uint8_t mask = 0xF;
    std::vector<uint32_t> words;
    bool consecutive = false;
};
// A list as the converter stores it: for each command the first word, the header, then the rest; padded to an even word count.
static std::vector<uint32_t> encode(const std::vector<Cmd>& cmds) {
    std::vector<uint32_t> out;
    for (const Cmd& c : cmds) {
        const uint32_t extra = (uint32_t)c.words.size() - 1;
        out.push_back(c.words[0]);
        out.push_back(c.reg | (uint32_t)c.mask << 16 | extra << 20 | (c.consecutive ? 0x80000000u : 0));
        for (size_t i = 1; i < c.words.size(); i++) out.push_back(c.words[i]);
        if (out.size() & 1) out.push_back(0);
    }
    return out;
}
static Cmd W(uint16_t reg, uint32_t v, uint8_t mask = 0xF) { Cmd c; c.reg = reg; c.mask = mask; c.words = {v}; return c; }

struct MatSpec {
    std::string name = "mat", shader = "2@DefaultShader-rs-nl";
    std::string tex[3], lut[12];
    bool params = true;
    uint32_t sampler[3][4] = {};      // flags|wrap_s<<8|wrap_t<<16|mag<<24, min, lod bias (float bits), border
    bool mapper = true;               // v21: false stores a zero sampler pointer
    uint8_t tc[3][4] = {};            // flags, transform type, mapping, reference camera
    float tc_f[3][5] = {};            // scale x y, rotation, translation x y
    uint16_t light_set = 0, fog = 0;
    uint32_t color[12] = {};
    float color_scale = 1;
    uint8_t light_flags = 0, light_bytes[4] = {};
    uint32_t light_words[3] = {};
    float depth_offset = 0;
    std::vector<uint32_t> raw_tex, raw_frag;   // when not empty, used as the command lists (words as stored) instead of the commands
    std::vector<Cmd> tex_cmds, frag_cmds;
    int tex_words_delta = 0, frag_words_delta = 0;   // added to the stored word counts
    // hostile edits
    uint32_t params_ptr_override = 0xFFFFFFFF, name_ptr_override = 0xFFFFFFFF, mapper_ptr_override = 0xFFFFFFFF, shader_ptr_override = 0xFFFFFFFF;
};
struct ModelSpec {
    std::string name = "model";
    std::vector<MatSpec> mats;
    uint32_t count_override = 0xFFFFFFFF;
};
struct FileSpec {
    uint8_t version = 0x21;
    std::vector<ModelSpec> models;
    uint32_t model_count_override = 0xFFFFFFFF;
    uint32_t model_ptr_override = 0xFFFFFFFF;
    uint32_t table_ptr_override = 0xFFFFFFFF;   // a model's material table pointer
};

struct Builder {
    Bytes cont, str, cmd;
    struct R { size_t at; int tgt; };
    std::vector<R> rel;
    std::map<std::string, uint32_t> strings;
    uint32_t add_str(const std::string& s) {
        auto it = strings.find(s);
        if (it != strings.end()) return it->second;
        if (str.empty()) str.push_back(0);       // offset 0 is "no string"
        uint32_t o = (uint32_t)str.size();
        str.insert(str.end(), s.begin(), s.end());
        str.push_back(0);
        strings[s] = o;
        return o;
    }
    uint32_t add_cmd(const std::vector<uint32_t>& w) {
        uint32_t o = (uint32_t)cmd.size();
        for (uint32_t v : w) { cmd.push_back((uint8_t)v); cmd.push_back((uint8_t)(v >> 8)); cmd.push_back((uint8_t)(v >> 16)); cmd.push_back((uint8_t)(v >> 24)); }
        return o;
    }
    void grow(size_t n) { if (cont.size() < n) cont.resize(n, 0); }
    // a stored pointer: the offset in the target section, with a relocation entry (tgt 0 contents, 1 strings, 2 commands)
    void ptr(size_t at, int tgt, uint32_t off) { grow(at + 4); p32(cont, at, off); rel.push_back({at, tgt}); }
    void u32(size_t at, uint32_t v) { grow(at + 4); p32(cont, at, v); }
    void u16(size_t at, uint32_t v) { grow(at + 2); p16(cont, at, v); }
    void u8(size_t at, uint32_t v) { grow(at + 1); cont[at] = (uint8_t)v; }
    size_t alloc(size_t n) { size_t o = (cont.size() + 3) & ~(size_t)3; grow(o + n); return o; }
};

static Bytes build(const FileSpec& fs, size_t* mat_offset = nullptr) {
    Builder B;
    const bool v21 = fs.version == 0x21;
    const size_t rec = v21 ? 0x2C : 0x58;
    B.grow(15 * 12);
    const size_t table = B.alloc(4 * fs.models.size());
    for (size_t mi = 0; mi < fs.models.size(); mi++) {
        const ModelSpec& ms = fs.models[mi];
        const size_t mo = B.alloc(0x98);
        B.ptr(table + 4 * mi, 0, (uint32_t)mo);
        B.ptr(mo + 0x84, 1, B.add_str(ms.name));
        const size_t mt = B.alloc(rec * (ms.mats.size() ? ms.mats.size() : 1));
        if (mat_offset && mi == 0) *mat_offset = mt;
        B.ptr(mo + 0x34, 0, fs.table_ptr_override != 0xFFFFFFFF ? fs.table_ptr_override : (uint32_t)mt);
        B.u32(mo + 0x38, ms.count_override != 0xFFFFFFFF ? ms.count_override : (uint32_t)ms.mats.size());
        for (size_t k = 0; k < ms.mats.size(); k++) {
            const MatSpec& m = ms.mats[k];
            const size_t r = mt + k * rec;
            const size_t names = v21 ? 0x1C : 0x48;
            for (int u = 0; u < 3; u++) if (!m.tex[u].empty()) B.ptr(r + names + 4 * u, 1, B.add_str(m.tex[u]));
            B.ptr(r + names + 12, 1, m.name_ptr_override != 0xFFFFFFFF ? m.name_ptr_override : B.add_str(m.name));
            // sampler block
            size_t sb;
            if (v21) {
                if (m.mapper) { sb = B.alloc(0x30); B.ptr(r + 0x18, 0, m.mapper_ptr_override != 0xFFFFFFFF ? m.mapper_ptr_override : (uint32_t)sb); }
                else sb = 0;
            } else sb = r + 0x18;
            if (v21 ? m.mapper : true)
                for (int u = 0; u < 3; u++) {
                    B.u32(sb + 16 * u, m.sampler[u][0]); B.u32(sb + 16 * u + 4, m.sampler[u][1]);
                    B.u32(sb + 16 * u + 8, m.sampler[u][2]); B.u32(sb + 16 * u + 12, m.sampler[u][3]);
                }
            // texture command list
            std::vector<uint32_t> tw = m.raw_tex.empty() ? encode(m.tex_cmds) : m.raw_tex;
            B.ptr(r + 0x10, 2, B.add_cmd(tw));
            B.u32(r + 0x14, (uint32_t)((int)tw.size() + m.tex_words_delta));
            // parameter block
            if (m.params) {
                const size_t p = B.alloc(0x10C);
                B.ptr(r, 0, m.params_ptr_override != 0xFFFFFFFF ? m.params_ptr_override : (uint32_t)p);
                B.u8(p + 6, m.light_flags);
                for (int u = 0; u < 3; u++) {
                    const size_t t = p + 0x0C + 24 * u;
                    for (int j = 0; j < 4; j++) B.u8(t + j, m.tc[u][j]);
                    for (int j = 0; j < 5; j++) B.u32(t + 4 + 4 * j, f2u(m.tc_f[u][j]));
                }
                B.u16(p + 0x54, m.light_set); B.u16(p + 0x56, m.fog);
                for (int j = 0; j < 12; j++) B.u32(p + 0x58 + 4 * j, m.color[j]);
                B.u32(p + 0x88, f2u(m.color_scale));
                for (int j = 0; j < 4; j++) B.u8(p + 0xA4 + j, m.light_bytes[j]);
                B.u32(p + 0xA8, m.light_words[0]); B.u32(p + 0xAC, 0xF01D0);
                B.u32(p + 0xB0, m.light_words[1]); B.u32(p + 0xB4, 0xF01D1);
                B.u32(p + 0xB8, m.light_words[2]); B.u32(p + 0xBC, 0xF01D2);
                B.u32(p + 0xC4, f2u(m.depth_offset));
                std::vector<uint32_t> fw = m.raw_frag.empty() ? encode(m.frag_cmds) : m.raw_frag;
                B.ptr(p + 0xC8, 2, B.add_cmd(fw));
                B.u32(p + 0xCC, (uint32_t)((int)fw.size() + m.frag_words_delta));
                for (int j = 0; j < 12; j++) if (!m.lut[j].empty()) B.ptr(p + 0xD4 + 4 * j, 1, B.add_str(m.lut[j]));
                B.ptr(p + 0x104, 1, m.shader_ptr_override != 0xFFFFFFFF ? m.shader_ptr_override : B.add_str(m.shader));
            }
        }
    }
    // contents table: entry 0 = the models
    B.ptr(0, 0, fs.model_ptr_override != 0xFFFFFFFF ? fs.model_ptr_override : (uint32_t)table);
    B.u32(4, fs.model_count_override != 0xFFFFFFFF ? fs.model_count_override : (uint32_t)fs.models.size());
    // sections
    const size_t hsize = v21 ? 0x44 : 0x3C;
    while (B.cmd.size() & 3) B.cmd.push_back(0);
    while (B.str.size() & 3) B.str.push_back(0);
    while (B.cont.size() & 3) B.cont.push_back(0);
    if (B.str.empty()) B.str.assign(4, 0);
    const size_t cont = hsize, str = cont + B.cont.size(), cmd = str + B.str.size(), raw = cmd + B.cmd.size(), rel = raw;
    Bytes rl;
    for (const Builder::R& r : B.rel) {
        uint32_t loc = r.tgt == 1 ? (uint32_t)r.at : (uint32_t)(r.at / 4);   // source: the contents (0); words, or bytes for a string target
        uint32_t e = loc | (uint32_t)r.tgt << 25 | 0u << 29;
        Bytes t(4); p32(t, 0, e); rl.insert(rl.end(), t.begin(), t.end());
    }
    Bytes f(rel + rl.size(), 0);
    memcpy(&f[0], "BCH", 4);
    f[4] = fs.version; f[5] = fs.version; p16(f, 6, 1);
    if (v21) {
        p32(f, 8, (uint32_t)cont); p32(f, 12, (uint32_t)str); p32(f, 16, (uint32_t)cmd); p32(f, 20, (uint32_t)raw); p32(f, 24, (uint32_t)raw); p32(f, 28, (uint32_t)rel);
        p32(f, 32, (uint32_t)B.cont.size()); p32(f, 36, (uint32_t)B.str.size()); p32(f, 40, (uint32_t)B.cmd.size()); p32(f, 44, 0); p32(f, 48, 0); p32(f, 52, (uint32_t)rl.size());
    } else {
        p32(f, 8, (uint32_t)cont); p32(f, 12, (uint32_t)str); p32(f, 16, (uint32_t)cmd); p32(f, 20, (uint32_t)raw); p32(f, 24, (uint32_t)rel);
        p32(f, 28, (uint32_t)B.cont.size()); p32(f, 32, (uint32_t)B.str.size()); p32(f, 36, (uint32_t)B.cmd.size()); p32(f, 40, 0); p32(f, 44, (uint32_t)rl.size());
    }
    memcpy(&f[cont], B.cont.data(), B.cont.size());
    memcpy(&f[str], B.str.data(), B.str.size());
    memcpy(&f[cmd], B.cmd.data(), B.cmd.size());
    memcpy(&f[rel], rl.data(), rl.size());
    return f;
}

static BchStatus read(const Bytes& b, BchMaterials* out) { return bch_read_materials(b.data(), b.size(), out); }

// ------------------------------------------------------------------------------------------------------------ a full material

// Every field set to its own value. The register values are composed by hand from the layout:
//   0x101 blend: equation rgb 2, alpha 4 (bits 0-2, 8-10), source rgb 6, destination rgb 7, source alpha 9, destination alpha 0xA
//        = 0xA9760402;  0x104 alpha test: on, function 6, reference 0x80 = 0x61 | 0x8000 = 0x8061
//   0x105 stencil: on, function 3, write mask 0xF0, reference 0x55, mask 0xAA = 0x31 | 0xF000 | 0x550000 | 0xAA000000 = 0xAA55F031
//   0x106 stencil ops: fail 2, depth fail 3, pass 5 = 0x2 | 0x30 | 0x500 = 0x532
//   0x107 depth: test on, function 5, color mask 0xA, write on = 0x1 | 0x50 | 0xA00 | 0x1000 = 0x1A51
static MatSpec full_material() {
    MatSpec m;
    m.name = "full_material";
    m.shader = "7@DefaultShader-s2-nl";
    m.tex[0] = "tex_a"; m.tex[1] = "tex_b"; m.tex[2] = "tex_c";
    m.lut[0] = "lut_d0"; m.lut[2] = "lut_fr"; m.lut[6] = "spec_d0"; m.lut[7] = "rim_d1"; m.lut[8] = "refl_fr"; m.lut[10] = "refl_g"; m.lut[11] = "refl_b";
    for (int u = 0; u < 3; u++) {
        // flags 1+u, wrap s 2, wrap t 3 (+u), magnify linear (1), minify 4+u, lod bias, border
        m.sampler[u][0] = (uint32_t)(1 + u) | 2u << 8 | (uint32_t)(3 - u) << 16 | 1u << 24;
        m.sampler[u][1] = 4 + u;
        m.sampler[u][2] = f2u(-0.5f * (u + 1));
        m.sampler[u][3] = 0x11223300u + u;
        m.tc[u][0] = (uint8_t)(0x10 + u); m.tc[u][1] = (uint8_t)(2 + u); m.tc[u][2] = (uint8_t)(1 + u); m.tc[u][3] = (uint8_t)(5 + u);
        m.tc_f[u][0] = 1.5f + u; m.tc_f[u][1] = 2.5f + u; m.tc_f[u][2] = 0.25f * (u + 1); m.tc_f[u][3] = -3.5f - u; m.tc_f[u][4] = 7.25f + u;
    }
    m.light_set = 2; m.fog = 1;
    for (int j = 0; j < 12; j++) m.color[j] = 0x01010101u * (uint32_t)(j + 1) + (uint32_t)j;
    m.color_scale = 3.5f;
    m.light_flags = 0x2D; m.light_bytes[0] = 0x13; m.light_bytes[1] = 2; m.light_bytes[2] = 1; m.light_bytes[3] = 3;
    m.light_words[0] = 0x02222222; m.light_words[1] = 0x00003020; m.light_words[2] = 0x00210010;
    m.depth_offset = -1.25f;
    m.tex_cmds = {W(0x80, 0x2007), W(0x81, 0x11223344), W(0x83, 0x00001502), W(0x91, 0x55667788), W(0x93, 0x400), W(0x99, 0xAABBCCDD), W(0x9B, 0x1200),
                  W(0x82, 0x00100020), W(0x84, 0x77), W(0x85, 0x1234), W(0x8E, 0xC), W(0x92, 0x00200040), W(0x94, 0x78), W(0x95, 0x2345), W(0x96, 0xD),
                  W(0x9A, 0x00400080), W(0x9C, 0x79), W(0x9D, 0x3456), W(0x9E, 0xE)};
    m.frag_cmds = {W(0x40, 1), W(0x8F, 1), W(0xE0, 0x0000A500), W(0xFD, 0x80402010), W(0x100, 0x100, 3), W(0x101, 0xA9760402), W(0x102, 0xB), W(0x103, 0x80402010),
                   W(0x104, 0x8061, 3), W(0x105, 0xAA55F031), W(0x106, 0x532), W(0x107, 0x1A51),
                   W(0x112, 0xF, 1), W(0x113, 0xF, 1), W(0x114, 2, 1), W(0x115, 3, 1), W(0x110, 1), W(0x111, 1), W(0x23D, 1)};
    // the six combiner stages: five words each, written consecutively from the stage's register
    const uint16_t base[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};
    for (int s = 0; s < 6; s++) {
        Cmd c; c.reg = base[s]; c.consecutive = true;
        c.words = {0x00300000u * (uint32_t)(s + 1) + 0x0F0F0F0Fu - 0x01010101u * (uint32_t)s, 0x00001111u * (uint32_t)(s + 1), 0x00010001u * (uint32_t)(s + 1),
                   0xFF000000u | (uint32_t)(s + 1) * 0x010203u, 0x00010002u};
        m.frag_cmds.push_back(c);
    }
    return m;
}

static void check_full(const Material& m, const MatSpec& s, const char* tag) {
    char buf[200];
#define CHK(c, what) do { snprintf(buf, sizeof buf, "%s: %s", tag, what); CHECK((c), buf); } while (0)
    CHK(m.name == s.name, "the name");
    CHK(m.shader_ref == s.shader, "the shader variant");
    for (int u = 0; u < 3; u++) CHK(m.texture_name[u] == s.tex[u], "the texture names by unit");
    for (int j = 0; j < 12; j++) CHK(m.lut_name[j] == s.lut[j], "the lookup-table slot names, empty where unset");
    CHK(lighting_table_name(m, kSamplerD0) == "spec_d0" && lighting_table_name(m, kSamplerD1) == "rim_d1" && lighting_table_name(m, kSamplerFresnel) == "refl_fr", "the first three samplers' tables");
    CHK(lighting_table_name(m, kSamplerReflectR).empty() && lighting_table_name(m, kSamplerReflectG) == "refl_g" && lighting_table_name(m, kSamplerReflectB) == "refl_b", "the reflection samplers' tables");
    CHK(lighting_table_name(m, -1).empty() && lighting_table_name(m, 6).empty(), "a sampler out of range has no table");
    CHK(m.has_params, "the parameter block was found");
    CHK(m.light_set == 2 && m.fog == 1, "light set 2, fog 1");
    for (int j = 0; j < kMaterialColorCount; j++) CHK(m.color[j] == s.color[j], "the twelve color words in order");
    CHK(m.color_scale == 3.5f, "the color scale");
    CHK(m.light_flags == 0x2D && m.light_bytes[0] == 0x13 && m.light_bytes[1] == 2 && m.light_bytes[2] == 1 && m.light_bytes[3] == 3, "the light flag and bytes");
    CHK(m.light_table_words[0] == 0x02222222 && m.light_table_words[1] == 0x3020 && m.light_table_words[2] == 0x210010, "the three table words");
    CHK(m.depth_offset == -1.25f, "the depth offset");
    for (int u = 0; u < 3; u++) {
        const MaterialSampler& a = m.sampler[u];
        CHK(a.flags == 1 + u && a.wrap_s == 2 && a.wrap_t == 3 - u && a.mag_filter == 1 && a.min_filter == (uint32_t)(4 + u), "each sampler's flags, wraps, filters");
        CHK(a.lod_bias == -0.5f * (u + 1) && a.border == 0x11223300u + u, "each sampler's LOD bias and border");
        const MaterialTexCoord& c = m.texcoord[u];
        CHK(c.flags == 0x10 + u && c.transform_type == 2 + u && c.mapping == 1 + u && c.reference_camera == 5 + u, "each texture coordinate's bytes");
        CHK(c.scale[0] == 1.5f + u && c.scale[1] == 2.5f + u && c.rotation == 0.25f * (u + 1) && c.translation[0] == -3.5f - u && c.translation[1] == 7.25f + u, "its scale, rotation, translation");
    }
    CHK(m.texture_enable == 7 && m.texture2_uses_coord1, "0x80: units 0-2 on, bit 13 set");
    CHK(m.border_register[0] == 0x11223344 && m.border_register[1] == 0x55667788 && m.border_register[2] == 0xAABBCCDD, "the border registers");
    CHK(m.texture_param[0] == 0x1502 && m.texture_param[1] == 0x400 && m.texture_param[2] == 0x1200 && m.texture_param_seen[0] && m.texture_param_seen[2], "the texture parameter registers");
    CHK(m.unit_size[0] == 0x00100020 && m.unit_size[1] == 0x00200040 && m.unit_size[2] == 0x00400080, "the unit size registers");
    CHK(m.unit_lod[0] == 0x77 && m.unit_lod[1] == 0x78 && m.unit_lod[2] == 0x79, "the unit LOD registers");
    CHK(m.unit_address[0] == 0x1234 && m.unit_address[1] == 0x2345 && m.unit_address[2] == 0x3456, "the unit address registers");
    CHK(m.unit_format[0] == 0xC && m.unit_format[1] == 0xD && m.unit_format[2] == 0xE, "the unit format registers");
    CHK(m.cull == 1 && m.fragment_lighting, "culling mode 1, lighting on");
    CHK(m.combiner_buffer_register == 0xA500 && m.combiner_color_register == 0x80402010, "the combiner buffer registers");
    CHK(m.blend_enable && m.blend_equation_rgb == 2 && m.blend_equation_alpha == 4, "blend on, equations 2 and 4");
    CHK(m.blend_src_rgb == 6 && m.blend_dst_rgb == 7 && m.blend_src_alpha == 9 && m.blend_dst_alpha == 0xA, "blend factors");
    CHK(m.logic_op == 0xB && m.blend_color == 0x80402010, "logic op and blend color");
    CHK(m.alpha_test && m.alpha_func == 6 && m.alpha_ref == 0x80, "alpha test");
    CHK(m.stencil_test && m.stencil_func == 3 && m.stencil_write_mask == 0xF0 && m.stencil_ref == 0x55 && m.stencil_mask == 0xAA, "stencil test");
    CHK(m.stencil_fail == 2 && m.stencil_zfail == 3 && m.stencil_zpass == 5, "stencil operations");
    CHK(m.depth_test && m.depth_func == 5 && m.color_write_mask == 0xA && m.depth_write, "depth state");
    CHK(m.framebuffer_access[0] == 0xF && m.framebuffer_access[1] == 0xF && m.framebuffer_access[2] == 2 && m.framebuffer_access[3] == 3, "framebuffer access");
    CHK(m.unmapped.empty(), "nothing in the lists is unmapped");
    // the combiner: stage 5's words by hand: sources 0x00300000*6 + 0x0F0F0F0F - 5*0x01010101 = 0x01200000... computed in the check below
    uint32_t w[6][5];
    for (int st = 0; st < 6; st++) for (int k = 0; k < 5; k++) w[st][k] = m.combiner_words[st][k];
    const albw_gfx::CombinerConfig c = albw_gfx::CombinerConfig::from_registers(w, m.combiner_buffer_register, m.combiner_color_register);
    bool same = true;
    for (int st = 0; st < 6; st++) {
        uint32_t a[5], b[5];
        c.stage[st].to_words(a); m.combiner.stage[st].to_words(b);
        for (int k = 0; k < 5; k++) if (a[k] != b[k]) same = false;
    }
    CHK(same && c.buffer_update_color == m.combiner.buffer_update_color && c.buffer_update_alpha == m.combiner.buffer_update_alpha, "the combiner config is from_registers of the six stages' words");
    CHK(m.combiner_words[5][3] == (0xFF000000u | 6u * 0x010203u) && m.combiner_words[0][4] == 0x00010002, "stage 5's constant and stage 0's scales as written");
    CHK(m.combiner.buffer_update_color == 0x5 && m.combiner.buffer_update_alpha == 0xA, "0xE0 = 0xA500: color update bits 8-11 = 5, alpha bits 12-15 = 0xA");
    CHK(m.combiner.stage[5].constant.a == 0xFF && m.combiner.stage[5].constant.r == (6 * 0x010203u & 0xFF), "stage 5's constant color");
#undef CHK
}

static void test_full_material() {
    FileSpec fs;
    ModelSpec ms; ms.name = "m0"; ms.mats.push_back(full_material());
    ModelSpec m1; m1.name = "m1"; MatSpec second = full_material(); second.name = "second"; m1.mats.push_back(second); m1.mats.push_back(MatSpec());
    fs.models = {ms, m1};
    for (int pass = 0; pass < 1; pass++) {
        Bytes f = build(fs);
        BchMaterials out;
        CHECK(read(f, &out) == BchStatus::Ok, "the file reads");
        CHECK(out.version == 0x21 && out.models.size() == 2 && out.material_count == 3, "two models, three materials in all");
        if (out.models.size() == 2 && out.models[0].materials.size() == 1 && out.models[1].materials.size() == 2) {
            CHECK(out.models[0].name == "m0" && out.models[1].name == "m1", "model names");
            check_full(out.models[0].materials[0], full_material(), "v21 first");
            check_full(out.models[1].materials[0], second, "v21 second model");
            CHECK(out.models[1].materials[1].name == "mat" && out.models[1].materials[1].texture_name[0].empty(), "a plain material after it");
        }
    }
    // the old record layout (0x20): the sampler block inside the record, the names at +0x48
    fs.version = 0x20;
    Bytes f = build(fs);
    BchMaterials out;
    CHECK(read(f, &out) == BchStatus::Ok && out.version == 0x20, "a version 0x20 file reads");
    if (out.models.size() == 2 && out.models[0].materials.size() == 1) check_full(out.models[0].materials[0], full_material(), "v20");
}

// ------------------------------------------------------------------------------------------------------------ registers

static void test_registers() {
    FileSpec fs; ModelSpec ms; MatSpec m;
    m.params = true;
    // write order: a later write to a register wins; byte enables keep the other bytes; a write under no enabled byte changes nothing;
    // a consecutive header counts up; an unknown register is kept and flagged
    m.frag_cmds = {W(0x103, 0x11111111), W(0x103, 0xAABBCCDD, 0x5),             // bytes 0 and 2 replaced: 0x11BB11DD
                   W(0x102, 0x7), W(0x102, 0xF, 0x0),                              // the second changes nothing
                   W(0x1C0, 0x1234), W(0x2C1, 5),                                  // 0x1C0 is not mapped; 0x2C1 is a vertex uniform write (mapped)
                   W(0x80, 0xFFFF, 0),                                             // no byte enabled: 0x80 is never written
                   W(0x0E0, 0xFFFFFFFF, 0x2)};                                     // only byte 1: 0xFF00
    Cmd run; run.reg = 0xC8; run.consecutive = true; run.words = {1, 2, 3, 4, 5};
    m.frag_cmds.push_back(run);
    Cmd same; same.reg = 0x1C8; same.consecutive = false; same.words = {10, 11, 12};   // the same register three times
    m.frag_cmds.push_back(same);
    ms.mats = {m}; fs.models = {ms};
    BchMaterials out;
    CHECK(read(build(fs), &out) == BchStatus::Ok, "reads");
    const Material& r = out.models[0].materials[0];
    uint32_t v = 0;
    CHECK(r.get_register(0x103, &v) && v == 0x11BB11DD, "byte enables: bytes 0 and 2 of the second write replace the first");
    CHECK(r.blend_color == 0x11BB11DD, "and the field takes the folded value");
    CHECK(r.get_register(0x102, &v) && v == 7 && r.logic_op == 7, "a write under no byte changes nothing");
    CHECK(!r.get_register(0x80, &v), "a register only written under no byte is not written");
    CHECK(r.get_register(0xE0, &v) && v == 0xFF00, "one byte of 0xE0");
    for (int i = 0; i < 5; i++) CHECK(r.get_register((uint16_t)(0xC8 + i), &v) && v == (uint32_t)(1 + i), "a consecutive header counts up from its register");
    CHECK(r.get_register(0x1C8, &v) && v == 12, "a plain header writes one register again and again: the last word wins");
    CHECK(r.unmapped.size() == 2 && r.unmapped[0] == 0x1C0 && r.unmapped[1] == 0x1C8, "the registers no field takes are listed once each, sorted");
    CHECK(r.get_register(0x1C0, &v) && v == 0x1234, "an unmapped register keeps its value");
    int n1c0 = 0, nwrites = (int)r.writes.size();
    for (const RegisterWrite& w : r.writes) if (w.reg == 0x1C0) n1c0++;
    CHECK(n1c0 == 1, "and its write is in the list");
    CHECK(nwrites == 16, "sixteen writes in the list: 8 single commands, 5 consecutive, 3 repeated");
    CHECK(r.partial_writes == 4, "writes that did not enable all four bytes: 0x103's second, 0x102's second, 0x80, 0xE0");
    CHECK(material_register_is_mapped(0x2C8) && !material_register_is_mapped(0x2C9) && material_register_is_mapped(0xFD) && !material_register_is_mapped(0x1D0), "the mapped set");
    CHECK(r.writes[0].reg == 0x103 && r.writes[0].mask == 0xF && r.writes[0].value == 0x11111111 && r.writes[1].mask == 5, "the write list keeps order, masks and words");
}

static void test_defaults() {
    // nothing written: the fields are the hardware's reset values as the reader states them
    FileSpec fs; ModelSpec ms; MatSpec m; m.params = false;
    ms.mats = {m}; fs.models = {ms};
    BchMaterials out;
    CHECK(read(build(fs), &out) == BchStatus::Ok, "a material without a parameter block reads");
    const Material& r = out.models[0].materials[0];
    CHECK(!r.has_params && r.light_set == 0 && r.fog == 0 && r.shader_ref.empty(), "no parameter block: everything from it is default");
    CHECK(r.cull == 2 && r.depth_test && r.depth_func == 4 && r.depth_write && r.color_write_mask == 0xF && !r.blend_enable && !r.alpha_test && !r.stencil_test, "register defaults");
    CHECK(r.writes.empty() && r.unmapped.empty() && r.partial_writes == 0 && r.texture_enable == 0 && !r.fragment_lighting, "nothing written");
    // version 0x21 with a zero sampler pointer: the sampler comes from the texture registers
    MatSpec n; n.mapper = false;
    n.tex_cmds = {W(0x83, 0x00003502), W(0x81, 0x01020304), W(0x93, 0x4), W(0x9B, 0x5000)};
    // 0x83: magnify (bit 1) = 1, minify mipmap bit (bit 2) = 0 -> min 0, wrap t bits 8-10 = 5, wrap s bits 12-14 = 3
    ms.mats = {n}; fs.models = {ms};
    CHECK(read(build(fs), &out) == BchStatus::Ok, "reads");
    const Material& s = out.models[0].materials[0];
    CHECK(s.sampler[0].mag_filter == 1 && s.sampler[0].min_filter == 0 && s.sampler[0].wrap_t == 5 && s.sampler[0].wrap_s == 3 && s.sampler[0].border == 0x01020304, "unit 0's sampler from 0x83 and 0x81");
    CHECK(s.sampler[1].min_filter == 3 && s.sampler[1].mag_filter == 0 && s.sampler[2].wrap_s == 5 && s.sampler[2].wrap_t == 0, "units 1 and 2 from 0x93 and 0x9B");
}

static void test_light_and_shader_names() {
    // the fragment list is only read through the parameter block; strings that are zero are empty
    FileSpec fs; ModelSpec ms; MatSpec m;
    m.shader = ""; m.name = "";
    ms.mats = {m}; fs.models = {ms};
    BchMaterials out;
    CHECK(read(build(fs), &out) == BchStatus::Ok && out.models[0].materials[0].name.empty(), "an empty name reads as empty");
    // an empty model list and an empty material table
    FileSpec none; BchMaterials o2;
    CHECK(read(build(none), &o2) == BchStatus::Ok && o2.models.empty() && o2.material_count == 0, "a file with no models");
    ModelSpec e; e.name = "empty"; FileSpec one; one.models = {e};
    CHECK(read(build(one), &o2) == BchStatus::Ok && o2.models.size() == 1 && o2.models[0].materials.empty(), "a model with no materials");
}

// ------------------------------------------------------------------------------------------------------------ hostile files

static void test_hostile() {
    FileSpec base; ModelSpec ms; ms.mats = {full_material()}; base.models = {ms};
    BchMaterials out;
    CHECK(read(build(base), &out) == BchStatus::Ok, "the base file reads");
    // counts that lie
    { FileSpec f = base; f.model_count_override = 0x7FFFFFFF; CHECK(read(build(f), &out) == BchStatus::BadContents && out.models.empty(), "a model count that does not fit is refused and clears the result"); }
    { FileSpec f = base; f.model_count_override = 4097; Bytes b = build(f); const size_t cont = b[8] | b[9] << 8 | b[10] << 16;
      p32(b, cont, (uint32_t)(b.size() - cont)); b.resize(b.size() + 4097 * 4 + 64, 0);   // the table is in the zero bytes after the file's own
      CHECK(read(b, &out) == BchStatus::BadContents, "more than 4,096 models, though the table fits the file"); }
    { FileSpec f = base; f.model_ptr_override = 0x7FFFFFF0; CHECK(read(build(f), &out) == BchStatus::BadContents, "a model table outside the file"); }
    { FileSpec f = base; f.models[0].count_override = 0x10000; CHECK(read(build(f), &out) == BchStatus::BadModel, "more than 4,096 materials in a model"); }
    { FileSpec f = base; f.models[0].count_override = 4097;
      Bytes probe = build(f); const size_t cont = probe[8] | probe[9] << 8 | probe[10] << 16;
      f.table_ptr_override = (uint32_t)(probe.size() - cont); Bytes b = build(f); b.resize(b.size() + 4097 * 0x2C + 64, 0);
      CHECK(read(b, &out) == BchStatus::BadModel, "4,097 materials in a model, though the table fits the file"); }
    { FileSpec f = base; f.models[0].count_override = 3000; CHECK(read(build(f), &out) == BchStatus::BadModel, "a material table longer than the file"); }
    { FileSpec f = base; f.table_ptr_override = 0x7FFFFFF0; CHECK(read(build(f), &out) == BchStatus::BadModel, "a material table outside the file"); }
    // a command list that does not fit
    { FileSpec f = base; f.models[0].mats[0].tex_words_delta = 0x100000; CHECK(read(build(f), &out) == BchStatus::BadMaterial, "a texture list longer than the file"); }
    { FileSpec f = base; f.models[0].mats[0].frag_words_delta = 0x100000; CHECK(read(build(f), &out) == BchStatus::BadMaterial, "a fragment list longer than the file"); }
    { FileSpec f = base; f.models[0].mats[0].frag_words_delta = -3; CHECK(read(build(f), &out) == BchStatus::BadMaterial, "a list whose last command runs past its stated length"); }
    // a header whose extra count runs past the list: first word 1, header with 200 extra words, but the list has 4 words
    { FileSpec f = base; f.models[0].mats[0].raw_tex = {1, 0x80 | (200u << 20) | 0x000F0000u, 3, 4}; CHECK(read(build(f), &out) == BchStatus::BadMaterial, "an extra count that runs past the list"); }
    // a list with an odd word count at the end: the last single word is not a command
    { FileSpec f = base; f.models[0].mats[0].raw_tex = {1, 0x000F0080, 5}; CHECK(read(build(f), &out) == BchStatus::Ok, "a stray last word is ignored, as the converter pads"); }
    // pointers
    { FileSpec f = base; f.models[0].mats[0].params_ptr_override = 0x7FFFFFF0; CHECK(read(build(f), &out) == BchStatus::BadMaterial, "a parameter block outside the file"); }
    { FileSpec f = base; f.models[0].mats[0].name_ptr_override = 0x7FFFFFF0; CHECK(read(build(f), &out) == BchStatus::BadMaterial, "a name outside the file"); }
    { FileSpec f = base; f.models[0].mats[0].shader_ptr_override = 0x7FFFFFF0; CHECK(read(build(f), &out) == BchStatus::BadMaterial, "a shader name outside the file"); }
    { FileSpec f = base; f.models[0].mats[0].mapper_ptr_override = 0x7FFFFFF0; CHECK(read(build(f), &out) == BchStatus::BadMaterial, "a sampler block outside the file"); }
    // a name longer than 255 bytes is not a name
    { FileSpec f = base; f.models[0].mats[0].name = std::string(300, 'a'); CHECK(read(build(f), &out) == BchStatus::BadMaterial, "a name of 300 bytes"); }
    { FileSpec f = base; f.models[0].mats[0].name = std::string(255, 'a'); CHECK(read(build(f), &out) == BchStatus::Ok, "a name of 255 bytes"); }
    // the file's limits: 65,536 materials in all. Every model points at one table of 4,096 zero records, put after the file's own bytes.
    { ModelSpec big; big.mats.assign(1, MatSpec()); big.mats[0].params = false; big.count_override = 4096;
      for (int models = 16; models <= 17; models++) {
          FileSpec f; f.models.assign(models, big);
          Bytes probe = build(f);
          const size_t cont = probe[8] | probe[9] << 8 | probe[10] << 16;
          f.table_ptr_override = (uint32_t)(probe.size() - cont);
          Bytes b = build(f); b.resize(b.size() + 4096 * 0x2C + 64, 0);
          if (models == 16) CHECK(read(b, &out) == BchStatus::Ok && out.material_count == 65536, "sixteen models of 4,096 materials: 65,536, the most a file may hold");
          else CHECK(read(b, &out) == BchStatus::BadModel && out.models.empty(), "one more material than that is refused");
      } }
    // the write budget: a million writes in all
    { FileSpec f; ModelSpec big; MatSpec m; m.params = false;
      Cmd c; c.reg = 0x1C8; c.words.assign(256, 7); for (int i = 0; i < 20; i++) m.tex_cmds.push_back(c);   // 5,120 writes
      big.mats.assign(300, m);                                                                              // 1,536,000 writes in all
      f.models = {big};
      CHECK(read(build(f), &out) == BchStatus::BadMaterial, "more than a million register writes in a file is refused"); }
    // every prefix of a valid file, and every byte replaced by 0x00, 0xFF and 0x80: nothing may crash, and a bad file leaves nothing behind
    { Bytes f = build(base); int ok = 0, bad = 0, leaked = 0;
      for (size_t n = 0; n < f.size(); n++) { BchMaterials o; BchStatus s = bch_read_materials(f.data(), n, &o); if (s == BchStatus::Ok) ok++; else { bad++; if (!o.models.empty()) leaked++; } }
      CHECK(bad > 0 && leaked == 0, "every shorter prefix is refused or reads, and a refusal clears the result");
      (void)ok;
      for (size_t i = 0; i < f.size(); i++) for (uint8_t v : {0x00, 0xFF, 0x80}) { Bytes g = f; g[i] = v; BchMaterials o; BchStatus s = read(g, &o); if (s != BchStatus::Ok && !o.models.empty()) leaked++; }
      CHECK(leaked == 0, "damaging any byte never crashes and never leaves a half-read result"); }
    { Bytes tiny(3, 0); BchMaterials o; CHECK(bch_read_materials(tiny.data(), tiny.size(), &o) == BchStatus::TooShort, "three bytes"); }
    { Bytes f = build(base); f[0] = 'X'; BchMaterials o; CHECK(read(f, &o) == BchStatus::NotBch, "not a BCH"); }
    { Bytes f = build(base); f[4] = 6; BchMaterials o; CHECK(read(f, &o) == BchStatus::BadVersion, "version 6 is refused"); }
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"full_material", test_full_material},
        {"registers", test_registers},
        {"defaults", test_defaults},
        {"names", test_light_and_shader_names},
        {"hostile", test_hostile},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("material_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
