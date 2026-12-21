// NintendoWare's h3d model state (its runtime's part of a model, 0x0056613C to 0x00566C0C): the sizes of the blocks a
// model's state needs, each material's state built from its material, and the skeleton's bones and poses, all read
// from a .bch file as its loader leaves it (docs/bch.md, "The models' objects"). 3DS-level: no game header, and what
// the game makes of it stays in the game's files. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_SDK_H3D_MODEL_H
#define ALBW_GAME_SDK_H3D_MODEL_H

#include <cstdint>
#include <vector>

#include "game/graphics/bch_file.h"

namespace albw {
namespace display {

// A word the original copies out of a file: where it was read, so that its value is the one the original reads
// there (the address a relocated or bound word names, else the file's own word). No file: the word is 0.
struct BchWordFrom {
    const H3dResource* file = nullptr;
    BchRef at;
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
    uint32_t m1C = 0;              // +0x1C
    uint16_t m20 = 0;              // +0x20: the parameters' +0x54
    uint16_t m22 = 0;              // +0x22: the parameters' +0x56
    // +0x24 to +0x4F: eleven words of -1, then the parameters' +0x6C to +0x80 (six) and +0x58 to +0x68 (five)
    uint32_t m24[11] = {~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u};
    uint32_t m50 = ~0u;            // +0x50: the parameters' +0x84
    uint8_t mE4 = 0;               // +0xE4
    float coordinators[3][6] = {}; // +0xE8, +0x100, +0x118: the parameters' +0x0C, +0x24, +0x3C
    uint32_t borders[3] = {~0u, ~0u, ~0u};   // +0x130: the three mappers' +0x0C
    BchWordFrom textureWords[6];   // +0x13C to +0x150: texture k's +8k and +8k+4, 0 with no texture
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


// 0x0056613C: the bytes of each block a model's state needs and each array's count and bytes in them (24 words: six
// blocks' bytes, then count and bytes pairs), for the model whose record is at `model` (`m` its bytes) and `sets`
// texture coordinate sets.
void h3dModelSizes(uint32_t s[24], const H3dResource& h, BchRef model, const uint8_t* m, uint32_t sets);

// Where material `i` of the model is (0x2C bytes in the list at the record's +0x34), `faultAt` the original's read.
BchRef h3dMaterialAt(const H3dResource& h, BchRef model, uint32_t i, uint32_t faultAt);

// 0x00566A28 (with 0x00566508): a set of material states built in `states` and their work arrays laid out in `work`
// (the sizes' first two blocks; null when the heap had no room; `workAt` the work block's 3DS address, which its
// arrays' places are counted from), each state filled from its material.
void h3dBuildStates(BchStateSet& u, const H3dResource& h, BchRef model, const uint32_t* s, void* states, void* work,
                    uint32_t workAt);

// 0x00566350 (with 0x00566750): the skeleton's arrays laid out in `block` (the sizes' third; `blockAt` its 3DS
// address), each bone's number and inverse matrix, then each bone's pose.
void h3dBuildSkeleton(BchSkeleton& sk, const H3dResource& h, BchRef model, const uint8_t* m, const uint32_t* s,
                      void* block, uint32_t blockAt);

// 0x005666D4: the model's bits copied into `block` (the sizes' fourth; `blockAt` its 3DS address), for the model whose
// record is at `model` (`m` its bytes).
void h3dBuildBits(BchBits& b, const H3dResource& h, BchRef model, const uint8_t* m, const uint32_t* s, void* block,
                  uint32_t blockAt);

}  // namespace display
}  // namespace albw

#endif
