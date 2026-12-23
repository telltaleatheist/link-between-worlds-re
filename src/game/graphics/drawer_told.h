// What the game's drawers tell our renderer beside the words they write (docs/draw-record.md): a combiner stage, a texture's sampling, a
// shader's rows and whose mesh is drawn, in plain settings.
#ifndef ALBW_GAME_GRAPHICS_DRAWER_TOLD_H
#define ALBW_GAME_GRAPHICS_DRAWER_TOLD_H

#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

#include "platform/gfx/record/draw_record.h"

namespace albw {
namespace drawer_told {

using namespace albw_gfx;
using namespace albw_gfx::record;

constexpr Rgba kWhite = {255, 255, 255, 255}, kClear = {0, 0, 0, 0};

// A combiner stage, every part of it. The operands are the sources' own colors and alphas but where `operand` says otherwise, and nothing is
// scaled but by `scale` (0 not, 1 twice).
struct CombinerStage {
    uint8_t color[3], alpha[3];
    uint8_t color_op = kOpReplace, alpha_op = kOpReplace;
    Rgba constant = kWhite;
    uint8_t operand[3] = {kColorSrc, kColorSrc, kColorSrc};
    uint8_t color_scale = 0, alpha_scale = 0;
};
inline void tellStage(uint8_t stage, const CombinerStage& s) {
    tell(CombinerSources{stage, {s.color[0], s.color[1], s.color[2]}, {s.alpha[0], s.alpha[1], s.alpha[2]}});
    tell(CombinerMath{stage, {s.operand[0], s.operand[1], s.operand[2]}, {}, s.color_op, s.alpha_op, s.color_scale, s.alpha_scale});
    tell(CombinerConstant{stage, s.constant});
}

// A color as the game keeps it in a word: red in its lowest byte.
inline Rgba colorOf(uint32_t word) { return {uint8_t(word), uint8_t(word >> 8), uint8_t(word >> 16), uint8_t(word >> 24)}; }

// `count` of a shader's rows, four floats each, from the register its uniform has.
inline void tellRows(uint32_t first, const float* v, uint32_t count, Stage stage = Stage::Vertex) {
    if (!told)
        return;
    Rows rows{stage, uint8_t(first), std::vector<Row>(count)};
    std::memcpy(rows.rows.data(), v, count * sizeof(Row));
    tell(std::move(rows));
}

// Whose the next draws are: part `part` of `object`, whose place is in `rows` of the shader's rows from `first` on.
inline void tellWhose(Source::Kind kind, const void* object, uint32_t part, uint32_t first, uint32_t rows) {
    if (told)
        tell(Whose{{kind, told->object(object), part}, uint8_t(first), uint8_t(rows)});
}
// The meshes are done: a draw after them says itself whose it is.
inline void tellNoOnes() { tell(Whose()); }

// How a texture is looked up, from the word the game's fonts and materials keep it in. None of them has smaller copies.
inline TextureSampling samplingOf(uint8_t unit, uint32_t word) {
    return {unit, TextureSampling::Kind(word >> 28 & 7), TextureSampling::Wrap(word >> 12 & 7), TextureSampling::Wrap(word >> 8 & 7),
            (word >> 1 & 1) != 0, (word >> 2 & 1) != 0, word >> 24 & 1 ? TextureSampling::LinearMip : TextureSampling::NearestMip};
}

// Transparent over what is there, as both drawers start and as most pictures are.
inline void tellAlphaBlend() {
    tell(ShadowOutput{false});
    tell(Mixing::Blend);
    tell(BlendRule{BlendOp::Add, BlendOp::Add, Factor::SourceAlpha, Factor::OneMinusSourceAlpha, Factor::SourceAlpha, Factor::OneMinusSourceAlpha});
}

}  // namespace drawer_told
}  // namespace albw

#endif
