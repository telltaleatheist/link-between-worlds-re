// How far ahead of Link the camera looks, how a change of distance goes, and what is off the picture (follow_view.h,
// play_camera.h; docs/stages.md, "How far ahead the camera looks"), decompiled by hand.
#include <cmath>

#include "crt/arm_arith.h"
#include "game/common/angle_leaves.h"
#include "game/common/camera_tags.h"
#include "game/common/follow_view.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/play_camera.h"
#include "game/common/way_math.h"
#include "game/common/world_objects.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/render_singleton.h"
#include "game/player/player.h"

namespace albw {

namespace {

constexpr float kFlatReach = 1.25f;                     // flat on a wall, either way along it
constexpr float kReachX = 2.0f, kReachZ = 2.5f;         // upright: the half axes of an ellipse on the ground
constexpr float kPushX = 35.0f, kPushZ = 25.0f;         // for each of CameraSubject::m10
constexpr int16_t kTagFrames = 45;

float bits(uint32_t v) { return albw_f32_from_bits(v); }

// The words at 0x00708924 to 0x00708930, set at start-up by 0x005EE298.
float startRatio() { return bits(0x3D274140u); }     // 0.0408
float uprightRatio() { return bits(0x3C4E1880u); }   // 0.0126
float flatRatio() { return bits(0x3CCF6D20u); }      // 0.0253
float ratioShare() { return bits(0x3DD83690u); }     // 0.1056
float leastRatio() { return bits(0x3C23D70Au); }     // 0.01
float areaStep() { return bits(0x3DA3D70Au); }       // 0.08: 0x002E0458

void copy3(float out[3], const float v[3]) {
    for (int i = 0; i < 3; ++i)
        out[i] = v[i];
}

float dot(const float a[3], const float b[3]) { return albw_vfp_mla(albw_vfp_mla(a[0] * b[0], a[1], b[1]), a[2], b[2]); }
float acrossSquared(const float v[3]) { return albw_vfp_mla(v[0] * v[0], v[2], v[2]); }

// How far upright Link's lead reaches the way `v` goes.
float uprightReach(const float v[3]) {
    float x, z;
    angle_table_pair(gameTables().sinCos, &x, &z, way_angle(v));
    x = x * kReachX;
    z = z * kReachZ;
    return std::sqrt(albw_vfp_mla(x * x, z, z));
}

// FIX (A), here and at each originalFaults below: a read through null stops (docs/fixes.md).
TagCameraOffset* findTag() {
    Object00706E20* const actors = Object00706E20::sInstance;
    if (!actors)
        originalFaults(0x0036FA94, "no object at 0x00706E20: its table read through null");
    Actor** const slot = actors->findKind(gameTables().actorKind006932C4);
    if (!slot)
        originalFaults(0x0036FA9C, "no table of actors");
    return slot == actors->end ? nullptr : dynamic_cast<TagCameraOffset*>(*slot);
}

// The lead of one flat on a wall gone toward `goal`, and kept from swinging round behind him: when it moved aside of the way
// to the goal, five times that is taken back, and when it crosses the line of the goal then, it is put on that line.
void approachFlat(float now[3], const float goal[3], float ratio) {
    float before[3], moved[3];
    copy3(before, now);
    approach(now, goal, ratio, leastRatio(), 0.5f);
    vec3_sub(moved, now, before);
    const float step = vec3_normalize(moved);
    if (albw_fcmp_le(step, 0.0f))
        return;
    float way[3] = {goal[0], 0.0f, goal[2]};
    vec3_normalize(way);
    const uint32_t angle = way_angle(way);
    const float along = dot(way, moved);
    if (albw_f32_bits(along) >= 0xBF800000u || albw_f32_bits_s(along) >= 0x3F800000)
        return;
    const float aside = std::sqrt(albw_vfp_mls(1.0f, along, along)) * step;
    const bool left = angle_size(angle + 0x40000000u - way_angle(moved)) < 0x40000000u;
    const float side[3] = {left ? way[2] : -way[2], 0.0f, left ? -way[0] : way[0]};
    float was[3], is[3], back[3];
    vec3_cross(was, now, way);
    vec3_scale(back, side, aside * 5.0f);
    vec3_add(now, now, back);
    vec3_cross(is, now, way);
    if (!albw_fcmp_lo(dot(was, is), 0.0f))
        return;
    vec3_scale(back, way, dot(now, way));
    now[0] = back[0];
    now[2] = back[2];
}

}  // namespace

// 0x0036F590
void FollowView::Lead::settle() {
    float shown[3], holds[3];
    uint8_t at = 0;
    offset(shown, true, &at);
    vec3_add(holds, roomOffset(), m34);
    if (at & 1)
        now[0] = now[0] - holds[0];
    if (at & 2)
        now[2] = now[2] - holds[2];
    limit[0] = limit[1] = limit[2] = 0.0f;
}

// 0x0036FA58
void FollowView::Lead::step(const CameraSubject& subject, const float from[3], bool alone) {
    // A tag for the room is looked for in the first two frames, taken once it has its offset, and gone then.
    if (m17 < 2) {
        if (TagCameraOffset* const tag = findTag()) {
            if (tag->m40C) {
                copy3(m1C, tag->offset);
                room = int16_t(tag->roomIndex());
                tag->m2D7 = 1;
                m17 = 0xFF;
            }
        } else {
            ++m17;
        }
    }

    const bool upright = albw_f32_bits(subject.m20->m04) == 0x3F800000u;
    if (!upright || subject.m00 != 0)
        m12 = 0;
    const uint8_t charged = m16;
    m16 = 0;
    m14 = 0;
    const Object0070FB60* const link = Object0070FB60::sInstance;
    if (!link)
        originalFaults(0x0036FB88, "no Link: read through null");
    if (!PlayCamera::sInstance)
        originalFaults(0x00589084, "no play camera: read through null");
    float area[3], holds[3];
    if (!PlayCamera::sInstance->areaOffset(area, link->m1C)) {
        vec3_add(holds, roomOffset(), m34);
        if (holds[0] == 0.0f && holds[1] == 0.0f && holds[2] == 0.0f)
            settle();
    }

    const uint8_t kind = subject.m00;
    const auto swings = [](uint8_t k) { return k == 4 || k == 5 || k == 6; };
    if (swings(kind) && m15 == 0) {   // he aims: at once as far as it may the way he does
        uint32_t way = link->aimAngle();
        if (kind == 5) {
            if (!link->m24)
                originalFaults(0x0036FC44, "Link with no angle he looks at");
            way = (*link->m24 + 0x10000000u) & 0xE0000000u;   // the nearest of eight
        }
        float x, z;
        angle_table_pair(gameTables().sinCos, &x, &z, way);
        const float reach = kind == 5 ? 2.0f : 2.5f;
        now[0] = x * reach;
        now[2] = z * reach;
        copy3(limit, now);
        m0C = startRatio();
        m12 = 1;
        m13 = kind == 5;
        m14 = m10 != 4 && m10 != 5;
    } else if (kind == 8 && alone) {   // his sword is charged
        now[0] = now[2] = 0.0f;
        settle();
        m0C = startRatio();
        m16 = 1;
        m14 = m10 != 8;
    } else if (m11 || (m10 == 8 ? charged != 0 : m10 != 0 && !swings(m10) && kind == 0)) {
        // It starts over: from where the target was.
        vec3_sub(now, from, subject.place);
        if (albw_fcmp_lo(now[1], -0.5f))
            now[1] = -0.5f;
        else if (albw_fcmp_gt(now[1], 0.5f))
            now[1] = 0.5f;
        vec3_add(holds, roomOffset(), m34);
        vec3_sub(now, now, holds);
        shorten(now, upright ? uprightReach(now) : kFlatReach);
        m14 = 1;
    } else if ((albw_fcmp_le(subject.m08, 0.0f) || subject.m1C & 1) && subject.m10[0] == 0.0f && subject.m10[1] == 0.0f &&
               subject.m10[2] == 0.0f) {
        // He stands still: it stays. The farther out an aim put it, the slower it sets off again.
        m0C = startRatio();
        if (m12) {
            const float farthest = m13 ? 2.0f : 2.5f;
            const float length = std::sqrt(acrossSquared(now));
            const float reach = uprightReach(now);   // m12 is 0 when he is flat
            float share = 0.0f;
            if (!albw_fcmp_ls(length, reach)) {
                if (albw_fcmp_ge(length, farthest))
                    share = 1.0f;
                else if (farthest - reach != 0.0f)
                    share = (length - reach) / (farthest - reach);
            }
            m0C = albw_vfp_mla(m0C, leastRatio() - m0C, share);
        }
        settle();
    } else {
        // He goes: toward a place as far ahead as he is fast.
        float goal[3] = {0.0f, 0.0f, 0.0f};
        float reach = kFlatReach;
        if (upright) {
            float x, z;
            angle_table_pair(gameTables().sinCos, &x, &z, subject.way);
            goal[0] = x * kReachX;
            goal[2] = z * kReachZ;
            reach = std::sqrt(dot(goal, goal));
            vec3_scale(goal, goal, subject.m08);
        } else {
            way_along(goal, subject.way, subject.m08 * reach);
        }
        const float push[3] = {subject.m10[0] * kPushX, 0.0f, subject.m10[2] * kPushZ};
        vec3_add(goal, goal, push);
        if (m12 == 0) {
            const float most = (albw_f32_bits_s(subject.m08) <= 0x3F800000 ? 1.0f : subject.m08) * reach;
            if (albw_fcmp_lo(most * most, acrossSquared(goal))) {
                const float length = std::sqrt(dot(goal, goal));
                if (!albw_fcmp_le(length, 0.0f))
                    vec3_scale(goal, goal, most / length);
            }
        }
        if (upright)
            approach(now, goal, m0C, leastRatio(), 0.5f);
        else
            approachFlat(now, goal, m0C);
        m0C = albw_vfp_mla(m0C, (upright ? uprightRatio() : flatRatio()) - m0C, ratioShare());
        if (upright)
            reach = uprightReach(now);
        if (m12 && albw_fcmp_ls(acrossSquared(now), reach * reach))
            m12 = 0;
        settle();
    }

    m10 = kind;
    m11 = 0;
    m15 = 0;
    // The area's offset comes in, or goes, by 0.08 a frame; the room's in 45 frames, slowly at both ends.
    float way[3];
    vec3_sub(way, area, m34);
    const float length = std::sqrt(dot(way, way));
    if (albw_fcmp_hi(length, areaStep())) {
        vec3_scale(way, way, 1.0f / length);
        vec3_scale_add(m34, way, areaStep(), m34);
    } else {
        copy3(m34, area);
    }
    if (m1A < kTagFrames) {
        ++m1A;
        float sine, cosine;
        angle_table_pair(gameTables().sinCos, &sine, &cosine,
                         albw_f32_to_u32(float(m1A) * bits(0x3CB60B61u) * 2147483648.0f));   // 1/45 of half a turn each
        vec3_scale(m28, m1C, (cosine - 1.0f) * -0.5f);
    }
}

// 0x0029FA1C
void FollowView::Zoom::step() {
    if (m14 <= 0)
        return;
    if (m18 > 0) {
        --m18;
        return;
    }
    const float share = 1.0f / float(m14);
    distance = albw_vfp_mla(distance, m04 - distance, share);
    fov = albw_vfp_mla(fov, m0C - fov, share);
    --m14;
}

// 0x00588F28
uint32_t PlayCamera::sidesPast(const float at[3], float across, float up) {
    display::CameraSet& cameras = display::RenderSingleton::topCameras();
    float seen[3], in[3];
    mtx34_transform_point_copy(seen, cameras.usedCamera().view, at);   // 0x005801EC
    display::projectPoint(in, cameras.usedProjection(), seen);         // 0x0057D2C4
    return (in[1] > up ? 1u : 0u) | (in[1] < -up ? 2u : 0u) | (in[0] < -across ? 4u : 0u) | (in[0] > across ? 8u : 0u);
}

}  // namespace albw
