// Layout animations (BFLAN) read at run time, from the player's own copy, and applied to a layout so a page's panes sit where the game
// puts them after the animation has played (a button that slides in is off-screen in the file's base state). Read-only and safe on
// hostile input. tools/layout.py reads the same files for our surveys; the rules here are its rules plus the curve and tag details,
// which come from the files and from the game's own code (docs/touch-screen.md, "Layout animations").
//
// The format (little-endian, the same framing as a layout):
//   pat1: u16 order, u16 group count, u32 name offset, u32 groups offset, s16 start frame, s16 end frame, u8 child binding.
//   pai1: u16 frame size, u16 flags (bit 0 = loops), u16 file count, u16 target count, u32 target-table offset; file names at +20.
//         Each target: char[28] name, u8 tag count, u8 kind (0 a pane, 1 a material), 2 pad, u32 tag offsets (from the target).
//         Each tag: char[4] id ("FLPA" pane transform, "FLVI" visibility, "FLVC" vertex colors and pane alpha, "FLMC" material colors,
//         "FLTS" texture transforms, "FLTP" texture patterns, "FLFS", "FLAC"), u8 entry count, 3 pad, u32 entry offsets (from the tag).
//         Each entry: u8 index, u8 target, u8 curve type (1 step, 2 Hermite), pad, u16 key count, 2 pad, u32 keys offset (from the entry).
//         A Hermite key is { f32 frame, f32 value, f32 slope }; a step key is { f32 frame, u16 value, 2 pad }.
//   Pane transform targets: 0-2 translate x y z, 3-5 rotate x y z, 6-7 scale x y, 8-9 size width height. Visibility target 0 (step,
//   non-zero shows). Pane alpha is the vertex-color tag's target 16, 0 to 255.
// Key frames are in the animation's own time; pat1's frames name a stretch of a longer timeline and are not used. A curve is
// evaluated as the game's code does: the Hermite search and blend at 0x003FF720 (the basis constants are at 0x003FF880) and the step
// search at 0x003FEB54, both called from the tag walker at 0x003FE8C8.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "layout.h"

namespace albw_assets {

enum class AnimStatus {
    Ok,
    TooShort,
    BadMagic,
    BadByteOrder,
    BadHeader,
    BadSize,
    TooManyBlocks,
    BadBlock,
    BadTarget,       // a target, tag or entry table that runs past its block
    BadCurve,        // an unknown curve type, a key list past its block, or a key that is not a number
    TooMany,         // more targets, entries or keys than the caps
};
const char* anim_status_text(AnimStatus s);

constexpr size_t kMaxAnimTargets = 20000;
constexpr size_t kMaxAnimKeys = 500000;

enum class CurveType : uint8_t { Step = 1, Hermite = 2 };

struct AnimKey {
    float frame = 0, value = 0, slope = 0;     // a step key has no slope; its value is the u16, as a float
};

struct AnimCurve {
    uint8_t index = 0;          // the entry's first byte (a texture map or similar; 0 for pane transforms)
    uint8_t target = 0;
    CurveType type = CurveType::Hermite;
    std::vector<AnimKey> keys;
};

struct AnimTag {
    char id[5] = {0, 0, 0, 0, 0};          // "FLPA" ...
    std::vector<AnimCurve> curves;
};

struct AnimTarget {
    std::string name;
    bool material = false;
    std::vector<AnimTag> tags;
};

struct Anim {
    std::string name;
    uint32_t version = 0;
    uint16_t frame_size = 0;
    bool loops = false;
    int16_t start = 0, end = 0;            // pat1's stretch of the timeline (not used when evaluating)
    std::vector<std::string> groups, textures;
    std::vector<AnimTarget> targets;
};

// Reads an animation. `out` is cleared on any refusal.
AnimStatus anim_parse(const uint8_t* data, size_t n, Anim* out);

// The value of a curve at a frame, as the game's code evaluates it: a Hermite curve holds its first value before its first key and its
// last after its last, takes a key's value within 0.001 of the key (the next key's when two keys share a frame), and is a cubic
// Hermite between keys with the slopes in value per frame; a step curve holds the earlier key's value until within 0.001 of the next
// key. An empty curve is 0.
float curve_value(const AnimCurve& c, float frame);

// The frame an animation is evaluated at once the player has run `frame` frames: a looping animation wraps into [0, frame_size) (a
// frame size of 0 stays at 0), any other is held between 0 and frame_size.
float anim_frame(const Anim& a, float frame);

struct ApplyReport {
    int panes_posed = 0;         // distinct pane targets that matched a pane of the layout
    int unmatched = 0;           // pane targets whose name is not in the layout
    int skipped_tags = 0;        // tags read but not applied (the pane's other tags; a material's FLIM)
    int materials_posed = 0;     // material targets that changed a material of the layout
    int unmatched_materials = 0; // material targets whose name is not a material of the layout
    int material_colors = 0, texture_transforms = 0, texture_patterns = 0, alpha_refs = 0;   // curves applied, by tag (FLMC, FLTS, FLTP, FLAC)
    int vertex_colors = 0;       // FLVC curves applied to a corner color
};

// Poses the layout as the animation has it at `frame` (after anim_frame): translate, rotate, scale, size, visibility, alpha and corner
// colors of the panes it names, and the colors, texture transforms, texture patterns and alpha reference of the materials it names. Panes the animation does not name are
// left as they are, so several animations can be applied in turn.
void apply_anim(Layout* layout, const Anim& anim, float frame, ApplyReport* report = nullptr);

}  // namespace albw_assets
