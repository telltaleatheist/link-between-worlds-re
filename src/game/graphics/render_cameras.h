// The cameras and projections the render singleton at 0x0070B960 makes (docs/render-task.md, "The render singleton"):
// sead's projection objects (a base of vtable 0x006F4F20 and the perspective, frustum, orthographic and direct kinds),
// its cameras (a base of vtable 0x006F7500, the look-at and direct kinds), and the two camera sets that hold them, of
// 0x528 and 0x80C bytes. The kinds are read from what each constructor stores and from the vtables' code; the names
// are sead's where its own code shows them and ours otherwise.
#ifndef ALBW_GAME_GRAPHICS_RENDER_CAMERAS_H
#define ALBW_GAME_GRAPHICS_RENDER_CAMERAS_H

#include <cstdint>

#include "game/sead/disposer.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

// The screen's z flip every projection copies when it is made: 0x00715168 (-1) and 0x0071516C (0).
extern float gDeviceZScale;    // 0x00715168
extern float gDeviceZOffset;   // 0x0071516C

// The projection base (vtable 0x006F4F20, 0x94 bytes): dirty and a second flag set, the device's posture (0x00715164)
// and z flip copied. The two matrices (+0x08, +0x48) are left as the memory was.
struct Projection {
    Projection();
    uint8_t dirty = 1;       // +0x04
    uint8_t m05 = 1;         // +0x05
    uint8_t posture;         // +0x88
    float zScale;            // +0x8C
    float zOffset;           // +0x90
};

// 0x00498624 (vtable 0x006F6FFC, 0xB8 bytes): near 1, far 10000, a field of view of pi/4 with the sine, cosine and
// tangent of half of it, an aspect of 4/3 and no lens shift (sead's Vector2f::zero, 0x0072599C).
struct PerspectiveProjection : Projection {
    PerspectiveProjection();
    // 0x00498564: the given near, far, field of view and aspect, the sine, cosine and tangent of half the field of
    // view, and no lens shift.
    PerspectiveProjection(float nearZ, float farZ, float fovy, float aspect);
    float nearZ = 0, farZ = 0;   // +0x94
    float fovy = 0;              // +0x9C
    float sinHalf = 0, cosHalf = 0, tanHalf = 0;   // +0xA0
    float aspect = 0;            // +0xAC
    float offset[2] = {};        // +0xB0
};

// 0x00494EC0 (vtable 0x006F69D8, 0xAC bytes): near 1, far 10000, top 0.5, bottom -0.5, left -2/3, right 2/3.
struct FrustumProjection : Projection {
    FrustumProjection();
    float nearZ, farZ, top, bottom, left, right;   // +0x94
};

// 0x004928E8 (vtable 0x006F5CBC, 0xAC bytes): near 0, far 1, top 0.5, bottom -0.5, left -0.5, right 0.5.
struct OrthoProjection : Projection {
    OrthoProjection();
    float nearZ, farZ, top, bottom, left, right;   // +0x94
};

// 0x00494058 (vtable 0x006F67AC, 0xD4 bytes): a 4x4 matrix given directly, the identity (0x007A9860) at first
// (0x001150B8).
struct DirectProjection : Projection {
    DirectProjection();
    float matrix[16];   // +0x94
};

// The camera base (vtable 0x006F7500): its view matrix (3x4) at +4, the identity (0x007A96F0) at first.
struct Camera {
    Camera();
    float view[12];   // +0x04
};

// The look-at camera (vtable 0x006F5108, 0x58 bytes): its eye, target and up.
struct LookAtCamera : Camera {
    LookAtCamera() = default;
    // Slot +0x10 (0x0057DAC0): the view matrix from the eye, target and up into `out`; nothing when the eye and the
    // target are equal.
    void updateMatrix(float out[12]) const;
    float eye[3];      // +0x34
    float target[3];   // +0x40
    float up[3];       // +0x4C
};

// The direct camera (vtable 0x006F50DC, 0x64 bytes): a view matrix given directly, the identity at first.
struct DirectCamera : Camera {
    DirectCamera();
    // Slot +0x10 (0x0057D9FC): the given matrix copied into `out` (0x001151EC).
    void updateMatrix(float out[12]) const;
    float matrix[12];   // +0x34
};

// 0x0026ED38 (0x528 bytes, vtable 0x006D7880, a disposer at +0 in the current heap): a look-at camera at +0x10 (eye
// (0, 0, 10), target the origin, up +y), a perspective projection at +0x68, a direct camera at +0x190 and a direct
// projection at +0x1F4, then words, bytes and 0x210 cleared bytes; both cameras' matrices brought up to date.
struct CameraSet {
    static constexpr uint32_t k3dsSize = 0x528;
    explicit CameraSet(uint32_t address3ds);
    sead::IDisposer disposer;            // +0x000
    LookAtCamera lookAt;                 // +0x010
    PerspectiveProjection perspective;   // +0x068
    DirectCamera direct;                 // +0x190
    DirectProjection directProjection;   // +0x1F4
    uint32_t m2C8 = 0;                   // +0x2C8
    uint8_t m2CC[5] = {};                // +0x2CC
    uint8_t cleared[0x210] = {};         // +0x2D4
    uint32_t m4E4[11] = {};              // +0x4E4 to +0x50C
    int32_t m510 = -1;                   // +0x510
    uint32_t m514[4] = {};               // +0x514 to +0x520
    uint8_t m524 = 1;                    // +0x524
};

// What 0x003E22D4 gives the stereo set's +0x798 (0x60 bytes; 0x003E2E74 sets +0x50 and +0x5C first): every float 0 but
// +0x48, the fifth float of the console's stereo camera settings.
struct StereoParams {
    StereoParams();   // 0x003E2E74, then 0x003E22D4
    float values[24];   // +0x00 to +0x5C
};

// 0x00388254 (0x80C bytes, vtable 0x006E632C): a camera set, then two direct projections (+0x528, +0x5FC) and two
// direct cameras (+0x6D0, +0x734) (0x004956E0), the stereo parameters at +0x798, and floats.
struct StereoCameraSet : CameraSet {
    static constexpr uint32_t k3dsSize = 0x80C;
    explicit StereoCameraSet(uint32_t address3ds);
    DirectProjection projections[2];   // +0x528, +0x5FC
    DirectCamera cameras[2];           // +0x6D0, +0x734
    StereoParams stereo;               // +0x798
    float m7F8 = 5.0f, m7FC = 1.0f;    // +0x7F8
    uint8_t m800 = 0;                  // +0x800
    float m804 = 1.0f, m808 = 1000.0f; // +0x804
};

// 0x003E22D4's first part, done once (the flag at 0x00714A68): nn::cfg's stereo camera settings (config block 0x50005,
// 0x20 bytes) read into 0x0079D13C. FIX (A): the platform layer answers (SystemSettings::stereoCamera).
const float* stereoCameraBlock();
// Whether the block has been read (the byte at 0x00714A68).
bool stereoCameraBlockRead();

}  // namespace display
}  // namespace albw

#endif
