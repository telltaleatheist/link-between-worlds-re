// The camera the player sees a stage through (play_camera.h), decompiled by hand.
#include "game/common/play_camera.h"

#include <cmath>
#include <cstring>
#include <new>

#include "crt/arm_arith.h"
#include "crt/arm_int.h"
#include "game/collision/shape.h"
#include "game/common/byaml_iter.h"
#include "game/common/fader_set.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/engine/camera_math.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/viewport.h"
#include "game/sead/heap.h"
#include "game/sead/mathf.h"
#include "game/sead/task_scene.h"
#include "game/sound/sound_system.h"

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

float length3(const float v[3]) {
    return std::sqrt(albw_vfp_mla(albw_vfp_mla(v[0] * v[0], v[1], v[1]), v[2], v[2]));
}

// 0x004D84E8: `v` made `least` long when it is shorter and not nothing; whether it was.
bool lengthen(float v[3], float least) {
    const float length = length3(v);
    if (albw_fcmp_le(length, 0.0f) || albw_fcmp_hs(length, least))
        return false;
    vec3_scale(v, v, least / length);
    return true;
}

// What is left of a way `t` of its time in, times 1024: a Hermite curve from 1024 to 0, level at both ends.
float wayLeft(float t) {
    const float square = t * t;
    const float a = albw_vfp_nmls(t, t, t);
    const float b = a * t;
    const float gone = albw_vfp_mls(square, b, 2.0f);
    const float c = b - a;
    float left = albw_vfp_mls(1024.0f, gone, 1024.0f);
    left = albw_vfp_mla(left, gone, 0.0f);   // the end and the two slopes
    left = albw_vfp_mla(left, c, 0.0f);
    return albw_vfp_mla(left, b, 0.0f);
}

// `v` brought `share` of the way to `goal`.
void toward(float& v, float goal, float share) { v = albw_vfp_mla(v, goal - v, share); }

void toward3(float v[3], const float goal[3], float share) {
    float way[3];
    vec3_sub(way, goal, v);
    vec3_scale(way, way, share);
    vec3_add(v, v, way);
}

// A new place at the end of a ring; null when it is full.
template <class T>
T* putLast(CameraStates::Ring<T>& ring) {
    return ring.count < ring.most ? ring.at(ring.count++) : nullptr;
}

// Entry `i` taken out of a ring, the bytes of each one after it moved down; nothing with no such entry.
template <class T>
void takeOut(CameraStates::Ring<T>& ring, int32_t i) {
    if (ring.count <= 0 || i < 0 || i >= ring.count)
        return;
    for (; i < ring.count - 1; ++i)
        std::memcpy(static_cast<void*>(ring.at(i)), static_cast<const void*>(ring.at(i + 1)), sizeof(T));   // 0x001163A0
    --ring.count;
}

// Whether the camera's area moves it from `at` by more than `limit` along one axis.
bool movedFar(float moved, float at, float limit) {
    const float way = moved - at;
    return albw_fcmp_gt(albw_fcmp_le(way, 0.0f) ? -way : way, limit);
}

constexpr uint32_t kShakeTurn = 0x27100000;   // the word at 0x00709A38, set at start-up: a shake's turn in a frame

}  // namespace

CameraValues* CameraValues::sInstance = nullptr;

sead::SingletonDisposer<CameraValues>* CameraValues::sSingletonDisposer_ = nullptr;
void CameraValues::deleteSingleton_() { sInstance = nullptr; }

const CameraRow CameraRow::kStandard = {82.5f, 89.0f, 90.0f, 30.0f, 30.0f, 15.5f, 25.0f, 0.45f, 20.0f, 1, 1, 0, 1};

// 0x002E1BC4
bool CameraRow::read(const ByamlIter& file, const char* key) {
    ByamlIter list;
    if (!file.tryGetIterByKey(&list, key))
        return false;
    float CameraRow::*const floats[9] = {&CameraRow::pitch, &CameraRow::m04, &CameraRow::m08, &CameraRow::m0C, &CameraRow::m10,
                                         &CameraRow::m14, &CameraRow::distance, &CameraRow::m1C, &CameraRow::fov};
    int32_t i = 0;
    for (; i < 9; ++i)
        if (!list.tryGetFloatByIndex(&(this->*floats[i]), i)) {
            this->*floats[i] = kStandard.*floats[i];
            break;
        }
    const auto next = [&] {
        bool value = false;
        if (list.tryGetBoolByIndex(&value, i))
            ++i;
        return value;
    };
    steady = next();
    m25 = next();
    m26 = next();
    m27 = 0;
    return true;
}

// --- the shakes ---

CameraShakes::CameraShakes(uint32_t address3ds) : disposer(nullptr, kCurrentHeap, address3ds) {}

void CameraShakes::stop() {
    running = 0;
    for (FadingWave* s : {&upDown, &sideways}) {   // 0x00394E3C
        s->value = 0.0f;
        s->left = s->delayLeft = 0;
    }
}

void CameraShakes::step() {
    const SinCosTable& table = gameTables().sinCos;
    if (!upDown.step(table, kShakeTurn))
        running &= ~1u;
    if (!sideways.step(table, kShakeTurn))
        running &= ~2u;
}

// --- the states ---

CameraStates::CameraStates(uint32_t address3ds) : disposer(nullptr, kCurrentHeap, address3ds) {
    views = {slots, kMost, 0, 0};
    poseRing = {poses, 4, 0, 0};
    lookRing = {looks, 4, 0, 0};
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
        current = (views.count < 0 ? views.buffer : views.at(views.count - 1))->view();
        current->resume();
        if (poseRing.count > 0)
            --poseRing.count;
        if (lookRing.count > 0)
            --lookRing.count;
    }
}

void CameraStates::restart(CameraPose& pose, uint32_t yaw, const CameraSubject& subject) {
    leaveAll();
    FollowView* made = nullptr;
    if (views.count < views.most) {
        Slot* const at = views.at(views.count);
        ++views.count;
        if (at)
            made = new (static_cast<void*>(at->bytes)) FollowView(nextId, 1);
    }
    current = made;
    ++nextId;
    if (!made)
        originalFaults(0x0034F5DC, "no room for a view: written through null");
    made->place(pose, yaw, subject);
    fromLeft = -1;
    const int8_t kind = placeKind(0x001E8248);
    mEF8 = kind == 7 || kind == 0x25;
}

void CameraStates::step(CameraPose& pose, StereoLook& look, const CameraSubject& subject) {
    if (!current)
        return;
    if (fromLeft >= 0) {
        const float share = static_cast<float>(fromLeft) * albw_f32_from_bits(0x3D4CCCCDu);   // over 20
        copy3(current->from, from);
        current->fromShare = albw_f32_bits_s(share) > 0x3F800000 ? 1.0f : share;
        --fromLeft;
    }
    current->step(pose, subject);
    if (const PlacedView* const placed = dynamic_cast<PlacedView*>(current))   // 0x00548610 or 0x00554DC0
        look = placed->seen.stereo;
}

bool CameraStates::push(int32_t& handle, const CameraPose& pose, const float place[3], const PlacedLook& look, const StereoLook& wanted,
                        float& depth, int32_t pitchMore, float away, float more) {
    CameraPose* const kept = putLast(poseRing);
    if (!kept)
        return false;
    *kept = pose;
    if (StereoLook* const keptLook = putLast(lookRing))
        *keptLook = wanted;
    Slot* const at = putLast(views);
    current = at ? new (static_cast<void*>(at->bytes)) PlacedView(nextId, place, look, depth, pitchMore, away, more) : nullptr;
    handle = nextId;
    nextId = albw_s32_add(nextId, 1);
    return true;
}

bool CameraStates::change(int32_t handle, const float place[3], const PlacedLook& look) {
    for (int32_t i = views.count - 1; i >= 0; --i) {
        CameraState* const view = slots[i].view();
        if (view->id != handle)
            continue;
        if (PlacedView* const placed = dynamic_cast<PlacedView*>(view)) {
            placed->change(place, look);
            return true;
        }
    }
    return false;
}

bool CameraStates::leave(bool& newest, int32_t& handle) {
    const int32_t id = handle;
    if (!id)
        return false;
    handle = 0;
    if (mEF8 && current) {
        mEF8 = 0;
        fromLeft = 0x41;
        if (!PlayCamera::sInstance)
            originalFaults(0x00588F08, "no play camera: its view read through null");
        if (!PlayCamera::sInstance->view)
            originalFaults(0x001E86B8, "the play camera with no view: read through null");
        copy3(from, PlayCamera::sInstance->view->poseTarget);
    }
    int32_t i = views.count - 1;
    while (i >= 0 && slots[i].view()->id != id)
        --i;
    if (i < 0)
        return false;
    slots[i].view()->leave();
    newest = views.count - 1 == i;
    takeOut(views, i);
    if (views.count == 0) {
        current = nullptr;
        return true;
    }
    current = (views.count < 0 ? views.buffer : views.at(views.count - 1))->view();
    current->resume();
    // What was kept when it was laid over the one below goes too: but the StereoLook taken out is the next one's, when a
    // view lies over it.
    const int32_t kept = i - 1;
    if (kept >= 0 && poseRing.count > kept) {
        takeOut(lookRing, poseRing.count > kept + 1 ? kept + 1 : kept);
        takeOut(poseRing, kept);
    }
    return true;
}

bool CameraStates::last(CameraPose& pose, StereoLook& look) const {
    if (poseRing.count <= 0)
        return false;
    pose = *poseRing.at(poseRing.count - 1);
    look = lookRing.count <= 0 ? *lookRing.buffer : *lookRing.at(lookRing.count - 1);
    return true;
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
    distance = length3(way);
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
    if (!render)   // a step stops before it is here: `move`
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
    wanted.depth = row_->m14;
    wanted.strength = row_->m1C;
    wanted.m08 = row_->m26;
    m1DC = row_->m14;
    projection.nearZ = 0.2f;
    projection.dirty = 1;
    projection.farZ = 40.0f;
    show();
    measure();
}

void CameraView::step(const CameraSubject& subject) {
    if (flat) {
        const CameraRow* r = nullptr;
        if (flat & 2) {
            const CameraValues* const values = CameraValues::sInstance;
            const bool field = PlayCamera::outdoors();
            if (values)
                r = field ? &values->flatField : &values->flat;
        } else if (flat & 1) {
            r = row;
        }
        if (r) {
            m1DC = r->m14;
            wanted.strength = r->m1C;
        } else if (flat & 3) {
            originalFaults(0x001221E0, "the view with no numbers of a stage: read through null");
        }
        flat = 0;
        m1E0 = 1;
    }
    if (m1E0 < 1) {
        m1E0 = 0;
    } else {
        --m1E0;
        toward(wanted.depth, m1DC, 1.0f / static_cast<float>(m1E0 > 1 ? m1E0 : 1));
    }
    move(subject);
    display::RenderSingleton& render = *display::RenderSingleton::sInstance;
    render.setNear(projection.nearZ);
    render.setFar(5000.0f);
    show();
}

// The eye is never straight over its target, where it would have no way up: it stays as it was behind it, or 0.2 away.
void CameraView::keepBehind(const float before[3]) {
    float way[3];
    vec3_sub(way, pose.target, pose.eye);
    if (way[0] == 0.0f && way[2] == 0.0f) {
        pose.eye[0] = pose.target[0] - before[0];
        pose.eye[2] = pose.target[2] - before[2];
        return;
    }
    way[1] = 0.0f;
    if (lengthen(way, albw_f32_from_bits(0x3E4CCCCDu))) {
        pose.eye[0] = pose.target[0] - way[0];
        pose.eye[2] = pose.target[2] - way[2];
    }
}

void CameraView::change() {
    if (m108 == 0) {
        const int32_t gone = int32_t(uint32_t(m110) - uint32_t(m10C)), next = int32_t(uint32_t(gone) + 1u);
        const float frame = 1.0f / static_cast<float>(int32_t(uint32_t(m110) + 1u));
        const float now = wayLeft(static_cast<float>(gone) * frame), then = wayLeft(static_cast<float>(next) * frame);
        if (albw_fcmp_gt(now, then)) {
            const float share = (now - then) / now;
            toward3(poseEye, pose.eye, share);
            toward3(poseTarget, pose.target, share);
            float way[3];
            vec3_sub(way, poseEye, poseTarget);
            distance = length3(way);
            toward(fov, pose.fov, share);
            toward(used.depth, wanted.depth, share);
            toward(used.strength, wanted.strength, share);
        }
    } else if (m108 == 1) {
        float t = 1.0f;
        if (m110)
            t = 1.0f - static_cast<float>(m10C) / static_cast<float>(m110);
        const auto between = [t](float a, float b) { return albw_vfp_mla(a, b - a, t); };
        for (int i = 0; i < 3; ++i) {
            poseTarget[i] = between(from.target[i], pose.target[i]);
            poseEye[i] = between(from.eye[i], pose.eye[i]);
        }
        float way[3];
        vec3_sub(way, poseEye, poseTarget);
        distance = length3(way);
        fov = between(from.fov, pose.fov);
        used.depth = between(fromLook.depth, wanted.depth);
        used.strength = between(fromLook.strength, wanted.strength);
    }
    --m10C;
}

void CameraView::shake() {
    if (!shakes)
        originalFaults(0x00394E74, "the view with no shakes: read through null");
    shakes->step();
    if (!shakes->running) {
        copy3(eye, poseEye);
        copy3(target, poseTarget);
        return;
    }
    float moved[3] = {shakes->sideways.value, shakes->upDown.value, 0.0f};   // 0x00554E8C
    if (const float side = moved[0]; side != 0.0f) {
        float s, c;
        angle_table_pair(gameTables().sinCos, &s, &c, yaw);
        moved[0] = side * c;
        moved[2] = -(side * s);
    }
    vec3_add(eye, poseEye, moved);
    vec3_add(target, poseTarget, moved);
}

void CameraView::move(const CameraSubject& subject) {
    const CameraPose last = pose;
    float before[3];
    vec3_sub(before, pose.target, pose.eye);
    if (!states)
        originalFaults(0x001E8C98, "the view with no states: read through null");
    states->step(pose, wanted, subject);
    keepBehind(before);
    if (keep & 1)
        copy3(pose.eye, last.eye);
    else if (keep & 2)
        copy3(pose.target, last.target);
    if (started && !FaderSet::busy(FaderSet::sInstance)) {
        if (m10C < 0) {
            m10C = m110 = 15;
            m108 = 0;
        }
        started = 0;
    }
    if (m10C < 0)
        measure();
    else
        change();

    float way[3];
    vec3_sub(way, poseEye, poseTarget);
    yaw = sead::angleIdx(way[2], way[0]);   // 0x004904CC
    pitch = sead::angleIdx(std::sqrt(albw_vfp_mla(way[0] * way[0], way[2], way[2])), way[1]);
    shake();
    copy3(lookAt.eye, eye);
    copy3(lookAt.target, target);
    const float radians = fov * albw_f32_from_bits(0x3C8EFA35u);
    if (projection.fovy != radians)
        projection.setFov(radians);
    lookAt.updateMatrix(lookAt.view);
    display::RenderSingleton* const render = display::RenderSingleton::sInstance;
    if (!render)
        originalFaults(0x00130324, "no render singleton: its camera set read through null");
    render->setStereo(used.depth, used.strength);
}

void CameraView::leaveFrom() {
    copy3(from.target, poseTarget);
    copy3(from.eye, poseEye);
    from.fov = fov;
}

bool CameraView::lookTo(int32_t& handle, const float place[3], const PlacedLook& look, int32_t frames, int32_t mode, const float limits[3]) {
    if (!Object0070B728::sInstance)
        originalFaults(0x00120FF4, "no events: the one that runs read through null");
    const PlayCamera* const play = PlayCamera::sInstance;
    int32_t pitchMore = 0;
    float more = 0.0f;
    const auto* const event = dynamic_cast<const Object006F650C*>(Object0070B728::sInstance->m44);
    const bool laidOn = event && event->m7C == 1;
    if (!play)
        originalFaults(laidOn ? 0x0012106C : 0x0012107C, "no play camera: read through null");
    if (laidOn) {
        pitchMore = play->m8C;
        more = play->distanceMore;
    }
    float away = distance;
    if (!play->mE1) {
        if (!states)
            originalFaults(0x0053084C, "the view with no states: read through null");
        if (!states->current)
            originalFaults(0x00530850, "no current view: read through null");
        const float own = states->current->ownDistance();
        if (albw_fcmp_ge(own, 0.0f))
            away = own;
    }
    float to[3];
    copy3(to, place);
    if (!(albw_fcmp_lt(limits[0], 0.0f) && albw_fcmp_lt(limits[2], 0.0f))) {
        float at[3], moved[3];
        turnVector(at, look.pitch, look.yaw, look.distance);
        vec3_add(at, at, place);
        copy3(moved, at);
        if (!Object0070C8E0::sInstance)
            originalFaults(0x00581E00, "no map: read through null");
        if (Object0070C8E0::sInstance->holdCamera(moved, at, at))
            for (int axis = 0; axis < 3; axis += 2)
                if (movedFar(moved[axis], at[axis], limits[axis]))
                    to[axis] = (moved[axis] - at[axis]) + place[axis];
    }
    if (!states)
        originalFaults(0x001E8068, "the view with no states: read through null");
    float depth = used.depth;
    if (!states->push(handle, pose, to, look, wanted, depth, pitchMore, away, more))
        return false;
    m10C = m110 = frames;
    m108 = mode;
    fromLook = wanted;
    wanted = look.stereo;
    if (wanted.m08) {
        wanted.m08 = 0;
        wanted.depth = depth;
    }
    if (mode == 1)
        leaveFrom();
    return true;
}

bool CameraView::lookOn(int32_t handle, const float place[3], const PlacedLook& look) {
    if (!states)
        originalFaults(0x001E8284, "the view with no states: read through null");
    return states->change(handle, place, look);
}

void CameraView::clearStates108() {
    if (!states)
        originalFaults(0x001E8B34, "the view with no states: read through null");
    states->clear108();
}

void CameraStates::clear108() {
    for (int32_t i = views.count; i-- > 0;)
        if (auto* const follow = dynamic_cast<FollowView*>(slots[i].view()))
            follow->m108 = 0.0f;
}

void CameraView::turnFlat() {
    if (!states)
        originalFaults(0x001E8A80, "the view with no states: read through null");
    states->turnFlat();
}

void CameraStates::turnFlat() {
    for (int32_t i = views.count; i-- > 0;)
        if (auto* const follow = dynamic_cast<FollowView*>(slots[i].view()))
            follow->turnFlat();
}

bool CameraView::lookAway(int32_t& handle, int32_t frames, int32_t mode) {
    if (!states)
        originalFaults(0x00530784, "the view with no states: read through null");
    CameraPose last;
    // FIX (A): with none kept the original gives the picture what its stack held (docs/fixes.md); here it stays as it was.
    StereoLook lastLook = wanted;
    const bool kept = states->last(last, lastLook);
    bool newest = false;
    if (!states->leave(newest, handle))
        return false;
    if (newest) {
        m10C = m110 = frames;
        m108 = mode;
        wanted = lastLook;
        PlayCamera* const play = PlayCamera::sInstance;
        const bool atOnce = frames == 0 && kept;
        if (!play)
            originalFaults(atOnce ? 0x00121384 : 0x0012143C, "no play camera: read through null");
        if (atOnce) {
            pose = play->mE2 ? play->poseE4 : last;
            play->mE2 = play->mE1 = 0;
            measure();
            copy3(eye, poseEye);
            copy3(target, poseTarget);
        }
        if (play->mE1 && !play->mE2) {
            play->mE2 = 1;
            play->poseE4 = last;
        }
        if (mode == 1)
            leaveFrom();
        started = 0;
    }
    if (!shakes)
        originalFaults(0x00351C8C, "the view with no shakes: written through null");
    shakes->stop();
    return true;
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

void PlayCamera::step() {
    CameraSubject subject;
    Object0070FB60::tellCamera(subject);
    if (!view)
        originalFaults(0x001221A8, "the play camera with no view: read through null");
    view->step(subject);
    mtx34_inverse(m1C, view->lookAt.view);
    display::RenderSingleton::sInstance->leanTo(view->lookAt);
    if (!sound::SoundSystem::sInstance)   // 0x00149D90
        originalFaults(0x00149D90, "no sound system: its 3D part read through null");
    if (!sound::SoundSystem::sInstance->part34)
        originalFaults(0x00149DF8, "the sound system with no 3D part: written through null");
    sound::SoundSystem::sInstance->part34->hearFrom(view->poseEye, view->poseTarget, view->fov);

    m88 = distanceMore != 0.0f || m84 != distanceMore;
    m94 = m8C != 0 || m90 != 0;
    m97 = free95 != 0 || m96 != 0;
    m84 = distanceMore;
    m90 = m8C;
    m96 = free95;
    distanceMore = 0.0f;
    m8C = 0;
    free95 = 0;
}

}  // namespace albw
