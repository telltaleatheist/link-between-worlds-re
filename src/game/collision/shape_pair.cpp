// Whether two plain shapes touch (shape_pair.h), decompiled by hand.
#include "game/collision/shape_pair.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/collision/shape_line.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"

namespace albw {

namespace {

constexpr int32_t kNone = 0x34000000;   // 2^-23, compared as whole numbers

const float kAxes[3][3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};   // 0x007A9230, 0x007A923C, 0x007A9248

float dot(const float a[3], const float b[3]) {
    return albw_vfp_mla(albw_vfp_mla(a[0] * b[0], a[1], b[1]), a[2], b[2]);
}

void copy3(float out[3], const float in[3]) { std::memcpy(out, in, 12); }

float size(float v) { return arm_fcmp(v, 0.0f).le() ? -v : v; }

// The ball's middle moved against the answer's way by `far`.
void placeBack(LineAnswer& answer, const BallShape& ball, float far) {
    float way[3];
    vec3_scale(way, answer.normal, far);
    vec3_sub(answer.place, ball.position, way);
}

// Where the ball was at the update before, as seen from the other shape, which may have moved too.
void before(float out[3], const BallShape& ball, const Shape& other) {
    float moved[3];
    vec3_sub(moved, other.position, other.from);
    vec3_add(out, ball.from, moved);
}

// Out by the way it came, `from` as seen from the other's middle: to the place `far` from there that way. `anyLength`: also a way whose length
// does not compare is brought to the length 1.
void outWhereItCame(LineAnswer& answer, const BallShape& ball, const Shape& other, float from[3], float far, bool anyLength) {
    float way[3];
    vec3_normalize(from);
    vec3_scale(way, from, far);
    vec3_add(answer.place, other.position, way);
    vec3_sub(way, answer.place, ball.position);
    const float length = std::sqrt(dot(way, way));
    const ArmFlags flags = arm_fcmp(length, 0.0f);
    if (anyLength ? flags.ne() : flags.gt())
        for (float& v : way)
            v = v / length;
    copy3(answer.normal, way);
    answer.m1C = ball.half + length;
}

template <class T>
const T& as(const Shape& shape) { return static_cast<const T&>(shape); }

bool fromTheOther(bool met, LineAnswer* answer) {
    if (met && answer)
        turnAnswer(*answer);
    return met;
}

// Turned back by the box's matrix.
void intoBox(float out[3], const float m[9], const float v[3]) {
    for (int i = 0; i < 3; ++i)
        out[i] = albw_vfp_mla(albw_vfp_mla(m[i] * v[0], m[3 + i], v[1]), m[6 + i], v[2]);
}

// How deep `place`, on the plane's far side, is behind it: `reach` less how high it is over the plane.
float behindPlane(const PlaneShape& plane, const float place[3], float reach) {
    float foot[3], off[3];
    vec3_scale(foot, plane.normal, plane.distance);
    vec3_sub(off, place, foot);
    return reach - dot(plane.normal, off);
}

// How far it is to go along the answer's direction for `edge` to come to the answer's place.
void farFrom(LineAnswer& answer, const float edge[3]) {
    float way[3];
    vec3_sub(way, answer.place, edge);
    answer.m1C = dot(way, answer.normal);
}

// 0x0068A458 and the difference before it: from `a` to `b`, of length 1; its length before that. One of no length, or whose length does not
// compare, is all 0. FIX (A): docs/fixes.md
float wayBetween(float way[3], const float a[3], const float b[3]) {
    vec3_sub(way, b, a);
    const float length = vec3_normalize(way);
    if (!arm_fcmp(length, 0.0f).gt())
        way[0] = way[1] = way[2] = 0.0f;
    return length;
}

}  // namespace

// 0x0042AD18. The original's slips: a ball in front of the plane touches it however far it is, and is then to be moved toward it; and the place
// lies as far off the plane again as the middle does, not on it.
bool ballTouchesPlane(const BallShape& ball, const PlaneShape& plane, LineAnswer* answer) {
    const float depth = ball.half - (dot(plane.normal, ball.position) - plane.distance);
    if (arm_fcmp(ball.half, depth).ls())
        return false;
    if (!answer)
        return true;
    answer->m1C = depth;
    copy3(answer->normal, plane.normal);
    float way[3];
    vec3_scale(way, answer->normal, ball.half - depth);
    vec3_add(answer->place, ball.position, way);
    return true;
}

// 0x0042B5DC. Two whose middles are in one place, within 2^-23 squared, don't touch.
bool ballTouchesBall(const BallShape& ball, const BallShape& other, LineAnswer* answer) {
    float off[3];
    vec3_sub(off, ball.position, other.position);
    const float squared = albw_f32_canon(dot(off, off)), both = ball.half + other.half;
    if (arm_fcmp(both * both, squared).ls() || albw_f32_bits_s(squared) <= kNone)
        return false;
    if (!answer)
        return true;
    float from[3];
    before(from, ball, other);
    vec3_sub(from, from, other.position);
    if (arm_fcmp(dot(off, from), 0.0f).lo()) {   // it went past the middle since
        outWhereItCame(*answer, ball, other, from, other.half, true);
        return true;
    }
    const float distance = std::sqrt(squared);
    vec3_scale(answer->normal, off, 1.0f / distance);
    answer->m1C = both - distance;
    placeBack(*answer, ball, ball.half);
    return true;
}

// 0x0042A260
bool ballTouchesBox(const BallShape& ball, const BoxShape& box, LineAnswer* answer) {
    float off[3], half[3], at[3], past[3];
    vec3_sub(off, ball.position, box.position);
    vec3_scale(half, box.size, 0.5f);
    const float* const m = box.matrix;
    for (int i = 0; i < 3; ++i) {
        at[i] = albw_vfp_mla(albw_vfp_mla(m[i] * off[0], m[3 + i], off[1]), m[6 + i], off[2]);
        const float most = half[i] + ball.half;
        if (arm_fcmp(at[i], most).ge() || arm_fcmp(at[i], -most).ls())
            return false;
        past[i] = arm_fcmp(at[i], half[i]).gt() ? at[i] - half[i] : arm_fcmp(at[i], -half[i]).lo() ? half[i] + at[i] : 0.0f;
    }
    const float squared = dot(past, past);
    if (!arm_fcmp(ball.half * ball.half, squared).hi())
        return false;
    if (!answer)
        return true;
    if (arm_fcmp(squared, 0.0f).hi()) {   // its middle is outside
        const float distance = std::sqrt(squared);
        answer->m1C = ball.half - distance;
        vec3_scale(past, past, 1.0f / distance);
        mtx33_transform_vector(answer->normal, m, past);
        placeBack(*answer, ball, ball.half);
        return true;
    }
    // its middle is inside: out by the side it came in by
    float from[3], way[3];
    before(from, ball, box);
    vec3_sub(way, ball.position, from);
    const float length = std::sqrt(dot(way, way));
    if (arm_fcmp(length, 0.0f).hi()) {
        float back[3];
        for (float& v : way)
            v = v / length;
        vec3_scale(back, way, ball.half);
        vec3_sub(from, from, back);
        if (lineMeetsTurnedBox(box, from, way, ball.half + length, ball.half, answer)) {
            vec3_sub(way, answer->place, ball.position);
            answer->m1C = ball.half + dot(way, answer->normal);
            return true;
        }
    }
    // or by the nearest, as measured by the box's own size
    float part[3], side[3];
    for (int i = 0; i < 3; ++i)
        part[i] = size(at[i]) / half[i];
    const int first = arm_fcmp(part[0], part[1]).gt() ? 0 : 1, axis = arm_fcmp(part[first], part[2]).gt() ? first : 2;
    vec3_scale(side, kAxes[axis], arm_fcmp(at[axis], 0.0f).lt() ? -1.0f : 1.0f);
    answer->m1C = ball.half + (half[axis] - size(at[axis]));
    mtx33_transform_vector(answer->normal, m, side);
    placeBack(*answer, ball, ball.half);
    return true;
}

// 0x0042B9C8. The original's slip: the part of the capsule's line is taken of a way of length 1, not of the line, so the way out is right only
// for a line of length 1, or at its first end.
bool ballTouchesCapsule(const BallShape& ball, const CapsuleShape& capsule, LineAnswer* answer) {
    float part, way[3];
    const float squared = distanceToLine(ball.position, capsule.ends[0], capsule.ends[1], &part, way);
    const float both = capsule.radius + ball.half;
    if (arm_fcmp(both * both, squared).ls())
        return false;
    if (!answer)
        return true;
    answer->m1C = both - std::sqrt(squared);
    vec3_scale(way, way, part);
    vec3_add(way, capsule.ends[0], way);
    vec3_sub(answer->normal, ball.position, way);
    if (!arm_fcmp(vec3_normalize(answer->normal), 0.0f).hi())
        copy3(answer->normal, kAxes[1]);
    placeBack(*answer, ball, ball.half);
    return true;
}

// 0x0042C2DC
bool ballTouchesCylinder(const BallShape& ball, const CylinderShape& cylinder, LineAnswer* answer) {
    float off[3];
    vec3_sub(off, ball.position, cylinder.position);
    const float radius = cylinder.m64, up = off[1];
    const float squared = albw_vfp_mla(off[0] * off[0], off[2], off[2]), both = ball.half + radius, most = ball.half + cylinder.m68;
    if (arm_fcmp(both * both, squared).ls() || arm_fcmp(up, most).ge() || arm_fcmp(up, -most).ls())
        return false;
    const float past = size(up) - cylinder.m68;   // above the top or below the bottom
    if (arm_fcmp(past, 0.0f).gt() && !arm_fcmp(ball.half * ball.half, (squared - radius * radius) + past * past).hi())
        return false;
    if (!answer)
        return true;
    const float distance = std::sqrt(squared);
    const auto aside = [&] {
        answer->normal[0] = off[0] / distance;
        answer->normal[1] = 0.0f;
        answer->normal[2] = off[2] / distance;
        answer->m1C = ball.half - (distance - radius);
        placeBack(*answer, ball, distance - radius);
    };
    if (!arm_fcmp(radius, distance).hi()) {
        if (!arm_fcmp(past, 0.0f).gt()) {
            aside();
            return true;
        }
        // Off the nearest place on the rim: the upper one's, for a ball at the lower one too.
        float rim[3] = {off[0] / distance * radius, cylinder.m68, off[2] / distance * radius}, way[3];
        vec3_add(rim, rim, cylinder.position);
        vec3_sub(way, ball.position, rim);
        const float length = std::sqrt(dot(way, way));
        vec3_scale(way, way, 1.0f / length);
        answer->m1C = ball.half - length;
        copy3(answer->normal, way);
        vec3_scale(way, way, answer->m1C);
        vec3_add(answer->place, way, ball.position);
        return true;
    }
    if (arm_fcmp(past, 0.0f).gt()) {
        // Onto the top; under the bottom only while it goes down, and else aside, as from inside.
        const bool above = !arm_fcmp(up, 0.0f).lt();
        if (above || !arm_fcmp(ball.position[1], ball.from[1]).hs()) {
            answer->m1C = ball.half - past;
            answer->normal[0] = answer->normal[2] = 0.0f;
            answer->normal[1] = above ? 1.0f : -1.0f;
            copy3(answer->place, ball.position);
            answer->place[1] = above ? answer->place[1] - past : answer->place[1] + past;
            return true;
        }
    }
    float from[3];
    before(from, ball, cylinder);
    vec3_sub(from, from, cylinder.position);
    off[1] = from[1] = 0.0f;
    if (!arm_fcmp(dot(off, from), 0.0f).lo() && arm_fcmp(distance, 0.0f).hi())
        aside();
    else   // it went past the middle since
        outWhereItCame(*answer, ball, cylinder, from, radius, false);
    return true;
}

// 0x0042D668
bool ballTouchesPlace(const BallShape& ball, const float place[3], LineAnswer* answer) {
    float off[3];
    vec3_sub(off, ball.position, place);
    const float squared = dot(off, off);
    if (arm_fcmp(ball.half * ball.half, squared).ls())
        return false;
    if (!answer)
        return true;
    const float distance = std::sqrt(squared);
    answer->m1C = ball.half - distance;
    if (arm_fcmp(distance, 0.0f).gt())
        vec3_scale(answer->normal, off, 1.0f / distance);
    else
        copy3(answer->normal, kAxes[1]);
    placeBack(*answer, ball, ball.half);
    return true;
}

// 0x0042B834. The original's slip: only a plane that leans toward +x, +y or +z is met by the cylinder's edge on that way; on the others its
// middle counts. (0x0042B884: under a plane that lies flat the radius is taken along z, which the compare after drops again.)
bool cylinderTouchesPlane(const CylinderShape& cylinder, const PlaneShape& plane, LineAnswer* answer) {
    const float least = albw_f32_from_bits(kNone);
    const float reach[3] = {cylinder.m64, cylinder.m68, cylinder.m64};
    float edge[3];
    for (int i = 0; i < 3; ++i) {
        const float far = i == 1 ? reach[i] : plane.normal[i] * reach[i];
        edge[i] = arm_fcmp(plane.normal[i], least).hi() ? -far : 0.0f;
    }
    const float depth = behindPlane(plane, cylinder.position, -dot(plane.normal, edge));
    if (arm_fcmp(depth, 0.0f).ls())
        return false;
    if (!answer)
        return true;
    answer->m1C = depth;
    copy3(answer->normal, plane.normal);
    vec3_add(answer->place, edge, cylinder.position);
    return true;
}

// 0x0042D064. Always out aside, however little one stands in the other's top.
bool cylinderTouchesCylinder(const CylinderShape& one, const CylinderShape& other, LineAnswer* answer) {
    float off[3];
    vec3_sub(off, one.position, other.position);
    const float distance = std::sqrt(albw_vfp_mla(off[0] * off[0], off[2], off[2])), both = one.m64 + other.m64;
    if (arm_fcmp(distance, both).ge())
        return false;
    const float up = arm_fcmp(0.0f, off[1]).hs() ? -off[1] : off[1];
    if (!arm_fcmp(up, one.m68 + other.m68).lt())
        return false;
    if (!answer)
        return true;
    answer->m1C = both - distance;
    if (arm_fcmp(distance, 0.0f).gt()) {
        off[1] = 0.0f;
        vec3_scale(answer->normal, off, 1.0f / distance);
    } else {
        copy3(answer->normal, kAxes[2]);
    }
    float way[3];
    vec3_scale(way, answer->normal, other.m64);
    vec3_add(answer->place, other.position, way);
    // in the middle of the heights they share, or at the middle of the one that is all within the other's
    const float low = one.position[1] - one.m68, high = one.position[1] + one.m68;
    const float otherLow = other.position[1] - other.m68, otherHigh = other.position[1] + other.m68;
    if (arm_fcmp(low, otherLow).hs())
        answer->place[1] = arm_fcmp(high, otherHigh).le() ? one.position[1] : albw_vfp_mla(low, otherHigh - low, 0.5f);
    else
        answer->place[1] = arm_fcmp(high, otherHigh).hs() ? other.position[1] : albw_vfp_mla(otherLow, high - otherLow, 0.5f);
    return true;
}

// 0x0042B128. The cylinder is taken as standing upright in the box, however the box is turned. The original's slip: with its middle beside
// the box, the way out is told as the box has it and not turned with it.
bool cylinderTouchesBox(const CylinderShape& cylinder, const BoxShape& box, LineAnswer* answer) {
    float off[3], half[3], at[3], past[3] = {};
    vec3_sub(off, cylinder.position, box.position);
    vec3_scale(half, box.size, 0.5f);
    intoBox(at, box.matrix, off);
    const float radius = cylinder.m64;
    for (int i = 0; i < 3; ++i) {
        const float most = half[i] + (i == 1 ? cylinder.m68 : radius);
        if (arm_fcmp(at[i], most).ge() || arm_fcmp(at[i], -most).ls())
            return false;
    }
    for (int i = 0; i < 3; i += 2)
        past[i] = arm_fcmp(at[i], half[i]).gt() ? at[i] - half[i] : arm_fcmp(at[i], -half[i]).lo() ? half[i] + at[i] : 0.0f;
    const float squared = dot(past, past);
    if (!arm_fcmp(radius * radius, squared).hi())
        return false;
    if (!answer)
        return true;
    if (arm_fcmp(squared, 0.0f).gt()) {   // its middle is beside the box
        answer->m1C = radius - std::sqrt(squared);
        vec3_normalize(past);
        copy3(answer->normal, past);
        const float up = cylinder.position[1] - box.position[1];
        float height = cylinder.position[1];
        if (arm_fcmp(size(up), half[1]).hi()) {   // and higher or lower: in the middle of what they share
            if (arm_fcmp(up, 0.0f).gt()) {
                const float top = box.position[1] + half[1];
                height = albw_vfp_mls(top, top - (cylinder.position[1] - cylinder.m68), 0.5f);
            } else {
                const float bottom = box.position[1] - half[1];
                height = albw_vfp_mla(bottom, (cylinder.position[1] + cylinder.m68) - bottom, 0.5f);
            }
        }
        copy3(answer->place, cylinder.position);
        answer->place[1] = height;
        return true;
    }
    // Its middle is inside. The original's slip: the way it came is measured from where it was to that same place at the height it has now, so
    // it counts only when it rose or fell.
    const float level[3] = {cylinder.from[0], cylinder.position[1], cylinder.from[2]};
    float way[3];
    vec3_sub(way, cylinder.from, level);
    const float length = std::sqrt(dot(way, way));
    if (arm_fcmp(length, 0.0f).hi()) {
        float back[3], from[3];
        for (float& v : way)
            v = v / length;
        vec3_scale(back, way, radius);
        vec3_sub(from, level, back);
        if (lineMeetsTurnedBox(box, from, way, radius + length, radius, answer)) {
            farFrom(*answer, cylinder.position);
            return true;
        }
    }
    // or by the nearest of the four sides, as measured by the box's own size
    const int axis = arm_fcmp(size(at[0]) / half[0], size(at[2]) / half[2]).gt() ? 0 : 2;
    float side[3];
    vec3_scale(side, kAxes[axis], arm_fcmp(at[axis], 0.0f).lt() ? -1.0f : 1.0f);
    answer->m1C = radius + (half[axis] - size(at[axis]));
    mtx33_transform_vector(answer->normal, box.matrix, side);
    vec3_scale(way, answer->normal, radius);
    vec3_sub(answer->place, cylinder.position, way);
    return true;
}

// 0x0042D784. To the nearer of its side and its end; the direction is the one the cylinder goes, away from there.
bool cylinderTouchesPlace(const CylinderShape& cylinder, const float place[3], LineAnswer* answer) {
    float off[3], edge[3];
    vec3_sub(off, place, cylinder.position);
    const float radius = cylinder.m64;
    const float distance = albw_f32_canon(std::sqrt(albw_vfp_mla(off[0] * off[0], off[2], off[2])));
    if (arm_fcmp(radius, distance).lo())
        return false;
    const bool middle = albw_f32_bits_s(distance) <= kNone, below = arm_fcmp(off[1], 0.0f).lt();
    edge[0] = middle ? 0.0f : off[0] / distance * radius;
    edge[1] = below ? -cylinder.m68 : cylinder.m68;
    edge[2] = middle ? radius : off[2] / distance * radius;
    const float aside = distance - radius, past = (below ? -off[1] : off[1]) - cylinder.m68;   // both below 0
    if (!arm_fcmp(past, 0.0f).lt())
        return false;
    if (!answer)
        return true;
    if (arm_fcmp(aside, past).hi()) {
        answer->m1C = -aside;
        const float at[3] = {edge[0], off[1], edge[2]};
        copy3(answer->place, at);
        edge[1] = 0.0f;
    } else {
        answer->m1C = -past;
        const float at[3] = {off[0], edge[1], off[2]};
        copy3(answer->place, at);
        edge[0] = edge[2] = 0.0f;
    }
    vec3_normalize(edge);
    for (int i = 0; i < 3; ++i)
        answer->normal[i] = -edge[i];
    vec3_add(answer->place, answer->place, cylinder.position);
    return true;
}

// 0x0042E2E8. By its corner that is furthest behind the plane; along a side that lies along it, by the middle of that side.
bool boxTouchesPlane(const BoxShape& box, const PlaneShape& plane, LineAnswer* answer) {
    const float least = albw_f32_from_bits(kNone);
    float half[3], up[3], corner[3], foot[3], off[3], at[3];
    vec3_scale(half, box.size, 0.5f);
    intoBox(up, box.matrix, plane.normal);
    for (int i = 0; i < 3; ++i)
        corner[i] = arm_fcmp(up[i], least).gt() ? -half[i] : arm_fcmp(up[i], -least).hs() ? 0.0f : half[i];
    vec3_scale(foot, plane.normal, plane.distance);
    vec3_sub(off, box.position, foot);
    intoBox(at, box.matrix, off);
    const float depth = -dot(up, corner) - dot(up, at);
    if (arm_fcmp(depth, 0.0f).ls())
        return false;
    if (!answer)
        return true;
    answer->m1C = depth;
    copy3(answer->normal, plane.normal);
    mtx33_transform_vector(answer->place, box.matrix, corner);
    vec3_add(answer->place, answer->place, box.position);
    return true;
}

// 0x0042E170. The first box is taken as the ball round its corners, and the place on that ball deepest in the other box is asked of the first.
// The original's slip: the ball isn't told where the box was before, so with its middle in the other box it is taken to come from 0, 0, 0.
bool boxTouchesBox(const BoxShape& one, const BoxShape& other, LineAnswer* answer) {
    BallShape round;
    copy3(round.position, one.position);
    round.half = std::sqrt(dot(one.size, one.size)) * 0.5f;
    LineAnswer out;
    if (!ballTouchesBox(round, other, &out))
        return false;
    float place[3];
    vec3_scale(place, out.normal, round.half - out.m1C);
    vec3_sub(place, one.position, place);
    if (!boxTouchesPlace(one, place, 0.0f, answer))
        return false;
    if (answer)
        copy3(answer->normal, out.normal);
    return true;
}

// 0x0042CBE4. To the nearest side; to an edge or a corner when two or three are just as near. The original's slip: for the edges along x
// it says that there is nowhere to go.
bool boxTouchesPlace(const BoxShape& box, const float place[3], float margin, LineAnswer* answer) {
    float half[3], off[3], at[3], side[3], left[3];
    vec3_scale(half, box.size, 0.5f);
    vec3_sub(off, place, box.position);
    intoBox(at, box.matrix, off);
    for (int i = 0; i < 3; ++i) {
        const float most = half[i] + margin;
        const bool front = arm_fcmp(at[i], 0.0f).ge();
        side[i] = front ? most : -most;
        left[i] = front ? most - at[i] : most + at[i];
        if (arm_fcmp(left[i], 0.0f).lo())
            return false;
    }
    if (!answer)
        return true;
    const float x = left[0], y = left[1], z = left[2];
    bool to[3];   // which of the sides it goes to
    const auto only = [&to](int axis) {
        for (int i = 0; i < 3; ++i)
            to[i] = i == axis;
    };
    const auto allBut = [&to](int axis) {
        for (int i = 0; i < 3; ++i)
            to[i] = i != axis;
    };
    if (arm_fcmp(x, y).eq()) {
        if (arm_fcmp(x, z).eq())
            allBut(-1);
        else if (arm_fcmp(x, z).gt())
            only(2);
        else
            allBut(2);
    } else if (arm_fcmp(x, z).eq()) {
        if (arm_fcmp(z, y).gt())
            only(1);
        else
            allBut(1);
    } else if (arm_fcmp(y, z).eq()) {
        if (arm_fcmp(y, x).gt())
            only(0);
        else
            allBut(0);
    } else if (arm_fcmp(x, y).gt()) {
        only(arm_fcmp(y, z).gt() ? 2 : 1);
    } else {
        only(arm_fcmp(x, z).gt() ? 2 : 0);
    }
    if (to[0] && to[1] && to[2])
        answer->m1C = std::sqrt(dot(left, left));
    else if (to[0] && to[1])
        answer->m1C = std::sqrt(albw_vfp_mla(x * x, y, y));
    else if (to[0] && to[2])
        answer->m1C = std::sqrt(albw_vfp_mla(x * x, z, z));
    else if (to[1] && to[2])
        answer->m1C = 0.0f;
    else
        answer->m1C = to[0] ? x : to[1] ? y : z;
    for (int i = 0; i < 3; ++i) {
        answer->place[i] = to[i] ? side[i] : at[i];
        side[i] = to[i] ? side[i] : 0.0f;
    }
    vec3_normalize(side);
    for (float& v : side)
        v = -v;
    mtx33_transform_vector(answer->normal, box.matrix, side);
    mtx33_transform_vector(answer->place, box.matrix, answer->place);
    vec3_add(answer->place, answer->place, box.position);
    return true;
}

// 0x0042ADDC. By the end that is further behind the plane. The original's slip: when that is the first one, a place as far past it as the
// capsule is long is taken instead.
bool capsuleTouchesPlane(const CapsuleShape& capsule, const PlaneShape& plane, LineAnswer* answer) {
    float way[3], end[3];
    const float length = wayBetween(way, capsule.ends[0], capsule.ends[1]);
    copy3(end, capsule.ends[0]);
    const ArmFlags rises = arm_fcmp(dot(way, plane.normal), 0.0f);
    vec3_scale(way, way, length);
    if (rises.gt())
        vec3_sub(end, end, way);
    else if (rises.lo())
        vec3_add(end, end, way);
    const float depth = behindPlane(plane, end, capsule.radius);
    if (arm_fcmp(depth, 0.0f).ls())
        return false;
    if (!answer)
        return true;
    answer->m1C = depth;
    copy3(answer->normal, plane.normal);
    vec3_scale(way, answer->normal, capsule.radius);
    vec3_sub(answer->place, end, way);
    return true;
}

// 0x0042C7B8. The cylinder is taken as a capsule that stands in it, and past that one's round ends by the edge of its flat end. The original's
// slips: the edge counts only when the capsule reaches it on both sides, and one that does is met already; and an upright capsule only has to
// reach higher than that end, also for the lower one.
bool capsuleTouchesCylinder(const CapsuleShape& capsule, const CylinderShape& cylinder, LineAnswer* answer) {
    const float* const a = capsule.ends[0];
    const float* const b = capsule.ends[1];
    float low[3], high[3], onCapsule, onCylinder;
    copy3(low, cylinder.position);
    copy3(high, cylinder.position);
    low[1] = low[1] - cylinder.m68;
    high[1] = high[1] + cylinder.m68;
    const float squared = distanceOfLines(a, b, low, high, &onCapsule, &onCylinder);
    const float both = capsule.radius + cylinder.m64, most = both * both;
    if (arm_fcmp(squared, most).ge())
        return false;
    low[1] = low[1] + cylinder.m64;
    high[1] = high[1] - cylinder.m64;
    const float inner = arm_fcmp(low[1], high[1]).eq() ? distanceToLine(low, a, b, nullptr, nullptr) : distanceOfLines(a, b, low, high, nullptr, nullptr);
    if (!arm_fcmp(inner, most).lt()) {
        const bool upper = albw_f32_bits_s(onCylinder) >= albw_f32_bits_s(0.5f);
        const float height = upper ? cylinder.position[1] + cylinder.m68 : cylinder.position[1] - cylinder.m68;
        float way[3];
        vec3_sub(way, a, b);
        const float across = std::sqrt(albw_vfp_mla(way[0] * way[0], way[2], way[2]));
        if (arm_fcmp(across, 0.0f).eq()) {
            if (arm_fcmp(a[1], height).le() && arm_fcmp(b[1], height).le())
                return false;
        } else {
            const float one = 1.0f / across;
            float x = way[0] * one, z = way[2] * one;
            const auto reached = [&] {
                const float edge[3] = {albw_vfp_mla(cylinder.position[0], x, cylinder.m64), height, albw_vfp_mla(cylinder.position[2], z, cylinder.m64)};
                return arm_fcmp(distanceToLine(edge, a, b, nullptr, nullptr), capsule.radius * capsule.radius).lt();
            };
            if (!reached())
                return false;
            x = -x;
            z = -z;
            if (!reached())
                return false;
        }
    }
    if (!answer)
        return true;
    low[1] = low[1] - cylinder.m64;   // back again, as far as the rounding lets it
    high[1] = high[1] + cylinder.m64;
    float along[3], up[3];
    vec3_sub(along, b, a);
    vec3_sub(up, high, low);
    answer->m1C = both - std::sqrt(squared);
    vec3_scale(along, along, onCapsule);
    vec3_add(along, a, along);
    vec3_scale(up, up, onCylinder);
    vec3_add(up, low, up);
    vec3_sub(answer->normal, along, up);
    if (!arm_fcmp(vec3_normalize(answer->normal), 0.0f).hi())
        copy3(answer->normal, kAxes[1]);
    vec3_scale(up, answer->normal, capsule.radius);
    vec3_sub(answer->place, along, up);
    return true;
}

// 0x0042A9F0. With both ends in the box, out by the way it came, or by the nearest side; else by where its line, as thick as it is, comes in.
bool capsuleTouchesBox(const CapsuleShape& capsule, const BoxShape& box, LineAnswer* answer) {
    const float* const a = capsule.ends[0];
    const float* const b = capsule.ends[1];
    float way[3];
    if (boxTouchesPlace(box, a, capsule.radius, answer) && boxTouchesPlace(box, b, capsule.radius, answer)) {
        float from[3];
        vec3_sub(from, box.position, box.from);
        vec3_add(from, capsule.from, from);
        vec3_sub(way, capsule.position, from);
        const float length = albw_f32_canon(std::sqrt(dot(way, way)));
        if (albw_f32_bits_s(length) < kNone) {
            if (boxTouchesPlace(box, capsule.position, 0.0f, answer) && answer) {
                turnAnswer(*answer);
                float normal[3];
                copy3(normal, answer->normal);
                vec3_normalize(normal);
                capsuleTouchesPlane(capsule, PlaneShape(normal, dot(normal, answer->place)), answer);
            }
            return true;
        }
        for (float& v : way)
            v = v / length;
        if (lineMeetsTurnedBox(box, from, way, length, capsule.radius, answer) && answer)
            farFrom(*answer, capsule.position);
        return true;
    }
    vec3_sub(way, b, a);
    const float length = vec3_normalize(way);
    if (lineMeetsTurnedBox(box, a, way, length, capsule.radius, answer)) {
        if (answer)
            farFrom(*answer, b);
        return true;
    }
    for (float& v : way)
        v = -v;
    if (!lineMeetsTurnedBox(box, b, way, length, capsule.radius, answer))
        return false;
    if (answer)
        farFrom(*answer, a);
    return true;
}

// 0x0042BB2C. The original's slips: as with a ball (0x0042B9C8) the part of each line is taken of a way of length 1, and of the other capsule
// from its second end; and the place is on the far side of the first.
bool capsuleTouchesCapsule(const CapsuleShape& one, const CapsuleShape& other, LineAnswer* answer) {
    float onOne, onOther;
    const float squared = distanceOfLines(one.ends[0], one.ends[1], other.ends[0], other.ends[1], &onOne, &onOther), both = one.radius + other.radius;
    if (arm_fcmp(both * both, squared).ls())
        return false;
    if (!answer)
        return true;
    float at[3], from[3];
    wayBetween(at, one.ends[0], one.ends[1]);
    wayBetween(from, other.ends[0], other.ends[1]);
    answer->m1C = both - std::sqrt(squared);
    vec3_scale(at, at, onOne);
    vec3_add(at, one.ends[0], at);
    vec3_scale(from, from, onOther);
    vec3_add(from, other.ends[1], from);
    vec3_sub(answer->normal, at, from);
    if (!arm_fcmp(vec3_normalize(answer->normal), 0.0f).hi())
        copy3(answer->normal, kAxes[1]);
    vec3_scale(from, answer->normal, one.radius);
    vec3_add(answer->place, at, from);
    return true;
}

// 0x0042DD38. Two of a kind have one function, and of two of different kinds the answer is turned round where it is the other's.
bool shapesTouch(const Shape& a, const Shape& b, LineAnswer* answer) {
    // Whether the pair of these kinds has a function that takes `one` first; `met` is what it says.
    const auto asked = [answer](const Shape& one, const Shape& other, bool& met) {
        const auto of = [&](Shape::Type first, Shape::Type second) { return one.type == first && other.type == second; };
        if (of(Shape::Ball, Shape::Point))
            met = ballTouchesPlace(as<BallShape>(one), other.position, answer);
        else if (of(Shape::Ball, Shape::Plane))
            met = ballTouchesPlane(as<BallShape>(one), as<PlaneShape>(other), answer);
        else if (of(Shape::Ball, Shape::Ball))
            met = ballTouchesBall(as<BallShape>(one), as<BallShape>(other), answer);
        else if (of(Shape::Ball, Shape::Cylinder))
            met = ballTouchesCylinder(as<BallShape>(one), as<CylinderShape>(other), answer);
        else if (of(Shape::Ball, Shape::Box))
            met = ballTouchesBox(as<BallShape>(one), as<BoxShape>(other), answer);
        else if (of(Shape::Ball, Shape::Capsule))
            met = ballTouchesCapsule(as<BallShape>(one), as<CapsuleShape>(other), answer);
        else if (of(Shape::Cylinder, Shape::Point))
            met = cylinderTouchesPlace(as<CylinderShape>(one), other.position, answer);
        else if (of(Shape::Cylinder, Shape::Plane))
            met = cylinderTouchesPlane(as<CylinderShape>(one), as<PlaneShape>(other), answer);
        else if (of(Shape::Cylinder, Shape::Cylinder))
            met = cylinderTouchesCylinder(as<CylinderShape>(one), as<CylinderShape>(other), answer);
        else if (of(Shape::Cylinder, Shape::Box))
            met = cylinderTouchesBox(as<CylinderShape>(one), as<BoxShape>(other), answer);
        else if (of(Shape::Box, Shape::Point))
            met = boxTouchesPlace(as<BoxShape>(one), other.position, 0.0f, answer);
        else if (of(Shape::Box, Shape::Plane))
            met = boxTouchesPlane(as<BoxShape>(one), as<PlaneShape>(other), answer);
        else if (of(Shape::Box, Shape::Box))
            met = boxTouchesBox(as<BoxShape>(one), as<BoxShape>(other), answer);
        else if (of(Shape::Capsule, Shape::Plane))
            met = capsuleTouchesPlane(as<CapsuleShape>(one), as<PlaneShape>(other), answer);
        else if (of(Shape::Capsule, Shape::Cylinder))
            met = capsuleTouchesCylinder(as<CapsuleShape>(one), as<CylinderShape>(other), answer);
        else if (of(Shape::Capsule, Shape::Box))
            met = capsuleTouchesBox(as<CapsuleShape>(one), as<BoxShape>(other), answer);
        else if (of(Shape::Capsule, Shape::Capsule))
            met = capsuleTouchesCapsule(as<CapsuleShape>(one), as<CapsuleShape>(other), answer);
        else
            return false;
        return true;
    };
    bool met = false;
    if (asked(a, b, met))
        return met;
    return asked(b, a, met) && fromTheOther(met, answer);
}

}  // namespace albw
