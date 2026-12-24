// A line against the plain shapes (shape_line.h), decompiled by hand.
#include "game/collision/shape_line.h"

#include <cfloat>
#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/engine/camera_math.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"

namespace albw {

namespace {

constexpr int32_t kNone = 0x34000000;   // 2^-23, compared as whole numbers

float dot(const float a[3], const float b[3]) {
    return albw_vfp_mla(albw_vfp_mla(a[0] * b[0], a[1], b[1]), a[2], b[2]);
}

float apart(const float a[3], const float b[3]) {   // squared
    float way[3];
    vec3_sub(way, a, b);
    return dot(way, way);
}

// Without its sign; what does not compare comes out with one.
float size(float v) {
    v = albw_f32_canon(v);
    return arm_fcmp(v, 0.0f).le() ? -v : v;
}

void copy3(float out[3], const float in[3]) { std::memcpy(out, in, 12); }

const float kUp[3] = {0.0f, 1.0f, 0.0f};   // 0x007A923C

// 0x0069478C, 0x00694774: a box's six sides: along which way, and which end of it. Their directions are made at 0x007347F4.
constexpr struct Side {
    int axis;
    float sign;
    float normal[3];
} kSides[6] = {
    {0, 1.0f, {1.0f, 0.0f, 0.0f}}, {0, -1.0f, {-1.0f, -0.0f, -0.0f}}, {2, 1.0f, {0.0f, 0.0f, 1.0f}},
    {2, -1.0f, {-0.0f, -0.0f, -1.0f}}, {1, 1.0f, {0.0f, 1.0f, 0.0f}}, {1, -1.0f, {-0.0f, -1.0f, -0.0f}},
};

// Turned back by the box's matrix.
void intoBox(float out[3], const float m[9], const float v[3]) {
    float in[3];
    copy3(in, v);
    for (int i = 0; i < 3; ++i)
        out[i] = albw_vfp_mla(albw_vfp_mla(m[i] * in[0], m[3 + i], in[1]), m[6 + i], in[2]);
}

}  // namespace

// 0x0042D8F4
float distanceToLine(const float place[3], const float a[3], const float b[3], float* part, float way[3]) {
    float direction[3], off[3], nearest[3];
    vec3_sub(direction, b, a);
    const float length = vec3_normalize(direction);
    vec3_sub(off, place, a);
    const float along = dot(direction, off);
    vec3_scale(nearest, direction, along);
    vec3_add(nearest, a, nearest);
    float squared = apart(place, nearest), at;
    if (arm_fcmp(along, 0.0f).lo()) {
        at = 0.0f;
        squared = apart(place, a);
    } else if (arm_fcmp(along, length).gt()) {
        at = 1.0f;
        squared = apart(place, b);
    } else {
        at = along / length;
    }
    if (part)
        *part = at;
    if (way)
        copy3(way, direction);
    return squared;
}

// 0x0042DA98
float distanceOfLines(const float a0[3], const float a1[3], const float b0[3], const float b1[3], float* partA, float* partB) {
    float u[3], v[3], w[3];
    vec3_sub(u, a1, a0);
    vec3_sub(v, b1, b0);
    vec3_sub(w, a0, b0);
    const float uu = dot(u, u), vv = dot(v, v), uv = dot(u, v), uw = dot(u, w), vw = dot(v, w);
    const float all = albw_vfp_mls(uu * vv, uv, uv);
    // where the nearest places are, each as what it is to be divided by
    float s, sOf = all, t, tOf = all;
    if (albw_f32_bits_s(albw_f32_canon(all)) < kNone) {   // side by side
        s = 0.0f;
        sOf = 1.0f;
        t = vw;
        tOf = vv;
    } else {
        s = albw_vfp_mls(uv * vw, vv, uw);
        t = albw_vfp_mls(uu * vw, uv, uw);
        if (arm_fcmp(s, 0.0f).lo()) {
            s = 0.0f;
            t = vw;
            tOf = vv;
        } else if (arm_fcmp(s, sOf).gt()) {
            s = sOf;
            t = vw + uv;
            tOf = vv;
        }
    }
    const auto within = [&](float at) {
        if (arm_fcmp(at, 0.0f).lo()) {
            s = 0.0f;
        } else if (arm_fcmp(at, uu).gt()) {
            s = sOf;
        } else {
            s = at;
            sOf = uu;
        }
    };
    if (arm_fcmp(t, 0.0f).lo()) {
        t = 0.0f;
        within(-uw);
    } else if (arm_fcmp(t, tOf).gt()) {
        t = tOf;
        within(uv - uw);
    }
    const auto part = [](float v, float of) { return albw_f32_bits_s(size(v)) < kNone ? 0.0f : v / of; };
    const float onA = part(s, sOf), onB = part(t, tOf);
    if (partA)
        *partA = onA;
    if (partB)
        *partB = onB;
    vec3_scale(u, u, onA);
    vec3_add(u, w, u);
    vec3_scale(v, v, onB);
    return apart(u, v);
}

// 0x004363B4
void turnAnswer(LineAnswer& answer) {
    float way[3];
    vec3_scale(way, answer.normal, answer.m1C);
    vec3_add(answer.place, answer.place, way);
    for (float& v : answer.normal)
        v = -v;
}

// 0x0042D218. It is met at the place nearest its middle, inside it as a rule; `answer` is as the ball sees it.
bool lineMeetsBall(const BallShape& ball, const float from[3], const float way[3], float length, LineAnswer* answer) {
    float off[3], place[3];
    vec3_sub(off, ball.position, from);
    const float along = dot(way, off);
    vec3_scale(place, way, along);
    vec3_add(place, from, place);
    const float squared = apart(ball.position, place), most = ball.half * ball.half;
    if (arm_fcmp(most, squared).lo())
        return false;
    if (arm_fcmp(along, 0.0f).lo()) {
        copy3(place, from);
        if (arm_fcmp(most, apart(ball.position, place)).lo())
            return false;
    } else if (arm_fcmp(along, length).gt()) {
        vec3_scale(place, way, length);
        vec3_add(place, from, place);
        if (arm_fcmp(most, apart(ball.position, place)).lo())
            return false;
    }
    if (!answer)
        return true;
    copy3(answer->place, place);
    if (arm_fcmp(squared, 0.0f).gt()) {
        // how far the whole line is from the middle, also where the nearest place is one of its ends
        const float distance = std::sqrt(squared);
        vec3_sub(off, ball.position, place);
        vec3_scale_by_reciprocal(answer->normal, off, distance);
        answer->m1C = ball.half - distance;
    } else {
        copy3(answer->normal, kUp);
        answer->m1C = 0.0f;
    }
    return true;
}

// 0x0042D464. The original's slip: the two places are counted each from its own line's start, so what is told of the direction and the place
// is right only when the capsule's first end and the line's start are the same.
bool lineMeetsCapsule(const CapsuleShape& capsule, const float from[3], const float way[3], float length, LineAnswer* answer) {
    float along[3], to[3], onCapsule, onLine;
    vec3_scale(along, way, length);
    vec3_add(to, from, along);
    const float squared = distanceOfLines(capsule.ends[0], capsule.ends[1], from, to, &onCapsule, &onLine);
    if (arm_fcmp(capsule.radius * capsule.radius, squared).ls())
        return false;
    if (!answer)
        return true;
    float middle[3];
    vec3_sub(middle, capsule.ends[1], capsule.ends[0]);
    vec3_scale(middle, middle, onCapsule);
    vec3_scale(along, along, onLine);
    vec3_sub(answer->normal, middle, along);
    vec3_normalize(answer->normal);
    answer->m1C = capsule.radius - std::sqrt(squared);
    float back[3];
    vec3_scale(back, answer->normal, answer->m1C);
    vec3_add(answer->place, along, back);
    return true;
}

// 0x0042BD5C
bool lineMeetsTurnedBox(const BoxShape& box, const float from[3], const float way[3], float length, float radius, LineAnswer* answer) {
    float half[3], full[3], along[3], start[3];
    vec3_scale(half, box.size, 0.5f);
    for (int i = 0; i < 3; ++i)
        full[i] = half[i] + radius;
    intoBox(along, box.matrix, way);
    vec3_sub(start, from, box.position);
    intoBox(start, box.matrix, start);
    for (const Side& side : kSides) {
        const int axis = side.axis;
        if (arm_fcmp(along[axis] * side.sign, 0.0f).ge())   // it leaves by this side
            continue;
        float at = 0.0f;
        if (albw_f32_bits_s(size(along[axis])) > kNone)
            at = (side.normal[axis] * full[axis] - start[axis]) / along[axis];
        if (arm_fcmp(at, 0.0f).lo() || arm_fcmp(at, length).gt() || arm_fcmp(at, FLT_MAX).gt())
            continue;
        float place[3];
        vec3_scale(place, along, at);
        vec3_add(place, start, place);
        bool past = false;
        for (int i = 0; i < 3 && !past; ++i)
            past = i != axis && arm_fcmp(full[i], size(place[i])).lo();
        if (past)
            continue;
        if (!answer)
            return true;
        copy3(answer->normal, side.normal);
        answer->m1C = 0.0f;
        // brought from the thicker box onto the box itself
        for (int i = 0; i < 3; ++i)
            answer->place[i] = place[i] * (arm_fcmp(full[i], 0.0f).le() ? 0.0f : half[i] / full[i]);
        if (arm_fcmp(radius, 0.0f).gt()) {
            float to[3];
            vec3_scale(to, along, length);
            vec3_add(to, to, start);
            if (arm_fcmp(radius * radius, distanceToLine(answer->place, start, to, nullptr, nullptr)).lo())
                return false;
        }
        mtx33_transform_vector(answer->place, box.matrix, answer->place);
        vec3_add(answer->place, answer->place, box.position);
        mtx33_transform_vector(answer->normal, box.matrix, answer->normal);
        return true;
    }
    return false;
}

// 0x0042AFC4
bool lineMeetsShape(const float from[3], const float to[3], const Shape& shape, LineAnswer* answer) {
    float way[3];
    vec3_sub(way, to, from);
    // One of no length stays as it is. FIX (A): docs/fixes.md
    const float length = vec3_normalize(way);
    switch (shape.type) {
    case Shape::Plane: {
        const auto& plane = static_cast<const PlaneShape&>(shape);
        const float of[4] = {plane.normal[0], plane.normal[1], plane.normal[2], plane.distance};
        PlaneHit hit;
        if (!ray_meets_plane(of, from, way, length, answer ? &hit : nullptr))
            return false;
        if (answer) {
            copy3(answer->normal, hit.normal);
            copy3(answer->place, hit.point);
            answer->m1C = hit.m1C;
        }
        return true;
    }
    case Shape::Ball:
        if (!lineMeetsBall(static_cast<const BallShape&>(shape), from, way, length, answer))
            return false;
        if (answer)
            turnAnswer(*answer);
        return true;
    case Shape::Box: return lineMeetsTurnedBox(static_cast<const BoxShape&>(shape), from, way, length, 0.0f, answer);
    case Shape::Capsule: return lineMeetsCapsule(static_cast<const CapsuleShape&>(shape), from, way, length, answer);
    default: return false;
    }
}

}  // namespace albw
