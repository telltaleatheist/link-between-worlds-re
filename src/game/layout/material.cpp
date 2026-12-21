// A layout material (docs/startup-world.md, "Start-up G-a").
#include "game/layout/material.h"

#include <cstring>

#include "game/graphics/font_rect_drawer.h"

namespace nw {
namespace lyt {

namespace {

uint32_t get32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
void put32(uint8_t* p, uint32_t w) {
    p[0] = uint8_t(w);
    p[1] = uint8_t(w >> 8);
    p[2] = uint8_t(w >> 16);
    p[3] = uint8_t(w >> 24);
}
void put16(uint8_t* p, uint16_t h) {
    p[0] = uint8_t(h);
    p[1] = uint8_t(h >> 8);
}
uint32_t bitsOf(float f) {
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}

// 0x00406660: the counts' bits cleared (bits 17 and up kept).
void clearCounts(MaterialCounts& c) { c.word = c.word >> 17 << 17; }

}  // namespace

namespace texmap {

// 0x00404CF0's table from a texture's format to the GPU's (the formats 12 to 17 and past 19 leave it as it was).
constexpr int8_t kGpuFormat[20] = {7, 8, 9, 5, 6, 3, 1, 2, 4, 0, 0xC, 0xD, -1, -1, -1, -1, -1, -1, 0xA, 0xB};
// Its two tables on its stack, from 0x006A8850: the filters (two words) and the wraps (three).
constexpr uint32_t kFilter[2] = {0, 3};
constexpr uint32_t kWrap[3] = {0, 2, 3};

// 0x00404CF0. FIX (A): a wrap of 3 or a magnification filter of 2 or more reads the original's stack past its tables.
void update(uint8_t* m) {
    const uint32_t bits = get32(m + 8);
    const uint32_t format = bits >> 8 & 0xFF;
    if (format < 20 && kGpuFormat[format] >= 0)
        put32(m + 0x1C, uint32_t(kGpuFormat[format]));
    const uint32_t sizeWord = get32(m + 0x10);
    const bool straight = (bits & 0x30000) != 0;
    put32(m + 0x18, straight ? sizeWord : (sizeWord >> 16 | sizeWord << 16));
    const uint32_t mag = bits >> 4 & 7, min = bits >> 7 & 1, s = bits & 3, t = bits >> 2 & 3;
    if (mag >= 2)
        albw::originalFaults(0x00404E20, "a texture map's filter past the filter table: the stack after it read");
    if (s == 3 || t == 3)
        albw::originalFaults(0x00404E60, "a texture map's wrap past the wrap table: the stack after it read");
    const uint32_t filter = kFilter[mag];
    const uint32_t mip = (filter == 3 || filter == 4 || filter == 5) ? 1 : 0;
    const uint32_t etc = get32(m + 0x1C) == 0xC ? 2 : 0;
    uint32_t word = min << 1 | mip << 2 | etc << 4;
    if (straight)
        word |= kWrap[s] << 8 | kWrap[t] << 12;
    else
        word |= kWrap[t] << 8 | kWrap[s] << 12;
    word |= uint32_t(filter == 2 || filter == 5 ? 1 : 0) << 24;
    put32(m + 0x14, word);
}

// 0x00404FBC
void construct(uint8_t* m) {
    m[9] = 0x19;
    uint32_t bits = get32(m + 8);
    put32(m, 0);
    put16(m + 4, 0);
    put16(m + 6, 0);
    put32(m + 0xC, 0);
    bits &= ~0x30000u;
    put16(m + 0x10, 0);
    bits &= ~0x7Fu;
    put16(m + 0x12, 0);
    bits |= 0x90;
    put32(m + 8, bits);
    update(m);
}

// 0x00404F24. FIX (A): a texture that never loaded has the format and flags the heap left.
void set(uint8_t* m, const TexInfo* info) {
    if (!info)
        return;
    if (!info->loaded)
        albw::originalFaults(0x00404F48, "a texture map set from a texture that never loaded: the heap's bytes read");
    put32(m, info->m00);
    put16(m + 4, info->width);
    put16(m + 6, info->height);
    m[9] = info->format;
    put32(m + 8, (get32(m + 8) & ~0x30000u) | (uint32_t(info->m09) << 16 & 0x30000));
    put32(m + 0xC, info->physical);
    put16(m + 0x10, info->realWidth);
    put16(m + 0x12, info->realHeight);
    update(m);
}

// 0x00404CC8
void setWrapMode(uint8_t* m, uint32_t s, uint32_t t) {
    uint32_t bits = (get32(m + 8) & ~3u) | (s & 3);
    bits = (bits & ~0xCu) | (t << 2 & 0xC);
    put32(m + 8, bits);
    update(m);
}

// 0x00404F88
void setFilter(uint8_t* m, uint32_t mag, uint32_t min) {
    uint32_t bits = (get32(m + 8) & ~0x70u) | (mag << 4 & 0x70);
    bits = (bits & ~0x80u) | (min << 7 & 0x80);
    put32(m + 8, bits);
    update(m);
}

}  // namespace texmap

// 0x00406674
void Material::init() {
    colors[0] = 0;
    colors[1] = 0xFFFFFFFF;
    clearCounts(cap);
    clearCounts(used);
    m9E = 0;
    mem = nullptr;
    shaderKind = 0;
}

// 0x004060E0
bool Material::reserveMem(uint32_t texMap, uint32_t texSRT, uint32_t texCoordGen, uint32_t tevStage,
                          uint32_t alphaCompare, uint32_t blendMode, uint32_t indirect, uint32_t projTexGen,
                          uint32_t fontShadow) {
    if (texMap <= cap.texMap() && texSRT <= cap.texSRT() && texCoordGen <= cap.texCoordGen() &&
        tevStage <= cap.tevStage() && alphaCompare <= cap.alphaCompare() && blendMode <= cap.blendMode() &&
        indirect <= cap.indirect() && projTexGen <= cap.projTexGen() && fontShadow <= cap.fontShadow())
        return true;
    if (mem) {
        albw::font::freeFirst(mem);   // 0x0040411C
        mem = nullptr;
        clearCounts(cap);
        clearCounts(used);
    }
    const uint32_t size = texMap * 0x20 + texSRT * 0x14 + texCoordGen * 8 + alphaCompare * 8 + blendMode * 4 +
                          indirect * 0xC + tevStage * 4 + projTexGen * 0x14 + fontShadow * 8;
    mem = static_cast<uint8_t*>(albw::font::allocateFirst(size, 4, size));   // 0x00404138
    memSize = mem ? size : 0;
    if (!mem)
        return false;
    uint32_t w = cap.word;
    w = (w & ~3u) | (texMap & 3);
    w = (w & ~0xCu) | (texSRT << 2 & 0xC);
    w = (w & ~0x30u) | (texCoordGen << 4 & 0x30);
    w = (w & ~0x1C0u) | (tevStage << 6 & 0x1C0);
    w = (w & ~0x200u) | (alphaCompare << 9 & 0x200);
    w = (w & ~0xC00u) | (blendMode << 10 & 0xC00);
    w = (w & ~0x1000u) | (indirect << 12 & 0x1000);
    w = (w & ~0xE000u) | (projTexGen << 13 & 0xE000);
    w = (w & ~0x10000u) | (fontShadow << 16 & 0x10000);
    cap.word = w;
    used.word = (used.word & ~0xCu) | (w & 0xC);
    // the transforms: no translation or rotation, a scale of 1
    for (uint32_t i = 0; i < used.texSRT(); ++i) {
        uint8_t* e = mem + cap.texSRTAt() + 0x14 * i;
        put32(e + 8, 0);
        put32(e, 0);
        put32(e + 4, 0);
        put32(e + 0xC, bitsOf(1.0f));
        put32(e + 0x10, bitsOf(1.0f));
    }
    used.word = (used.word & ~0x200u) | (cap.word & 0x200);
    if (used.alphaCompare()) {
        // the word the original builds in a register still holding the flag: the function 7 and the flag's 0x200
        uint8_t* e = mem + cap.alphaCompareAt();
        put32(e, 0x207);
        put32(e + 4, 0);
    }
    used.word = (used.word & ~0xC00u) | (cap.word & 0xC00);
    if (used.blendMode()) {
        put32(mem + cap.blendModeAt(), 0x00050400);
        if (used.blendMode() == 2)
            put32(mem + cap.blendModeAt() + 4, 0x00050400);
    }
    used.word = (used.word & ~0x1000u) | (cap.word & 0x1000);
    if (used.indirect()) {
        uint8_t* e = mem + cap.indirectAt();
        put32(e, 0);
        put32(e + 4, bitsOf(1.0f));
        put32(e + 8, bitsOf(1.0f));
    }
    used.word = (used.word & ~0x10000u) | (cap.word & 0x10000);
    if (used.fontShadow()) {
        uint8_t* e = mem + cap.fontShadowAt();
        put16(e, 0);
        e[2] = 0;
        put32(e + 3, 0xFFFFFFFF);   // 0x0058FBE8: the byte 0xFF in all four
    }
    return true;
}

// 0x004066B4
Material::Material(ResPtr res, const ResBlockSet& set) {
    init();
    nameLength = copyName(name, res.text(0, 0x004066F8), 0x1D, res.textEnd(), 0x004066F8);
    for (uint32_t i = 0; i < 2; ++i)
        colors[i] = res.u32(0x1C + 4 * i, 0x00406728);
    const uint32_t flags = res.u32(0x24, 0x00406784);
    const uint32_t tm = flags & 3, srt = flags >> 2 & 3, tcgRaw = flags >> 4 & 3, tevRaw = flags >> 6 & 7;
    const uint32_t projRaw = flags >> 15 & 3;
    const ResPtr texMapsRes = res + 0x28;
    const ResPtr srtRes = texMapsRes + 4 * tm;
    const ResPtr tcgRes = srtRes + 0x14 * srt;
    const ResPtr tevRes = tcgRes + 8 * tcgRaw;
    const ResPtr alphaRes = tevRes + 4 * tevRaw;
    const ResPtr blendRes = alphaRes + ((flags & 0x200) ? 8 : 0);
    const ResPtr blendAlphaRes = blendRes + ((flags & 0x400) ? 4 : 0);
    const ResPtr indirectRes = blendAlphaRes + ((flags & 0x1000) ? 4 : 0);
    const ResPtr projRes = indirectRes + ((flags & 0x4000) ? 0xC : 0);
    const ResPtr shadowRes = projRes + 0x14 * projRaw;
    const uint32_t tcg = tcgRaw > 3 ? 3 : tcgRaw;
    const uint32_t tev = tevRaw > 6 ? 6 : tevRaw;
    const uint32_t proj = projRaw > 6 ? 6 : projRaw;
    const bool alpha = flags & 0x200, blend = flags & 0x400, blendAlpha = flags & 0x1000;
    const bool indirect = flags & 0x4000, shadow = flags & 0x20000;
    const uint32_t blendNum = blendAlpha ? 2 : blend ? 1 : 0;
    reserveMem(tm, srt, tcg, tev, alpha, blendNum, indirect, proj, shadow);
    m9E = uint8_t((m9E & 0xFD) | ((flags & 0x800) ? 2 : 0));

    if (mem) {
        for (uint32_t i = 0; i < cap.texMap(); ++i)
            texmap::construct(mem + texmap::kSize * i);
        used.word = (used.word & ~3u) | tm;
        m9E &= 0xFB;
        if (tm) {
            const ResPtr names = set.textureList + 0xC;
            for (uint32_t i = 0; i < tm; ++i) {
                const ResPtr r = texMapsRes + 4 * i;
                const ResPtr name_ = names + int32_t(names.u32(4 * int64_t(r.u16(0, 0x004069C4)), 0x004069C8));
                const TexInfo* info = set.accessor->getTexture(name_.text(0, 0x0026EAF8), name_.textEnd());   // +0x14
                uint8_t* m = mem + texmap::kSize * i;
                texmap::set(m, info);
                texmap::setWrapMode(m, r.u8(2, 0x004069FC) & 3, r.u8(3, 0x004069F8) & 3);
                texmap::setFilter(m, r.u8(2, 0x00406A10) >> 2 & 3, r.u8(3, 0x00406A14) >> 2 & 3);
            }
        }
        // the transforms
        for (uint32_t i = 0; i < cap.texSRT(); ++i)
            std::memset(mem + cap.texSRTAt() + 0x14 * i, 0, 0x14);
        used.word = (used.word & ~0xCu) | (srt << 2 & 0xC);
        m9E &= 0xFB;
        for (uint32_t i = 0; i < srt; ++i)
            std::memcpy(mem + cap.texSRTAt() + 0x14 * i, srtRes.bytes(0x14 * i, 0x14, 0x00406AF0), 0x14);
        // the coordinate generators, each projection map's address at +4
        for (uint32_t i = 0; i < cap.texCoordGen(); ++i) {
            mem[cap.texCoordGenAt() + 8 * i] = 0;
            mem[cap.texCoordGenAt() + 8 * i + 1] = 0;
        }
        used.word = (used.word & ~0x30u) | (tcg << 4 & 0x30);
        m9E &= 0xFB;
        uint32_t projIndex = 0;
        for (uint32_t i = 0; i < used.texCoordGen(); ++i) {
            uint8_t* e = mem + cap.texCoordGenAt() + 8 * i;
            std::memcpy(e, tcgRes.bytes(8 * i, 8, 0x00406BD4), 8);
            const uint8_t kind = e[1];
            if (kind == 3 || kind == 4 || kind == 5)
                texCoordGenProj[i] = int8_t(projIndex++);
            else
                texCoordGenProj[i] = -1;
            put32(e + 4, 0);   // the address is written by the tests' image from texCoordGenProj
        }
        // the combiner stages
        if (tev) {
            for (uint32_t i = 0; i < cap.tevStage(); ++i) {
                mem[cap.tevStageAt() + 4 * i] = 0;
                mem[cap.tevStageAt() + 4 * i + 1] = 0;
            }
            used.word = (used.word & ~0x1C0u) | (tev << 6 & 0x1C0);
            for (uint32_t i = 0; i < tev; ++i)
                std::memcpy(mem + cap.tevStageAt() + 4 * i, tevRes.bytes(4 * i, 4, 0x00406D44), 4);
        }
        if (alpha)
            std::memcpy(mem + cap.alphaCompareAt(), alphaRes.bytes(0, 8, 0x00406DB4), 8);
        if (blend)
            std::memcpy(mem + cap.blendModeAt(), blendRes.bytes(0, 4, 0x00406E08), 4);
        if (blendAlpha)
            std::memcpy(mem + cap.blendModeAt() + 4, blendAlphaRes.bytes(0, 4, 0x00406E60), 4);
        if (indirect)
            std::memcpy(mem + cap.indirectAt(), indirectRes.bytes(0, 0xC, 0x00406EC0), 0xC);
        if (proj) {
            for (uint32_t i = 0; i < cap.projTexGen(); ++i)
                std::memset(mem + cap.projTexGenAt() + 0x14 * i, 0, 0x14);
            used.word = (used.word & ~0xE000u) | (proj << 13 & 0xE000);
            for (uint32_t i = 0; i < proj; ++i)
                std::memcpy(mem + cap.projTexGenAt() + 0x14 * i, projRes.bytes(0x14 * i, 0x14, 0x00406FCC), 0x14);
        }
        if (shadow)   // 0x0010BB00
            std::memcpy(mem + cap.fontShadowAt(), shadowRes.bytes(0, 8, 0x0010BB00), 8);
    }

    // The shader the maps and stages need. FIX (A): a stage read past the block stops where the original reads on.
    auto stage = [&](uint32_t i, uint32_t reader) -> uint8_t {
        const uint32_t at = cap.tevStageAt() + 4 * i;
        if (!mem || at >= memSize)
            albw::originalFaults(reader, "a material's combiner stage read past its block");
        return mem[at];
    };
    const uint32_t n = used.tevStage();
    bool indexed = false;   // a stage of mode 9, 10 or 11
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t b = stage(i, 0x00407108);
        if (b == 9 || b == 10 || b == 11) {
            indexed = true;
            break;
        }
    }
    const uint32_t maps = used.texMap();
    if (maps == 0) {
        shaderKind = 1;
    } else if (maps == 1) {
        shaderKind = 2;
    } else if (!indexed) {
        if (maps == 2) {
            static constexpr uint8_t kTwoMaps[9] = {3, 4, 5, 7, 3, 6, 8, 9, 10};   // the jump table at 0x00407388
            const uint8_t b = stage(0, 0x0040737C);
            shaderKind = b < 9 ? kTwoMaps[b] : 3;
        } else {
            shaderKind = 0;
            if (cap.tevStage()) {
                for (uint32_t i = 0; i < n; ++i) {
                    const uint8_t b = stage(i, 0x004072EC);
                    if (!(b == 0 || b == 1 || b == 2 || b == 4 || b == 5)) {
                        shaderKind = 11;
                        break;
                    }
                }
            }
        }
    } else if (maps == 2) {
        shaderKind = 12;
    } else {
        shaderKind = 13;
        if (n && stage(1, 0x004071E8) == 11)
            shaderKind = 14;
    }
}

}  // namespace lyt
}  // namespace nw
