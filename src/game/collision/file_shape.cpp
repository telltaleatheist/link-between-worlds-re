// A shape made of a collision file's triangles (file_shape.h), decompiled by hand.
#include "game/collision/file_shape.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "game/collision/collision_file.h"
#include "game/collision/file_bytes.h"
#include "game/common/not_ported.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"

namespace albw {

namespace {

constexpr float kClose = 0x1p-23f;   // 0x34000000
const float kOnes[3] = {1.0f, 1.0f, 1.0f};   // 0x007A9254
const float kUnturned[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};

// Whether each number is the other's to within 2^-23; two that do not compare are not.
template <int N>
bool close(const float (&a)[N], const float* b) {
    for (int i = 0; i < N; ++i) {
        const float apart = b[i] - a[i];
        if (!albw_fcmp_ls(-kClose, apart) || !albw_fcmp_ls(apart, kClose))
            return false;
    }
    return true;
}

// The ones by their bits, the zeros of either sign.
bool isUnturned(const float m[9]) {
    for (int i = 0; i < 9; ++i)
        if (i % 4 == 0 ? albw_f32_bits(m[i]) != 0x3F800000 : !albw_fcmp_eq(m[i], 0.0f))
            return false;
    return true;
}

void placeBox(Shape& shape) {
    vec3_add(shape.boxMin, shape.boxMin, shape.position);
    vec3_add(shape.boxMax, shape.boxMax, shape.position);
}

}  // namespace

// 0x0043625C
void ShapeTransform::setPlace(const float place[3]) {
    std::memcpy(shape->position, place, 12);
}

// 0x0043610C
void ShapeTransform::setStretch(const float by[3]) {
    if (close(stretch, by))
        return;
    const bool none = close(kOnes, by);
    flags = uint8_t((flags & ~Stretched) | Changed | (none ? 0 : Stretched));
    std::memcpy(stretch, none ? kOnes : by, sizeof stretch);
}

// 0x00435ED0
void ShapeTransform::setTurn(const float by[9]) {
    if (close(turn, by))
        return;
    const bool none = isUnturned(by);
    flags = uint8_t((flags & ~Turned) | Changed | (none ? 0 : Turned));
    std::memcpy(turn, none ? kUnturned : by, sizeof turn);
}

void ShapeTransform::refresh() {
    if ((flags & Changed) == 0)
        return;
    if (flags & Stretched) {
        const float x = stretch[0], y = stretch[1], z = stretch[2];
        const float first = albw_fcmp_lo(x, y) ? x : y;   // the last of those that do not compare
        leastStretch = albw_fcmp_lo(first, z) ? first : z;
        perStretch = 1.0f / leastStretch;
        const float only[9] = {x, 0.0f, 0.0f, 0.0f, y, 0.0f, 0.0f, 0.0f, z};
        std::memcpy(matrix, only, sizeof matrix);
        if (flags & Turned)
            mtx33_multiply(matrix, turn, matrix);
    } else {
        leastStretch = 1.0f;
        perStretch = 1.0f;
        std::memcpy(matrix, turn, sizeof matrix);   // 0x001151CC
    }
    if (flags & (Stretched | Turned)) {
        mtx33_inverse(inverse, matrix);
        mtx33_inverse_transpose(normals, matrix);
    }
    flags = uint8_t(flags & ~Changed);
}

// 0x00435C2C
void ShapeTransform::turnBox(float boxMin[3], float boxMax[3]) {
    refresh();
    if ((flags & (Stretched | Turned)) == 0)
        return;
    float low[3], high[3];
    std::memcpy(low, boxMin, 12);
    std::memcpy(high, boxMax, 12);
    boxOfTurned(boxMin, boxMax, low, high, matrix);
}

// 0x00431F28
void FileShape::setFile(CollisionFile* from) {
    file = from;
    bytes = from ? from->file : nullptr;
}

// 0x004302B8
void FileShape::updateBox() {
    if (!file)   // FIX (A): docs/fixes.md
        originalFaults(0x004302BC, "a shape with no collision file: its box read through null");
    std::memcpy(boxMin, file->boxMin, 12);
    std::memcpy(boxMax, file->boxMax, 12);
    placeBox(*this);
}

// 0x005706B0
float FileShape::mostAtPlace() const {
    return FileBytes{bytes, file ? file->dataSize : 0}.read<float>(0x38, 0x005706B4);
}

// 0x0043422C
void MovedFileShape::updateBox() {
    if (!file)   // FIX (A): docs/fixes.md
        originalFaults(0x0043423C, "a shape with no collision file: its box read through null");
    std::memcpy(boxMin, file->boxMin, 12);
    std::memcpy(boxMax, file->boxMax, 12);
    transform.turnBox(boxMin, boxMax);
    placeBox(*this);
}

// 0x004342CC
void MovedFileShape::intoFile(float out[3], const float place[3]) {
    transform.refresh();
    vec3_sub(out, place, position);
    if (transform.flags & (ShapeTransform::Stretched | ShapeTransform::Turned))
        mtx33_transform_vector(out, transform.inverse, out);
}

// 0x00434418
float MovedFileShape::lengthIntoFile(float length) {
    transform.refresh();
    return transform.flags & (ShapeTransform::Stretched | ShapeTransform::Turned) ? transform.perStretch * length : length;
}

}  // namespace albw
