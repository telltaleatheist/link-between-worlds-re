// BFLIM (and BCLIM) layout images: the texture's bytes first, then a footer, so there is no magic at the start of the
// file. The footer is a FLIM header and an imag block; this reads it the way the game's loader does (USA 003FD738).
#pragma once
#include <cstddef>
#include <cstdint>

#include "texture_info.h"

namespace albw_assets {

enum class LimStatus {
    Ok,
    TooShort,        // under the 0x28 bytes of a footer
    NoFooter,        // no FLIM header where the data size says it is
    BadHeader,       // byte-order mark, version or sizes the game's loader would refuse
    NoImag,          // the blocks do not include an imag block, or one runs past the file
    BadFormat,       // a format code that is not one of the codes below
    BadDimensions,   // width or height 0, or one the hardware cannot hold
    BadSize,         // the data size is not the texture's size, or the data runs past the footer
};
const char* lim_status_text(LimStatus s);

// The FLIM format codes (the game's table at USA 006A8864): 0 L8, 1 A8, 2 LA4, 3 LA8, 4 HILO8, 5 RGB565, 6 RGB8, 7 RGBA5551,
// 8 RGBA4, 9 RGBA8, 10 ETC1, 11 ETC1A4, 0x12 L4, 0x13 A4. False for the codes the table leaves empty (12 to 17, over 0x13).
bool lim_format(int code, albw_gfx::TexFormat* out);

// Reads the footer. `info` is cleared on any refusal. The data starts at offset 0; `flags` is the imag block's flag byte.
LimStatus lim_read(const uint8_t* data, size_t n, TextureInfo* info, uint8_t* flags = nullptr);

}  // namespace albw_assets
