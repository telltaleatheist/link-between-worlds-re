// A .bch file as the game's loader prepares it (BchResource::create_, 0x00233F4C), in native objects: the file's parts
// where the loader put them, and what each relocated word of the file names (docs/bch.md). The original rewrites the
// file's words in place with 32-bit addresses; here the file's bytes stay as they were read and each word's meaning
// is kept as a section and an offset (#847). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_GRAPHICS_BCH_FILE_H
#define ALBW_GAME_GRAPHICS_BCH_FILE_H

#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

#include "game/sdk/gr_shader.h"

namespace albw_gfx {
namespace record {
class FileLists;
}
}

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

// One of a uniform record's eight slots, and of a shader object's seven (8 bytes; 0x003CBE60 makes one).
using UniformSlot = nn::gr::BindSymbol;

// The object 0x003FC8DC makes for a shader record (0x104 bytes in block A on the 3DS): the SDK's shader set up from
// the record's binary, and the slots of the uniforms TexMtx0, TexMtx1, TexMtx2, TexTran, TexcMap, MatAmbi and MatDiff.
struct BchShaderObject {
    static constexpr uint32_t k3dsSize = 0x104;
    nn::gr::Shader shader;   // +0x00
    UniformSlot slots[7];    // +0xCC
};

// What 0x003FC8DC writes into one of the contents' shader records (+0x08 to +0x1C and +0x24), kept beside the file
// (#847): the object it made for the record in block A, and the three command lists it wrote into block B's host
// block (the heap's while block B is in VRAM), each as an offset there and a length in words: the full commands,
// the constants and outputs, and those after the mode.
struct BchShaderSetUp {
    BchRef record;                        // where the record is
    BchShaderObject* object = nullptr;    // +0x24
    uint32_t objectAt = 0;                // ours: the object's offset in block A, where the original builds it
    const uint8_t* binary = nullptr;      // ours: the record's shader binary (+0x00), whose words the object names
    uint32_t start[3] = {};               // +0x08, +0x10, +0x18
    uint32_t words[3] = {};               // +0x0C, +0x14, +0x1C
};

struct H3dResource;

// A pointer word of a model's records that 0x003FC460 wrote (a material's shader, LUT entries and textures), kept
// beside the file as its relocated words are (#847): the word at `at` now names `to` in `file` (the file itself, or
// one create_ looks in after it), whose bytes are at the place `place` (`to`'s section, or the commands as read for
// type 3's when the commands moved); or, with no `file`, 0.
struct BchBinding {
    BchRef at;
    const H3dResource* file = nullptr;
    BchRef to;
    uint8_t place = 0;
};

// Where 0x003FC354 wrote a material's texture commands over the file: the list's pointer word (`at`), the place and
// offset written and the number of words, and whether the length after the pointer was set (with the pointer stored
// back as it was).
struct BchTextureList {
    BchRef at;
    uint8_t place = 0;
    uint32_t offset = 0;
    uint32_t words = 0;
    bool lengthSet = false;
};

// The prepared file (0x34 bytes at BchResource +0xC4 on the 3DS, made in the load's heap; +0x20 to +0x30 cleared
// there, the rest set by 0x003FCCF8 once the header passes its checks).
// A word 0x003FD0C8 wrote, kept so the words it wrote are known (#847): the place its bytes are at (one of the file's
// parts, or the commands as read) and the offset there. Its value is the file's bytes there.
struct BchReleased {
    uint8_t place = 0;
    uint32_t offset = 0;
};

// A number the game wrote over a word of a prepared file that the relocation had rewritten (#847).
struct BchGiven {
    BchRef at;
    uint32_t value = 0;
};

struct H3dResource {
    static constexpr uint32_t k3dsSize = 0x34;
    bool filled = false;                    // ours: whether 0x003FCCF8 set +0x00 to +0x1C and +0x28 to +0x30
    BchPlace sections[kBchSectionCount];    // +0x00 to +0x24
    BchPlace appendStart;                   // +0x28: block A as it was before the relocation added to it
    uint8_t* header = nullptr;              // +0x2C: the file
    BchPlace contents;                      // +0x30
    std::vector<BchRelocation> relocations; // the file's words 0x003FCE5C rewrote, in the table's order
    std::vector<uint32_t> relocationsByPlace;   // ours: their numbers in the order of their words' places
    // The places 0x003FCE5C added to its list in block A (types 5 to 8 and 10 to 13 while the header's bit 2 is
    // clear), one word each from block A's start, in order.
    std::vector<BchRef> appended;
    std::vector<BchShaderSetUp> shaders;    // the shader records 0x003FC8DC set up, in the contents' order
    // The objects themselves: a native object holds host pointers and does not fit the original's 0x104 bytes, so
    // each is kept here and its place in block A is a number (#847).
    std::deque<BchShaderObject> objects;
    std::vector<BchBinding> bindings;       // the words 0x003FC460 wrote, in its order (a word's last one holds)
    std::vector<BchTextureList> textureLists;   // what 0x003FC354 wrote, in its order
    std::vector<BchReleased> released;          // the words 0x003FD0C8 wrote, in its order
    std::vector<BchGiven> given;                // each word once, with the last number written
    std::shared_ptr<const albw_gfx::record::FileLists> lists;   // ours: what the file's own command lists say, read when it was first prepared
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

// 0x003FC8DC: an object and its command lists for each of the contents' shader records (+0x18, +0x1C), the objects
// and their work buffers in block A and the commands in block B, from the cursors on.
void setUpShaders(H3dResource& h3d, BchCursors& cursors);

// 0x003FCCF8: the header's checks (0x80000020 for a part not aligned as the GPU needs, 0x80000040 for no "BCH",
// 0x80000002 and 0x80000004 for a version other than 0x21, 0x80000008 for a file already prepared), then the
// relocation and the shader set-up; the error bits, negative when it stopped.
int32_t setUpBch(H3dResource* h3d, uint8_t* file, uint32_t fileSize, const BchPlace* sections);

// 0x003FD0C8: a prepared file let go of, as a .bch resource's delete does when its +0x11D is set (the header's bit 1
// set and bit 2 clear; with bit 2 set it answers 0x80000010 and does nothing; with bit 1 clear, 0): every model's
// materials' shader, LUT entries and textures cleared to 0 (+0x08 and +0x8C to +0xA0 of their parameters, +0x04 to
// +0x0C of the material), +0x4C and +0x50 of each entry of the contents' list at +0x3C whose byte +0x28 has bit 3,
// then each relocated word turned back into a number (0x003FC784), the header's bit 1 cleared and the prepared file's
// +0x2C (the file) cleared. The file's bytes then hold the original's numbers: the relocation and the bindings are
// gone from `h3d`. The answer is the error bits.
uint32_t releaseBch(H3dResource* h3d);

// 0x00564ABC: the number of the entry named `name` (`length` bytes) in one of the contents' sections of `h3d` (the
// section's count at the contents' `countAt`, its name tree's pointer after it), or 0xFFFF.
uint16_t findName(const H3dResource& h3d, uint32_t countAt, const char* name, uint32_t length);

// 0x003FC460: the materials of the model the contents' word at `modelAt` points to (in `h3d`'s file), given what
// their names name in `names` (the file itself, or one create_ looks in after it): each material's shader, its LUT
// entries and its three textures, where the word is still 0; and, once it found a texture, its texture units'
// commands written into its command list (0x003FC354; into the commands as read, `commandsRead`, when the commands
// moved to VRAM). The error bits (bit 31 with each): 0x80000010 a shader not found, 0x80000020 a LUT table,
// 0x80000008 a texture.
uint32_t bindMaterials(H3dResource& h3d, BchRef modelAt, const H3dResource* names, const BchPlace& commandsRead,
                       const BchPlace& commands);

// 0x003FD1EC: the light record at `record` (one of the contents' list at +0x3C) given its two LUT entries (+0x4C and
// +0x50) by their names in `luts` (the render manager's LUT file), where each is still 0. The error bits: 0x80000020
// a LUT table not found. FIX (A): no `luts`, or records past their parts, stop where the original reads them.
uint32_t bindLightLuts(H3dResource& h, BchRef record, const H3dResource* luts);

// 0x00564ABC over a name tree anywhere in the file: its count (16 bits) at `countAt`, the tree's pointer 4 bytes on.
uint16_t findName(const H3dResource& h3d, BchRef countAt, const char* name, uint32_t length);

// A pointer word of the file as the original reads it: where it points (a part and an offset, the commands as read
// for type 3 once they moved), the host bytes there and how many bytes of the part follow them. FIX (A): a word the
// relocation didn't make an address in main memory (not in the table, a GPU form, a part in VRAM, past its part) is
// used by the original as an address the PC has nothing of (docs/fixes.md).
struct BchTarget {
    BchRef ref;
    uint8_t* host = nullptr;
    uint32_t room = 0;
    const H3dResource* file = nullptr;   // the file the place is in
    uint8_t place = 0;                   // where its bytes are: ref's section, or the commands as read (type 3)
};

// Whether the word at `at` is not 0 as the original reads it (what 0x003FC460 bound there, else a relocated word,
// else the file's own word), and where it points; `faultAt` is the original's read of the word.
bool bchIsSet(const H3dResource& h3d, BchRef at, uint32_t faultAt);
BchTarget bchTarget(const H3dResource& h3d, BchRef at, uint32_t faultAt);

// The file's own bytes at `at` (the commands as read for the commands once they moved), `bytes` of them there. FIX
// (A): past its part, a fault at `faultAt`.
const uint8_t* bchBytes(const H3dResource& h3d, BchRef at, uint32_t bytes, uint32_t faultAt);

// The name the word at `at` points to (0x00103CBC, strlen, gives `length`). FIX (A): one with no end in its part is
// read by the original on into whatever follows it, a fault at `faultAt`.
const char* bchName(const H3dResource& h3d, BchRef at, uint32_t& length, uint32_t faultAt);
// The number the original reads in a word of the file, where it uses the word as a number (a sort key): the 3DS
// address of what a bound word names (0x003FC460), of what a relocated word names (types 0 to 4 and 9; type 3 the
// commands as read once they moved), else the file's own word. FIX (A): a word relocated into a GPU form stops at
// `faultAt` (no caller reads one as a number).
uint32_t bchWordValue(const H3dResource& h3d, BchRef at, uint32_t faultAt);
// The number the original reads in a word of the file, a GPU form included: as bchWordValue, but a word the relocation
// made a GPU form (types 5 to 8 and 10 to 14) reads as that form (an index stream's address, 0x005688C0).
uint32_t bchWordAsRead(const H3dResource& h3d, BchRef at, uint32_t faultAt);
// `value` written over the word at `at`, which bchWordAsRead reads from then on, until the file is let go of or prepared again.
void bchGive(H3dResource& h3d, BchRef at, uint32_t value);

// Where entry `i` of one of the contents' lists is (the list's pointer at the contents' `listAt`: +0x00 the models,
// +0x60, +0x6C and +0x78 the animations), the list read as create_ reads it (`faultAt`).
BchRef bchEntryAt(const H3dResource& h3d, uint32_t listAt, uint32_t i, uint32_t faultAt);

}  // namespace display
}  // namespace albw

#endif
