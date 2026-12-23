// A line against the faces of a collision file, and against a box (line.h), decompiled by hand.
#include "game/collision/line.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <utility>

#include "crt/arm_arith.h"
#include "game/collision/collision_file.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/file_face.h"
#include "game/collision/file_shape.h"
#include "game/collision/file_tree.h"
#include "game/common/not_ported.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"

namespace albw {

namespace {

constexpr float kNear = 0.001f;   // 0x3A83126F

float dot(const float a[3], const float b[3]) {
    return albw_vfp_mla(albw_vfp_mla(a[0] * b[0], a[1], b[1]), a[2], b[2]);
}

void hold(float box[6], const float place[3]) {
    grow_bounds(reinterpret_cast<uint8_t*>(box), reinterpret_cast<const uint8_t*>(place));
}

// Compared as whole numbers: what does not compare is past it, as the 3DS has only one such number, above all others.
bool isPast(float along) {
    return albw_f32_bits_s(albw_f32_canon(along)) > albw_f32_bits_s(kNear);
}

// Where the question's line goes through the face, counted from the face's corner; false when it doesn't.
bool meets(float place[3], const FileFace& face) {
    const FileQuestion& q = FileQuestion::sNow;
    float normal[3], low[3], high[3];
    vec3_sub(low, q.from, face.corner);
    vec3_sub(high, q.to, face.corner);
    face.way(normal, FileFace::Normal, 0x004303DC);
    float lowest = dot(low, normal), highest = dot(high, normal);
    if (arm_fcmp(lowest, highest).gt()) {
        std::swap(low, high);
        std::swap(lowest, highest);
    }
    if (arm_fcmp(lowest, 0.0f).gt() || arm_fcmp(highest, 0.0f).lo())
        return false;
    const float across = highest - lowest;
    if (!arm_fcmp(across, -kNear).lt() && arm_fcmp(across, kNear).ls())   // along the face
        return false;
    const float part = -lowest / across;
    for (int i = 0; i < 3; ++i)
        place[i] = albw_vfp_mla(low[i], high[i] - low[i], part);
    float side[3];
    face.way(side, FileFace::FirstSide, 0x004304E0);
    if (isPast(dot(place, side)))
        return false;
    face.way(side, FileFace::SecondSide, 0x0043050C);
    if (isPast(dot(place, side)))
        return false;
    face.way(side, FileFace::ThirdSide, 0x00430528);
    return !arm_fcmp(dot(place, side), face.height() + kNear).gt();
}

// The answer for a face met at `place` of the file's space, brought out of it.
LineAnswer answerOf(const FileShape& shape, const FileFace& face, const float place[3]) {
    const ShapeTransform* const transform = FileQuestion::sNow.transform;
    LineAnswer answer;
    face.way(answer.normal, FileFace::Normal, 0x00430618);
    answer.kind = (shape.kind & 0x1F) == 0x1F ? face.half(0xE) : shape.kind;
    answer.number = shape.number;
    for (int i = 0; i < 3; ++i)
        answer.place[i] = place[i];
    if (transform && transform->flags & (ShapeTransform::Stretched | ShapeTransform::Turned)) {
        float turned[3];
        mtx33_transform_vector(turned, transform->normals, answer.normal);
        const float length = std::sqrt(dot(turned, turned));
        if (arm_fcmp(length, 0.0f).gt())
            vec3_scale_by_reciprocal(answer.normal, turned, length);
        if (!arm_fcmp(length, 0.0f).eq())
            answer.m1C = answer.m1C / length;
        mtx33_transform_vector(answer.place, transform->matrix, answer.place);
    }
    vec3_add(answer.place, answer.place, transform ? transform->shape->position : shape.position);
    return answer;
}

// 0x0043033C: the shape's face that is asked now. The line isn't made shorter by one that is met: each is tried against all of it.
struct FaceLine final : FaceVisitor {
    void visit(FileShape& shape) override {
        FileQuestion& q = FileQuestion::sNow;
        const FileFace face(shape);
        float place[3];
        if (!meets(place, face))
            return;
        vec3_add(place, place, face.corner);
        q.met = 1;
        LineListener* const listener = q.line->listener;
        const bool counts = !listener || listener->met(answerOf(shape, face, place));
        if (counts && q.push) {
            float back[3];
            vec3_sub(back, place, q.to);
            if (q.transform && q.transform->flags & (ShapeTransform::Stretched | ShapeTransform::Turned))
                mtx33_transform_vector(back, q.transform->normals, back);
            hold(q.push, back);
        }
        if (!CollisionMgr::sInstance)   // FIX (A): docs/fixes.md
            originalFaults(counts ? 0x004307E4 : 0x0043080C, "a line that meets a face with no object at 0x00709D28");
        if (CollisionMgr::sInstance->stop)
            q.enough = 1;
        if (counts)
            q.answered = 1;
    }
};

// Where 0x00431F44 and 0x00434558 read what may not be there.
struct LineReads {
    uint32_t file, faces, kind, next;
};
constexpr LineReads kStill = {0x004321C8, 0x0043211C, 0x00432128, 0x00432178};
constexpr LineReads kMoved = {0x00434940, 0x0043486C, 0x00434878, 0x004348EC};

// What the two of them do alike; `transform` for the second.
bool askLine(FileShape& shape, float push[6], const LineQuery& query, const ShapeTransform* transform) {
    const LineReads& at = transform ? kMoved : kStill;
    LineQuery asked = query;
    asked.m2C = 0.0f;
    std::fill(asked.m30, asked.m30 + 3, 0.0f);
    if (query.gathered && !shape.nearSeveral) {
        const float most = shape.nearRadius * shape.nearRadius;
        const auto apart = [&](const float end[3]) {
            float way[3];
            vec3_sub(way, end, shape.nearPlace);
            return dot(way, way);
        };
        if (arm_fcmp(apart(query.to), most).gt() || !arm_fcmp(most, apart(query.from)).hs())
            asked.gathered = 0;
    }
    FileQuestion& q = FileQuestion::sNow;
    vec3_sub(q.from, query.from, shape.position);
    vec3_sub(q.to, query.to, shape.position);
    if (transform) {
        mtx33_transform_vector(q.from, transform->inverse, q.from);
        mtx33_transform_vector(q.to, transform->inverse, q.to);
    }
    asked.from = q.from;
    asked.to = q.to;
    q.answered = q.met = q.enough = 0;
    q.m60 = FLT_MAX;
    q.line = &asked;
    q.push = push;
    q.transform = transform;
    vec3_sub(q.way, q.to, q.from);
    q.depth = CollisionFile::sSmallest.depth;
    if (transform)
        q.depth = q.depth * transform->perStretch;
    FaceLine visitor;
    if (asked.gathered) {
        q.mask = asked.mask;
        for (uint32_t i = 0;; ++i) {
            if (i == FileShape::kMostNear)   // FIX (A): docs/fixes.md
                originalFaults(at.next, "a list of faces gathered that has no end");
            const uint16_t number = shape.nearFaces[i];
            if (number == 0)
                break;
            if (!shape.file)   // FIX (A): docs/fixes.md
                originalFaults(at.faces, "a shape with no collision file: a face it gathered read through null");
            const uint64_t face = shape.file->offsets[CollisionFile::Faces] + 16 * uint64_t(number);
            const FileBytes f{shape.bytes, shape.file->dataSize};
            shape.face = f.get(face, 16, at.kind);
            if (isThere(f.read<uint16_t>(face + 0xE, at.kind)))
                visitor.visit(shape);
        }
    } else {
        if (!shape.file)   // FIX (A): docs/fixes.md
            originalFaults(at.file, "a shape with no collision file: a line asked of it");
        float way[3];
        vec3_sub(way, q.from, q.to);
        if (arm_fcmp(dot(way, way), shape.file->radiusSquared).le()) {
            visitCubeAt(shape, q.from, asked.mask, visitor);
        } else {
            float box[6] = {FLT_MAX, FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
            hold(box, q.from);
            hold(box, q.to);
            visitBox(shape, box, box + 3, asked.mask, visitor);
        }
    }
    // The original leaves them, where the caller's stack was; each question sets them again.
    q.line = nullptr;
    q.push = nullptr;
    return q.answered != 0;
}

}  // namespace

// 0x00431F44
bool FileShape::line(float push[6], const LineQuery& query) {
    return askLine(*this, push, query, nullptr);
}

// 0x00434558
bool MovedFileShape::line(float push[6], const LineQuery& query) {
    transform.refresh();
    if ((transform.flags & (ShapeTransform::Stretched | ShapeTransform::Turned)) == 0)
        return FileShape::line(push, query);
    return askLine(*this, push, query, &transform);
}

// 0x0068B2DC
void boxBetween(float box[6], const float a[3], const float b[3]) {
    for (int i = 0; i < 3; ++i) {
        const float x = a[i], y = b[i];
        const bool less = arm_fcmp(x, y).lo();
        box[i] = less ? x : y;
        box[3 + i] = less ? y : x;
    }
}

// 0x0049EE84
bool lineMeetsBox(const float from[3], const float to[3], const float box[6], float* in, float* out) {
    float way[3];
    vec3_sub(way, to, from);
    return wayMeetsBox(from, way, box, box + 3, 0.0f, 1.0f, in, out);
}

// 0x0049F090
bool wayMeetsBox(const float from[3], const float way[3], const float low[3], const float high[3], float first, float last, float* in, float* out) {
    constexpr float kNone = 0x1p-23f;   // 0x34000000
    for (int i = 0; i < 3; ++i) {
        if (!arm_fcmp(-kNone, way[i]).hi() && !arm_fcmp(way[i], kNone).hi()) {
            if (arm_fcmp(low[i], from[i]).gt() || arm_fcmp(high[i], from[i]).lo())
                return false;
            continue;
        }
        const float per = 1.0f / way[i];
        float enters = (low[i] - from[i]) * per, leaves = (high[i] - from[i]) * per;
        if (arm_fcmp(enters, leaves).gt())
            std::swap(enters, leaves);
        if (arm_fcmp(first, enters).lo())
            first = enters;
        if (arm_fcmp(last, leaves).gt())
            last = leaves;
        if (arm_fcmp(first, last).gt())
            return false;
    }
    if (in)
        *in = first;
    if (out)
        *out = last;
    return true;
}

}  // namespace albw
