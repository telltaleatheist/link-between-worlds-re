// One face of a collision file (file_face.h), decompiled by hand.
#include "game/collision/file_face.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_arith.h"
#include "game/collision/collision_file.h"
#include "game/collision/file_shape.h"
#include "game/collision/file_tree.h"
#include "game/collision/line.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"

namespace albw {

// 0x00433ABC
FileFace::FileFace(const FileShape& shape) : file{shape.bytes, shape.file->dataSize}, face(shape.face) {
    const uint32_t* const offsets = shape.file->offsets;
    number = uint32_t(uint64_t(face - shape.bytes) - offsets[CollisionFile::Faces]) / 16;
    file.vector(corner, offsets[CollisionFile::Corners] + 12 * uint64_t(half(4)), 0x00433AE0);
    depth = file.read<float>(0x10, 0x00433AFC);
    normals = offsets[CollisionFile::Normals];
}

uint16_t FileFace::half(uint32_t field) const {
    uint16_t v;
    std::memcpy(&v, face + field, sizeof v);
    return v;
}

float FileFace::height() const {
    float v;
    std::memcpy(&v, face, sizeof v);
    return v;
}

void FileFace::way(float out[3], Way which, uint32_t at) const {
    file.vector(out, normals + 12 * uint64_t(half(which)), at);
}

LineAnswer answerFor(const FileShape& shape, const FileFace& face, const float place[3], float push, uint32_t at) {
    const ShapeTransform* const transform = FileQuestion::sNow.transform;
    LineAnswer answer;
    face.way(answer.normal, FileFace::Normal, at);
    answer.m1C = push;
    answer.kind = (shape.kind & 0x1F) == 0x1F ? face.half(0xE) : shape.kind;
    answer.number = shape.number;
    std::copy(place, place + 3, answer.place);
    if (transform && transform->flags & (ShapeTransform::Stretched | ShapeTransform::Turned)) {
        float turned[3];
        mtx33_transform_vector(turned, transform->normals, answer.normal);
        const float length = std::sqrt(albw_vfp_mla(albw_vfp_mla(turned[0] * turned[0], turned[1], turned[1]), turned[2], turned[2]));
        if (arm_fcmp(length, 0.0f).gt())
            vec3_scale_by_reciprocal(answer.normal, turned, length);
        if (!arm_fcmp(length, 0.0f).eq())
            answer.m1C = answer.m1C / length;
        mtx33_transform_vector(answer.place, transform->matrix, answer.place);
    }
    vec3_add(answer.place, answer.place, transform ? transform->shape->position : shape.position);
    return answer;
}

}  // namespace albw
