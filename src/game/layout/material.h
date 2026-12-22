// A layout material as the layout build makes it from the file's mat1 block (docs/startup-world.md, "Start-up G-a"):
// its name, two colors and the parts its flags say it has (texture maps, their transforms and coordinate generators,
// alpha test, blend modes, indirect transform, combiner stages, projection maps, font shadow), held in one block from
// the font allocator in the 3DS layout, and the shader kind its maps and stages need. The binary has no type names; the
// names follow NintendoWare's layout library (Material, TexMap), whose shapes these match.
#ifndef ALBW_GAME_LAYOUT_MATERIAL_H
#define ALBW_GAME_LAYOUT_MATERIAL_H

#include <cstdint>

#include "game/layout/pane.h"

namespace albw {
struct Object70B800Matrices;
}

namespace nw {
namespace lyt {

// A texture map (0x20 bytes in the material's block): the texture's handle, size, format and address, and the GPU
// words its wrap, filter and format make. These work on the block's bytes.
namespace texmap {
constexpr uint32_t kSize = 0x20;
void construct(uint8_t* m);                          // 0x00404FBC
void set(uint8_t* m, const TexInfo* info);           // 0x00404F24: nothing when `info` is null
void setWrapMode(uint8_t* m, uint32_t s, uint32_t t);    // 0x00404CC8
void setFilter(uint8_t* m, uint32_t mag, uint32_t min);  // 0x00404F88
void update(uint8_t* m);                             // 0x00404CF0
}  // namespace texmap

// What the material's block holds and has room for (the words at +0x74 and +0x78): bits 0-1 texture maps, 2-3
// transforms, 4-5 coordinate generators, 6-8 combiner stages, 9 alpha test, 10-11 blend modes, 12 indirect transform,
// 13-15 projection maps, 16 font shadow.
struct MaterialCounts {
    uint32_t word = 0;
    uint32_t texMap() const { return word & 3; }
    uint32_t texSRT() const { return word >> 2 & 3; }
    uint32_t texCoordGen() const { return word >> 4 & 3; }
    uint32_t tevStage() const { return word >> 6 & 7; }
    uint32_t alphaCompare() const { return word >> 9 & 1; }
    uint32_t blendMode() const { return word >> 10 & 3; }
    uint32_t indirect() const { return word >> 12 & 1; }
    uint32_t projTexGen() const { return word >> 13 & 7; }
    uint32_t fontShadow() const { return word >> 16 & 1; }
    // Where each part starts in the block, as the original adds them up.
    uint32_t texSRTAt() const { return texMap() * 0x20; }
    uint32_t texCoordGenAt() const { return texSRTAt() + texSRT() * 0x14; }
    uint32_t alphaCompareAt() const { return texCoordGenAt() + texCoordGen() * 8; }
    uint32_t blendModeAt() const { return alphaCompareAt() + alphaCompare() * 8; }
    uint32_t indirectAt() const { return blendModeAt() + blendMode() * 4; }
    uint32_t tevStageAt() const { return indirectAt() + indirect() * 0xC; }
    uint32_t projTexGenAt() const { return tevStageAt() + tevStage() * 4; }
    uint32_t fontShadowAt() const { return projTexGenAt() + projTexGen() * 0x14; }
};

// A material (0xA0 bytes; 0x004066B4, vtable 0x006F0230).
class Material {
public:
    static constexpr uint32_t k3dsSize = 0xA0;
    // 0x004066B4: from the material block `res` of the file whose blocks are `set`.
    Material(ResPtr res, const ResBlockSet& set);
    Material(const Material&) = delete;
    Material& operator=(const Material&) = delete;

    // 0x004060E0: room in the block for the parts given; when there is less, a new block (the old given back, the
    // counts cleared) with the transforms, alpha test, blend modes, indirect transform and font shadow set to their
    // defaults. False when the new block could not be had.
    bool reserveMem(uint32_t texMap, uint32_t texSRT, uint32_t texCoordGen, uint32_t tevStage, uint32_t alphaCompare,
                    uint32_t blendMode, uint32_t indirect, uint32_t projTexGen, uint32_t fontShadow);

    // 0x00568BD8: the constants its texture coordinate generators give the shader, made the first time it is drawn; a
    // projected texture's again each time. `coords`: the picture's sets of coordinates, null when it has none.
    void makeTexCoords(const albw::Object70B800Matrices& info, const TexCoordAry* coords);

    float texRows[6][4];           // +0x04: rows of four, the first texRowCount made
    uint8_t texRowCount = 0;       // +0x64: these six are not written by the constructor; each is made before it is read
    uint8_t texRowBits = 0;        // +0x65: two bits a generator, the first's highest: 1 one row, 2 four corners, 3 projected
    uint8_t texProjected = 0;      // +0x66
    uint8_t texRow[3] = {};        // +0x67: a projected generator's first row; 0x80 for the others
    uint16_t textureKinds = 0;     // +0x6A: two bits a map (its word at +8's 16 and 17), from bit 1
    uint32_t colors[2] = {0, 0xFFFFFFFF};   // +0x6C: black and white (0x003E6760, then 0x00406674)
    MaterialCounts cap;            // +0x74: the room (its bits from 17 kept)
    MaterialCounts used;           // +0x78: what is set (its bits from 17 kept)
    uint8_t* mem = nullptr;        // +0x7C
    uint8_t shaderKind = 0;        // +0x80
    char name[0x1D];               // +0x81: written up to its 0
    uint8_t m9E = 0;               // +0x9E: bit 1 the block's texture-only flag (its 0x800), bit 2 the rows made
    uint32_t nameLength = 0;       // ours
    uint32_t memSize = 0;          // ours: the block's bytes
    // ours: each coordinate generator's projection map, as its index (-1 none); the original keeps its address at the
    // generator's +4.
    int8_t texCoordGenProj[3] = {-1, -1, -1};

private:
    // 0x003FF2A8: two rows projecting texture map `map` on the pane from generator `projection`'s settings.
    void projectTexture(float out[2][4], const albw::Object70B800Matrices& info, uint32_t map, uint8_t kind,
                        uint32_t projection) const;
    void init();   // 0x00406674
};

}  // namespace lyt
}  // namespace nw

#endif
