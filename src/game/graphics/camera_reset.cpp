// The camera sets' reset and the projections' updates (render_cameras.h), decompiled by hand. Apart from
// render_cameras.cpp because the reset reads the render task's viewports.
#include "game/graphics/render_cameras.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_mathf.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/engine/camera_math.h"
#include "game/engine/mtx_math.h"
#include "game/engine/projection_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/viewport.h"
#include "game/sead/mathf.h"
#include "game/sead/task_scene.h"

namespace albw {
namespace display {

namespace {

float bits(uint32_t b) {
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

}  // namespace

// 0x0049840C
void PerspectiveProjection::set(float nearZ_, float farZ_, float fovy_, float aspect_) {
    nearZ = nearZ_;
    farZ = farZ_;
    setFov(fovy_);
    aspect = aspect_;
}

// 0x00498514
void PerspectiveProjection::setFov(float fovy_) {
    fovy = fovy_;
    const float half = fovy_ * 0.5f;
    sinHalf = albw_crt::sinf(half);
    cosHalf = albw_crt::cosf(half);
    tanHalf = albw_crt::tanf(half);
    dirty = 1;
}

namespace {

// The perspective's fields at their 3DS offsets, as the matrix builders read them (projection_math.h).
void perspectiveBytes(const PerspectiveProjection& p, uint8_t o[0xB8]) {
    std::memset(o, 0, 0xB8);
    auto put = [&](uint32_t off, float v) { std::memcpy(o + off, &v, 4); };
    o[4] = p.dirty;
    o[5] = p.m05;
    o[0x88] = p.posture;
    put(0x8C, p.zScale);
    put(0x90, p.zOffset);
    put(0x94, p.nearZ);
    put(0x98, p.farZ);
    put(0x9C, p.fovy);
    put(0xA0, p.sinHalf);
    put(0xA4, p.cosHalf);
    put(0xA8, p.tanHalf);
    put(0xAC, p.aspect);
    put(0xB0, p.offset[0]);
    put(0xB4, p.offset[1]);
}

}  // namespace

// 0x0057D258 with the perspective's slots +0x14 (0x0057F6C0) and +0x18 (0x0057D3E0)
const float* PerspectiveProjection::matrix() {
    uint8_t o[0xB8];
    if (dirty) {
        perspectiveBytes(*this, o);
        projection_perspective_matrix(o, base);
        dirty = 0;
        m05 = 1;
    }
    if (m05) {
        perspectiveBytes(*this, o);
        projection_finish_matrix(o, finished, base, posture);
        m05 = 0;
    }
    return base;
}

// 0x0057D5C4
const float* PerspectiveProjection::finishedMatrix() {
    matrix();
    return finished;
}

// 0x0057D258 with the direct kind's slots +0x14 (0x0057EEA8) and +0x18 (0x0057D3E0)
const float* DirectProjection::baseMatrix() {
    if (dirty) {
        std::memcpy(base, matrix, sizeof base);   // 0x00115224
        dirty = 0;
        m05 = 1;
    }
    if (m05) {
        uint8_t o[0x94] = {};
        std::memcpy(o + 0x8C, &zScale, 4);
        std::memcpy(o + 0x90, &zOffset, 4);
        projection_finish_matrix(o, finished, base, posture);
        m05 = 0;
    }
    return base;
}

// 0x0057D5C4
const float* DirectProjection::finishedMatrix() {
    baseMatrix();
    return finished;
}

// 0x004927C8
OrthoProjection::OrthoProjection(const Viewport* viewport, float nearZ_, float farZ_) : nearZ(nearZ_), farZ(farZ_) {
    if (!viewport)
        originalFaults(0x00492810, "no viewport: its rectangle read through null");
    const float h = viewport->max[1] - viewport->min[1];
    const float w = viewport->max[0] - viewport->min[0];
    top = h * 0.5f;
    bottom = -(h * 0.5f);
    left = -(w * 0.5f);
    right = w * 0.5f;
    posture = viewport->posture;
}

namespace {

// 0x0057D5C4 for the two kinds with a near and a far distance and four sides.
template <class Sides>
const float* finishSides(Sides& p, void (*make)(const uint8_t*, float*)) {
    uint8_t o[0xAC] = {};
    auto put = [&](uint32_t off, float v) { std::memcpy(o + off, &v, 4); };
    put(0x8C, p.zScale);
    put(0x90, p.zOffset);
    put(0x94, p.nearZ);
    put(0x98, p.farZ);
    put(0x9C, p.top);
    put(0xA0, p.bottom);
    put(0xA4, p.left);
    put(0xA8, p.right);
    if (p.dirty) {
        make(o, p.base);
        p.dirty = 0;
        p.m05 = 1;
    }
    if (p.m05) {
        projection_finish_matrix(o, p.finished, p.base, p.posture);   // 0x0057D3E0
        p.m05 = 0;
    }
    return p.finished;
}

}  // namespace

const float* OrthoProjection::finishedMatrix() { return finishSides(*this, projection_ortho_matrix); }       // 0x0057EAFC
const float* FrustumProjection::finishedMatrix() { return finishSides(*this, projection_frustum_matrix); }   // 0x0057EFC0

// 0x0048B130
LookAtCamera::LookAtCamera(const OrthoProjection& ortho) {
    eye[0] = (ortho.left + ortho.right) * 0.5f;
    eye[1] = (ortho.top + ortho.bottom) * 0.5f;
    eye[2] = ortho.nearZ;
    target[0] = eye[0];
    target[1] = eye[1];
    target[2] = ortho.nearZ - 1.0f;
    up[0] = 0.0f;
    up[1] = 1.0f;
    up[2] = 0.0f;
    vec3_normalize(up);   // 0x00115DC8
}

// 0x0048B2A8
LookAtCamera LookAtCamera::atOrigin() {
    LookAtCamera c;
    c.eye[0] = c.eye[1] = 0.0f;
    c.eye[2] = 1.0f;
    c.target[0] = c.target[1] = c.target[2] = 0.0f;
    c.up[0] = c.up[2] = 0.0f;
    c.up[1] = 1.0f;
    vec3_normalize(c.up);   // 0x00115DC8
    return c;
}

// 0x00493EE0
void DirectProjection::set(const float m[16], uint32_t pivot) {
    std::memcpy(matrix, m, sizeof matrix);   // 0x00115224
    auto negateRow = [&](int r) {
        for (int i = 0; i < 4; ++i)
            matrix[4 * r + i] = -matrix[4 * r + i];
    };
    switch (pivot) {
    case 1:
        mtx44_swap_first_rows(matrix);   // 0x0049AFD0
        negateRow(0);
        break;
    case 2:
        mtx44_swap_first_rows(matrix);
        negateRow(1);
        break;
    case 3:
        negateRow(0);
        negateRow(1);
        break;
    case 4:
        negateRow(0);
        break;
    case 5:
        negateRow(1);
        break;
    default:
        break;
    }
    dirty = 1;
}

// 0x0026EC7C
void CameraSet::reset() {
    static const float kOnes[3] = {1.0f, 1.0f, 1.0f};   // sead's Vector3f::ones (0x007A9254)
    float eye[3];
    vec3_scale(eye, kOnes, 5.0f);   // 0x00115D70
    std::memcpy(lookAt.eye, eye, sizeof eye);
    lookAt.target[0] = lookAt.target[1] = lookAt.target[2] = 0.0f;   // sead's Vector3f::zero (0x007A9260)
    lookAt.up[0] = 0.0f;   // sead's Vector3f::ey (0x007A923C)
    lookAt.up[1] = 1.0f;
    lookAt.up[2] = 0.0f;
    vec3_normalize(lookAt.up);   // 0x00115DC8
    lookAt.updateMatrix(lookAt.view);   // slot +0x10 (0x0057DAC0)
    mtx34_copy(direct.matrix, lookAt.view);   // 0x001151EC
    mtx34_inverse(inverseView, lookAt.view);   // 0x0011558C
    updateProjection();   // slot +0x28
}

namespace {

// The aspect of the render task's viewport at `offset` (+0x1B0 or +0x1B4): its width over its height. FIX (A): with
// no render task or no viewport, the original reads through null at `taskAt` or `viewportAt`.
float viewportAspect(uint32_t offset, uint32_t taskAt, uint32_t viewportAt) {
    const sead::TaskRender* const task = sead::TaskRender::sInstance;
    if (!task)
        originalFaults(taskAt, "no render task: its viewport read through null");
    const RenderViewport* const v = offset == 0x1B0 ? task->m1B0 : task->m1B4;
    if (!v)
        originalFaults(viewportAt, "no viewport: its rectangle read through null");
    const float w = v->max[0] - v->min[0];
    const float h = v->max[1] - v->min[1];
    return w / h;
}

}  // namespace

// 0x0026EBF8
void CameraSet::updateProjection() {
    if (isStereo) {   // the stereo set's vtable (0x006E632C) has 0x00388090 here
        static_cast<StereoCameraSet*>(this)->updateStereoProjection();
        return;
    }
    const float aspect = viewportAspect(0x1B4, 0x0026EC08, 0x0026EC0C);
    perspective.set(1.0f, 1000.0f, bits(0x3F490FDB), aspect);   // 0x0049840C, pi/4
    directProjection.set(perspective.matrix(), 0);              // 0x0057D258, 0x00493EE0
}

// 0x00388090
void StereoCameraSet::updateStereoProjection() {
    const float aspect = viewportAspect(0x1B0, 0x003880A0, 0x003880A4);
    perspective.set(1.0f, 1000.0f, bits(0x3F490FDB), aspect);   // 0x0049840C
}

// FIX (A), here and in useLookAt: docs/fixes.md
void RenderSingleton::usePerspective(const PerspectiveProjection& projection) {
    StereoCameraSet* const set = stereoSets[0];
    if (!set)
        originalFaults(0x00130828, "the render singleton with no camera set: written through null");
    set->perspective = projection;
    set->m2C8 &= ~2u;
}

void RenderSingleton::useLookAt(const LookAtCamera& camera) {
    StereoCameraSet* const set = stereoSets[0];
    if (!set)
        originalFaults(0x001151F0, "the render singleton with no camera set: written through null");
    set->lookAt = camera;
    set->m2C8 &= ~1u;
}

namespace {

// Angles (a full turn is 2^32), set at start-up at 0x0070B970 to 0x0070B978: 30, 55 and 85 degrees.
constexpr int32_t kLeanMost = 0x15555560, kLeanFrom = 0x271C71C0, kLeanTo = 0x3C71C740;

}  // namespace

// 0x0012FDD0
void RenderSingleton::leanTo(const LookAtCamera& camera) {
    const float* const back = camera.view + 8;   // 0x00580170
    const float across = std::sqrt(albw_vfp_mla(back[0] * back[0], back[2], back[2]));
    const int32_t down = int32_t(sead::angleIdx(across, back[1]));   // inlined
    int32_t lean = 0;
    if (down > kLeanFrom) {
        if (kLeanTo <= down)
            lean = kLeanMost;
        else
            lean = albw_f32_to_s32(float(kLeanMost) * float(down - kLeanFrom) / float(kLeanTo - kLeanFrom));
    }
    m2B80 = 0u - uint32_t(lean);
    if (lean) {
        m2B74[0] = camera.view[4];   // 0x00580160
        m2B74[1] = 0.0f;
        m2B74[2] = camera.view[6];
        vec3_normalize(m2B74);
        for (int i = 0; i < 3; ++i)
            m2B68[i] = camera.view[i];   // 0x00580180
        float turn[4];
        quat_from_axis_angle(gameTables().sinCos, turn, m2B68, m2B80);
        quat_to_mtx33(m2B84, turn);
    } else {
        for (int i = 0; i < 9; ++i)
            m2B84[i] = i % 4 ? 0.0f : 1.0f;
    }
    m2C18[0] = lean != 0;
}

StereoCameraSet& RenderSingleton::topSet(uint32_t writer) {
    if (!stereoSets[0])
        originalFaults(writer, "the render singleton with no camera set: written through null");
    return *stereoSets[0];
}

// 0x0012F75C
void RenderSingleton::setNear(float distance) {
    m2C10 = distance;
    topSet(0x0012F774).m804 = distance;
}

// 0x0012F60C
void RenderSingleton::setFar(float distance) {
    m2C14 = distance;
    topSet(0x0012F624).m808 = distance;
}

// 0x0013031C with what 0x00121634 writes there
void RenderSingleton::setStereo(float depth, float strength) {
    StereoCameraSet& set = topSet(0x00121BDC);
    set.m7F8 = depth;
    set.m7FC = strength;
    set.m800 = 0;
}

}  // namespace display
}  // namespace albw
