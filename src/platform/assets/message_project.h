// The game's message project file (docs/messages.md, "Colors"): "World/Message/CTRJack.msbp" inside the region's boot archive, a "MsgPrjBn" file whose
// CLR1 section is the list of colors a message's color tag (group 0, type 3) picks from by number. The game loads it with its message library
// (the section names are at 0x0011EFF4, the color getter is 0x0011E7CC and the loop that copies every color into the game's own table is 0x00490724,
// its path string at 0x0069E948 with "World/Message" after it). Pure: bytes in, colors out.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace albw_assets {

struct MsgColor { uint8_t r = 0, g = 0, b = 0, a = 255; };

// Reads the CLR1 section: u32 count, then count colors of four bytes (red, green, blue, alpha, in that order). False with *why when the file is not a
// well-formed project file, has no CLR1, or a size does not fit; *out is then empty. Every size is checked before it is used.
bool msbp_read_colors(const uint8_t* data, size_t size, std::vector<MsgColor>* out, std::string* why);

}  // namespace albw_assets
