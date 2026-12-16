// CTPK texture packs (the 3DS's CTR texture package): a header, one 0x20-byte record per texture, a table of level sizes, the
// names, and the texture data in one section. Layout: docs/texture-files.md.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "texture_info.h"

namespace albw_assets {

enum class CtpkStatus {
    Ok,
    TooShort,
    NotCtpk,
    BadHeader,      // a version, count or section offset that cannot be right or runs past the file
    BadRecord,      // a record's name, format, dimensions or level count is not valid
    BadSpan,        // a texture's data, or its stated level sizes, do not fit the file or each other
};
const char* ctpk_status_text(CtpkStatus s);

// Reads every texture. `out` is cleared on any refusal. A pack of no textures is refused (BadHeader).
CtpkStatus ctpk_read(const uint8_t* data, size_t n, std::vector<TextureInfo>* out);

}  // namespace albw_assets
