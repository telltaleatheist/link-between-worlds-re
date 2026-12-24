// A ball against the faces of a collision file (ball.h), decompiled by hand.
#include "game/collision/ball.h"

#include <cfloat>
#include <cmath>

#include "crt/arm_arith.h"
#include "game/collision/collision_file.h"
#include "game/collision/file_face.h"
#include "game/collision/file_shape.h"
#include "game/collision/file_tree.h"
#include "game/collision/line.h"
#include "game/common/not_ported.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"

namespace albw {

namespace {

float dot(const float a[3], const float b[3]) {
    return albw_vfp_mla(albw_vfp_mla(a[0] * b[0], a[1], b[1]), a[2], b[2]);
}

bool isTurned(const ShapeTransform* transform) {
    return transform && transform->flags & (ShapeTransform::Stretched | ShapeTransform::Turned);
}

// Where 0x0068156C and 0x00681D10 read a face's directions: its normal; its sides, for where the ball is and for where it came through the
// plane; those of the two sides it is furthest past; and the normal for who listens.
struct FaceReads {
    uint32_t normal, side[3], sideThrough[3], furthest, next, told;
};
constexpr FaceReads kAny = {0x0068165C, {0x006816DC, 0x00681700, 0x00681724}, {0x0068182C, 0x00681850, 0x00681874}, 0x0068194C, 0x00681950, 0x00681AD8};
constexpr FaceReads kSteep = {0x00681E00, {0x00681E80, 0x00681EA4, 0x00681EC8}, {0x00681FC4, 0x00681FE8, 0x0068200C}, 0x006820E4, 0x006820E8, 0x00682298};
constexpr FileFace::Way kSides[3] = {FileFace::FirstSide, FileFace::SecondSide, FileFace::ThirdSide};

// How far a place, counted from the face's corner, is past one of its sides.
float pastSide(const FileFace& face, int side, const float place[3], uint32_t at) {
    float out[3];
    face.way(out, kSides[side], at);
    const float past = dot(place, out);
    return side == 2 ? past - face.height() : past;
}

// A length, or 0, made positive as the original does it.
float positive(float v) {
    return arm_fcmp(v, 0.0f).le() ? -v : v;
}

// How far the question's ball has to be pushed out of the face along its normal; false when it doesn't touch it, or came from behind.
bool pushedOut(float& push, const float normal[3], const FileFace& face, bool steep, const FaceReads& at) {
    const FileQuestion& q = FileQuestion::sNow;
    const float radius = q.radius;
    float place[3], start[3];
    vec3_sub(place, q.place, face.corner);
    vec3_sub(start, q.place, q.way);
    vec3_sub(start, start, face.corner);
    if (arm_fcmp(dot(start, normal), 0.0f).lo())
        return false;
    const float reach = albw_vfp_mla(q.length, radius, 2.0f);
    const float deepest = arm_fcmp(q.depth, reach).gt() ? q.depth : reach;
    const float height = dot(place, normal);
    push = radius - height;
    if (arm_fcmp(push, 0.0f).eq() || arm_fcmp(0.0f, push).gt() || arm_fcmp(push, deepest).ge())
        return false;

    // FIX (A): docs/fixes.md. The original leaves those after the first it is out of as the registers were.
    float past[3] = {};
    int out = 0;
    for (; out < 3; ++out) {
        past[out] = pastSide(face, out, place, at.side[out]);
        if (arm_fcmp(past[out], radius).gt())
            break;
    }
    if (out < 3) {   // where it came through the plane counts then
        vec3_sub(start, start, face.corner);   // a second time: the original's slip
        const float after = positive(height), whole = positive(dot(start, normal)) + after;
        if (!arm_fcmp(whole, 0.0f).le()) {
            float through[3];
            vec3_scale(through, q.way, -(after / whole));
            vec3_add(through, through, q.place);
            vec3_sub(through, through, face.corner);
            for (int i = out; i < 3; ++i) {
                past[i] = pastSide(face, i, through, at.sideThrough[i]);
                if (arm_fcmp(past[i], radius).gt())
                    return false;
            }
        }
    }

    int furthest, next;
    if (arm_fcmp(past[0], past[1]).gt()) {
        furthest = arm_fcmp(past[0], past[2]).gt() ? 0 : 2;
        next = furthest == 2 ? 0 : arm_fcmp(past[1], past[2]).le() ? 2 : 1;
    } else if (arm_fcmp(past[0], past[2]).gt()) {
        furthest = 1;
        next = 0;
    } else {
        furthest = arm_fcmp(past[2], past[1]).hs() ? 2 : 1;
        next = 3 - furthest;
    }
    const float far = past[furthest], near = past[next];
    if (!arm_fcmp(far, 0.0f).ls()) {   // its center is beside the face: against an edge, or a corner
        float a[3], b[3];
        face.way(a, kSides[furthest], at.furthest);
        face.way(b, kSides[next], at.next);
        const float between = dot(a, b);
        float left;   // the square of how high over the plane the ball touches there
        if (arm_fcmp(between * far, near).gt()) {
            if (steep && arm_fcmp(far, height).gt())
                return false;
            left = albw_vfp_mls(radius * radius, far, far);
        } else {
            const float flat = albw_f32_canon(albw_vfp_nmls(1.0f, between, between));
            if (albw_f32_bits(flat) <= 0xB4000000)   // the two sides lie along each other, to 2^-23
                return false;
            const float alongA = albw_vfp_nmls(far, between, near) / flat;
            const float alongB = albw_vfp_mls(near, alongA, between);
            float corner[3];
            vec3_scale(a, a, alongA);
            vec3_scale(b, b, alongB);
            vec3_add(corner, a, b);
            const float away = dot(corner, corner);
            left = albw_vfp_nmls(away, radius, radius);
            if (arm_fcmp(left, 0.0f).ls())
                return false;
            if (steep && arm_fcmp(away, height * height * 2.0f).gt())
                return false;
        }
        if (arm_fcmp(height * height, left).gt())
            return false;
        push = std::sqrt(left) - height;
    }
    return arm_fcmp(push, 0.0f).hi();
}

// 0x0068156C, and 0x00681D10 when the question is `steep`: the shape's face that is asked now. The ball isn't moved by one that is met: each
// is tried against it as it was asked.
struct FaceBall final : FaceVisitor {
    void visit(FileShape& shape) override {
        FileQuestion& q = FileQuestion::sNow;
        const bool steep = q.ball->steep != 0;
        const FaceReads& at = steep ? kSteep : kAny;
        const FileFace face(shape);
        float normal[3], push;
        face.way(normal, FileFace::Normal, at.normal);
        if (!pushedOut(push, normal, face, steep, at))
            return;
        q.met = 1;
        float by[3];
        if (LineListener* const listener = q.ball->listener) {
            float place[3];
            vec3_scale(place, normal, q.radius - push);
            vec3_sub(place, q.place, place);
            LineAnswer answer = answerFor(shape, face, place, push, at.told);
            answer.part = shape.part;
            if (!listener->met(answer))
                return;
            vec3_scale(by, answer.normal, answer.m1C);
        } else {
            vec3_scale(by, normal, push);
            if (isTurned(q.transform))
                mtx33_transform_vector(by, q.transform->normals, by);
        }
        if (q.push)
            grow_bounds(reinterpret_cast<uint8_t*>(q.push), reinterpret_cast<const uint8_t*>(by));
        q.answered = 1;
    }
};

// Where 0x0042E4CC and 0x00433D60 read what may not be there.
struct BallReads {
    uint32_t file;
    GatheredReads gathered;
};
constexpr BallReads kStill = {0x0042E744, {0x0042E6C8, 0x0042E6D4, 0x0042E724}};
constexpr BallReads kMoved = {0x0043417C, {0x004340E0, 0x004340EC, 0x0043415C}};

// What the two of them do alike; `transform` for the second.
bool askBall(FileShape& shape, float push[6], const BallQuery& query, const ShapeTransform* transform) {
    const BallReads& at = transform ? kMoved : kStill;
    bool gathered = query.gathered != 0;
    if (gathered && !shape.nearSeveral) {
        float place[3], apart[3];
        vec3_add(place, query.to, query.offset);
        vec3_sub(apart, shape.nearPlace, place);
        const float room = shape.nearRadius - query.radius;   // squared, so that one larger than theirs may pass too
        if (arm_fcmp(dot(apart, apart), room * room).gt())
            gathered = false;
    }
    // Into the file's space. Where the shape itself has gone since its last step counts as the ball's way.
    FileQuestion& q = FileQuestion::sNow;
    float offset[3] = {query.offset[0], query.offset[1], query.offset[2]}, gone[3];
    vec3_sub(q.start, query.from, shape.position);
    vec3_sub(q.place, query.to, shape.position);
    vec3_sub(gone, shape.position, shape.from);
    if (transform)
        for (float* v : {offset, q.start, q.place, gone})
            mtx33_transform_vector(v, transform->inverse, v);
    vec3_add(q.start, q.start, offset);
    vec3_add(q.place, q.place, offset);
    vec3_add(q.start, q.start, gone);
    q.radius = query.radius;
    q.depth = CollisionFile::sSmallest.depth;
    if (transform) {
        q.radius = q.radius * transform->perStretch;
        q.depth = q.depth * transform->perStretch;
    }
    q.answered = q.met = q.enough = 0;
    q.m60 = FLT_MAX;
    q.ball = &query;
    q.push = push;
    q.transform = transform;
    vec3_sub(q.way, q.place, q.start);
    q.length = query.length;
    shape.cube = nullptr;
    FaceBall visitor;
    if (gathered) {
        visitGathered(shape, query.mask, visitor, at.gathered);
    } else {
        if (!shape.file)   // FIX (A): docs/fixes.md
            originalFaults(at.file, "a shape with no collision file: a ball asked of it");
        const FileBytes f{shape.bytes, shape.file->dataSize};
        const float place[3] = {q.place[0], q.place[1], q.place[2]};
        if (arm_fcmp(q.radius, f.read<float>(0x38, at.file)).gt()) {
            const float reach[3] = {q.radius, q.radius, q.radius};
            float low[3], high[3];
            vec3_add(high, place, reach);
            vec3_sub(low, place, reach);
            visitBox(shape, low, high, query.mask, visitor);
        } else {
            visitCubeAt(shape, place, query.mask, visitor);
        }
    }
    // The original leaves them, where the caller's stack was; each question sets them again.
    q.ball = nullptr;
    q.push = nullptr;
    return q.answered != 0;
}

}  // namespace

// 0x0042E4CC
bool FileShape::ball(float push[6], const BallQuery& query) {
    return askBall(*this, push, query, nullptr);
}

// 0x00433D60
bool MovedFileShape::ball(float push[6], const BallQuery& query) {
    transform.refresh();
    if ((transform.flags & (ShapeTransform::Stretched | ShapeTransform::Turned)) == 0)
        return FileShape::ball(push, query);
    return askBall(*this, push, query, &transform);
}

}  // namespace albw
