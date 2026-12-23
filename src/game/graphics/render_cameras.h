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

class Viewport;
struct OrthoProjection;

// The screen's z flip every projection copies when it is made: 0x00715168 (-1) and 0x0071516C (0).
extern float gDeviceZScale;    // 0x00715168
extern float gDeviceZOffset;   // 0x0071516C

// The projection base (vtable 0x006F4F20, 0x94 bytes): dirty and a second flag set, the device's posture (0x00715164)
// and z flip copied. The two matrices (+0x08, +0x48) are left as the memory was until the first update (0x0057D258).
struct Projection {
    Projection();
    uint8_t dirty = 1;       // +0x04: +0x08 to be made again
    uint8_t m05 = 1;         // +0x05: +0x48 to be made again
    float base[16] = {};     // +0x08: the matrix the kind's slot +0x14 makes
    float finished[16] = {}; // +0x48: the base turned for the screen and given the z flip (slot +0x18, 0x0057D3E0)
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
    // 0x0049840C: near, far, the field of view with the sine, cosine and tangent of half of it, and the aspect; the
    // lens shift kept.
    void set(float nearZ, float farZ, float fovy, float aspect);
    // 0x0057D258, sead's Projection::getProjectionMatrix with the kind's slots: when dirty the base matrix made
    // (0x0057F6C0), then when +0x05 is set the finished one (0x0057D3E0); the base matrix answered.
    const float* matrix();
    // 0x0057D5C4: the same, the finished matrix answered.
    const float* finishedMatrix();
    void setFov(float fovy);   // 0x00498514: the field of view with the sine, cosine and tangent of half of it
    // 0x00498470: the field of view, aspect and lens shift of a frustum with these sides at the near distance (+0x94).
    void setSides(float top, float bottom, float left, float right);
    float nearZ = 0, farZ = 0;   // +0x94
    float fovy = 0;              // +0x9C
    float sinHalf = 0, cosHalf = 0, tanHalf = 0;   // +0xA0
    float aspect = 0;            // +0xAC
    float offset[2] = {};        // +0xB0
};

// 0x00494EC0 (vtable 0x006F69D8, 0xAC bytes): near 1, far 10000, top 0.5, bottom -0.5, left -2/3, right 2/3.
struct FrustumProjection : Projection {
    FrustumProjection();
    // 0x0057D5C4 with the kind's slots (0x0057EFC0, 0x0057D3E0), as the orthographic one's.
    const float* finishedMatrix();
    float nearZ, farZ, top, bottom, left, right;   // +0x94
};

// 0x004928E8 (vtable 0x006F5CBC, 0xAC bytes): near 0, far 1, top 0.5, bottom -0.5, left -0.5, right 0.5.
struct OrthoProjection : Projection {
    OrthoProjection();
    // 0x004927C8: near and far, the sides half the viewport's height and width either way, and the viewport's posture.
    OrthoProjection(const Viewport* viewport, float nearZ, float farZ);
    // 0x0057D5C4 with the kind's slots (0x0057EAFC, 0x0057D3E0): both matrices made when they are to be, the finished
    // one answered.
    const float* finishedMatrix();
    float nearZ, farZ, top, bottom, left, right;   // +0x94
};

// 0x00494058 (vtable 0x006F67AC, 0xD4 bytes): a 4x4 matrix given directly, the identity (0x007A9860) at first
// (0x001150B8).
struct DirectProjection : Projection {
    DirectProjection();
    // 0x00493EE0: the matrix copied (0x00115224), turned for `pivot` (1: its first two rows swapped (0x0049AFD0) and
    // the first negated; 2: swapped and the second negated; 3: both negated; 4: the first; 5: the second; 0 and 6 up:
    // as it is), and dirty set.
    void set(const float m[16], uint32_t pivot);
    // 0x0057D258 and 0x0057D5C4 with the kind's slots: the base matrix a copy of the given one (0x0057EEA8).
    const float* baseMatrix();
    const float* finishedMatrix();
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
    // 0x0048B130: in the middle of what `ortho` shows, at its near distance and looking one further, up +y. Its matrix
    // is left the identity.
    explicit LookAtCamera(const OrthoProjection& ortho);
    // 0x0048C028: from `eye_` to `target_`, `up_` made one long. Its matrix is left the identity.
    LookAtCamera(const float eye_[3], const float target_[3], const float up_[3]);
    // 0x0048B2A8: one from the origin, looking at it, up +y. Its matrix is left the identity.
    static LookAtCamera atOrigin();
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
    // 0x0026EC7C: the look-at camera put back (its eye at (5, 5, 5), looking at the origin, up +y), its matrix made
    // and copied to the direct camera, the inverse kept at +0x120; then slot +0x28.
    void reset();
    // Slot +0x28 (0x0026EBF8): the perspective set to near 1, far 1000, a field of view of pi/4 and the aspect of the
    // render task's bottom viewport (TaskRender +0x1B4), its matrix made and given to the direct projection. A stereo
    // set's is its own (0x00388090).
    void updateProjection();
    // Slot +0x10 (0x0049224C; a stereo set's 0x003880E8), once a frame: the inverses of the view and the projection used.
    void calc();
    // Slot +0x14 (0x0053AB8C; a stereo set's 0x0055A3DC): both cameras, both projections, the inverse view and the flags
    // copied to `other`, and between stereo sets the depth, the strength and +0x800.
    void copyTo(CameraSet& other) const;
    // The camera the flags at +0x2C8 name (bit 0): the direct one, or the look-at one.
    const Camera& usedCamera() const { return m2C8 & 1 ? static_cast<const Camera&>(direct) : lookAt; }
    // The base matrix of the projection they name (bit 1), made when it is to be: 0x0057D258's part of 0x0057D2C4.
    const float* usedProjection() { return m2C8 & 2 ? directProjection.baseMatrix() : perspective.matrix(); }
    // The finished one of the same: slot +0x20 (0x0053AB64), then 0x0057D5C4.
    const float* usedFinishedProjection() { return m2C8 & 2 ? directProjection.finishedMatrix() : perspective.finishedMatrix(); }
    const Projection& usedProjectionObject() const { return m2C8 & 2 ? static_cast<const Projection&>(directProjection) : perspective; }
    // 0x0026EB74: the set's fog written at the 3DS address `at` of the current block: whether there is any, its color and, with
    // some, its table (+0x2D4). +0x524 is cleared. The end.
    uint32_t putFog(uint32_t at);
    sead::IDisposer disposer;            // +0x000
    LookAtCamera lookAt;                 // +0x010
    PerspectiveProjection perspective;   // +0x068
    float inverseView[12] = {};          // +0x120: the look-at camera's matrix inverted (0x0011558C), once reset
    float inverseProjection[16] = {};    // +0x150: the used projection's matrix inverted, once calculated
    DirectCamera direct;                 // +0x190
    DirectProjection directProjection;   // +0x1F4
    uint32_t m2C8 = 0;                   // +0x2C8: bit 0 the direct camera used, bit 1 the direct projection
    uint8_t m2CC[5] = {};                // +0x2CC: fog, turned with depth, its color
    uint8_t cleared[0x210] = {};         // +0x2D4: the fog's table, as commands
    uint32_t m4E4[11] = {};              // +0x4E4 to +0x50C
    int32_t m510 = -1;                   // +0x510
    uint32_t m514[4] = {};               // +0x514 to +0x520
    uint8_t m524 = 1;                    // +0x524
    uint8_t isStereo = 0;                // ours: a StereoCameraSet (vtable 0x006E632C, not 0x006D7880)
};

// 0x0057D2C4, once the projection's matrices are made: the point (as the camera sees it) on the screen, -1 to 1 across it
// and up it, with its depth.
void projectPoint(float out[3], const float projection[16], const float point[3]);

// The two eyes' matrices, the left one's first.
struct StereoMatrices {
    float projection[2][16];
    float view[2][12];
};

// What the game's two eyes are made from (0x60 bytes, the stereo set's +0x798; 0x003E2E74 sets +0x50 and +0x5C first,
// then 0x003E22D4): every float 0 but +0x48, the fifth float of the console's stereo camera settings.
struct StereoParams {
    StereoParams();   // 0x003E2E74, then 0x003E22D4
    void setFrustum(const float projection[16]);   // 0x0048A2C4
    void setView(const float view[12]);            // 0x003E23A4
    // 0x003E27CC: the eyes to each side of the camera, their pictures meeting at `depth`; `strength` from 0 to 1.
    void makeEyes(float depth, float strength, StereoMatrices& out);
    // 0x003E2B04: the same, the cameras first moved so that `depth` is as far off as the screen is from the player.
    void makeEyesAtScreen(float depth, float strength, StereoMatrices& out);
    // 0x003E23F4: the same from a projection and a view, the frustum and the camera taken from them; with `atScreen` moved
    // as 0x003E2B04 does. Answers the shift over the screen's width, which its one caller does not read.
    float makeEyesFor(float depth, float strength, const float projection[16], const float view_[12], bool atScreen,
                      StereoMatrices& out);
    // 0x00564688: +0x48 over the third float of the console's settings, halved, times the slider.
    float sliderDistance() const;

    float left = 0, right = 0, bottom = 0, top = 0, nearZ = 0, farZ = 0;   // +0x00: the frustum
    float at[3] = {}, rightward[3] = {}, up[3] = {}, forward[3] = {};      // +0x18: the camera
    float eyeDistance = 0;             // +0x48
    float screenWidth = 0;             // +0x4C
    float screenDepth = 0;             // +0x50
    float eyeNear = 0, eyeFar = 0;     // +0x54
    float shift = 0;                   // +0x5C: how far each eye is to its side
};
static_assert(sizeof(StereoParams) == 0x60, "the tests read it as the 3DS's 24 floats");

// 0x00388254 (0x80C bytes, vtable 0x006E632C): a camera set, then two direct projections (+0x528, +0x5FC) and two
// direct cameras (+0x6D0, +0x734) (0x004956E0), the stereo parameters at +0x798, and floats.
struct StereoCameraSet : CameraSet {
    static constexpr uint32_t k3dsSize = 0x80C;
    explicit StereoCameraSet(uint32_t address3ds);
    // Slot +0x28 (0x00388090): the perspective set as the camera set's, with the aspect of the top viewport
    // (TaskRender +0x1B0); its matrix is not made.
    void updateStereoProjection();
    // Slot +0x10 (0x003880E8): the two eyes made for the camera and projection used, then both inverses; the inverse
    // projection is of the same frustum with its near and far distances at +0x804.
    void calcStereo();
    // 0x00495670 and 0x004956A8, by 0x0048E924: the eyes' projections and cameras from a projection's base matrix and a
    // view. Answers 0x00564688's, which no caller reads.
    float updateEyes(const float base[16], const float view[12], bool atScreen, float depth, float strength);
    // 0x0055A478: the frustum of an eye's projection (0 the left one's) with other near and far distances.
    void eyeFrustum(FrustumProjection& out, float nearZ, float farZ, int eye);
    DirectProjection projections[2];   // +0x528, +0x5FC
    DirectCamera cameras[2];           // +0x6D0, +0x734
    StereoParams stereo;               // +0x798
    float m7F8 = 5.0f, m7FC = 1.0f;    // +0x7F8: the depth the eyes' pictures meet at, and the strength
    uint8_t m800 = 0;                  // +0x800: the eyes made by 0x003E2B04
    float m804 = 1.0f, m808 = 1000.0f; // +0x804: the near and far distances of the inverse projection
};

// 0x003E22D4's first part, done once (the flag at 0x00714A68): nn::cfg's stereo camera settings (config block 0x50005,
// 0x20 bytes) read into 0x0079D13C. FIX (A): the platform layer answers (SystemSettings::stereoCamera).
const float* stereoCameraBlock();
// Whether the block has been read (the byte at 0x00714A68).
bool stereoCameraBlockRead();

}  // namespace display
}  // namespace albw

#endif
