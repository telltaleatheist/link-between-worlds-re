#include "game/sdk/gx_tiling.h"

#include <cstring>
#include <vector>

#include "game/common/not_ported.h"

namespace nn {
namespace gx {

namespace {

// The jump table at 0x003C9F14: each format's number and bits per pixel, and whether its pixels are byte-swapped first.
struct FormatInfo {
    uint32_t index;
    uint32_t bits;
    bool swapped;
};
constexpr FormatInfo kFormats[12] = {
    {0, 32, true},  {1, 24, true},  {2, 16, false}, {3, 16, false}, {4, 16, false}, {5, 16, true},
    {7, 8, false},  {8, 8, false},  {9, 8, false},  {10, 4, false}, {11, 4, false}, {6, 16, false},
};

// A work buffer: the hook's answer (0 for none) and the host's bytes.
struct WorkBuffer {
    uint32_t address = 0;
    std::vector<uint8_t> bytes;
};

bool takeBuffer(TilingMemory* memory, uint32_t size, WorkBuffer& buffer) {
    if (!memory || !memory->hasAllocate())
        return false;
    buffer.address = memory->allocate(size);
    if (!buffer.address)
        return false;
    buffer.bytes.assign(size, 0);
    return true;
}

}  // namespace

// 0x003C9E8C
uint32_t tileTexture(uint32_t format, uint32_t width, uint32_t height, const uint8_t* src, uint8_t* dst,
                     uint32_t* formatIndex, TilingMemory* memory) {
    if (!src || !dst)
        return kTilingNoData;
    if (width == 0 || height == 0 || (width & 7) || (height & 7))
        return kTilingBadSize;
    if (format - 0x64 >= 12)
        return kTilingBadFormat;
    const FormatInfo& info = kFormats[format - 0x64];
    uint32_t status = kTilingDone;
    if (formatIndex)
        *formatIndex = info.index;

    const uint32_t pixelBytes = info.bits >> 3;   // 0 for the 4-bit formats
    const uint32_t pixels = width * height;
    const uint32_t bytes = pixels * pixelBytes;
    uint8_t* out = dst;
    const uint8_t* in = src;
    WorkBuffer staging, swapped;
    const bool inPlace = src == dst;
    if (inPlace) {
        if (!takeBuffer(memory, bytes, staging))
            return kTilingNoMemory;   // 0x003CA0BC: nothing was taken
        out = staging.bytes.data();
    }
    if (info.swapped) {
        if (!takeBuffer(memory, bytes, swapped)) {
            status = kTilingNoMemory;   // 0x003CA0C8
        } else {
            uint8_t* to = swapped.bytes.data();
            in = to;
            if (format == 0x64) {
                for (uint32_t i = 0; i < pixels; ++i)
                    for (uint32_t k = 0; k < 4; ++k)
                        to[4 * i + k] = src[4 * i + 3 - k];
            } else if (format == 0x65) {
                for (uint32_t i = 0; i < pixels; ++i)
                    for (uint32_t k = 0; k < 3; ++k)
                        to[3 * i + k] = src[3 * i + 2 - k];
            } else {
                for (uint32_t i = 0; i < pixels; ++i) {
                    to[2 * i] = src[2 * i + 1];
                    to[2 * i + 1] = src[2 * i];
                }
            }
        }
    }
    if (status == kTilingDone) {
        // FIX (A): a 4-bit texture converted in place has a work buffer of 0 bytes (its size counts whole bytes per
        // pixel), which the original writes past into whatever follows it (docs/fixes.md).
        if (inPlace && info.bits == 4)
            albw::originalFaults(0x003CA334, "a 4-bit texture tiled in place: written past its empty work buffer");
        for (uint32_t y = 0; y < height; ++y) {
            const uint32_t row = height - y - 1;
            for (uint32_t x = 0; x < width; ++x) {
                const uint32_t from = y * width + x;
                uint32_t to = (((row >> 3) * (width >> 3)) + (x >> 3)) << 6;
                for (uint32_t bit = 1; bit < 8; bit <<= 1)
                    to += ((x & bit) + 2 * (row & bit)) * bit;
                if (info.bits == 4) {
                    uint8_t& byte = out[to >> 1];
                    const uint8_t source = in[from >> 1];
                    byte = (x & 1) ? uint8_t((source & 0xF0) | (byte & 0x0F)) : uint8_t(source & 0x0F);
                } else {
                    std::memcpy(out + to * pixelBytes, in + from * pixelBytes, pixelBytes);
                }
            }
        }
        if (inPlace)
            std::memcpy(dst, staging.bytes.data(), bytes);   // 0x001163A0: the ranges are apart
    }
    if (staging.address && memory->hasFree())
        memory->free(staging.address);
    if (swapped.address && memory->hasFree())
        memory->free(swapped.address);
    return status;
}

}  // namespace gx
}  // namespace nn
