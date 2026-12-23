// What the command lists in a BCH file say, in plain fields: how a material's surface is drawn, what a mesh's vertices are read from and which
// corners a group draws. They come from one reader (bch_lists.h). Values are as the hardware numbers them (docs/materials.md, docs/models.md).
#pragma once
#include <cstdint>
#include <vector>

#include "../gfx/combiner/combiner.h"

namespace albw_assets {

// One register write from a command list: the register, the byte enables of the header (bits 0-3, 0xF writes all four bytes) and the
// word. A header that writes several words in a row gives one entry per word (consecutive headers count up from their register).
struct RegisterWrite {
    uint16_t reg = 0;
    uint8_t mask = 0;
    uint32_t value = 0;
    uint32_t at = 0;   // the word's place in the file
};

// Four numbers with the one they are stored under: a row of the vertex shader's constants, or a fixed attribute's value.
struct NumberedRow {
    uint8_t number = 0;
    float v[4] = {0, 0, 0, 0};
};

// A material's side of it (the final value of each; the defaults are the hardware's reset state as the fields are written below).
struct SurfaceSettings {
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
};

// A mesh's: one attribute, and one buffer the attributes are read from.
struct Attribute {
    uint8_t semantic = 0;       // AttributeSemantic (bch_model.h)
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
struct VertexInputs {
    std::vector<Attribute> attributes;    // in the order of the format register; at most 12; `scale` is 1 in all
    std::vector<VertexBuffer> buffers;    // `available` is 0 in all
    std::vector<NumberedRow> fixed;       // the constants written, by the attribute's place, in their order
    std::vector<NumberedRow> rows;        // the vertex shader's constants written
    bool off_alignment = false;           // an attribute doesn't start at a multiple of its numbers' size, or a gap at one of 4: the hardware moves it there
    bool past_stride = false;             // an attribute does not fit inside its buffer's stride
};

// A group's.
struct IndexList {
    uint32_t offset = 0;        // file offset of the first index
    uint32_t count = 0;
    bool halves = false;        // 16-bit indices, else 8-bit
    uint8_t primitive = 0;      // 0x25E bits 8-9
    uint16_t switches = 0;      // 0x2B0 bits 0-15: the vertex shader's switches that are on
};

}  // namespace albw_assets
