// The camera the player sees a stage through (play_camera.h), decompiled by hand.
#include "game/common/play_camera.h"

#include <cmath>
#include <cstring>
#include <new>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/engine/camera_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/viewport.h"
#include "game/sead/heap.h"
#include "game/sead/task_scene.h"

namespace albw {

namespace {

constexpr float kIdentity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};   // 0x007A96F0

constexpr sead::IDisposer::HeapNullOption kCurrentHeap = sead::IDisposer::HeapNullOption::CurrentHeap;

void copy3(float out[3], const float v[3]) {
    for (int i = 0; i < 3; ++i)
        out[i] = v[i];
}

// `new T` from the current heap (0x0010BAB4), made with its own 3DS address; null with no room.
template <class T>
T* makeInCurrentHeap() {
    void* const block = sead::allocFromCurrentHeap(T::k3dsSize, sizeof(T));
    return block ? new (block) T(sead::Heap::address3ds(block)) : nullptr;
}

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
int8_t placeKind(uint32_t reader) {
    if (!Object00709DF8::sInstance)
        originalFaults(reader, "no object at 0x00709DF8: the kind of place read through null");
    return Object00709DF8::sInstance->room.kind;
}

// The top screen's width over its height.
float topAspect() {
    const sead::TaskRender* const task = sead::TaskRender::sInstance;
    if (!task)
        originalFaults(0x001222BC, "no render task: its viewport read through null");
    const display::RenderViewport* const v = task->m1B0;
    if (!v)
        originalFaults(0x001222C4, "no viewport: its rectangle read through null");
    const float w = v->max[0] - v->min[0];
    const float h = v->max[1] - v->min[1];
    return w / h;
}

}  // namespace

CameraValues* CameraValues::sInstance = nullptr;

CameraValues* CameraValues::createInstance(sead::Heap*) { notPorted(0x00328114); }

// --- the shakes ---

CameraShakes::CameraShakes(uint32_t address3ds) : disposer(nullptr, kCurrentHeap, address3ds) {}

void CameraShakes::stop() {
    m10 = 0;
    for (Shake& s : shakes) {   // 0x00394E3C
        s.m14 = 0.0f;
        s.m10 = s.m12 = 0;
    }
}

// --- the states ---

CameraStates::CameraStates(uint32_t address3ds) : disposer(nullptr, kCurrentHeap, address3ds) {
    views = {reinterpret_cast<FollowView*>(viewMemory), kMost, 0, 0};
    poseRing = {poses, 4, 0, 0};
    vectorRing = {vectors, 4, 0, 0};
}

void CameraStates::leaveAll() {
    while (views.count > 0) {
        if (!current) {
            --views.count;
        } else {
            current->leave();
            if (views.count > 0)
                --views.count;
        }
        if (views.count == 0) {
            current = nullptr;
            continue;
        }
        current = views.count < 0 ? views.buffer : views.at(views.count - 1);
        current->resume();
        if (poseRing.count > 0)
            --poseRing.count;
        if (vectorRing.count > 0)
            --vectorRing.count;
    }
}

void CameraStates::restart(CameraPose& pose, uint32_t yaw, const CameraSubject& subject) {
    leaveAll();
    FollowView* made = nullptr;
    if (views.count < views.most) {
        FollowView* const at = views.at(views.count);
        ++views.count;
        if (at)
            made = new (static_cast<void*>(at)) FollowView(nextId, 1);
    }
    current = made;
    ++nextId;
    if (!made)
        originalFaults(0x0034F5DC, "no room for a view: written through null");
    made->place(pose, yaw, subject);
    mEFC = -1;
    const int8_t kind = placeKind(0x001E8248);
    mEF8 = kind == 7 || kind == 0x25;
}

// --- the view ---

CameraView::CameraView(uint32_t address3ds) : CameraView(address3ds, topAspect()) {}

CameraView::CameraView(uint32_t address3ds, float aspect)
    : disposer(nullptr, kCurrentHeap, address3ds),
      projection(0.2f, 40.0f, albw_f32_from_bits(0x3EDF66F3u), aspect) {   // 25 degrees: 0x00708948, set at start-up
    const float eye_[3] = {0.0f, 0.0f, 10.0f}, up[3] = {0.0f, 1.0f, 0.0f};
    copy3(lookAt.eye, eye_);
    std::memset(lookAt.target, 0, sizeof lookAt.target);
    copy3(lookAt.up, up);
    shakes = makeInCurrentHeap<CameraShakes>();
    states = makeInCurrentHeap<CameraStates>();
    takePose();
    show();
}

void CameraView::measure() {
    copy3(poseEye, pose.eye);
    copy3(poseTarget, pose.target);
    float way[3];
    vec3_sub(way, poseEye, poseTarget);
    distance = std::sqrt(albw_vfp_mla(albw_vfp_mla(way[0] * way[0], way[1], way[1]), way[2], way[2]));
    fov = pose.fov;
    used = wanted;
}

void CameraView::takePose() {
    measure();
    copy3(eye, poseEye);
    copy3(target, poseTarget);
    copy3(lookAt.eye, eye);
    copy3(lookAt.target, target);
}

void CameraView::show() const {
    display::RenderSingleton* const render = display::RenderSingleton::sInstance;
    if (!render)
        originalFaults(0x0013081C, "no render singleton: its camera set read through null");
    render->usePerspective(projection);
    render->useLookAt(lookAt);
}

void CameraView::setFlat(int32_t flat_) { flat = flat_ ? 2 : 1; }

void CameraView::start(const CameraSubject& subject, uint32_t yaw) {
    pose = CameraPose();
    if (!shakes)
        originalFaults(0x00351C8C, "the view with no shakes: written through null");
    shakes->stop();
    if (!states)
        originalFaults(0x001E89B8, "the view with no states: read through null");
    states->restart(pose, yaw, subject);
    takePose();
    m10C = -1;
    m110 = 0;
    started = 1;
}

void CameraView::place(const CameraSubject& subject, uint32_t yaw, const CameraRow* row_) {
    start(subject, yaw);
    row = row_;
    wanted.m14 = row_->m14;
    wanted.m1C = row_->m1C;
    wanted.m26 = row_->m26;
    m1DC = row_->m14;
    projection.nearZ = 0.2f;
    projection.dirty = 1;
    projection.farZ = 40.0f;
    show();
    measure();
}

// --- the camera ---

PlayCamera* PlayCamera::sInstance = nullptr;
sead::SingletonDisposer<PlayCamera>* PlayCamera::sSingletonDisposer_ = nullptr;

PlayCamera* PlayCamera::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* const block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(PlayCamera));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            return nullptr;
        }
        sInstance = new (block) PlayCamera(heap, sead::Heap::address3ds(block));
    }
    return sInstance;
}

void PlayCamera::deleteSingleton_() { sInstance = nullptr; }

PlayCamera::PlayCamera(sead::Heap* heap, uint32_t address3ds) : singletonDisposer(heap, address3ds) {
    sSingletonDisposer_ = &singletonDisposer;
    view = makeInCurrentHeap<CameraView>();
    mtx34_copy(m1C, kIdentity);
    mtx34_copy(m4C, kIdentity);
}

bool PlayCamera::outdoors() {
    const int8_t kind = placeKind(0x004ED870);
    return kind == 0 || kind == 1 || kind == 0x20;
}

void PlayCamera::setBack() {
    std::memset(mA0, 0, sizeof mA0);
    std::memset(mC0, 0, sizeof mC0);
    distanceMore = 0.0f;
    m88 = m84 != 0.0f;
    mE2 = mE1 = 0;
}

void PlayCamera::placeForStage() {
    distanceMore = 0.0f;
    m88 = m84 != 0.0f;
    row = CameraValues::sInstance ? &CameraValues::sInstance->now : nullptr;
    CameraSubject subject;
    Object0070FB60::tellCamera(subject);
    if (!view)
        originalFaults(0x00152080, "the play camera with no view: written through null");
    view->place(subject, 0, row);
    mE2 = mE1 = 0;
}

}  // namespace albw
