#include "bch_material.h"

#include <algorithm>
#include <cstring>

#include "bch_lists.h"
#include "../ctr/le_bytes.h"

namespace albw_assets {
namespace {
using albw_ctr::le32;
using albw_ctr::le16;
float lef(const uint8_t* p) { uint32_t u = le32(p); float f; memcpy(&f, &u, 4); return f; }

const uint32_t kMaxModels = 4096, kMaxMaterialsPerModel = 4096, kMaxMaterials = 65536, kMaxWrites = 1u << 20;

// The folded register values and the fields taken from them.
void fold_writes(Material* m) {
    for (const RegisterWrite& w : m->writes) {
        if (w.mask != 0xF) m->partial_writes++;
        if (!material_register_is_mapped(w.reg) && !std::binary_search(m->unmapped.begin(), m->unmapped.end(), w.reg))
            m->unmapped.insert(std::upper_bound(m->unmapped.begin(), m->unmapped.end(), w.reg), w.reg);
    }
    m->final_registers = fold(m->writes);
    take_surface(m->final_registers, m);
}

void sampler_from_block(const uint8_t* p, MaterialSampler* s) {
    s->flags = p[0];
    s->wrap_s = p[1];
    s->wrap_t = p[2];
    s->mag_filter = p[3];
    s->min_filter = le32(p + 4);
    s->lod_bias = lef(p + 8);
    s->border = le32(p + 12);
}

bool read_name(const BchView& v, uint32_t ptr, std::string* out) {
    out->clear();
    if (ptr == 0) return true;
    return v.cstr(ptr, out);
}

BchStatus read_material(const BchView& v, uint32_t rec, uint32_t* budget, Material* m) {
    const bool v21 = v.data()[4] >= 0x21;
    const uint32_t size = v21 ? 0x2C : 0x58;
    if (!v.has(rec, size)) return BchStatus::BadMaterial;
    const uint8_t* p = v.data() + rec;
    const uint32_t names = v21 ? 0x1C : 0x48;
    for (int k = 0; k < 3; k++) if (!read_name(v, v.word(rec + names + 4 * k), &m->texture_name[k])) return BchStatus::BadMaterial;
    if (!read_name(v, v.word(rec + names + 12), &m->name)) return BchStatus::BadMaterial;
    // The sampler block: a pointer in a 0x21 record, inline at +0x18 in a 0x20 one; 16 bytes per unit.
    uint32_t mapper = rec + 0x18;
    if (v21) {
        mapper = v.word(rec + 0x18);
        if (mapper != 0 && !v.has(mapper, 0x30)) return BchStatus::BadMaterial;
    }
    if (!read_commands(v, v.word(rec + 0x10), le32(p + 0x14), false, budget, &m->writes)) return BchStatus::BadMaterial;
    const uint32_t params = v.word(rec);
    if (params != 0) {
        if (!v.has(params, 0x10C)) return BchStatus::BadMaterial;
        const uint8_t* pp = v.data() + params;
        m->has_params = true;
        for (int k = 0; k < 3; k++) {
            const uint8_t* t = pp + 0x0C + 24 * k;
            MaterialTexCoord& c = m->texcoord[k];
            c.flags = t[0]; c.transform_type = t[1]; c.mapping = t[2]; c.reference_camera = t[3];
            c.scale[0] = lef(t + 4); c.scale[1] = lef(t + 8); c.rotation = lef(t + 12);
            c.translation[0] = lef(t + 16); c.translation[1] = lef(t + 20);
        }
        m->light_flags = pp[6];
        for (int k = 0; k < 4; k++) m->light_bytes[k] = pp[0xA4 + k];
        m->light_table_words[0] = le32(pp + 0xA8); m->light_table_words[1] = le32(pp + 0xB0); m->light_table_words[2] = le32(pp + 0xB8);
        m->depth_offset = lef(pp + 0xC4);
        m->light_set = (uint16_t)le16(pp + 0x54);
        m->fog = (uint16_t)le16(pp + 0x56);
        for (int k = 0; k < kMaterialColorCount; k++) m->color[k] = le32(pp + 0x58 + 4 * k);
        m->color_scale = lef(pp + 0x88);
        for (int k = 0; k < 12; k++) if (!read_name(v, v.word(params + 0xD4 + 4 * k), &m->lut_name[k])) return BchStatus::BadMaterial;
        if (!read_name(v, v.word(params + 0x104), &m->shader_ref)) return BchStatus::BadMaterial;
        if (!read_commands(v, v.word(params + 0xC8), le32(pp + 0xCC), false, budget, &m->writes)) return BchStatus::BadMaterial;
    }
    fold_writes(m);
    for (int k = 0; k < 3; k++) {
        MaterialSampler* s = &m->sampler[k];
        if (mapper != 0) {
            sampler_from_block(v.data() + mapper + 16 * k, s);
        } else {
            // No sampler block: the sampler comes from the texture registers (0x83 parameter word, 0x81 border).
            const uint32_t t = m->texture_param[k];
            s->mag_filter = (t >> 1) & 1;
            s->min_filter = (t >> 2) & 1 ? 3 : 0;
            s->wrap_t = (t >> 8) & 7;
            s->wrap_s = (t >> 12) & 7;
            s->border = m->border_register[k];
        }
    }
    return BchStatus::Ok;
}
}  // namespace

bool material_register_is_mapped(uint16_t reg) {
    switch (reg) {
    case 0x40: case 0x80: case 0x81: case 0x83: case 0x8F: case 0x91: case 0x93: case 0x99: case 0x9B:
    case 0x00: case 0x82: case 0x84: case 0x85: case 0x8E: case 0x92: case 0x94: case 0x95: case 0x96: case 0x9A: case 0x9C: case 0x9D: case 0x9E:
    case 0x110: case 0x111: case 0x112: case 0x113: case 0x114: case 0x115: case 0x23D:
    case 0xE0: case 0xFD: case 0x100: case 0x101: case 0x102: case 0x103: case 0x104: case 0x105: case 0x106: case 0x107:
        return true;
    }
    for (const int stage : {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8}) if (reg >= stage && reg <= stage + 4) return true;
    return reg >= 0x2C0 && reg <= 0x2C8;
}

bool Material::get_register(uint16_t reg, uint32_t* value) const {
    auto it = std::lower_bound(final_registers.begin(), final_registers.end(), reg, [](const std::pair<uint16_t, uint32_t>& a, uint16_t r) { return a.first < r; });
    if (it == final_registers.end() || it->first != reg) return false;
    *value = it->second;
    return true;
}

bool Material::combiner_uses_source(uint8_t source) const {
    for (const albw_gfx::TevStage& s : combiner.stage)
        for (int k = 0; k < 3; k++) if (s.color_source[k] == source || s.alpha_source[k] == source) return true;
    return false;
}

BchStatus bch_read_materials(const uint8_t* d, size_t n, BchMaterials* out) {
    *out = BchMaterials();
    BchView v;
    BchInfo info;
    BchStatus st = v.open(d, n, &info);
    if (st != BchStatus::Ok) return st;
    if (!v.has(v.cont(), 15 * 12) || v.cont_length() < 15 * 12) return BchStatus::BadContents;
    const uint32_t count = le32(d + v.cont() + 4);
    const uint32_t table = v.word(v.cont());
    if (count > kMaxModels || (count && !v.has(table, (uint64_t)count * 4))) return BchStatus::BadContents;
    BchMaterials res;
    res.version = info.version;
    const uint32_t rec_size = info.version >= 0x21 ? 0x2C : 0x58;
    uint32_t budget = kMaxWrites;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t mo = v.word(table + (uint64_t)i * 4);
        if (!v.has(mo, 0x98)) return BchStatus::BadModel;
        ModelMaterials mm;
        if (!read_name(v, v.word(mo + 0x84), &mm.name)) return BchStatus::BadModel;
        const uint32_t mt = v.word(mo + 0x34), mn = le32(d + mo + 0x38);
        if (mn > kMaxMaterialsPerModel || res.material_count + mn > kMaxMaterials || (mn && !v.has(mt, (uint64_t)mn * rec_size))) return BchStatus::BadModel;
        mm.materials.resize(mn);
        for (uint32_t k = 0; k < mn; k++) {
            st = read_material(v, mt + k * rec_size, &budget, &mm.materials[k]);
            if (st != BchStatus::Ok) return st;
        }
        res.material_count += mn;
        res.models.push_back(std::move(mm));
    }
    *out = std::move(res);
    return BchStatus::Ok;
}

const std::string& lighting_table_name(const Material& m, int sampler) {
    static const std::string none;
    return (sampler >= 0 && sampler < kLightingSamplers) ? m.lut_name[6 + sampler] : none;
}

}  // namespace albw_assets
