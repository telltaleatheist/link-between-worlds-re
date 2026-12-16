// The materials of a BCH file (nw::h3d), read as they are on disk: how each surface is colored, blended, tested and sampled.
// A material is a record in a model, a parameter block, a texture-sampler block and two command lists of GPU register writes; the
// register writes are kept in the order they come and also folded into the final register values, from which the fields below
// are taken. Nothing here draws. The layout, its sources and the evidence are in docs/materials.md.
//
// Hostile-safe: every offset, count and length is checked against the file before it is read, counts are capped, and a file that
// breaks a check is refused as a whole with the status that says which kind of thing broke. A register the reader does not
// map is kept in `writes` and listed in `unmapped`, never dropped.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "bch.h"
#include "combiner.h"

namespace albw_assets {

// One register write from a command list: the register, the byte enables of the header (bits 0-3, 0xF writes all four bytes) and the
// word. A header that writes several words in a row gives one entry per word (consecutive headers count up from their register).
struct RegisterWrite {
    uint16_t reg = 0;
    uint8_t mask = 0;
    uint32_t value = 0;
};

// A texture unit's sampler. In a 0x21 file it comes from the material's sampler block (16 bytes per unit); in a 0x20 file from the
// same block stored inside the record. The values are as stored.
struct MaterialSampler {
    uint8_t flags = 0;       // the block's first byte (not worked out)
    uint8_t wrap_s = 0, wrap_t = 0;
    uint8_t mag_filter = 0;  // 0 nearest, 1 linear
    uint32_t min_filter = 0;
    float lod_bias = 0;
    uint32_t border = 0;     // the border color word, as stored
};

// One texture unit's coordinate source and transform, from the parameter block (24 bytes per unit).
struct MaterialTexCoord {
    uint8_t flags = 0, transform_type = 0, mapping = 0, reference_camera = 0;
    float scale[2] = {0, 0};
    float rotation = 0;
    float translation[2] = {0, 0};
};

// The color words of a material, in the order the parameter block stores them.
enum MaterialColor : int {
    kColorEmission = 0, kColorAmbient, kColorDiffuse, kColorSpecular0, kColorSpecular1,
    kColorConstant0, kColorConstant1, kColorConstant2, kColorConstant3, kColorConstant4, kColorConstant5,
    kColorBlend,
    kMaterialColorCount
};

// The game's six lighting-table samplers, in the order the light code (0x00565A10) walks them: its table of select values at 0x006A851C gives
// 0x000, 0x100, 0x300, 0x600, 0x500, 0x400, which are the tables D0, D1, Fresnel, reflection R, G and B.
enum LightingSampler : int { kSamplerD0 = 0, kSamplerD1, kSamplerFresnel, kSamplerReflectR, kSamplerReflectG, kSamplerReflectB, kLightingSamplers };

struct Material;
// The name of the lookup table a sampler is linked to: slot 6 + sampler of the names (the parameter block's +0xEC to +0x100; the link by name is
// from albw-native's loader, not read in our binary). Empty when the material has none or `sampler` is out of range.
const std::string& lighting_table_name(const Material& m, int sampler);

struct Material {
    std::string name;
    std::string shader_ref;            // e.g. "2@DefaultShader-rs-nl"
    std::string texture_name[3];       // by texture unit; empty when the unit has none
    std::string lut_name[12];          // fragment-lighting table slots by name, parameter block +0xD4 to +0x100 (empty when unset); slots 6 to 11 are the six samplers, lighting_table_name
    MaterialSampler sampler[3];
    MaterialTexCoord texcoord[3];
    bool has_params = false;           // false when the record's parameter-block pointer is zero (then everything from it is default)
    uint16_t light_set = 0, fog = 0;
    uint32_t color[kMaterialColorCount] = {0};
    float color_scale = 0;

    // The lighting side of the parameter block (docs/materials.md): byte 6 holds flags the light environment takes (bit 0: the three
    // reflection tables), bytes 0xA4 to 0xA7 the bump texture and shadow bytes, and 0xA8, 0xB0 and 0xB8 the values of the table
    // absolute-input, input and scale registers (0x1D0, 0x1D1, 0x1D2; each is stored with its register header after it). 0xC4 is a
    // float, the depth offset the material asks for.
    uint8_t light_flags = 0;
    uint8_t light_bytes[4] = {0, 0, 0, 0};
    uint32_t light_table_words[3] = {0, 0, 0};
    float depth_offset = 0;

    // From the registers (the final value of each; the defaults are the hardware's reset state as the fields are written below).
    uint8_t texture_enable = 0;        // register 0x80 bits 0-2
    bool texture2_uses_coord1 = false; // 0x80 bit 13
    uint32_t border_register[3] = {0, 0, 0};   // 0x81, 0x91, 0x99
    uint32_t texture_param[3] = {0, 0, 0};     // 0x83, 0x93, 0x9B
    bool texture_param_seen[3] = {false, false, false};
    uint8_t cull = 2;                  // 0x40 bits 0-1: 0 none, 1 culls counter-clockwise fronts, 2 culls backs (the default)
    bool fragment_lighting = false;    // 0x8F bit 0
    albw_gfx::CombinerConfig combiner;                     // from_registers of the words below
    uint32_t combiner_words[6][5] = {};
    uint32_t combiner_buffer_register = 0;   // 0xE0
    uint32_t combiner_color_register = 0;    // 0xFD
    bool blend_enable = false;         // 0x100 bit 8
    uint8_t blend_equation_rgb = 0, blend_equation_alpha = 0;                  // 0x101 bits 0-2, 8-10: 0 add, 1 subtract, 2 reverse subtract, 3 min, 4 max
    uint8_t blend_src_rgb = 0, blend_dst_rgb = 0, blend_src_alpha = 0, blend_dst_alpha = 0;  // 0x101 bits 16-19, 20-23, 24-27, 28-31
    uint8_t logic_op = 0;              // 0x102 bits 0-3
    uint32_t blend_color = 0;          // 0x103
    // Texture unit registers (unit 0: 0x82 size, 0x84 LOD, 0x85 address, 0x8E format; unit 1: 0x92, 0x94, 0x95, 0x96; unit 2: 0x9A, 0x9C,
    // 0x9D, 0x9E). The size word holds the height in bits 0-10 and the width in 16-26.
    uint32_t unit_size[3] = {0, 0, 0}, unit_lod[3] = {0, 0, 0}, unit_address[3] = {0, 0, 0}, unit_format[3] = {0, 0, 0};
    // The framebuffer access registers 0x112 to 0x115 (color read, color write, depth/stencil read, depth/stencil write; byte 0 only).
    uint8_t framebuffer_access[4] = {0, 0, 0, 0};
    bool alpha_test = false;           // 0x104 bit 0
    uint8_t alpha_func = 0, alpha_ref = 0;   // bits 4-6, 8-15
    bool stencil_test = false;         // 0x105 bit 0
    uint8_t stencil_func = 0, stencil_write_mask = 0, stencil_ref = 0, stencil_mask = 0;   // bits 4-6, 8-15, 16-23, 24-31
    uint8_t stencil_fail = 0, stencil_zfail = 0, stencil_zpass = 0;          // 0x106 bits 0-2, 4-6, 8-10
    bool depth_test = true;            // 0x107 bit 0
    uint8_t depth_func = 4;            // bits 4-6 (the default 4 is "less")
    uint8_t color_write_mask = 0xF;    // bits 8-11
    bool depth_write = true;           // bit 12

    std::vector<RegisterWrite> writes;       // every write of both command lists, in order (texture list first, then the fragment list)
    std::vector<std::pair<uint16_t, uint32_t>> final_registers;   // the folded values, sorted by register
    std::vector<uint16_t> unmapped;          // registers written that no field above takes, sorted, each once
    uint32_t partial_writes = 0;             // writes whose byte enables were not 0xF

    // The folded value of a register (false when it was never written).
    bool get_register(uint16_t reg, uint32_t* value) const;
    // Which stage of the combiner, if any, takes `source` (a TevSource) as a color or alpha source.
    bool combiner_uses_source(uint8_t source) const;
};

struct ModelMaterials {
    std::string name;
    std::vector<Material> materials;
};

struct BchMaterials {
    uint8_t version = 0;
    std::vector<ModelMaterials> models;
    uint32_t material_count = 0;
};

// Reads every material of every model. `out` is cleared on any refusal. Limits: 4,096 models, 4,096 materials per model, 65,536
// materials in a file, 1,048,576 register writes per file.
BchStatus bch_read_materials(const uint8_t* data, size_t n, BchMaterials* out);

// True for the registers a Material takes a field from (the fixed set the reader maps); everything else a command list writes is
// listed in `unmapped`. 0x2C0 to 0x2C8, the vertex shader's constant writes, count as mapped (kept in `writes`, not decoded).
bool material_register_is_mapped(uint16_t reg);

}  // namespace albw_assets
