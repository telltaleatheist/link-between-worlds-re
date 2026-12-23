// A window drawn (docs/startup-world.md, "Windows"): the frames around it, one rectangle each, then its content, with a
// picture's materials and waiting rectangles (drawer_picture.cpp).
#include <cstring>

#include "game/common/not_ported.h"
#include "game/common/object_0070b800.h"
#include "game/graphics/drawer_told.h"
#include "game/layout/layout.h"
#include "game/layout/material.h"

namespace albw {

namespace {

using nw::lyt::Material;
using nw::lyt::Window;

// How a frame's texture is turned, by the file's flip (0x006F8198, and the same at 0x006F81F8 and 0x006F8218).
constexpr uint32_t kFlips = 6;
const uint32_t kFlip[kFlips] = {0, 0x20000, 0x40000, 0x30000, 0x60000, 0x50000};

// Four frames' settings: top, right, left, bottom (0x006F81B0).
const uint32_t kBorder[4] = {0x813, 0x923, 0xA2B, 0xB17};
// Two frames', left and right: 0x006F8210, and with no content between them 0x006F8230.
const uint32_t kSides[2] = {0x403, 0x503};
const uint32_t kSidesAlone[2] = {0xC13, 0x503};

// The frame's own flip. FIX (A): one past the table reads the words after it in the original.
uint32_t flipOf(const nw::lyt::WindowFrame& frame, uint32_t reader) {
    if (frame.textureFlip >= kFlips)
        originalFaults(reader, "a window frame's flip past the table of 6");
    return kFlip[frame.textureFlip];
}

// A frame with its material and at least one texture, or null.
Material* texturedFrame(const Window& w, uint32_t i) {
    Material* const material = i < w.frameNum ? w.frames[i].material : nullptr;
    return material && material->used.texMap() ? material : nullptr;
}

}  // namespace

// 0x00401434: the flags of the next rectangle's matrix and size, from a frame's setting. Without 0x40000000 its
// corners' colors are the vertices' own.
void FontDrawer::rectangleFlags(uint32_t setting) {
    static const uint32_t kBits[8][2] = {{2, 0x80}, {4, 8}, {8, 4}, {0x10, 0x20}, {0x20, 0x10}, {0x10000, 0x40},
                                         {0x20000, 2}, {0x40000, 1}};
    uint32_t flags = 0;
    for (const auto& bit : kBits)
        if (setting & bit[0])
            flags |= bit[1];
    deltas[0] = uint8_t(flags);
    deltas[1] = setting && !(setting & 0x40000000) ? 8 : 0;
}

// The next rectangle's size and corner in the texture rows, and the rectangle added to those waiting (inlined).
void FontDrawer::addRectangle(float width, float height, float x, float y) {
    m5FC[1] = float(texRow + 0x20u);
    float* const row = uniforms[kTexRows + texRow];
    row[0] = width;
    row[1] = height;
    row[2] = x;
    row[3] = y;
    texRow = uint8_t(texRow + 1);
    appendVertex();   // 0x0041F5E4
    ++from.part;
}

// 0x00403360: the material's textures, and for each the size of a texel and the part of the texture that is used.
// FIX (A): with no texture the original copies -4 bytes of them (0x0041F3C0) and faults.
uint32_t* FontDrawer::frameTextures(uint32_t* commands, Material& material) {
    commands = textures(commands, material);
    const uint32_t maps = material.used.texMap();
    if (!maps)
        originalFaults(0x00110D68, "a window frame's rows for no texture");
    float rows[3][4];
    for (uint32_t i = 0; i < maps; ++i) {
        const uint8_t* const map = material.mem + nw::lyt::texmap::kSize * i;
        const auto half = [&](uint32_t at) { return float(uint32_t(map[at]) | uint32_t(map[at + 1]) << 8); };
        const float width = half(4), height = half(6);
        rows[i][0] = 1.0f / width;
        rows[i][1] = 1.0f / height;
        rows[i][2] = width / half(0x10);
        rows[i][3] = height / half(0x12);
    }
    return loadUniforms(commands, rows, 6, maps);   // 0x0041F3C0
}

// 0x00403444: a frame's texture coordinates, made with no corners of its own; their rows go among the matrices'.
uint32_t* FontDrawer::frameTexCoords(uint32_t* commands, const Object70B800Matrices& info, Material& material) {
    if (!(material.m9E & 4) || material.texProjected)
        material.makeTexCoords(info, nullptr);   // 0x00568BD8
    const uint32_t rows = material.texRowCount;
    if (m61C[2] != rows) {
        commands = drawIfWaiting(commands);
        m61C[2] = rows;
    }
    if (rows) {
        if (rows >= 2)
            commands = drawIfWaiting(commands);
        m5FC[2] = float(colorRow);
        std::memcpy(uniforms[colorRow], material.texRows, 16 * rows);   // 0x00110D44
        colorRow = uint8_t(colorRow + rows);
    }
    deltas[2] = material.texRowBits;
    return commands;
}

// The settings a window's first frame starts with (inlined in each).
uint32_t* FontDrawer::frameMaterial(uint32_t* commands, const Object70B800Matrices& info, Material& material) {
    commands = combiner(commands, material);
    commands = frameTextures(commands, material);
    return frameTexCoords(commands, info, material);
}

// 0x00402470: one frame turned for each of the four sides.
uint32_t* FontDrawer::borderOfOne(uint32_t* commands, const Window& w, const Object70B800Matrices& info,
                                  const float corner[2], const float frame[4]) {
    Material* const material = texturedFrame(w, 0);
    if (!material)
        return commands;
    commands = frameMaterial(commands, info, *material);
    const uint32_t whole = w.windowFlags & 1 ? 0 : 0x40000000;
    float rects[4][4];
    borderRectangles(rects, w, corner, frame);
    static const uint8_t kOrder[4] = {0, 1, 3, 2}, kTurn[4] = {0, 1, 4, 2};
    for (uint32_t i = 0; i < 4; ++i) {
        if (i)
            commands = reserve(commands, 1, 0, 1, false);
        const float* const r = rects[kOrder[i]];
        rectangleFlags(kBorder[kOrder[i]] | kFlip[kTurn[i]] | whole);
        addRectangle(r[0], r[1], r[2], r[3]);
    }
    return commands;
}

// The four frames' sizes and corners: top, right, left, bottom.
void FontDrawer::borderRectangles(float out[4][4], const Window& w, const float corner[2], const float frame[4]) {
    const float width = w.size[0], height = w.size[1], x = corner[0], y = corner[1];
    const float left = frame[0], right = frame[1], top = frame[2], bottom = frame[3];
    const float rects[4][4] = {
        {width - right, top, x, y},
        {right, height - bottom, x + width - right, y},
        {left, height - top, x, y - top},
        {width - left, bottom, x + left, y - height + bottom},
    };
    std::memcpy(out, rects, sizeof rects);
}

// 0x0040279C: four frames, each with its own texture; with flag 2 the first's material stands for all but the textures.
uint32_t* FontDrawer::borderOfFour(uint32_t* commands, const Window& w, const Object70B800Matrices& info,
                                   const float corner[2], const float frame[4]) {
    const uint32_t whole = w.windowFlags & 1 ? 0 : 0x40000000;
    const bool shared = w.windowFlags & 2;
    bool first = true;
    float rects[4][4];
    borderRectangles(rects, w, corner, frame);
    for (uint32_t i = 0; i < 4; ++i) {
        Material* const material = texturedFrame(w, i);
        if (!material)
            continue;
        if (!shared) {
            commands = reserve(commands, 1, 0, 7, false);
            commands = combiner(commands, *material);
            commands = frameTextures(commands, *material);
            commands = texCoords(commands, info, *material, nullptr);
        } else if (first) {
            commands = frameMaterial(commands, info, *material);
            first = false;
        } else {
            commands = reserve(commands, 1, 0, 1, false);
            commands = frameTextures(commands, *material);
        }
        rectangleFlags(kBorder[i] | flipOf(w.frames[i], shared ? 0x004029B0 : 0x00402B04) | whole);
        addRectangle(rects[i][0], rects[i][1], rects[i][2], rects[i][3]);
    }
    return commands;
}

// 0x00403694 and 0x00403A38: one frame at the left and, turned over, at the right.
uint32_t* FontDrawer::sidesOfOne(uint32_t* commands, const Window& w, const Object70B800Matrices& info,
                                 const float corner[2], const float frame[4], const uint32_t settings[2]) {
    Material* const material = texturedFrame(w, 0);
    if (!material)
        return commands;
    commands = frameMaterial(commands, info, *material);
    const uint32_t whole = w.windowFlags & 1 ? 0 : 0x40000000;
    rectangleFlags(settings[0] | kFlip[0] | whole);
    addRectangle(frame[0], w.size[1], corner[0], corner[1]);
    commands = reserve(commands, 1, 0, 1, false);
    rectangleFlags(settings[1] | kFlip[1] | whole);
    addRectangle(frame[1], w.size[1], corner[0] + w.size[0] - frame[1], corner[1]);
    return commands;
}

// 0x00403BEC: the left frame and the right one's texture, with no content. Neither is checked for having a texture.
uint32_t* FontDrawer::sidesOfTwo(uint32_t* commands, const Window& w, const Object70B800Matrices& info,
                                 const float corner[2], const float frame[4]) {
    if (!w.frameNum || !w.frames[0].material)
        return commands;
    commands = frameMaterial(commands, info, *w.frames[0].material);
    const uint32_t whole = w.windowFlags & 1 ? 0 : 0x40000000;
    rectangleFlags(kSidesAlone[0] | flipOf(w.frames[0], 0x00403C7C) | whole);
    addRectangle(frame[0], w.size[1], corner[0], corner[1]);
    if (w.frameNum <= 1 || !w.frames[1].material)
        return commands;
    commands = reserve(commands, 1, 0, 1, false);
    commands = frameTextures(commands, *w.frames[1].material);
    rectangleFlags(kSidesAlone[1] | flipOf(w.frames[1], 0x00403D48) | whole);
    addRectangle(frame[1], w.size[1], corner[0] + w.size[0] - frame[1], corner[1]);
    return commands;
}

// 0x00402F68: the content inside the frames, larger by the inflation, in sixteenths.
// The original first asks for the window's first material (0x00568A68) and never uses it.
void FontDrawer::windowContent(const Window& w, const float corner[2], const float frame[4]) {
    rectangleFlags(w.windowFlags & 1 ? 0xD00 : 0);
    float x = corner[0] + frame[0], y = corner[1] - frame[2];
    float width = w.size[0] - frame[0], height = w.size[1] - frame[2];
    if (w.windowFlags & 8) {
        const auto by = [&](uint32_t i) { return float(int16_t(w.inflation[i])) * 0.0625f; };
        x = x - by(0);
        y = y + by(2);
        width = width + by(0) - frame[1] + by(1);
        height = height + by(2) - frame[3] + by(3);
    } else {
        width = width - frame[1];
        height = height - frame[3];
    }
    addRectangle(width, height, x, y);
}

// 0x00403154 (kind 0, a border) and 0x00403534 (kind 1, a frame at each side): the frames, then the content. The second
// leaves the combiner as its frames set it.
uint32_t* FontDrawer::framedContent(uint32_t* commands, const Window& w, const Object70B800Matrices& info,
                                    const float corner[2]) {
    float frame[4];
    for (uint32_t i = 0; i < 4; ++i)
        frame[i] = float(uint32_t(w.frameSize[i]));
    if (w.kind == 0) {
        if (w.frameNum == 1)
            commands = borderOfOne(commands, w, info, corner, frame);
        else if (w.frameNum == 4)
            commands = borderOfFour(commands, w, info, corner, frame);
        else if (w.frameNum == 8)
            notPorted(0x00402B98);
    } else {
        if (w.frameNum == 1)
            commands = sidesOfOne(commands, w, info, corner, frame, kSides);
        else if (w.frameNum == 2 || w.frameNum == 4)
            notPorted(0x00403848);
        else
            return commands;
    }
    Material* const content = w.contentMaterial;
    if ((w.windowFlags & 4) || !content)
        return commands;
    commands = reserve(commands, 1, 0, 7, false);
    if (!(w.windowFlags & 1))
        cornerColors(w.contentColors, w.globalAlpha);
    if (w.kind == 0)
        commands = combiner(commands, *content);
    commands = textures(commands, *content);
    commands = texCoords(commands, info, *content, &w.texCoords);
    windowContent(w, corner, frame);
    return commands;
}

// 0x00400748 (slot +0x30), with its block 0x004008C8
uint32_t* FontDrawer::window(uint32_t* commands, Window& w, Object70B800Matrices& info) {
    commands = reserve(commands, 1, 14, 7, true);
    if (drawer_told::told)
        from = {drawer_told::Source::Pane, drawer_told::told->object(&w), 0};
    info.mBA = 0;
    std::memcpy(info.m74, w.mtx, sizeof info.m74);
    float corner[2];
    w.cornerFromOrigin(corner);   // 0x00568B68
    const bool ownColors = w.windowFlags & 1;
    if (ownColors) {   // the whole window's size and corner, which its colors are spread over
        const float whole[4] = {w.size[0], w.size[1], corner[0], corner[1]};
        std::memcpy(uniforms[colorRow], whole, sizeof whole);
        colorRow = uint8_t(colorRow + 1);
    }
    std::memcpy(uniforms[colorRow], info.m74, sizeof info.m74);
    m5FC[0] = float(colorRow);
    colorRow = uint8_t(colorRow + 3);
    cornerColors(ownColors ? w.contentColors : nullptr, w.globalAlpha);
    if (w.kind < 2)
        return framedContent(commands, w, info, corner);
    if (w.kind > 2)
        return commands;
    const float right = float(uint32_t(w.frameSize[1]));
    const float frame[4] = {w.size[0] - right, right, float(uint32_t(w.frameSize[2])), float(uint32_t(w.frameSize[3]))};
    if (w.frameNum == 1)
        return sidesOfOne(commands, w, info, corner, frame, kSidesAlone);
    if (w.frameNum == 2 || w.frameNum == 4)
        return sidesOfTwo(commands, w, info, corner, frame);
    return commands;
}

}  // namespace albw
