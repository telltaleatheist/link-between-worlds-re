// Whether two plain shapes touch (shape_pair.h), decompiled by hand.
#include "game/collision/shape_pair.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/collision/shape_line.h"
#include "game/common/not_ported.h"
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

bool fromTheOther(bool met, LineAnswer* answer) {
    if (met && answer)
        turnAnswer(*answer);
    return met;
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

// 0x0042C2DC. The shape that is called turned stands upright and is round: as wide as size[0], as high as size[1].
bool ballTouchesCylinder(const BallShape& ball, const TurnedShape& cylinder, LineAnswer* answer) {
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

// 0x0042DD38. Two of a kind have one function, and of two of different kinds the answer is turned round where it is the other's.
bool shapesTouch(const Shape& a, const Shape& b, LineAnswer* answer) {
    const auto ballAgainst = [answer](const BallShape& ball, const Shape& other) {
        switch (other.type) {
        case Shape::Point: return ballTouchesPlace(ball, other.position, answer);
        case Shape::Plane: return ballTouchesPlane(ball, static_cast<const PlaneShape&>(other), answer);
        case Shape::Turned: return ballTouchesCylinder(ball, static_cast<const TurnedShape&>(other), answer);
        case Shape::Box: return ballTouchesBox(ball, static_cast<const BoxShape&>(other), answer);
        case Shape::Capsule: return ballTouchesCapsule(ball, static_cast<const CapsuleShape&>(other), answer);
        default: return false;
        }
    };
    if (a.type == Shape::Ball && b.type == Shape::Ball)
        return ballTouchesBall(static_cast<const BallShape&>(a), static_cast<const BallShape&>(b), answer);
    if (a.type == Shape::Ball)
        return ballAgainst(static_cast<const BallShape&>(a), b);
    if (b.type == Shape::Ball)
        return fromTheOther(ballAgainst(static_cast<const BallShape&>(b), a), answer);
    const auto pair = [&](Shape::Type one, Shape::Type other) { return (a.type == one && b.type == other) || (a.type == other && b.type == one); };
    if (pair(Shape::Turned, Shape::Point))
        notPorted(0x0042D784);
    if (pair(Shape::Turned, Shape::Plane))
        notPorted(0x0042B834);
    if (pair(Shape::Turned, Shape::Turned))
        notPorted(0x0042D064);
    if (pair(Shape::Turned, Shape::Box))
        notPorted(0x0042B128);
    if (pair(Shape::Capsule, Shape::Turned))
        notPorted(0x0042C7B8);
    if (pair(Shape::Box, Shape::Point))
        notPorted(0x0042CBE4);
    if (pair(Shape::Box, Shape::Plane))
        notPorted(0x0042E2E8);
    if (pair(Shape::Box, Shape::Box))
        notPorted(0x0042E170);
    if (pair(Shape::Capsule, Shape::Box))
        notPorted(0x0042A9F0);
    if (pair(Shape::Capsule, Shape::Plane))
        notPorted(0x0042ADDC);
    if (pair(Shape::Capsule, Shape::Capsule))
        notPorted(0x0042BB2C);
    return false;
}

}  // namespace albw
