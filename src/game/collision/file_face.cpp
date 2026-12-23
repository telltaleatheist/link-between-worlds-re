// One face of a collision file (file_face.h), decompiled by hand.
#include "game/collision/file_face.h"

#include "game/collision/collision_file.h"
#include "game/collision/file_shape.h"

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

}  // namespace albw
