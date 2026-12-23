// A text box drawn (docs/text.md, "Text drawn"): its material's colors and blending, its matrix with the text's
// corner, then its text by the font code (src/game/graphics/font_text_draw.cpp).
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/object_0070b800.h"
#include "game/crt/runtime_leaves.h"
#include "game/graphics/drawer_told.h"
#include "game/graphics/font_text_draw.h"
#include "game/layout/draw.h"
#include "game/layout/material.h"
#include "game/layout/text_box.h"

namespace nw {
namespace lyt {

// 0x00405618 (slot +0x40): the pane's, then a text changed since it was laid out marked to be laid out again.
void TextBox::calculateMtx(MatrixContext& context, bool force) {
    Pane::calculateMtx(context, force);   // 0x003FF964
    if (!textLength || !font || !material || !(bits & 4))
        return;
    if (!dispBuffer)   // FIX (A): the original writes the byte at null + 6
        albw::originalFaults(0x00405658, "a changed text with no display buffer");
    dispBuffer->drawn = 0;
    bits &= uint8_t(~4);
}

// 0x0040566C (slot +0x44)
bool TextBox::accept(DrawVisitor& visitor) { return visitor.text(*this); }

// 0x004372F4
bool DrawVisitor::text(TextBox& p) {
    if (p.globalAlpha != 0)
        commands = drawer->text(commands, p);   // slot +0x28
    return !(p.flags & 2) || p.alpha != 0;
}

// 0x00569264
void TextBox::placeInBox(float out[2], const float area[2], bool roundUp) const {
    for (uint32_t i = 0; i < 2; ++i) {
        const uint32_t place = textPosition >> 2 * i & 3;
        const float half = area[i] * 0.5f;
        out[i] = place == 0 ? (roundUp ? albw::game_ceilf(half) : half) : place == 2 ? area[i] : 0.0f;
    }
}

// 0x005694A0: the pane's matrix moved to where the text is placed in the box, y down.
void TextBox::textMatrix(float out[12]) const {
    std::memcpy(out, mtx, 12 * sizeof(float));
    float corner[2], place[2];
    cornerFromOrigin(corner);   // 0x00568B68
    placeInBox(place, size, false);
    const float x = corner[0] + place[0], y = corner[1] - place[1];
    for (uint32_t row = 0; row < 12; row += 4) {
        out[row + 3] = albw_vfp_mla(out[row] * x, out[row + 1], y) + out[row + 3];
        out[row + 1] = -out[row + 1];
    }
}

}  // namespace lyt
}  // namespace nw

namespace albw {

// 0x00401E14
uint32_t* FontDrawer::forgetTextures(uint32_t* commands, bool start) {
    m634[2] = m634[10] = m634[18] = 0;
    if (!start)
        return commands;
    static const uint32_t kStart[8] = {0, 0x0002006F, 0, 0x00200080, 0, 0, 0x1000, 0x000B0080};   // 0x0041F7EC
    std::memcpy(commands, kStart, sizeof kStart);
    drawer_told::tell(drawer_told::TextureUse());
    return commands + 8;
}

// 0x00400C80 (slot +0x28)
uint32_t* FontDrawer::text(uint32_t* commands, nw::lyt::TextBox& box) {
    nw::lyt::Material* const material = box.getMaterialNum() ? box.getMaterial(0) : nullptr;   // 0x00568A68
    if (!box.textLength || !box.font || !material || !box.dispBuffer)
        return commands;
    if (vertexCount())
        commands = drawWaiting(commands);
    if (!box.dispBuffer->drawn)
        box.updateCommands(this);   // slot +0x64
    if (!box.dispBuffer->charCount)
        return commands;

    float matrix[12];
    box.textMatrix(matrix);
    const float per255 = albw_f32_from_bits(0x3B808081);
    const float alpha = float(box.globalAlpha) * per255;
    auto part = [&](uint32_t color, uint32_t i) { return float(color >> 8 * i & 0xFF) * per255; };
    TextDrawParams p;
    p.buffer = box.dispBuffer;
    p.matrix = matrix;
    p.colors = box.colors;
    p.bits = box.bits >> 4 & 1;
    for (uint32_t i = 0; i < 3; ++i) {
        p.black[i] = part(material->colors[0], i);
        p.white[i] = part(material->colors[1], i);
    }
    p.black[3] = alpha;
    p.white[3] = part(material->colors[1], 3) * alpha;
    p.shadowBlack[3] = p.shadowWhite[3] = alpha;
    if (material->cap.fontShadow()) {
        const uint8_t* const shadow = material->mem + material->cap.fontShadowAt();
        for (uint32_t i = 0; i < 3; ++i) {
            p.shadowBlack[i] = float(shadow[i]) * per255;
            p.shadowWhite[i] = float(shadow[3 + i]) * per255;
        }
        p.shadowWhite[3] = float(shadow[6]) * per255 * alpha;
    }
    m62A = 5;
    commands = blending(commands, *material);
    if (box.bits & 0x20) {   // first all in the black colors
        TextDrawParams under = p;
        for (uint32_t i = 0; i < 3; ++i) {
            under.white[i] = p.black[i];
            under.shadowWhite[i] = p.shadowBlack[i];
        }
        under.bits &= ~1u;
        commands = drawText(*this, commands, under);   // slot +0x14
        p.bits |= 1;
    }
    commands = drawText(*this, commands, p);
    return forgetTextures(commands, true);
}

}  // namespace albw
