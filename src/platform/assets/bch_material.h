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
#include "bch_settings.h"

namespace albw_assets {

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

// The registers' side is SurfaceSettings.
struct Material : SurfaceSettings {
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
