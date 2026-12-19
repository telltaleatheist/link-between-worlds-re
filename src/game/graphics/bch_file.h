// A .bch file as the game's loader prepares it (BchResource::create_, 0x00233F4C), in native objects: the file's parts
// where the loader put them, and what each relocated word of the file names (docs/bch.md). The original rewrites the
// file's words in place with 32-bit addresses; here the file's bytes stay as they were read and each word's meaning
// is kept as a section and an offset (#847). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_GRAPHICS_BCH_FILE_H
#define ALBW_GAME_GRAPHICS_BCH_FILE_H

#include <cstdint>
#include <vector>

namespace albw {
namespace display {

// The ten places the loader keeps (BchResource +0xE4, H3dResource +0x00): the file's six parts as its header names
// them, then the loader's two blocks for data the file only sizes, then where the moved parts came from.
enum BchSection : uint8_t {
    kBchContents = 0,      // the objects and their tables
    kBchStrings = 1,
    kBchCommands = 2,      // the GPU's command words: moved to VRAM when there is room
    kBchData = 3,          // vertices and textures: moved to VRAM when there is room
    kBchDataExt = 4,       // more of the same: moved to VRAM when there is room
    kBchRelocations = 5,   // the relocation table
    kBchBlockA = 6,        // a block of the header's +0x38 bytes from the load's heap
    kBchBlockB = 7,        // a block of +0x3C bytes: in VRAM when there is room, else from the load's heap
    kBchCommandsRead = 8,  // the commands as read, when they moved
    kBchBlockBHeap = 9,    // block B's heap block, while block B is in VRAM
    kBchSectionCount = 10
};

// One of the places: in main memory (a host pointer, with the 3DS address the original would have for it, which its
// alignment tests read), or in VRAM (the address the graphics allocator gave, a number: #848). Neither when unset.
struct BchPlace {
    uint8_t* host = nullptr;
    uint32_t address3ds = 0;
    bool isSet() const { return host || address3ds; }
    bool inVram() const { return !host && address3ds; }
};

// A place in the file: a section and an offset into it.
struct BchRef {
    uint8_t section = 0;
    uint32_t offset = 0;
};

// One word of the relocation table, done (0x003FCE5C). The word at `at` now names `to`, in the form `type` gives:
// 0 to 4 and 9 the address, 3 the commands as read when they moved, 5 and 10 the physical address / 8, 6, 8, 11 and
// 13 the physical address less VRAM's, 7 and 12 the same with bit 31 set, 14 VRAM's physical address / 8 (no `to`).
// Type 15 stores nothing and is not kept.
struct BchRelocation {
    BchRef at;
    BchRef to;
    uint8_t type = 0;
};

// The two cursors 0x003FCCF8 hands the shader set-up: block A's, then block B's (its heap block while it is in VRAM).
struct BchCursors {
    BchPlace a;
    uint32_t aUsed = 0;
    uint32_t aSize = 0;
    BchPlace b;
    uint32_t bUsed = 0;
    uint32_t bSize = 0;
};

// The prepared file (0x34 bytes at BchResource +0xC4 on the 3DS, made in the load's heap; +0x20 to +0x30 cleared
// there, the rest set by 0x003FCCF8 once the header passes its checks).
struct H3dResource {
    static constexpr uint32_t k3dsSize = 0x34;
    bool filled = false;                    // ours: whether 0x003FCCF8 set +0x00 to +0x1C and +0x28 to +0x30
    BchPlace sections[kBchSectionCount];    // +0x00 to +0x24
    BchPlace appendStart;                   // +0x28: block A as it was before the relocation added to it
    const uint8_t* header = nullptr;        // +0x2C: the file
    BchPlace contents;                      // +0x30
    std::vector<BchRelocation> relocations; // the file's words 0x003FCE5C rewrote, in the table's order
    // The places 0x003FCE5C added to its list in block A (types 5 to 8 and 10 to 13 while the header's bit 2 is
    // clear), one word each from block A's start, in order.
    std::vector<BchRef> appended;
};

// 0x003FCE5C's answer: the list's start (block A) and its error bits.
struct BchRelocateResult {
    BchPlace listStart;
    uint32_t error = 0;
};

// 0x003FCE5C: every word of the relocation table, of which there are `count`, into `relocations` and the places it
// lists into `appended` (block A's words, from `cursors`).
BchRelocateResult relocateBch(std::vector<BchRelocation>& relocations, std::vector<BchRef>& appended,
                              const BchPlace* sections, const uint8_t* file, uint32_t fileSize, uint32_t count,
                              BchCursors& cursors);

// 0x003FCCF8 up to the shader set-up: the checks and the relocation, the error bits (negative when it stopped there).
int32_t prepareBch(H3dResource* h3d, uint8_t* file, uint32_t fileSize, const BchPlace* sections, BchCursors& cursors);

// 0x003FCCF8: the header's checks (0x80000020 for a part not aligned as the GPU needs, 0x80000040 for no "BCH",
// 0x80000002 and 0x80000004 for a version other than 0x21, 0x80000008 for a file already prepared), then the
// relocation and the shader set-up; the error bits, negative when it stopped.
int32_t setUpBch(H3dResource* h3d, uint8_t* file, uint32_t fileSize, const BchPlace* sections);

}  // namespace display
}  // namespace albw

#endif
