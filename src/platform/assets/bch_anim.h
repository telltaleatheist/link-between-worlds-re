// The animations of a BCH file (nw::h3d), read as they are on disk: skeletal (bone transforms), material (colors, texture
// coordinate transforms, texture patterns) and camera headers. Curves keep file offsets: evaluate_curve decodes keys from the file's
// bytes at the moment of use (the caller keeps them alive). pose() turns a skeletal animation into each bone's local, world and
// skinning matrices through a model's bones (bch_model). Nothing draws. The layout, its sources and the evidence are in
// docs/animations.md.
//
// Hostile-safe like bch_model: every offset, count and length is checked against the file, counts are capped, a file that breaks a
// check is refused whole. What is wrong but not fatal is flagged on the curve or element (a curve that does not fit its file or uses an
// encoding this reader does not know evaluates to 0 and says so).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "bch.h"
#include "bch_model.h"

namespace albw_assets {

enum AnimKind : uint8_t { kAnimSkeletal = 0, kAnimMaterial = 1, kAnimVisibility = 2, kAnimCamera = 3 };
enum CurveInterp : uint8_t { kCurveStep = 0, kCurveLinear = 1, kCurveHermite = 2 };
// How a curve's keys are stored (the second type byte). Hermite: 0 frame, value, in and out slopes as floats (16 bytes a key);
// 1 12-bit frame + 20-bit value and two 16-bit slopes (8); 2 8-bit frame, 16-bit value, two 12-bit slopes (6); 3 floats with one
// slope (12); 4 16-bit frame and value, one 16-bit slope (6); 5 8-bit frame, 12-bit value, one 12-bit slope (4). Step and linear:
// 6 float frame and value (8); 7 12-bit frame + 20-bit value (4).
enum CurveQuant : uint8_t { kQuantHermite128 = 0, kQuantHermite64 = 1, kQuantHermite48 = 2, kQuantUnified96 = 3, kQuantUnified48 = 4,
                            kQuantUnified32 = 5, kQuantStepLinear64 = 6, kQuantStepLinear32 = 7 };
enum RepeatMode : uint8_t { kRepeatHold = 0, kRepeatWrap = 1, kRepeatMirror = 2 };

struct Curve {
    float start = 0, end = 0;               // the frame range the keys are relative to
    uint8_t pre = 0, post = 0;              // RepeatMode before the start and after the end
    uint8_t interp = 0, quant = 0;
    uint16_t key_count = 0;
    float value_scale = 1, value_offset = 0, frame_scale = 1, index_scale = 0;   // record +0x10, +0x14, +0x18, +0x1C
    uint32_t keys = 0;                      // file offset of the first key
    bool valid = false;                     // the keys fit the file, the count is not zero and the encoding is known
};

enum SlotState : uint8_t { kSlotAbsent = 0, kSlotConstant = 1, kSlotCurve = 2 };
struct Slot {
    uint8_t state = kSlotAbsent;
    float constant = 0;
    int32_t curve = -1;                     // index into Animation::curves
};

// A baked curve: one value (3 floats, or 4 for a rotation) for each whole frame, blended in between (USA 0068FD18 and 0068FC18).
// Record: +0 start, +4 end, +8 pre-repeat, +9 post-repeat, +0xC the values' offset.
struct Baked {
    float start = 0, end = 0;
    uint8_t pre = 0, post = 0;
    uint32_t data = 0;                      // file offset of the first value
    bool valid = false;                     // the values the frame range reaches fit the file
};
// A part of a primitive-7 element (translation, rotation as a quaternion, scale): absent, a constant (read when the file is read),
// or a baked curve.
struct Part7 {
    uint8_t state = kSlotAbsent;
    float constant[4] = {0, 0, 0, 0};
    Baked curve;
};

struct Element {
    std::string name;                       // a bone, a material, a mesh
    uint16_t target = 0;                    // the low half of the element's type word
    uint16_t primitive = 0;                 // the high half
    uint32_t flags = 0;
    uint8_t slot_count = 0;
    Slot slots[9];
    bool supported = false;                 // false: its layout is not known here; no slots
    Part7 scale7, rotation7, translation7;  // primitive 7 (a baked transform): scale, rotation (x y z w) and translation
    Baked visibility;                       // primitive 8: one bit a frame, from `visibility_bits`
    uint32_t visibility_bits = 0;           // the number of bits (frames); 1 means a constant
};

struct Animation {
    std::string name;
    uint8_t kind = 0;                       // AnimKind
    uint16_t flags = 0;                     // header word, low half
    bool loops = false;                     // flags bit 0
    float frame_count = 0;
    uint32_t declared_elements = 0;
    uint8_t camera_bytes[12] = {0};         // camera animations: header bytes +0x18 to +0x23 (the mode and the elements' indexes)
    std::vector<Element> elements;
    std::vector<Curve> curves;
    uint32_t unsupported_elements = 0;
    uint32_t invalid_curves = 0;
};

struct BchAnimations {
    uint8_t version = 0;
    std::vector<Animation> animations;
};

// Reads every skeletal, material, visibility and camera animation header, and the elements and curves of skeletal and material ones.
// `out` is cleared on any refusal. Limits: 4,096 animations per kind, 4,096 elements per animation, 1,048,576 curves per file.
BchStatus bch_read_animations(const uint8_t* data, size_t n, BchAnimations* out);

// The curve's value at `frame` (in the animation's frames), the repeat modes applied. False, with `out` 0, when the curve is not valid.
bool evaluate_curve(const uint8_t* file, size_t file_size, const Curve& c, float frame, float* out);
// An element's slots at `frame`: constants as stored, curves evaluated, absent slots 0. False when the element is not supported
// or a curve is not valid (those slots read 0).
bool evaluate_element(const uint8_t* file, size_t file_size, const Animation& a, const Element& e, float frame, float out[9]);

// A primitive-7 element at `frame`: which of its three parts are present, and their values (scale, quaternion, translation).
bool evaluate_element7(const uint8_t* file, size_t file_size, const Element& e, float frame, bool has[3], float scale[3], float quat[4], float trans[3]);
// A visibility element at `frame`: whether its target is shown. False when the element is not a visibility element or its bits do not
// reach the frame.
bool evaluate_visibility(const uint8_t* file, size_t file_size, const Element& e, float frame, bool* visible);

// The frame a camera animation plays at `frame`: wrapped when the loop flag is set, else held between 0 and the frame count (USA 00122688).
float camera_frame(const Animation& a, float frame);
// A camera animation's channels at `frame`. The header's bytes +0x1a to +0x21 each name an element (0xff: none): in the game's
// aim mode (byte +0x18 = 0) the first is the position (a transform, its translation slots), the second the point looked at, the
// third the roll, the sixth the field of view; the others are evaluated but their use is not checked.
struct CameraChannel {
    bool present = false;
    uint8_t element = 0xFF;
    uint8_t slots = 0;
    bool set[9] = {false};                  // a slot that is absent leaves the game's value alone
    float v[9] = {0};
};
struct CameraValues {
    uint8_t mode = 0;
    float frame = 0;
    CameraChannel channel[8];               // header bytes +0x1a to +0x21
};
bool evaluate_camera(const uint8_t* file, size_t file_size, const Animation& a, float frame, CameraValues* out);

struct Mat34 { float m[12]; };              // row-major 3x4: rotation and scale in the left 3x3, translation in the last column

// Each bone's local and world transform and its skinning matrix (world times inverse bind) at `frame`. The frame is wrapped by the
// animation's loop flag (modulo the frame count) or held at 0 and the frame count. A bone no element names keeps its bind transform.
// Elements that name no bone are counted in `unmatched`. False when the skeleton has no bones.
struct Pose {
    std::vector<Mat34> local, world, skin;
    std::vector<uint8_t> animated;          // 1 when an element drove the bone
    uint32_t unmatched = 0;
};
bool pose(const Model& skeleton, const uint8_t* file, size_t file_size, const Animation& a, float frame, Pose* out);

// The 3x4 matrix of scale, euler rotation (radians, applied about x, then y, then z) and translation.
Mat34 compose_transform(const float scale[3], const float rotation[3], const float translation[3]);
Mat34 multiply(const Mat34& a, const Mat34& b);

}  // namespace albw_assets
