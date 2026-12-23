#include "game/graphics/render_cameras.h"

#include <cstring>

#include "crt/arm_mathf.h"
#include "game/engine/camera_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/viewport.h"
#include "game/sdk/system_settings.h"

namespace albw {
namespace display {

float gDeviceZScale = -1.0f;   // 0x00715168
float gDeviceZOffset = 0.0f;   // 0x0071516C

namespace {

// 0x007A96F0, the 3x4 identity (static initializer 0x005A8630), and 0x007A9860, the 4x4 one.
constexpr float kIdentity34[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
constexpr float kIdentity44[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

float bits(uint32_t b) {
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

}  // namespace

Projection::Projection() : posture(gDevicePosture), zScale(gDeviceZScale), zOffset(gDeviceZOffset) {}

// 0x00498624
PerspectiveProjection::PerspectiveProjection() {
    nearZ = 1.0f;
    farZ = 10000.0f;
    aspect = bits(0x3FAAAAAB);   // 4/3
    offset[0] = 0.0f;            // sead's Vector2f::zero (0x0072599C)
    offset[1] = 0.0f;
    fovy = bits(0x3F490FDB);     // pi/4
    const float half = bits(0x3EC90FDB);   // pi/8
    sinHalf = albw_crt::sinf(half);
    cosHalf = albw_crt::cosf(half);
    tanHalf = albw_crt::tanf(half);
    dirty = 1;
}

// 0x00498564
PerspectiveProjection::PerspectiveProjection(float nearZ_, float farZ_, float fovy_, float aspect_) {
    aspect = aspect_;
    nearZ = nearZ_;
    farZ = farZ_;
    const float half = fovy_ * 0.5f;
    offset[0] = 0.0f;   // sead's Vector2f::zero (0x0072599C)
    offset[1] = 0.0f;
    fovy = fovy_;
    sinHalf = albw_crt::sinf(half);
    cosHalf = albw_crt::cosf(half);
    tanHalf = albw_crt::tanf(half);
    dirty = 1;
}

// 0x00494EC0
FrustumProjection::FrustumProjection()
    : nearZ(1.0f), farZ(10000.0f), top(0.5f), bottom(-0.5f), left(bits(0xBF2AAAAB)), right(bits(0x3F2AAAAB)) {}

// 0x004928E8
OrthoProjection::OrthoProjection() : nearZ(0.0f), farZ(1.0f), top(0.5f), bottom(-0.5f), left(-0.5f), right(0.5f) {}

// 0x00494058
DirectProjection::DirectProjection() {
    std::memcpy(matrix, kIdentity44, sizeof matrix);   // 0x001150B8
    dirty = 1;
}

Camera::Camera() { mtx34_copy(view, kIdentity34); }   // 0x001119F4

// 0x0048C028
LookAtCamera::LookAtCamera(const float eye_[3], const float target_[3], const float up_[3]) {
    for (int i = 0; i < 3; ++i) {
        eye[i] = eye_[i];
        target[i] = target_[i];
        up[i] = up_[i];
    }
    vec3_normalize(up);   // 0x00115DC8
}

// 0x0057DAC0
void LookAtCamera::updateMatrix(float out[12]) const {
    if (eye[0] == target[0] && eye[1] == target[1] && eye[2] == target[2])   // vcmp: a NaN is never equal
        return;
    float z[3], x[3], y[3];
    vec3_sub(z, eye, target);   // 0x00115C70
    vec3_normalize(z);          // 0x00115DC8
    vec3_cross(x, up, z);       // 0x00115E10
    vec3_normalize(x);
    vec3_cross(y, z, x);
    float dx = x[0] * eye[0];
    dx = dx + x[1] * eye[1];
    dx = dx + x[2] * eye[2];
    float dy = y[0] * eye[0];
    dy = dy + y[1] * eye[1];
    dy = -dy - y[2] * eye[2];   // vnmla
    float dz = z[0] * eye[0];
    dz = dz + z[1] * eye[1];
    dz = -dz - z[2] * eye[2];
    out[0] = x[0];
    out[1] = x[1];
    out[2] = x[2];
    out[3] = -dx;
    out[4] = y[0];
    out[5] = y[1];
    out[6] = y[2];
    out[7] = dy;
    out[8] = z[0];
    out[9] = z[1];
    out[10] = z[2];
    out[11] = dz;
}

DirectCamera::DirectCamera() { mtx34_copy(matrix, kIdentity34); }

// 0x0057D9FC
void DirectCamera::updateMatrix(float out[12]) const { std::memcpy(out, matrix, sizeof matrix); }   // 0x001151EC

// 0x0026ED38
CameraSet::CameraSet(uint32_t address3ds) : disposer(nullptr, sead::IDisposer::HeapNullOption::CurrentHeap, address3ds) {
    lookAt.eye[0] = 0.0f;
    lookAt.eye[1] = 0.0f;
    lookAt.eye[2] = 10.0f;
    lookAt.target[0] = lookAt.target[1] = lookAt.target[2] = 0.0f;
    lookAt.up[0] = 0.0f;
    lookAt.up[1] = 1.0f;
    lookAt.up[2] = 0.0f;
    std::memset(cleared, 0, sizeof cleared);   // 0x00110490
    lookAt.updateMatrix(lookAt.view);   // slot +0x10
    direct.updateMatrix(direct.view);
}

namespace {
float gStereoBlock[8];      // 0x0079D13C
bool gStereoBlockRead = false;   // 0x00714A68
}  // namespace

const float* stereoCameraBlock() {
    if (!gStereoBlockRead) {
        uint8_t bytes[SystemSettings::kStereoCameraSize];
        systemSettings().stereoCamera(bytes);   // FIX (A): nn::cfg's Initialize, the block's read and Finalize
        std::memcpy(gStereoBlock, bytes, sizeof gStereoBlock);
        gStereoBlockRead = true;
    }
    return gStereoBlock;
}

bool stereoCameraBlockRead() { return gStereoBlockRead; }

// 0x003E2E74 (+0x50 and +0x5C), then 0x003E22D4
StereoParams::StereoParams() {
    eyeDistance = stereoCameraBlock()[4];
}

// 0x00388254 (0x004956E0 for the two projections and cameras)
StereoCameraSet::StereoCameraSet(uint32_t address3ds) : CameraSet(address3ds) { isStereo = 1; }

}  // namespace display
}  // namespace albw
