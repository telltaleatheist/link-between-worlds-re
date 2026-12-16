// What a texture file says about each texture inside it: name, format, size, mip count and where the bytes are. The three
// readers (lim, ctpk, bch) all give this; none of them copies or changes the file, and each refuses a file whose numbers
// do not fit inside it. docs/texture-files.md has the formats, their sources and the places the sources disagree.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "../gfx/texture/texture.h"

namespace albw_assets {

struct TextureInfo {
    std::string name;                 // empty when the file keeps none
    albw_gfx::TexFormat format = albw_gfx::TexFormat::RGBA8;
    uint32_t width = 0, height = 0;   // as stored: what albw_gfx::decode takes (multiples of 8)
    uint32_t visible_width = 0, visible_height = 0;   // the part to show (BFLIM; the same as width and height elsewhere)
    uint32_t mips = 1;                // levels in the data, at least 1
    uint64_t offset = 0;              // of level 0, from the start of the file
    uint64_t size = 0;                // of all levels together
    std::vector<uint64_t> level_size; // bytes of each level, level 0 first; they add up to `size`
    // BCH only: the format byte in the texture record (-1 when there is none) and the one in the format register, kept so
    // a disagreement can be counted.
    int record_format = -1, register_format = -1;
};

// The file offset and size of level `level` (0 is the largest); false when the level does not exist.
bool level_span(const TextureInfo& t, uint32_t level, uint64_t* offset, uint64_t* size);

// The dimensions of level `level` as stored: the base side halved `level` times and rounded up to a multiple of 8 (at least 8).
// This is how the levels' sizes are worked out when a file does not state them.
void level_dims(uint32_t width, uint32_t height, uint32_t level, uint32_t* w, uint32_t* h);

// Fills level_size, size and mips from the format and base dimensions; false when a dimension is not valid.
bool compute_levels(TextureInfo* t);

}  // namespace albw_assets
