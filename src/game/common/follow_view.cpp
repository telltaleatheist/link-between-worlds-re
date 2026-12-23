// The views the play camera goes through (follow_view.h), decompiled by hand.
#include "game/common/follow_view.h"

#include <cmath>

#include "crt/arm_arith.h"
#include "crt/arm_int.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/play_camera.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/sead/mathf.h"
#include "game/player/player.h"

namespace albw {

namespace {

constexpr float kNothing[3] = {0.0f, 0.0f, 0.0f};   // 0x007A9260; 0x00730690, made at its first use

void copy3(float out[3], const float v[3]) {
    for (int i = 0; i < 3; ++i)
        out[i] = v[i];
}

bool isOne(float f) { return albw_f32_bits(f) == 0x3F800000u; }

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
const PlayCamera& camera(uint32_t reader) {
    if (!PlayCamera::sInstance)
        originalFaults(reader, "no play camera: read through null");
    return *PlayCamera::sInstance;
}

// At least 1, compared by the bits as a signed number.
float atLeastOne(float f) { return albw_f32_bits_s(f) <= 0x3F800000 ? 1.0f : f; }

float squares(const float v[3]) { return albw_vfp_mla(albw_vfp_mla(v[0] * v[0], v[1], v[1]), v[2], v[2]); }

}  // namespace

void placeAround(float out[3], const float at[3], uint32_t pitch, uint32_t yaw, float distance) {
    float up, flat, x, z;
    angle_table_pair(gameTables().sinCos, &up, &flat, pitch);   // 0x00115154
    const float across = distance * flat;
    const float rise = distance * up;
    angle_table_pair(gameTables().sinCos, &x, &z, yaw);
    const float dz = across * z, dx = across * x;
    out[1] = at[1] + rise;
    out[0] = at[0] + dx;
    out[2] = at[2] + dz;
}

bool approach(float v[3], const float goal[3], float ratio, float least, float most) {
    float way[3];
    vec3_sub(way, v, goal);
    float step = std::sqrt(squares(way)) * ratio;
    if (albw_fcmp_lo(step, least))
        step = least;
    else if (albw_fcmp_gt(step, most))
        step = most;
    vec3_sub(way, goal, v);
    const float length = std::sqrt(squares(way));
    if (!albw_fcmp_hi(length, step)) {
        copy3(v, goal);
        return true;
    }
    const float inverse = 1.0f / length;
    for (float& w : way)
        w = w * inverse;
    vec3_scale_add(v, way, step, v);   // 0x00115DAC
    return false;
}

// --- the view of one place ---

void PlacedView::countFrom(float distance, float depth) {
    seen.distance = atLeastOne(seen.distance + distance);
    seen.stereo.depth = atLeastOne(seen.stereo.depth + depth);
    seen.stereo.m08 = 0;
}

PlacedView::PlacedView(int32_t id_, const float place[3], const PlacedLook& look, float& depth, int32_t pitchMore, float away, float more)
    : CameraState(id_), seen(look), distanceMore(away + more), depthMore(depth) {
    copy3(target, place);
    seen.distance = seen.distance + more;
    if (seen.stereo.m08) {
        countFrom(away, depth);
        depth = seen.stereo.depth;
    }
    pitch = seen.pitch;
    if (pitchMore) {
        constexpr int32_t kSteepest = 0x3FEDCBC0;
        const int32_t steep = albw_s32_add(albw_s32_from_u32(pitch), pitchMore);
        pitch = uint32_t(steep > kSteepest ? kSteepest : steep < -kSteepest ? -kSteepest : steep);
    }
    yaw = seen.yaw;
}

void PlacedView::change(const float place[3], const PlacedLook& look) {
    copy3(target, place);
    seen = look;
    if (seen.stereo.m08)
        countFrom(distanceMore, depthMore);
    pitch = seen.pitch;
    yaw = seen.yaw;
}

void PlacedView::step(CameraPose& pose, const CameraSubject&) {
    const float(&offset)[3] = seen.offset;
    pose.fov = seen.fov;
    float across, along;   // `offset` turned: 0x004D7F70
    angle_table_pair(gameTables().sinCos, &across, &along, yaw);
    const float turned[3] = {albw_vfp_mla(offset[0] * along, offset[2], across), offset[1],
                             albw_vfp_mls(offset[2] * along, offset[0], across)};
    vec3_add(pose.target, target, turned);
    placeAround(pose.eye, pose.target, pitch, yaw, seen.distance);
    fromShare = 0.0f;
}

// --- the parts of the view that follows Link ---

FollowView::Lead::Lead() { reset(0); }

void FollowView::Lead::reset(uint8_t m15_) {
    copy3(now, kNothing);
    m0C = albw_f32_from_bits(0x3D274140u);   // the word at 0x00708924, set at start-up
    m10 = m11 = m14 = 0;
    m15 = m15_;
}

const float* FollowView::Lead::roomOffset() const {
    return room < 0 || Object0070C8E0::roomNumber(Object0070C8E0::sInstance) == room ? m28 : kNothing;
}

void FollowView::Lead::offset(float out[3], bool held, uint8_t* at) const {
    if (!held) {
        copy3(out, now);
        return;
    }
    float holds[3];
    vec3_add(holds, roomOffset(), m34);
    vec3_add(out, now, holds);
    for (int axis = 0; axis < 3; axis += 2) {
        const float most = limit[axis];
        if ((albw_fcmp_gt(most, 0.0f) && albw_fcmp_gt(out[axis], most)) ||
            (albw_fcmp_lo(most, 0.0f) && albw_fcmp_lo(out[axis], most))) {
            if (at)
                *at |= axis ? 2 : 1;
            out[axis] = most;
        }
    }
}

void FollowView::Zoom::reset() {
    m00 = 0;
    m04 = distance = owner->row->distance + camera(0x0029F9E8).distanceMore;
    m0C = fov = owner->row->fov;
    m14 = m18 = 0;
}

// --- the view ---

FollowView::FollowView(int32_t id_, uint8_t cameraToo_) : CameraState(id_), cameraToo(cameraToo_) {
    row = camera(0x003519B0).row;
    if (!row)
        originalFaults(0x003519B8, "the play camera with no numbers of a stage");
    const CameraValues* const values = CameraValues::sInstance;   // `row` is one of its own
    const bool out = PlayCamera::outdoors();
    flatRow = row->m26 ? &values->flatOwn : out ? &values->flatField : &values->flat;
    zoom.owner = this;
    zoom.reset();
    reset(0);
    onTouched = {this, &FollowView::touched};
    onCrossed = {this, &FollowView::crossed};
}

void FollowView::step(CameraPose&, const CameraSubject&) { notPorted(0x0034F96C); }
void FollowView::touched(const CameraContact&) { notPorted(0x0034F760); }
void FollowView::crossed(const CameraContact&) { notPorted(0x003516F4); }

void FollowView::resume() {
    lead.reset(0);
    lead.m11 = 1;
    m2C = m30;
    m34 = m38;
    PlayCamera* const play = PlayCamera::sInstance;
    if (play && play->m99) {   // it is to look another way than when it was left
        play->m99 = 0;
        m34 = m38 = yaw = uint32_t(play->m9C);
        m250 = 1;
    }
    m10C = m108;
    m108 = 1.0f;
    m22 = 1;
}

void FollowView::turnFlat() {
    const uint8_t was = flat;
    flat = was ? 0 : 1;
    if (m29E >= 0 && m29E < 1) {
        if (m2A0 && !m2A1 && !flat) {   // it stays flat this once
            flat = 1;
            m164 = 0;
            m2A1 = 1;
            return;
        }
        if (m2A0 && m2A1)
            flat = 1;
        m2A1 = 0;
    }
    m21 = 1;
    if (flat)
        m131 = 1;
    m136 = 0;
    CameraView* const view = camera(0x0034E3B8).view;
    if (!view)
        originalFaults(0x00122184, "the play camera with no view: written through null");
    view->setFlat(flat);
}

void FollowView::reset(uint32_t yaw_) {
    flat = 0;
    m22 = 1;
    copy3(held, kNothing);
    m108 = 1.0f;
    m21 = 0;
    firstYaw = yaw_;
    m100 = m104 = 0.0f;
    const Object0070FB60* const link = Object0070FB60::sInstance;
    if (!link)
        originalFaults(0x0034CCE8, "no Link: read through null");
    const player::WallWay* const way = link->m28;
    if (!way)
        originalFaults(0x0034CCEC, "Link with no part at +0x28");
    if (isOne(way->m04)) {
        yaw = yaw_;
    } else {
        turnFlat();
        m164 = 0;
        m22A = 1;
        yaw = sead::angleIdx(way->m08[2], way->m08[0]);   // 0x004904CC
        flatDistance = zoom.distance;
        flatHeight = height;
        flatFov = zoom.fov;
        copy3(m1CC, kNothing);
    }
    pitch = m2C = m30 = entryAngle((flat ? flatRow : row)->pitch);   // 0x00114608
    m34 = m38 = yaw;
    m3C = m40 = 0;
    lead.reset(0);
    zoom.reset();
    boundsB8 = Bounds();
    boundsDC = Bounds();
    m29E = -1;
    m2B8 = 0;
    m2C8 = 0.0f;
    m2A0 = m2A1 = 0;
    tower = nullptr;
}

void FollowView::hold(float at[3], const float followed[3], const float last[3], float distance) {
    float push[3] = {0.0f, 0.0f, 0.0f}, eye[3];
    placeAround(eye, at, pitch, yaw, distance);
    Object0070C8E0* const map = Object0070C8E0::sInstance;
    const bool slowly = Object0070C8E0::roomTurned(map) != 0 && !m22 && !lead.m14;
    if (last) {
        float way[3];
        vec3_sub(way, at, last);
        if (way[0] != 0.0f || way[1] != 0.0f || way[2] != 0.0f) {
            copy3(push, way);
            float from[3];
            vec3_sub(from, eye, way);
            map->holdCameraMove(push, eye, followed, from);
        }
        copy3(at, last);
        approach(moved, push, albw_f32_from_bits(0x3DE147AEu), albw_f32_from_bits(0x3BA3D70Au), albw_f32_from_bits(0x3F333333u));
        vec3_add(at, at, moved);
        return;
    }
    map->holdCamera(push, eye, followed);
    if (slowly)
        approach(held, push, albw_f32_from_bits(0x3DA3D70Au), albw_f32_from_bits(0x3C23D70Au), albw_f32_from_bits(0x3E4CCCCDu));
    else
        copy3(held, push);
    vec3_add(at, at, held);
}

float FollowView::heightMore(bool moving) const {
    const float own = m29E >= 0 && m29E < 1 ? m2C8 : 0.0f;
    const float more = cameraToo ? camera(0x00554920).distanceMore : 0.0f;
    if (moving && heightStep >= 0) {
        const float t = static_cast<float>(heightStep) / heightSteps;
        if (albw_f32_bits_s(t) <= 0x3F800000)
            return heightFrom + albw_vfp_mla(own, more - heightFrom, t);
    }
    return more + own;
}

void FollowView::putEye(CameraPose& pose, bool first, float distance) {
    if (flat)
        notPorted(first ? 0x00670D14 : 0x0066FA50);   // then +0x100 is 0
    m26A = 2;
    m268 = 0;
    placeAround(pose.eye, pose.target, pitch, yaw, distance);
    if (!row->steady || (cameraToo && camera(0x0034DFB4).free95) || (tower && m250))
        return;
    const float height_ = heightMore(true) + (row->distance + m104);
    if (aboveTarget) {
        if (albw_fcmp_gt(height_, pose.target[1]))
            pose.eye[1] = height_;
    } else if (!albw_fcmp_lt(pose.eye[1], height_)) {
        pose.eye[1] = height_;
        aboveTarget = 1;
    }
}

void FollowView::place(CameraPose& pose, uint32_t yaw_, const CameraSubject& subject) {
    height = isOne(subject.m20->m04) ? 1.5f : 0.8f;   // 0x00542330
    reset(yaw_);
    m2B0 = 0;
    heightSteps = 1.0f;
    m2B4 = 0;
    heightStep = -1;
    copy3(pose.target, subject.place);
    if (flat && m137)
        lead.reset(0);
    float ahead[3];
    lead.offset(ahead, !flat, nullptr);
    vec3_add(pose.target, pose.target, ahead);
    pose.target[1] = pose.target[1] + (flat ? flatHeight : height);
    float distance = zoom.distance;
    if (!flat && row->steady && !(cameraToo && camera(0x0034F6C8).free95)) {
        distance = row->distance + heightMore(false) + subject.floor - pose.target[1];
        if (albw_fcmp_le(distance, 0.0f))
            distance = -distance;
    }
    hold(pose.target, pose.target, nullptr, distance);
    putEye(pose, true, zoom.distance);
    pose.fov = zoom.fov;
}

}  // namespace albw
