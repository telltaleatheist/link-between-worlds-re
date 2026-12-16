// BCH (nw::h3d) files, read as they are on disk: nothing is changed and nothing is copied. The file's pointers are stored as
// offsets inside their sections, plus a relocation table that the game's loader applies in place (USA 003FCCF8 and 003FC8DC);
// here the table is only looked up, so each pointer is worked out when it is read and the file stays as it is.
// This reads the header, the section table and the texture list. Models, materials and shaders are not read. The layout and
// its sources are in docs/texture-files.md.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "texture_info.h"

namespace albw_assets {

enum class BchStatus {
    Ok,
    TooShort,
    NotBch,
    BadVersion,       // a backward-compatibility byte other than 0x20 or 0x21
    BadHeader,        // a section that runs past the file, or a length that is not a whole number of words
    BadRelocation,    // a relocation entry that points outside its section
    BadContents,      // a content table or a count that does not fit the file
    BadTexture,       // a texture record, its command words or its data span do not fit
    BadModel,         // a model record, or its material table, does not fit (bch_read_materials)
    BadMaterial,      // a material record, its parameter block, a command list or a name does not fit (bch_read_materials)
    BadMesh,          // a mesh or sub-mesh record, a command list, a vertex or index buffer does not fit (bch_read_models)
    BadSkeleton,      // a bone table does not fit, a parent is out of range, or the parents loop (bch_read_models)
    BadAnimation,     // an animation header, element table or element does not fit (bch_read_animations)
};
const char* bch_status_text(BchStatus s);

struct BchInfo {
    uint8_t version = 0;            // the backward-compatibility byte (byte 4)
    uint8_t forward = 0;            // byte 5
    uint16_t converter = 0;         // bytes 6 and 7
    uint16_t flags = 0;             // the header's flag word (byte 0x40 on 0x21): bit 1 is set once the game has relocated the file
    uint16_t address_count = 0;     // the header's count of address entries (0x42 on 0x21)
    uint32_t relocations = 0;       // entries in the relocation table
    uint32_t cut_sections = 0;      // sections whose stated length ran past the end of the file and was cut to it
    uint32_t counts[15] = {0};      // objects per content section: models, materials, shaders, textures, LUTs, lights, cameras, fogs, ...
    std::vector<TextureInfo> textures;
};

// Reads the header and the textures. `out` is cleared on any refusal.
BchStatus bch_read(const uint8_t* data, size_t n, BchInfo* out);

// The header's layout, for a caller that only wants the version byte (false when it is not a BCH at all).
bool bch_is(const uint8_t* data, size_t n);

}  // namespace albw_assets
