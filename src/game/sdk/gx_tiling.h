// The 3DS SDK's conversion of a texture from rows of pixels to the GPU's tiled order (0x003C9E8C): 8x8 tiles, the
// pixels in each in Morton order, the rows bottom first, for the twelve formats 0x64 to 0x6F. Its work buffers come
// through the caller's memory interface. It holds no game state (#898). The binary has no type names: these names are
// ours.
#ifndef ALBW_GAME_SDK_GX_TILING_H
#define ALBW_GAME_SDK_GX_TILING_H

#include <cstdint>

namespace nn {
namespace gx {

// What the conversion asks for its work buffers: in the game, the GPU manager's memory hooks (0x00714820, 0x00714824)
// with main memory (0x10000) and kind 0x100. allocate answers the buffer's 3DS address, 0 for none; the bytes
// themselves are the host's (FIX (A), docs/fixes.md), so the answer counts only as room or no room.
class TilingMemory {
public:
    virtual bool hasAllocate() const = 0;
    virtual bool hasFree() const = 0;
    virtual uint32_t allocate(uint32_t size) = 0;
    virtual void free(uint32_t address) = 0;

protected:
    ~TilingMemory() = default;
};

// The conversion's answers: done, and the four errors (bit 31 set).
constexpr uint32_t kTilingDone = 0x13000;
constexpr uint32_t kTilingNoData = 0xE0E13002;      // no source or no destination
constexpr uint32_t kTilingBadSize = 0xE0E1300A;     // a width or height of 0 or not a multiple of 8
constexpr uint32_t kTilingBadFormat = 0xE0E1300C;   // a format other than 0x64 to 0x6F
constexpr uint32_t kTilingNoMemory = 0xD8613004;    // no work buffer

// 0x003C9E8C: `width` x `height` pixels of `format` at `src` written tiled to `dst` (the same place is allowed: then
// through a work buffer). Formats 0x64 (32 bits), 0x65 (24) and 0x69 (16) are first byte-swapped into a work buffer
// per pixel. `formatIndex`, when given, gets the format's number from 0 to 11 once the checks pass. The answer is
// kTilingDone or an error; 0x003CA35C hands an error to the error hook at 0x00725838, which nothing in the game sets.
uint32_t tileTexture(uint32_t format, uint32_t width, uint32_t height, const uint8_t* src, uint8_t* dst,
                     uint32_t* formatIndex, TilingMemory* memory);

}  // namespace gx
}  // namespace nn

#endif
