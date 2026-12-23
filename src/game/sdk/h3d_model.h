// NintendoWare's h3d model state (its runtime's part of a model, 0x0056613C to 0x00566C0C): the sizes of the blocks a
// model's state needs, each material's state built from its material, and the skeleton's bones and poses, all read
// from a .bch file as its loader leaves it (docs/bch.md, "The models' objects"). 3DS-level: no game header, and what
// the game makes of it stays in the game's files. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_SDK_H3D_MODEL_H
#define ALBW_GAME_SDK_H3D_MODEL_H

#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/graphics/bch_file.h"

namespace albw {
namespace display {

// A word the original copies out of a file: where it was read, so that its value is the one the original reads
// there (the address a relocated or bound word names, else the file's own word). No file: the word is `own`.
struct BchWordFrom {
    const H3dResource* file = nullptr;
    BchRef at;
    uint32_t own = 0;   // with no file: the word itself, for what the game made and no file has
};

// A material's state (0x154 bytes on the 3DS): 0x00566A28 builds it, 0x00566508 fills it from the material.
struct BchMaterialState {
    static constexpr uint32_t k3dsSize = 0x154;
    uint16_t flags = 0x100;        // +0x00: the parameters' +0x04 added; 0x100 cleared after when bit 0 is clear
    uint8_t formatC = 0;           // +0x02: bit k set when texture k's format (its +0x18) is 0xC
    uint8_t m03 = 0;               // +0x03: the parameters' byte +0xA4, its high four bits
    uint32_t words = 0;            // +0x04: the words of each of the two work arrays
    bool hasParameters = false;    // ours: whether +0x08 and +0xE8 to +0x12F were written
    uint32_t m08 = 0;              // +0x08: the parameters' +0xC0
    uint32_t m0C = 0;              // +0x0C
    uint32_t m10 = 0;              // +0x10
    uint32_t* work[2] = {};        // +0x14, +0x18: in the unit's second block
    uint32_t workAt[2] = {};       // ours: their 3DS addresses (from 0 when the block was not made)
    uint32_t workRoom[2] = {};     // ours: the words from each to the end of that block
    uint32_t m1C = 0;              // +0x1C
    uint16_t m20 = 0;              // +0x20: the parameters' +0x54
    uint16_t m22 = 0;              // +0x22: the parameters' +0x56
    // +0x24 to +0x4F: eleven words of -1, then the parameters' +0x6C to +0x80 (six) and +0x58 to +0x68 (five)
    uint32_t m24[11] = {~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u};
    uint32_t m50 = ~0u;            // +0x50: the parameters' +0x84
    // The rows of the shader's TexMtx0, TexMtx1 (three each) and TexMtx2 (two), and its TexTran, from the last time 0x003FA8AC made them.
    // FIX (A): nothing writes them before; what is left out then is what the heap held on the 3DS, and 0 here (docs/fixes.md).
    float texMtx[8][4] = {};       // +0x54
    float texTran[4] = {};         // +0xD4
    uint8_t mE4 = 0;               // +0xE4: 1 once a texture's move was put in +0xD4
    float coordinators[3][6] = {}; // +0xE8, +0x100, +0x118: the parameters' +0x0C, +0x24, +0x3C
    uint32_t borders[3] = {~0u, ~0u, ~0u};   // +0x130: the three mappers' +0x0C
    BchWordFrom textureWords[6];   // +0x13C to +0x150: texture k's +8k and +8k+4, 0 with no texture
    // Ours: a list of lights too long for the block of the work arrays (0x005655D0), and its words; 0 for one that is in there.
    static constexpr uint32_t kLongestLights = 18 + 14 * 8 + 2 + 2 + 2;
    uint32_t longLights[kLongestLights];
    uint32_t longWords = 0;
};

// A bone's pose (0x40 bytes, here as there): its flags with bit 1 set, its scale and its local matrix (3x4).
struct BchBonePose {
    uint32_t flags;      // +0x00
    float scale[3];      // +0x04
    float matrix[12];    // +0x10
};
static_assert(sizeof(BchBonePose) == 0x40, "a bone's pose is 0x40 bytes, as on the 3DS");

// The skeleton (0x24 bytes at the model's +0x28; 0x00566350), its arrays in one block of the model's heap.
struct BchSkeleton {
    uint8_t flags = 0;              // +0x00: bit 0 set when a bone's flags have any of 0x70000
    bool flagsWritten = false;      // ours: whether +0x00 was written
    uint8_t kind = 0;               // +0x01: the model's byte +1
    uint16_t* ids = nullptr;        // +0x04: each bone's +0x04
    uint32_t idCount = 0;           // +0x08
    BchBonePose* poses = nullptr;   // +0x0C
    uint32_t poseCount = 0;         // +0x10
    float (*inverses)[12] = nullptr;   // +0x14: each bone's +0x2C inverted (0x30 bytes each)
    uint32_t inverseCount = 0;      // +0x18
    uint8_t* m1C = nullptr;         // +0x1C: 12 bytes a bone, for a model whose byte +1 is 2
    uint32_t m1CCount = 0;          // +0x20
    std::vector<bool> inverted;     // ours: whether each inverse was written (a matrix with no inverse leaves it)
    void* block = nullptr;          // ours: the arrays' block (an instance's, 0x00522E1C)
};

// A copy of the model's bits (12 bytes; 0x005666D4): the record's +0x7C, +0x80 of them, in a block of the model's
// heap.
struct BchBits {
    uint8_t* bits = nullptr;   // +0x00: in the block (null when the copy has no bytes)
    uint32_t count = 0;        // +0x04: the bits
    uint8_t filled = 0;        // +0x08: 1 once copied
    void* block = nullptr;     // ours: the block (an instance's, 0x00522F44)
};

// One of a model object's two sets of material states (12 bytes; 0x00566A28 fills one).
struct BchStateSet {
    BchMaterialState* states = nullptr;   // +0x00: in `block`
    uint32_t count = 0;                   // +0x04
    int32_t m08 = 0;                      // +0x08: -1 once read
    bool m08Written = false;              // ours: the constructor leaves +0x08
    void* block = nullptr;                // ours: the states' block (+0x4C bytes)
    void* workBlock = nullptr;            // ours: the work arrays' block (+0x50 bytes)
};


// A mesh's culling tree (docs/bch.md, "A model's culling trees"): the model record's +0x68 table holds one 0x1C-byte
// record a mesh, +0x00 its nodes (8 bytes each: +0 the first child, the node itself for a leaf; +2 the node to go on
// to, the node itself at the end; +3 its first segment; +4 its segments), +0x04 their count, +0x08 and +0x0C an array
// as long (not read here), +0x10 the segments (8 bytes each: the start, bit 31 of the first one's the shift, and the
// length), +0x14 their count.

// 0x00566D08's entry (8 bytes): room for a box (0x18 bytes: the least x, y and z, then the most) for each node of a
// mesh's tree, which the culling (0x00567198) reads.
struct H3dNodeBoxes {
    float (*boxes)[6] = nullptr;   // +0x00
    uint32_t at = 0;               // ours: their 3DS address (0 for none)
    uint32_t count = 0;            // +0x04
};

// 0x00566E28's entry (12 bytes): room for the runs of a mesh's segments the culling keeps (0x005688C0): each its start
// and length words.
struct H3dRuns {
    uint32_t (*runs)[2] = nullptr;   // +0x00
    uint32_t at = 0;                 // ours: their 3DS address (0 for none)
    uint32_t count = 0;              // +0x04
    uint8_t used = 0;                // +0x08
};

// What a culling looks through (0x80 bytes on the caller's stack): a box (+0x00, the least then the most) and up to
// six planes (+0x18, 0x10 bytes each: a point is outside when x * a + y * b + z * c + d is above 0), whether the box is
// used (+0x78) and how many planes (+0x79).
struct H3dCullView {
    float box[6] = {};
    float planes[6][4] = {};
    uint8_t hasBox = 0;
    uint8_t planeCount = 0;
};

// Where 0x00567198 is in a tree between calls (8 bytes on 0x005688C0's stack): the node to start from, the run found
// (its first segment and how many) and the segments' shift.
struct H3dCullCursor {
    uint16_t node = 0;    // +0x00
    uint8_t start = 0;    // +0x02
    uint8_t count = 0;    // +0x03
    uint8_t shift = 0;    // +0x04
};

// 0x00566D08: for each record of the model's table, its nodes' boxes laid out in `block` (the sizes' fifth; `blockAt`
// its 3DS address): `entries` (the record count of them) then each one's boxes. FIX (A): with records and no block,
// the original writes them from address 0.
void h3dBuildNodeBoxes(H3dNodeBoxes*& entries, uint32_t& entriesAt, uint32_t& count, const H3dResource& h, BchRef model,
                       const uint32_t* s, void* block, uint32_t blockAt);

// The host bytes the blocks of h3dBuildNodeBoxes and h3dBuildRuns hold for the model whose record is at `model`.
std::size_t h3dNodeBoxesHostBytes(const H3dResource& h, BchRef model);
std::size_t h3dRunsHostBytes(const H3dResource& h, BchRef model);

// 0x00566E28: for each record, room for (its segments + 1) / 2 runs (a byte) laid out in `block` (the sizes' sixth):
// `entries`, then each one's runs. FIX (A): as h3dBuildNodeBoxes.
void h3dBuildRuns(H3dRuns*& entries, uint32_t& entriesAt, uint32_t& count, const H3dResource& h, BchRef model,
                  const uint32_t* s, void* block, uint32_t blockAt);

// 0x00567198: the next run of the tree at `record` (the table's, `file` its file) whose nodes `view` does not leave
// out, from the cursor's node: its first segment and count in the cursor, the cursor moved past it (to the node count
// at the end); 1 when one was found, else 0.
int32_t h3dCullNext(const H3dResource& file, BchRef record, H3dCullCursor& cursor, const H3dNodeBoxes& boxes,
                    const H3dCullView& view);

// 0x005688C0: mesh `mesh`'s runs through `view`, written in `runs` (`used` counted from 0): each the first segment's
// start and the last one's length plus the distance between their starts, shifted by the first one's bit 31.
void h3dCullMesh(const H3dResource& file, BchRef mesh, H3dRuns& runs, const H3dNodeBoxes& boxes,
                 const H3dCullView& view);

// 0x0056613C: the bytes of each block a model's state needs and each array's count and bytes in them (24 words: six
// blocks' bytes, then count and bytes pairs), for the model whose record is at `model` (`m` its bytes) and `sets`
// texture coordinate sets.
void h3dModelSizes(uint32_t s[24], const H3dResource& h, BchRef model, const uint8_t* m, uint32_t sets);

// Where material `i` of the model is (0x2C bytes in the list at the record's +0x34), `faultAt` the original's read.
BchRef h3dMaterialAt(const H3dResource& h, BchRef model, uint32_t i, uint32_t faultAt);

// 0x00566C34: state `st` of the model's material `i` given its textures' words and formats again, after the file's textures
// moved (docs/bch.md, "Back from VRAM").
void h3dTakeTextures(const H3dResource& h, BchRef model, uint16_t i, BchMaterialState& st);

// 0x00566A28 (with 0x00566508): a set of material states built in `states` and their work arrays laid out in `work`
// (the sizes' first two blocks; null when the heap had no room; `workAt` the work block's 3DS address, which its
// arrays' places are counted from), each state filled from its material.
void h3dBuildStates(BchStateSet& u, const H3dResource& h, BchRef model, const uint32_t* s, void* states, void* work,
                    uint32_t workAt);

// 0x00566350 (with 0x00566750): the skeleton's arrays laid out in `block` (the sizes' third; `blockAt` its 3DS
// address), each bone's number and inverse matrix, then each bone's pose.
void h3dBuildSkeleton(BchSkeleton& sk, const H3dResource& h, BchRef model, const uint8_t* m, const uint32_t* s,
                      void* block, uint32_t blockAt);

// 0x00566750: every joint's pose put back as the model's file has it, and marked as moved.
void h3dRestJoints(const H3dResource& h, BchRef model, BchSkeleton& sk);

// 0x005666D4: the model's bits copied into `block` (the sizes' fourth; `blockAt` its 3DS address), for the model whose
// record is at `model` (`m` its bytes).
void h3dBuildBits(BchBits& b, const H3dResource& h, BchRef model, const uint8_t* m, const uint32_t* s, void* block,
                  uint32_t blockAt);

}  // namespace display
}  // namespace albw

#endif
