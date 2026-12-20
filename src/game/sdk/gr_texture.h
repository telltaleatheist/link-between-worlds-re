// The SDK's texture command writers (nn::gr): the GPU command words that configure the texture units from a set of
// units (nn::gr::UnitSet, gr_render_parts.h). The binary has no names; these are ours. Each command is a value word
// then its header word (the register in the low 16 bits, the byte mask 0xF in bits 16 to 19), as the GPU reads them;
// the registers are the PICA200's texture registers (docs/shader.md, "Texture commands").
//
// What a unit's fields configure, as these writers read them: +0x00 the address (bytes; written / 8), +0x04 and +0x06
// the width and height, +0x08 the format (0xC also sets a bit of the parameters), +0x09 and +0x0A the wrap modes
// (t and s), +0x0B the magnification filter, +0x0C the minification filter (3 to 5 set a bit, 0 and 3 leave the LOD
// word 0), +0x10 the LOD bias (a float), +0x14 the minimum LOD, +0x15 the maximum (the mipmap count less 1), +0x16 to
// +0x19 the border color. The set's kind bytes (+0x1C of each unit) say which units are on and, for the first, its
// type (0, 2 and 3 one address, 1 and 4 six: a cube map's faces at +0x20 to +0x34; 5 off).
#ifndef ALBW_GAME_SDK_GR_TEXTURE_H
#define ALBW_GAME_SDK_GR_TEXTURE_H

#include <cstdint>

#include "game/sdk/gr_render_parts.h"

namespace nn {
namespace gr {

// The most words writeTextureCommands writes: 6 for the configuration, 22 for the first unit (with a cube map's six
// addresses), 12 for each of the others.
constexpr uint32_t kTextureCommandWords = 6 + 22 + 12 + 12;

// 0x00563220: the units' configuration (register 0x80) from the kind bytes, after (with `clear`) a write of 0 to
// 0x80 with two more words that clears it first. Returns the end.
uint32_t* writeTextureConfig(const UnitSet& set, uint32_t* out, bool clear);

// 0x005632B0: the first unit's registers (0x81 to 0x85 and 0x8E; with a cube map 0x85 to 0x8A), after its set's
// configuration when `config`. Returns the end.
uint32_t* writeTexture0(const UnitSet::First& unit, uint32_t* out, bool config);

// 0x00563548: the second unit's (0x91 to 0x96).
uint32_t* writeTexture1(const UnitSet::Second& unit, uint32_t* out, bool config);

// 0x00563750: the third unit's (0x99 to 0x9E).
uint32_t* writeTexture2(const UnitSet::Other& unit, uint32_t* out, bool config);

// 0x00563710: the configuration (after its clear when `clear`), then the three units' registers (it falls through
// into 0x00563750 for the third). Returns the end.
uint32_t* writeTextureCommands(const UnitSet& set, uint32_t* out, bool clear);

}  // namespace gr
}  // namespace nn

#endif
