// The one reader of the command lists a BCH file holds: written by the tool that made the file, they are the only place where it keeps most of
// what is said of a material's surface and all of a mesh's vertices and corners. They are read as the file is, into plain settings
// (bch_settings.h), once. Only the readers of this folder and what tells a file's lists to the draw record include this (tools/merge_check.py,
// "file-lists"); what the game itself writes as it draws is never read back (docs/draw-record.md, "The lists in the model files").
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bch_settings.h"
#include "bch_view.h"

namespace albw_assets {

// A list's writes in their order: pairs of {first word, header}, then the header's further words, padded to an even count; the file's
// relocations are done. False when the list does not fit the file or runs over its own length. `budget`, when given, is how many writes are still
// allowed. A single word left over at the end is passed over, or with `whole` refused.
bool read_commands(const BchView& v, uint32_t off, uint32_t words, bool whole, uint32_t* budget, std::vector<RegisterWrite>* out);

// The registers' values in the end, sorted by register: a write changes only the bytes its enables name, one with none changes nothing.
using FoldedRegisters = std::vector<std::pair<uint16_t, uint32_t>>;
FoldedRegisters fold(const std::vector<RegisterWrite>& writes);

void take_surface(const FoldedRegisters& regs, SurfaceSettings* out);
void take_inputs(const std::vector<RegisterWrite>& writes, VertexInputs* out);
void take_indices(const std::vector<RegisterWrite>& writes, IndexList* out);

// ---- Every list of a file ----------------------------------------------------------------------------------------------------------------

// A place in the data (`ext` false) or its extension, whose addresses the loader decides.
struct InData {
    bool ext = false;
    uint32_t offset = 0;
};
struct FileList {
    uint32_t at = 0;                    // in the file's commands
    const char* not_known = nullptr;    // why it is not taken: it has a register, a value or a form these lists aren't known to have
};
struct SurfaceList : FileList {
    SurfaceSettings settings;
    bool has_logic_op = false, has_blend_color = false;   // the rest is in every list
    std::vector<NumberedRow> rows;
};
// A material's list of textures. It has how each is read and no texture: the game writes one with them over it once it has found them by name
// (0x003FC460), and this is what stays when it finds none.
struct TexturesList : FileList {
    struct Unit {
        uint8_t kind = 0, s = 0, t = 0;   // the hardware's numbers
        albw_gfx::TexFormat format = albw_gfx::TexFormat::RGBA8;
    };
    bool on[3] = {false, false, false}, second_place_for_third = false;
    std::vector<Unit> units;   // three, or none where the list says nothing of them
};
// One of the three lists a texture has, one for each unit it can be put in: what the game calls when an animation changes the texture alone.
struct TextureList : FileList {
    uint8_t unit = 0;
    uint16_t width = 0, height = 0;
    uint8_t last_level = 0;
    albw_gfx::TexFormat format = albw_gfx::TexFormat::RGBA8;
    InData image;
};
struct InputsList : FileList {
    VertexInputs inputs;    // one buffer
    InData vertices;        // where it is
};
// What closes a mesh: its buffer let go, and some constants set back. `fixed` are the inputs left as constants.
struct InputsEndList : FileList {
    std::vector<uint8_t> still_fixed;   // semantics
    std::vector<NumberedRow> values;    // by semantic
};
struct IndicesList : FileList {
    IndexList draw;
    InData indices;
};
struct LightTableList : FileList {
    struct Step { int16_t value = 0, to_next = 0; };
    std::vector<Step> steps;   // 256
};

struct BchLists {
    std::vector<SurfaceList> surfaces;
    std::vector<TexturesList> textures;
    std::vector<InputsList> inputs;
    std::vector<InputsEndList> ends;
    std::vector<IndicesList> indices;
    std::vector<LightTableList> light_tables;
    std::vector<TextureList> units;
};

// The lists of every material, mesh, group, lighting table and texture of a version 0x21 file, each place once. False, with `out` cleared, for another
// version or a file whose tables don't fit it.
bool bch_read_lists(const uint8_t* data, size_t n, BchLists* out);

}  // namespace albw_assets
