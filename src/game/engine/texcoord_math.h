// The texture coordinate matrices the game writes into the vertex shader's uniforms (0x003FA8AC): for each of the three texture units, a 4 x 4
// matrix from the material's scale, rotation and translation, of which the first three rows (two for unit 2) become the registers TexMtx0 to
// TexMtx2. The block this works on is the game's: the uniform rows from the start (TexMtx0 rows 0 to 2, TexMtx1 rows 3 to 5, TexMtx2 rows 6 and 7, then
// TexTran at +0x80) and, from +0x94, the three units' 24-byte records (flags, transform type, mapping, camera reference, scale x and y, rotation,
// translation x and y; the same as the material's MaterialTexCoord). Only the mappings that need nothing else are here: 0, 2 and any above 5
// (texcoord_update says no to 1, 3, 4 and 5, which need a camera; the whole routine is makeTextureMatrices, game/graphics/mesh_uniforms.cpp).
#ifndef ALBW_GAME_ENGINE_TEXCOORD_MATH_H
#define ALBW_GAME_ENGINE_TEXCOORD_MATH_H

#include <cstdint>

namespace albw {

constexpr unsigned kTexBlockSize = 0xDC;

// The matrix for one unit's record, 16 floats row by row (0x003FA95C to 0x003FABE0): transform type 0, 1 and 2 are three ways to apply scale, rotation
// (radians, taken to the game's sine table as radians times 256 / (2 pi), the 40.7437 at 0x003FAC10) and translation
// about the texture's center; any other type is the identity.
void texcoord_matrix(const uint8_t record[24], float m[16]);

// 0x003FA8AC for the mappings above: builds each unit that is marked (its flag byte's bit 0) or whose bit in `dirty` is set, clears the mark, and
// writes its rows. `mode` (0 to 5) picks which rows a unit uploads (the table at 0x006A854E). Returns false, touching nothing, when a unit needs a
// mapping this does not cover; otherwise true. *built is the original's return value: set when some unit built uploaded at least one part.
bool texcoord_update(uint8_t block[kTexBlockSize], uint16_t dirty, uint8_t mode, bool* built);

}  // namespace albw

#endif
