// The geometry of a BCH file (nw::h3d), read as it is on disk: each model's bones, meshes, vertex layouts, index buffers, bone palettes
// and shader programs. Vertex and index data are not copied: a mesh holds file offsets and the accessors below decode one value at a
// time from the file's bytes (which the caller keeps alive). Nothing draws. The layout, its sources and the evidence are in
// docs/models.md.
//
// Hostile-safe like bch_material: every offset, count and length is checked against the file, counts are capped, and a file that
// breaks a check is refused whole. What is not an error but is wrong is flagged on the mesh: indices that point past the vertex
// data (the accessors refuse those vertices, nothing is read past the buffer), attributes that do not fit their stride.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "bch.h"

namespace albw_assets {

// The vertex shader's input registers, which is what the converter's attribute table maps each stored attribute to.
enum AttributeSemantic : uint8_t {
    kAttrPosition = 0, kAttrNormal = 1, kAttrTangent = 2, kAttrColor = 3, kAttrTexcoord0 = 4, kAttrTexcoord1 = 5, kAttrTexcoord2 = 6,
    kAttrBoneIndex = 7, kAttrBoneWeight = 8, kAttrUser0 = 9,
    kAttrSemanticCount = 16
};
// The GPU's component types (the format register's two low bits per attribute).
enum AttributeType : uint8_t { kTypeS8 = 0, kTypeU8 = 1, kTypeS16 = 2, kTypeF32 = 3 };
enum SkinningMode : uint8_t { kSkinNone = 0, kSkinSmooth = 1, kSkinRigid = 2 };   // the stored byte of a sub-mesh (and 2 for a culling-list entry bound to one bone)
enum PrimitiveMode : uint8_t { kPrimTriangles = 0, kPrimStrip = 1, kPrimFan = 2, kPrimGeometry = 3 };

struct Attribute {
    uint8_t semantic = 0;       // AttributeSemantic
    uint8_t type = 0;           // AttributeType
    uint8_t components = 0;     // 1 to 4
    bool fixed = false;         // a constant: the value is in fixed_value and the buffer has nothing for it
    uint8_t buffer = 0;         // which vertex buffer (not meaningful for a fixed attribute)
    bool in_buffer = false;     // false when no buffer lists it and it is not fixed (it reads as zero)
    uint16_t offset = 0;        // byte offset inside a vertex of its buffer
    float scale = 1;            // the vertex shader's scale constant for this semantic (1 when the mesh sets none)
    float fixed_value[4] = {0, 0, 0, 1};
};

struct VertexBuffer {
    uint32_t offset = 0;        // file offset of vertex 0
    uint32_t stride = 0;        // bytes per vertex
    uint32_t available = 0;     // bytes from `offset` to the end of the section the data lies in
};

struct SubMesh {
    uint8_t skinning = 0;       // SkinningMode
    uint8_t primitive = 0;      // PrimitiveMode (register 0x25E bits 8-9)
    bool index_16bit = false;
    uint16_t bone_count = 0;    // entries of `bones` in use (at most 20)
    uint16_t bones[20] = {};    // the palette: a vertex's bone index -> the skeleton's bone
    uint32_t index_count = 0;
    uint32_t index_offset = 0;  // file offset of the first index
    uint32_t max_index = 0;     // the largest index in the buffer (0 when empty)
};

struct Mesh {
    uint16_t material = 0;      // index into the model's materials
    uint8_t flags = 0, priority = 0, layer = 0;   // layer: 0 opaque, 1 translucent, 2 subtractive, 3 additive (from the model's layer ranges)
    uint16_t node = 0;          // the visibility node
    float center[3] = {0, 0, 0};
    float position_offset[4] = {0, 0, 0, 0};   // vertex shader constant c6
    std::vector<Attribute> attributes;         // in the order of the format register; at most 12
    std::vector<VertexBuffer> buffers;
    std::vector<SubMesh> submeshes;
    uint32_t vertex_count = 0;  // the largest index plus one over all sub-meshes, cut to what the buffers hold
    bool indices_past_buffer = false;          // an index points beyond the vertex data
    bool attribute_past_stride = false;        // an attribute does not fit inside its buffer's stride
    bool material_out_of_range = false;        // `material` names no material of the model
    std::vector<uint16_t> unmapped;            // registers the mesh and sub-mesh command lists write that nothing here takes, sorted
};

struct Bone {
    uint32_t flags = 0;
    int16_t parent = -1;
    float scale[3] = {1, 1, 1}, rotation[3] = {0, 0, 0}, translation[3] = {0, 0, 0};   // rotation: euler angles, radians
    float inverse_bind[12] = {};                                                          // 3x4 row-major
    std::string name;
};

struct Model {
    std::string name;
    float world[12] = {};       // the model's transform, 3x4 row-major
    uint32_t material_count = 0;
    std::vector<Mesh> meshes;
    std::vector<Bone> bones;
};

// A shader of a file's shader section. In the dump one file lists all the programs, each named as a material names it
// ("2@DefaultShader-rs-nl"); the model files list none. The binary is not read, only located.
struct ShaderProgram {
    std::string name;
    uint16_t program_index = 0;
    uint32_t binary_offset = 0, binary_size = 0;
};

struct BchModels {
    uint8_t version = 0;
    std::vector<Model> models;
    std::vector<ShaderProgram> shaders;
};

// Reads every model and the shader list. `out` is cleared on any refusal. Limits: 4,096 models, 65,536 meshes and 4,096 bones per
// model, 4,096 sub-meshes per mesh, 4,096 shaders, 16 million vertices or indices per sub-mesh.
BchStatus bch_read_models(const uint8_t* data, size_t n, BchModels* out);

// Vertex `vertex` of `mesh`'s attribute `a` as four floats, scaled as the GPU's shader scales it (missing components 0, w 1 for a
// buffer attribute with fewer than four components). False, with `out` zeroed, when the vertex is not inside the vertex data.
// A fixed attribute returns its constant.
bool read_vertex_attribute(const uint8_t* file, size_t file_size, const Mesh& mesh, const Attribute& a, uint32_t vertex, float out[4]);
// Index `i` of a sub-mesh; false when i is past the count or the index bytes lie outside the file.
bool read_index(const uint8_t* file, size_t file_size, const SubMesh& s, uint32_t i, uint32_t* out);
// The program whose name equals a material's shader name (`ref`), from the list of the file that holds the shaders. Null when none.
const ShaderProgram* find_shader_program(const BchModels& models, const std::string& material_shader_ref);

}  // namespace albw_assets
