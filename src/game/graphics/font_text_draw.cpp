#include "game/graphics/font_text_draw.h"

#include <cstring>

#include "game/engine/mtx_math.h"
#include "game/graphics/color_pack.h"
#include "game/graphics/drawer_told.h"
#include "game/graphics/font_drawer.h"
#include "game/graphics/light_buffers.h"
#include "game/sdk/gx_command_call.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

using nw::font::DispStringBuffer;
using namespace drawer_told;

constexpr uint32_t kUniformBits = 0x000F02B0;

uint32_t* put(uint32_t* to, uint32_t a, uint32_t b) {
    to[0] = a;
    to[1] = b;
    return to + 2;
}

uint32_t bytesBetween(const uint32_t* from, const uint32_t* to) { return uint32_t(to - from) * 4; }

// The two color rows of a pass and its glyphs' slant, scale and offset, then the combiner's two colors.
uint32_t* passState(FontDrawerBase& d, uint32_t* out, uint32_t bits, const float rows[2][4], const void* colors,
                    const float white[4], const float black[4]) {
    out = put(out, bits, kUniformBits);
    tell(Switches{Stage::Vertex, uint16_t(bits)});
    d.colorRow = d.colorRowFlushed = 3;
    std::memcpy(d.uniforms[3], rows, 2 * sizeof d.uniforms[3]);
    d.uniformsWritten[3] = d.uniformsWritten[4] = true;
    d.colorRow = 5;
    d.setColors(static_cast<const uint8_t*>(colors));   // 0x0041E840
    const uint32_t from = d.colorRowFlushed;
    out = d.loadUniforms(out, &d.uniforms[from], from + 0x20, d.colorRow - from);
    d.colorRow = d.colorRowFlushed = 0;
    tell(CombinerConstant{3, colorOf(color_pack_rgba(white))});
    tell(CombinerConstant{4, colorOf(color_pack_rgb_alpha(black, 0))});
    out = put(out, color_pack_rgba(white), 0x000F00DB);
    return put(out, color_pack_rgb_alpha(black, 0), 0x000F00F3);
}

// The text's own list: called where it is, copied in, or built in place when it has none.
uint32_t* textCommands(FontDrawerBase& d, uint32_t* out, DispStringBuffer& buffer) {
    if (buffer.m07 & 2)   // with bit 2 its own copy at +0x14, else the list
        return callCommands(d.calls, out, buffer.m07 & 4 ? buffer.m14 : buffer.commands, buffer.commandCount * 4);
    if (!buffer.commands)
        return d.buildCommands(out, &buffer);   // slot +0x1C
    std::memcpy(out, buffer.commands, buffer.commandCount * 4);   // 0x00110D44
    if (told && buffer.commandCount)
        told->call(buffer.commands);
    return out + buffer.commandCount;
}

}  // namespace

// 0x0041F83C
uint32_t* callCommands(CommandCalls& calls, uint32_t* commands, const uint32_t* target, uint32_t bytes) {
    using nn::gx::kCallBytes, nn::gx::padList, nn::gx::callList;
    uint32_t* slot = nullptr;
    if (told && bytes && (target || !calls.list))
        told->call(target);
    if (CommandCalls::List* const list = calls.list) {
        list->end = padList(commands, bytesBetween(list->start, list->end) + kCallBytes);
        if (!target)
            return list->end;
        list->end = padList(list->end, bytesBetween(list->piece, list->end) + kCallBytes);
        list->end = callList(list->end, slot, target, bytes);
        if (list->lengthSlot)
            *list->lengthSlot = bytesBetween(list->piece, list->end) >> 3;
        list->piece = list->end;
        list->lengthSlot = slot;
        if (!list->firstBytes)
            list->firstBytes = bytesBetween(list->start, list->end);
        return list->end;
    }
    commands = padList(commands, (sead::Heap::address3dsOf(commands) & 0xF) + kCallBytes);
    commands = callList(commands, slot, target, bytes);
    if (calls.lengthSlot)
        *calls.lengthSlot = uint32_t(int32_t(bytesBetween(calls.piece, commands)) >> 3);
    calls.piece = commands;
    calls.lengthSlot = slot;
    if (!calls.first)
        calls.first = commands;
    return commands;
}

// 0x0041F970
uint32_t* drawText(FontDrawerBase& d, uint32_t* commands, const TextDrawParams& p) {
    DispStringBuffer* const buffer = p.buffer;
    if (!buffer || !buffer->charCount)
        return commands;
    static const uint32_t kStart[10] = {1, 0x000F0111, 0x100, 0x0002006F, 0, 0x00200080, 0, 0, 0x00011001,
                                        0x000B0080};   // 0x006A803C
    std::memcpy(commands, kStart, sizeof kStart);
    tell(TextureUse{{true, false, false}, false});
    const uint8_t buffered = p.bits & 1 ? 2 : 1;
    tell(CombinerBuffer{buffered, buffered});
    uint32_t* out = put(commands + 10, p.bits & 1 ? 0x2200 : 0x1100, 0x000200E0);
    if (p.projection) {   // with the four floats after it
        std::memcpy(d.m38, p.projection, sizeof d.m38);
        float rows[5][4];
        std::memcpy(rows, d.m38, sizeof d.m38);
        std::memcpy(rows[4], d.m78, sizeof d.m78);
        out = d.loadUniforms(out, rows, 0, 5);
    }
    float matrix[12];
    if (p.second && p.matrix)
        mtx34_multiply(matrix, p.matrix, p.second);   // 0x00114E74
    else
        std::memcpy(matrix, p.second ? p.second : p.matrix ? p.matrix : display::identityMatrix(), sizeof matrix);
    std::memcpy(d.uniforms[0], matrix, sizeof matrix);
    d.uniformsWritten[0] = d.uniformsWritten[1] = d.uniformsWritten[2] = true;
    out = d.loadUniforms(out, &d.uniforms[0], 0x20, 3);
    if (buffer->flags & 1) {   // the shadow
        const float rows[2][4] = {
            {float(int16_t(uint16_t(buffer->italic) + uint16_t(buffer->shadowItalic))), 0.0f, 0.0f, 0.0f},
            {buffer->shadowScale[0], buffer->shadowScale[1], buffer->shadowOffset[0], -buffer->shadowOffset[1]}};
        out = passState(d, out, 0x7FFF0005, rows, buffer->shadowColors, p.shadowWhite, p.shadowBlack);
        out = textCommands(d, out, *buffer);
    }
    const float rows[2][4] = {{float(buffer->italic), 0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f, -0.0f}};
    out = passState(d, out, 0x7FFF0001, rows, p.colors ? p.colors : buffer->colors, p.white, p.black);
    out = textCommands(d, out, *buffer);
    out = put(out, 0x7FFF0000, kUniformBits);
    tell(Switches{Stage::Vertex, 0});
    d.colorRow = d.colorRowFlushed = d.texRow = d.texRowFlushed = 0;
    return out;
}

}  // namespace albw
