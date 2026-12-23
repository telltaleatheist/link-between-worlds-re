// NintendoWare's h3d animation binding (0x003FA0B0 to 0x003FB1CC, 0x005675BC): an animation's tracks matched by name
// to a model's bones, materials or shapes, its textures to the file's, and the materials an animation moves marked in
// their states, all read from a .bch file as its loader leaves it (docs/bch.md, "The animations' objects").
// 3DS-level: no game header, and what the game makes of it stays in the game's files. The binary has no type names;
// these names are ours.
#ifndef ALBW_GAME_SDK_H3D_ANIMATION_H
#define ALBW_GAME_SDK_H3D_ANIMATION_H

#include <cstdint>

#include "game/graphics/bch_file.h"
#include "game/sdk/h3d_model.h"

namespace albw {
namespace display {

// A track's target in the model for each of an animation's tracks (8 bytes: a pointer and a count), 0xFFFF for none.
struct H3dTargets {
    uint16_t* data = nullptr;   // +0x00
    uint32_t size = 0;          // +0x04
};

// A texture of the file for each of a material animation's textures (8 bytes: a pointer and a count); each the word
// the original copies from the contents' texture list, or none.
struct H3dTextures {
    BchWordFrom* data = nullptr;   // +0x00: 4 bytes each on the 3DS
    uint32_t size = 0;             // +0x04
};

// What a curve was read from last (0x20 bytes), one for each curve of a playing animation (h3d_keys.h): the span between
// two of its keys, as a cubic of the frames gone by since the first of them.
struct H3dFrame {
    uint32_t key = 0;       // +0x00: the key the next span starts at: its place in its part of the file, and 1 (on the
                            // 3DS its address); 0 with none
    int32_t rounds = 0;     // +0x04: how many times round the curve the span is
    float from = 0.0f;      // +0x08: the frame the span starts at
    float until = 0.0f;     // +0x0C: the frame it ends at
    float part[4];          // +0x10: the cubic's parts, the constant one first; not written until a span is read
};
static_assert(sizeof(H3dFrame) == 0x20, "a curve's span is 0x20 bytes on the 3DS");

// The spans of an animation's curves (8 bytes: a pointer and a count).
struct H3dFrames {
    H3dFrame* data = nullptr;   // +0x00
    uint32_t size = 0;          // +0x04
};

// 0x003FAF74: the spans' array over `data` (`count` of them), each 0, 0, 0.0, 0.0. FIX (A): with no array and a
// count, the original writes through null.
void h3dInitFrames(H3dFrames& f, H3dFrame* data, uint32_t count);

// 0x003FAEF8: each of the array's frames 0, 0, 0.0, 0.0 again.
void h3dClearFrames(const H3dFrames& f);

// 0x003FA3F4: the targets' array over `data` (`count` halfwords), each 0xFFFF. FIX (A): with no array and a count,
// the original writes through null.
void h3dInitTargets(H3dTargets& t, uint16_t* data, uint32_t count);

// 0x003FB198: the textures' array over `data` (`count` words), each 0. FIX (A): the same.
void h3dInitTextures(H3dTextures& t, BchWordFrom* data, uint32_t count);

// What an animation's tracks are matched to (by the name each track's entry names, through 0x00564ABC): bones
// (0x003FA1C8, the model's record +0x74, in the model's own file), materials (0x003FA0B0, +0x38) or shapes (0x003FA2E0, +0x88). A track whose
// kind (+0x04) is 0x30 takes 0. The answer: 0x80000001 for more tracks than room, else 0x80008000 when none matched,
// 0x4000 when some name was not found, 0.
enum class H3dTargetKind { kBones, kMaterials, kShapes };
uint32_t h3dBindTargets(H3dTargets& t, const H3dResource& h, BchRef animation, const H3dResource& modelFile, BchRef model,
                        H3dTargetKind kind);

// 0x003FB084: for each texture name of the animation (+0x18, +0x1C) whose word is 0, the texture of that name in
// `file`'s contents (+0x24, through +0x28's name tree), else 0; the rest of the array 0. The answer as above.
uint32_t h3dBindTextures(H3dTextures& t, const H3dResource& h, BchRef animation, const H3dResource& file);

// 0x005675BC: for each track matched to a material, its state's flags marked by the track's kind: 0x200 for 7 to 11,
// with 0x400 for 1 to 11 when one of the six nibbles of its +0x08 is the kind less one; 0x800 for 0x12; 0x8000 for
// 0x0C, 0x0E and 0x10; 0x1000, 0x2000 and 0x4000 for 0x13 to 0x15, 0x16 to 0x18 and 0x19 to 0x1B.
void h3dMarkStates(const H3dResource& h, BchRef animation, BchStateSet* states, const H3dTargets& t);

}  // namespace display
}  // namespace albw

#endif
