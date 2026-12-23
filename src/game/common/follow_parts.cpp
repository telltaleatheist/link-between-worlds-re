// Parts of the frame of the view that follows Link (follow_view.h), decompiled by hand: which way it looks, and what it keeps
// in sight.
#include <cmath>

#include "crt/arm_arith.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_input.h"
#include "game/common/actors.h"
#include "game/common/angle_leaves.h"
#include "game/common/float_leaves.h"
#include "game/common/follow_view.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/play_camera.h"
#include "game/common/stage_object.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/mathf.h"

namespace albw {

namespace {

constexpr float kUp[3] = {0.0f, 1.0f, 0.0f};   // 0x007A923C
constexpr uint32_t kQuarter = 0x40000000u;
constexpr uint32_t k89Degrees = 0x3F49F49Fu, k91Degrees = 0x40B60B60u;

// For a held view (+0x29E, whose one number is 0): by how much it turns in a frame at most: +0x0C of its row at 0x00708A18.
constexpr int32_t kHeldTurn[1] = {0};

bool isOne(float f) { return albw_f32_bits(f) == 0x3F800000u; }

// FIX (A), here and at each originalFaults below: a read through null stops (docs/fixes.md).
template <class T>
const T& at(const T* p, uint32_t reader, const char* what) {
    if (!p)
        originalFaults(reader, what);
    return *p;
}

int8_t placeKind(uint32_t reader) { return at(Object00709DF8::sInstance, reader, "no object at 0x00709DF8").room.kind; }

float squares(const float v[3]) { return albw_vfp_mla(albw_vfp_mla(v[0] * v[0], v[1], v[1]), v[2], v[2]); }
float positive(float f) { return albw_fcmp_le(f, 0.0f) ? -f : f; }

// `v` goes to `goal` by `step`.
void stepFloat(float& v, float goal, float step) {
    float next;
    if (!albw_fcmp_hs(v, goal)) {
        next = v + step;
        if (albw_fcmp_ls(goal, next) || !albw_fcmp_le(v, next))
            next = goal;
    } else {
        if (albw_fcmp_le(v, goal))   // there, or not a number
            return;
        next = v - step;
        if (albw_fcmp_ls(next, goal) || !albw_fcmp_le(next, v))
            next = goal;
    }
    v = next;
}

// The way from `b` to `a`, seen from above.
uint32_t wayTo(const float a[3], const float b[3]) {
    float v[3];
    vec3_sub(v, a, b);
    return sead::angleIdx(v[2], v[0]);
}

}  // namespace

// --- what is kept in sight ---

void FollowView::Bounds::add(const float at[3], float most_, uint32_t rank_) {
    for (int i = 0; i < 3; ++i) {
        const float v = at[i];
        min[i] = rank && albw_fcmp_le(min[i], v) ? min[i] : v;
        max[i] = rank && !albw_fcmp_le(max[i], v) ? max[i] : v;
    }
    if (rank < rank_)
        rank = rank_;
    if (!albw_fcmp_hs(most, most_))
        most = most_;
}

void FollowView::Bounds::draw(float target[3], float& distance, bool ease, bool forget, bool whole) {
    if (ease) {
        const float goal = rank ? 1.0f : 0.0f;
        float ratio = float(rank > 1 ? rank : 1u) * 0.05f;
        if (!albw_fcmp_hs(1.0f, ratio))
            ratio = 1.0f;
        float step = positive((goal - share) * ratio);
        if (albw_fcmp_lo(step, 0.005f))
            step = 0.005f;
        else if (albw_fcmp_gt(step, FLT_MAX))
            step = FLT_MAX;
        stepFloat(share, goal, step);
    }
    if (whole)
        share = 1.0f;
    const auto pull = [&] {
        if (albw_fcmp_le(share, 0.0f))
            return;
        float low[3], high[3], way[3];
        vec3_sub(low, min, target);
        vec3_sub(high, max, target);
        if (whole) {
            vec3_sub(way, min, target);
        } else {
            for (int i = 0; i < 3; ++i) {   // the target itself is in the box too
                if (albw_fcmp_gt(low[i], 0.0f))
                    low[i] = 0.0f;
                if (albw_fcmp_le(high[i], 0.0f))
                    high[i] = 0.0f;
                way[i] = (low[i] + high[i]) * 0.5f;
            }
        }
        vec3_scale(way, way, share);
        const float length = std::sqrt(squares(way));
        if (albw_fcmp_le(length, 0.0f))
            return;
        float step = whole ? length : length - 0.5f;
        if (!albw_fcmp_le(step, 0.0f)) {
            if (albw_fcmp_hs(step, most))
                step = most;
            vec3_scale(way, way, step / length);
            vec3_add(target, target, way);
        }
        const float far = length - 1.5f;
        if (whole || albw_fcmp_le(far, 0.0f))
            return;
        float more = far * 1.5f;
        if (albw_fcmp_hs(more, 5.0f))
            more = 5.0f;
        distance = distance + more;
    };
    pull();
    if (forget) {
        rank = 0;
        most = 0.0f;
    }
}

bool FollowView::lookAbout(Bounds& box, const float at_[3]) {
    if (at(EngineSingleton::sInstance, 0x002E1440, "no engine singleton at 0x00712468").m25 != 0)
        return false;
    const int8_t kind = placeKind(0x002E1454);
    if (kind == 7 || kind == 0x25)
        return false;
    // the control pad, up, down, left and right from bit 16 on
    const uint32_t held = at(GameInput::sInstance, 0x002E147C, "no input singleton at 0x007124F0").wrapper(2)->base.padHold;
    const bool up = held & 0x10000u, down = held & 0x20000u, left = held & 0x40000u, right = held & 0x80000u;
    if (left == right && up == down)
        return false;
    float way[3] = {0.0f, 0.0f, 0.0f};
    if (left)
        way[0] = way[0] - 1.0f;
    if (right)
        way[0] = way[0] + 1.0f;
    if (up)
        way[2] = way[2] - 1.0f;
    if (down)
        way[2] = way[2] + 1.0f;
    vec3_normalize(way);
    way[0] = way[0] * 10.0f;
    way[2] = way[2] * 7.0f;
    float place[3];
    vec3_add(place, way, at_);
    box.add(place, 10.0f, 10000);
    return true;
}

void FollowView::Lead::pictureLimits(float limits[2], float* give) const {
    const int8_t kind = placeKind(0x00558384);
    const bool there = kind == 7 || kind == 0x25;
    const bool near = m10 == 4 || m10 == 5 || m10 == 6 || m10 == 8;
    limits[0] = 0.93f;
    limits[1] = near && there ? 0.6f : 1.0f;
    if (give)
        *give = near ? 0.0f : there ? 0.02f : 0.0f;
}

bool FollowView::withinPicture(float share[2], const float eye[3], const float target[3], float across, float upward, float give,
                               const float at_[3], const Object0070FB60::Part1C* moved) {
    display::LookAtCamera look(eye, target, kUp);
    look.updateMatrix(look.view);
    float seen[3], place[3];
    mtx34_transform_point_copy(seen, look.view, at_);
    const display::RenderSingleton& render = at(display::RenderSingleton::sInstance, 0x0051E5E0, "no render singleton at 0x0070B960");
    if (!render.stereoSets[0])
        originalFaults(0x0051E5E4, "no cameras for the top screen");
    display::projectPoint(place, render.stereoSets[0]->usedProjection(), seen);
    const float x = place[0], y = place[1];
    if (moved && give != 0.0f) {
        const float z = moved->m08;
        const bool out = !albw_fcmp_le(y, 0.0f) && albw_fcmp_lo(z, 0.0f);
        if (out || (!albw_fcmp_hs(y, 0.0f) && !albw_fcmp_le(z, 0.0f))) {
            upward = albw_vfp_mls(upward, positive(z) * 100.0f, give);
            if (albw_f32_bits_s(upward) < albw_f32_bits_s(0.2f))
                upward = 0.2f;
        }
    }
    share[0] = share[1] = 1.0f;   // 0x00725994
    const auto past = [](float v, float most) { return albw_fcmp_lo(v, -most) || albw_fcmp_gt(v, most); };
    const bool side = past(x, across), over = past(y, upward);
    if (side)
        share[0] = positive(across / x);
    if (over)
        share[1] = positive(upward / y);
    return !side && !over;
}

bool FollowView::keepLinkSeen(float out[3], const float target[3], const float eye[3], float up, const Lead& lead) {
    float limits[2], give, share[2];
    lead.pictureLimits(limits, &give);
    const Object0070FB60& link = at(Object0070FB60::sInstance, 0x002E12F4, "no Link");
    const Object0070FB60::Part1C& place = at(link.m1C, 0x002E12F8, "Link with no place");
    const float head[3] = {place.m00, place.m04 + up, place.m08};
    if (withinPicture(share, eye, target, limits[0], limits[1], give, head, link.m20) || (share[0] == 1.0f && share[1] == 1.0f)) {
        out[0] = out[1] = out[2] = 0.0f;
        return true;
    }
    float way[3], kept[3];
    vec3_sub(way, head, target);
    kept[0] = way[0] * share[0];
    kept[1] = way[1];
    kept[2] = way[2] * share[1];
    vec3_sub(out, way, kept);
    return false;
}

// --- which way it looks ---

uint32_t FollowView::flatWay(const CameraSubject& subject) const {
    if (m29C == 0) {
        if (m228 < 0)
            return subject.m24;
        return m29D == 2 ? 0 : 0x80000000u;
    }
    const Object0070FB60::Part28& wall = at(subject.m20, 0x005549D8, "a subject with no way");
    const uint32_t way = sead::angleIdx(wall.m10, wall.m08);
    return m29C == 1 ? way : m29C == 2 ? 0 : 0x80000000u;
}

void FollowView::turn(const CameraSubject& subject, const float target[3]) {
    const Object0070FB60* const link = Object0070FB60::sInstance;
    const Object0070FB60::Part28& wall = at(subject.m20, 0x0034CE48, "a subject with no way");
    const bool heldFrom = m2A1 && m29E >= 0 && m29E < 1;   // the view is held from +0x2A4
    if (isOne(wall.m04) && subject.m2C == 0 && !heldFrom) {
        m228 = -1;
        m38 = 0;
        if (tower)
            turnRound(link, target);
        else if (at(row, 0x0034D42C, "a view with no numbers of a stage").m25)
            step_angle(m34, 0, int32_t(kQuarter));
        else
            chase_integer(m34, 0, 0.15f);
        yaw = m34;
        return;
    }
    const bool counting = m228 >= 0;
    if (!at(link, 0x00556E7C, "no Link").part14Is(0x62))
        m228 = -1;
    else
        m228 = counting ? int16_t(uint16_t(m228) + 1) : int16_t(0);
    if (flat)
        turnFlatView(*link, wall, subject, target, heldFrom);
    step_angle(m34, m38, int32_t(kQuarter));
    yaw = m34;
}

// 0x0034CEC8 to 0x0034D3A4: Link flat on a wall.
void FollowView::turnFlatView(const Object0070FB60& link, const Object0070FB60::Part28& wall, const CameraSubject& subject,
                              const float target[3], bool heldFrom) {
    const float told = subject.m08;
    const bool fromPlace = m137 && m148 && m164;   // seen from +0x158
    const bool turned = m228 >= 10;
    uint32_t way = at(link.m24, 0x0034CED8, "Link with no angle");
    if (fromPlace)
        way = 0;
    uint32_t out = sead::angleIdx(wall.m10, wall.m08);   // straight out of the wall
    if (heldFrom) {
        const Object0070FB60::Part1C& place = at(link.m1C, 0x00115C74, "Link with no place");
        const float v[3] = {place.m00, place.m04, place.m08};
        out = wayTo(m2A4, v);
    }
    if (fromPlace)
        out = wayTo(m158, m14C);
    if (turned) {
        out = int32_t(out) < 0 ? 0u - kQuarter : kQuarter;
        m224 = int32_t(out);
    } else if (m22A != 2 && !m164 && !heldFrom) {   // half way to the wall ahead of him
        const bool one = int32_t(way - out) > 0;
        const uint32_t next = one ? sead::angleIdx(wall.m44, wall.m3C) : sead::angleIdx(wall.m2C, wall.m24);
        out = angle_between(out, next, 0.5f);
    }
    const uint32_t goal = flatWay(subject);
    if (m29C == 2 || m29C == 3 || (m22A == 0 && m29C == 0 && m228 >= 0 && !turned))
        out = goal;
    const uint32_t gap = angle_size(way - (turned || fromPlace ? out : goal));

    const uint32_t last = m38 - m40 - m3C;   // `out` in the last frame
    uint32_t aside = uint32_t(albw_f32_to_s32(float(int32_t(goal - out)) * (gap < kQuarter ? 0.4f : 0.7f)));
    if (turned)
        aside = 0;
    if (m137)
        aside = wayTo(m158, target) - out;
    m40 = m40 - (out - last);   // where it looks stays, whatever `out` did
    if (albw_fcmp_lo(told, 0.0f)) {
        m40 = aside;
    } else {
        float ratio = m135 ? 0.04f : 0.065f;
        if (gap < k89Degrees) {
            ratio = 0.04f;
            m135 = 1;
        } else if (gap > k91Degrees) {
            ratio = 0.15f;
            m135 = 0;
        }
        if (turned) {
            m135 = 0;
            ease_angle(m40, aside, 0, int32_t(entryAngle(1.5f)), 1.0f);
        } else if (m22A == 2) {
            ease_angle(m40, aside, 0, int32_t(entryAngle(2.0f)), 1.0f);
        } else if (m137 && !m164 && m136) {
            step_angle(m40, aside, int32_t(entryAngle(4.5f)));
        } else {
            ease_angle(m40, aside, int32_t(entryAngle(1.0f)), int32_t(entryAngle(2.1f)), ratio * told);
        }
    }
    // Its goal is a part of the way from him, and the part is 0; it goes there by 0.
    step_angle(m3C, uint32_t(albw_f32_to_s32(float(int32_t(out - way)) * 0.0f * albw_f32_from_bits(0x3C360B61u))), 0);
    if (!m164)
        m38 = m40 + out + m3C;
    if (m2B8 && m29E >= 0 && m29E < 1) {
        if (m164) {
            m2B0 = m2B4 = int32_t(m38);
        } else {
            uint32_t held_ = uint32_t(m2B4);
            step_angle(held_, uint32_t(m2B0), kHeldTurn[m29E]);
            m2B4 = int32_t(held_);
            m38 = held_;
        }
    }
}

// 0x0034D408 to 0x0034D6E8: round a tower.
void FollowView::turnRound(const Object0070FB60* link, const float target[3]) {
    const Object0070FB60::Part1C* const place = at(link, 0x0034D408, "no Link").m1C;
    const TowerCameraRow* const by = tower->row();
    if (!m250) {
        const float height = at(place, 0x0034D45C, "Link with no place").m04;
        if (albw_fcmp_hi(height, at(by, 0x0034D460, "a tower with no row").foot)) {
            turnShare = 0.0f;
            return;
        }
    }
    if (!m248) {
        turnShare = 0.0f;
        return;
    }
    int32_t most;
    if (m250) {   // with Link, by how fast he goes
        const TowerCameraRow& r = at(by, 0x0034D4A8, "a tower with no row");
        m38 = wayTo(m23C, target) + r.aside;
        const Object0070FB60::Part1C& moved = at(link->m20, 0x0034D4C4, "Link with no way he moves");
        const float speed = std::sqrt(albw_vfp_mla(moved.m00 * moved.m00, moved.m08, moved.m08));
        float part = 1.0f;
        if (albw_fcmp_hs(r.fastest, 0.0f))
            part = !albw_fcmp_le(r.fastest, 0.0f) ? speed / r.fastest : albw_fcmp_lo(0.0f, speed) ? 1.0f : 0.0f;
        if (albw_f32_bits_s(part) > 0x3F800000)
            part = 1.0f;
        most = albw_f32_to_s32(m254 * float(albw_f32_to_s32(float(r.mostTurn) * part)));
    } else {
        m38 = by->yaw;
        most = albw_f32_to_s32(float(by->mostTurn) * 0.5f);
    }
    const uint32_t before = m34;
    step_angle(m34, m38, most);
    const uint32_t after = m34;
    const int32_t turned = int32_t(after - before);
    float part = turnShare;
    if (turned > 0 || (turned == 0 && albw_fcmp_lo(part, 0.0f)))
        part = part + by->ease;
    else if (turned < 0 || !albw_fcmp_le(part, 0.0f))
        part = part - by->ease;
    if (albw_fcmp_lo(part, -1.0f))
        part = -1.0f;
    else if (albw_fcmp_gt(part, 1.0f))
        part = 1.0f;
    turnShare = part;
    m34 = before;
    // while it still turns the other way it goes on that way, slower and slower
    const bool against = turned > 0 ? !albw_fcmp_ls(0.0f, part) : turned < 0 ? !albw_fcmp_ls(part, 0.0f) : false;
    chase_integer(m34, int32_t(against ? before - uint32_t(turned) : after), positive(part));
    const auto slowly = [&](uint32_t gap, int32_t within) {   // by a part of that, the nearer the smaller
        const uint32_t to = m34;
        m34 = before;
        chase_integer(m34, int32_t(to), float(gap) / float(within));
    };
    const uint32_t near = angle_size(m34 - m38);
    if (uint32_t(by->slowNear) > near) {
        slowly(near, by->slowNear);
        return;
    }
    const uint32_t far = angle_size(m34 - (m38 + 0x80000000u));
    if (far < uint32_t(by->slowFar))
        slowly(far, by->slowFar);
}

}  // namespace albw
