// The layout system's font rectangle drawer (the part at +0xF0 of the singleton at 0x0070B898, made by 0x003FE044): the
// GPU commands that load its shader (Shader/nwfont2_RectDrawerShader.shbin) and the vertices of its 23 rectangles, built
// once into one block from the allocator the singleton installs (docs/startup-world.md, "Start-up F1"). The binary has
// no type names; the shader's file name says the drawer is NintendoWare's font RectDrawer, and these names follow it.
#ifndef ALBW_GAME_GRAPHICS_FONT_RECT_DRAWER_H
#define ALBW_GAME_GRAPHICS_FONT_RECT_DRAWER_H

#include <cstddef>
#include <cstdint>

namespace albw {
namespace font {

// The allocator interface the layout system's font code takes its blocks from (vtable 0x006F8128 for the singleton's
// own): slot +0x08 a block, slot +0x0C one given back. `hostSize` is ours: the bytes our object in the block needs,
// as the heap's own calls take it.
class Allocator {
public:
    virtual ~Allocator() = default;
    virtual void* alloc(uint32_t size, uint32_t alignment, std::size_t hostSize) = 0;
    virtual void free(void* block) = 0;
};

// 0x003FD6D8 (with 0x00404350): the two allocators the font code uses, kept at 0x00714C80 and 0x00714C84.
void setAllocators(Allocator* first, Allocator* second);
extern Allocator* gAllocators[2];   // 0x00714C80, 0x00714C84
// 0x00404478: a block of `size` from the second allocator, aligned to `alignment`'s low byte.
void* allocate(uint32_t size, uint32_t alignment);
// 0x00404138: the same from the first allocator, for an object of ours of `hostSize` bytes.
void* allocateFirst(uint32_t size, uint32_t alignment, std::size_t hostSize);
// 0x0040411C: a block given back to the first allocator.
void freeFirst(void* block);

// A buffer commands are appended to (0x10 bytes, 0x003E6A90 clears one): where it starts, how much is used, its size
// rounded down to 8, and a byte the set-up (0x003E6A30) is given.
struct CommandBuffer {
    uint8_t* base = nullptr;   // +0x00
    uint32_t used = 0;         // +0x04
    uint32_t size = 0;         // +0x08
    uint8_t m0C = 0;           // +0x0C
    // Not the original's: the end of the block the buffer is in, past which an append stops the port (FIX (A)).
    const uint8_t* blockEnd = nullptr;

    // 0x003E6A30: over `size` bytes at `start` (the 3DS address `start3ds`), aligned up to 4.
    void setUp(uint8_t* start, uint32_t start3ds, uint32_t size_, uint8_t m0C_, const uint8_t* blockEnd_);
    // 0x003E6A04: `n` bytes from `src` appended (0x001163A0).
    void append(const void* src, uint32_t n);
    // 0x003E6A5C: the used size moved up to a multiple of `alignment`, the gap cleared (0x001164F4).
    void align(uint32_t alignment);
};

// The drawer (0x30 bytes at the singleton's +0xF0; made by 0x003FE044).
struct RectDrawer {
    static constexpr uint32_t kRects = 0x17;          // rectangles in the vertex table
    static constexpr uint32_t kVertexBytes = 0x8A0;   // 23 rectangles of six 16-byte vertices
    static constexpr uint32_t kTailBytes = 0x28;

    // 0x003FDFF4: built from the shader file's `size` bytes at `shbin` into a block from the font allocator, once.
    void setUp(const uint8_t* shbin, uint32_t size);
    // 0x0041F33C: the bytes the block needs for this shader file (the commands, the tail and the vertices).
    static uint32_t blockSize(const uint8_t* shbin, uint32_t size);
    // 0x00420574: the commands built into `block` (the 3DS address `block3ds`), once.
    void build(uint8_t* block, uint32_t block3ds, const uint8_t* shbin, uint32_t size);
    // 0x004205A4.
    void buildCommands(uint8_t* block, uint32_t block3ds, const uint8_t* shbin, uint32_t size);

    uint8_t* block = nullptr;          // +0x00
    CommandBuffer commands;            // +0x04: the shader's load and the draw state
    CommandBuffer tail;                // +0x14: 0x28 bytes after the commands
    uint32_t vertexAddress = 0;        // +0x24: the vertices' physical address, its low four bits cleared
    uint8_t built = 0;                 // +0x28: set by 0x00420574
    uint8_t m29 = 0;                   // +0x29: cleared by 0x00420574
    uint8_t setUpDone = 0;             // +0x2C: set by 0x003FDFF4
};

}  // namespace font
}  // namespace albw

#endif
