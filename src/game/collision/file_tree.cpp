// The way down a collision file's tree of cubes (file_tree.h), decompiled by hand.
#include "game/collision/file_tree.h"

#include <algorithm>
#include <cfloat>

#include "crt/arm_arith.h"
#include "game/collision/collision_file.h"
#include "game/collision/file_bytes.h"
#include "game/collision/file_shape.h"
#include "game/common/not_ported.h"
#include "game/engine/vec_math.h"

namespace albw {

FileQuestion FileQuestion::sNow;
uint8_t gFissures = 0;

bool isThere(uint16_t kind) {
    if ((FileQuestion::sNow.mask & 1u << (kind & 0x1F)) == 0)
        return false;
    return (kind & 0xB000) != (gFissures ? 0x9000 : 0x8000);
}

namespace {

constexpr uint32_t kList = 0x80000000;    // a cube's word: a list of faces, else its eight cubes
constexpr uint32_t kDeepest = 0x40000 / 0x80;   // the 3DS's main stack in frames of 0x004317D4

// How a cube's faces are gone through: gathered with those of other places, gathered for one, or told to the visitor.
enum Way { Several, One, Visit };

// Where each copy of the loop over a cube's faces reads, for the stops at a file's end.
struct Reads {
    uint32_t first, next, kind, node, corner, sides[3], normal, put;
};
constexpr Reads kAtPlace[3] = {
    {0x0042EAC0, 0x0042ECD8, 0x0042EAEC, 0, 0x0042EB5C, {0x0042EBA4, 0x0042EBD0, 0x0042EC08}, 0x0042EC40, 0x0042ECB4},
    {0x0042ED00, 0x0042EF0C, 0x0042ED2C, 0, 0x0042ED9C, {0x0042EDE8, 0x0042EE14, 0x0042EE5C}, 0x0042EE9C, 0x0042EEE4},
    {0x0042EF24, 0x0042EF98, 0x0042EF48, 0, 0, {}, 0, 0}};
constexpr Reads kWhole[3] = {
    {0x00431840, 0x00431ACC, 0x0043186C, 0x004318CC, 0x00431934, {0x00431980, 0x004319B0, 0x004319F0}, 0x00431A28, 0x00431AA8},
    {0x00431AF4, 0x00431D68, 0x00431B20, 0x00431B8C, 0x00431BF8, {0x00431C48, 0x00431C78, 0x00431CB0}, 0x00431CE8, 0x00431D40},
    {0x00431D8C, 0x00431E20, 0x00431DAC, 0x00431E0C, 0, {}, 0, 0}};
// Where the way into a part of a cube reads: in one that is wholly in the box, and in one that isn't.
struct PartReads {
    uint32_t wholeWord;
    Reads whole[3];
    uint32_t word;
    Reads part[3];
};
constexpr PartReads kPart = {
    0x00430944,
    {{0x00430988, 0x00430C04, 0x004309B8, 0x00430A18, 0x00430A80, {0x00430AC4, 0x00430AF4, 0x00430B2C}, 0x00430B64, 0x00430BF4},
     {0x00430C30, 0x00430E78, 0x00430C60, 0x00430CC0, 0x00430D24, {0x00430D74, 0x00430DA4, 0x00430DDC}, 0x00430E14, 0x00430E68},
     {0x00430E94, 0x00430F2C, 0x00430EB8, 0x00430F18, 0, {}, 0, 0}},
    0x004308A0,
    {{0x004308E0, 0x00431244, 0x00430910, 0x0043105C, 0x004310C4, {0x00431108, 0x00431138, 0x00431170}, 0x004311A8, 0x00431228},
     {0x004308E0, 0x004314A0, 0x0043127C, 0x004312DC, 0x00431344, {0x0043138C, 0x004313BC, 0x004313F4}, 0x0043142C, 0x00431480},
     {0x004314BC, 0x00431554, 0x004314E4, 0x00431540, 0, {}, 0, 0}}};
constexpr PartReads kBox = {
    0x0042F2D0,
    {{0x0042F320, 0x0042F5C4, 0x0042F35C, 0x0042F3CC, 0x0042F448, {0x0042F494, 0x0042F4C4, 0x0042F4FC}, 0x0042F534, 0x0042F5B0},
     {0x0042F320, 0x0042F848, 0x0042F608, 0x0042F66C, 0x0042F6E8, {0x0042F730, 0x0042F760, 0x0042F798}, 0x0042F7D0, 0x0042F820},
     {0x0042F868, 0x0042F904, 0x0042F88C, 0x0042F8F0, 0, {}, 0, 0}},
    0x0042F210,
    {{0x0042F25C, 0x0042FC40, 0x0042F298, 0x0042FA40, 0x0042FABC, {0x0042FB04, 0x0042FB34, 0x0042FB6C}, 0x0042FBA4, 0x0042FC20},
     {0x0042FC60, 0x0042FED8, 0x0042FC9C, 0x0042FD00, 0x0042FD7C, {0x0042FDC4, 0x0042FDF4, 0x0042FE2C}, 0x0042FE64, 0x0042FEB4},
     {0x0042FEFC, 0x0042FF94, 0x0042FF20, 0x0042FF80, 0, {}, 0, 0}}};

FileBytes bytesOf(const FileShape& shape) {
    return {shape.bytes, shape.file ? shape.file->dataSize : 0};
}

Way wayNow(const FileShape& shape) {
    return !FileQuestion::sNow.gathering ? Visit : shape.nearSeveral ? Several : One;
}

// How far behind the face the question's place is, or -FLT_MAX when its ball doesn't reach the face. One that does not compare does.
float behindFace(const FileShape& shape, const FileBytes& f, uint64_t face, const Reads& at) {
    const uint32_t* const offsets = shape.file->offsets;
    const float radius = FileQuestion::sNow.radius;
    float corner[3], from[3];
    f.vector(corner, offsets[CollisionFile::Corners] + 12 * uint64_t(f.read<uint16_t>(face + 4, at.kind)), at.corner);
    vec3_sub(from, FileQuestion::sNow.place, corner);
    const auto along = [&](uint32_t field, uint32_t readAt) {
        float way[3];
        f.vector(way, offsets[CollisionFile::Normals] + 12 * uint64_t(f.read<uint16_t>(face + field, at.kind)), readAt);
        return albw_vfp_mla(albw_vfp_mla(from[0] * way[0], from[1], way[1]), from[2], way[2]);
    };
    if (arm_fcmp(along(8, at.sides[0]), radius).gt() || arm_fcmp(along(0xA, at.sides[1]), radius).gt()
        || arm_fcmp(along(0xC, at.sides[2]), f.read<float>(face, at.kind) + radius).gt())
        return -FLT_MAX;
    const float behind = -along(6, at.normal);
    if (arm_fcmp(behind, -radius).lo() || arm_fcmp(behind, radius).gt())
        return -FLT_MAX;
    return behind;
}

// The face put in a list of touched ones; false when it is in one, this shape's or another's of the same file.
bool touch(FileShape& shape, uint16_t face, uint32_t at) {
    const CollisionFile& file = *shape.file;
    if (!file.nodes)   // FIX (A): docs/fixes.md
        originalFaults(at, "a collision file with no room for its faces' nodes: one read through null");
    sead::ListNode* const node = file.nodes + (uint32_t(file.nodeCount) > face ? face : 0);
    if (node->next || node->prev)
        return false;
    shape.touched.pushBack(node);
    return true;
}

// The face put at the end of those gathered; false when there is no more room, and then the next one takes its place.
bool gather(FileShape& shape, uint16_t face, bool several, uint32_t at) {
    uint16_t* const last = shape.nearFaces + FileShape::kMostNear;
    const auto full = [&] {   // FIX (A): docs/fixes.md
        originalFaults(at, "a face gathered before the list of those gathered was begun, or past its end");
    };
    if (!shape.nearEnd)
        full();
    const uint16_t* there = several ? shape.nearFaces : shape.nearEnd;
    while (there != shape.nearEnd && *there != face)
        ++there;
    if (there == shape.nearEnd) {
        if (shape.nearEnd == last)
            full();
        *shape.nearEnd++ = face;
    }
    if (shape.nearEnd != last)
        return true;
    --shape.nearEnd;
    return false;
}

// The faces of a cube's list, which begins at `list`. `once`: only those that are in no list of touched ones, and until there are enough.
// 0x0042E990 has this loop three times, 0x004317D4 three, 0x0043081C and 0x0042EFB0 six each: one for each way.
void visitList(FileShape& shape, const FileBytes& f, uint64_t list, FaceVisitor& visitor, const Reads (&reads)[3], bool once) {
    const FileQuestion& question = FileQuestion::sNow;
    const Way way = wayNow(shape);
    const Reads& at = reads[way];
    if (way == Visit && once && question.enough)
        return;
    uint32_t readAt = at.first;
    while (const uint16_t number = f.read<uint16_t>(list += 2, readAt)) {
        readAt = at.next;
        const uint64_t face = shape.file->offsets[CollisionFile::Faces] + 16 * uint64_t(number);
        shape.face = f.get(face, 16, at.kind);
        if (!isThere(f.read<uint16_t>(face + 0xE, at.kind)) || once && !touch(shape, number, at.node))
            continue;
        if (way == Visit) {
            visitor.visit(shape);
            if (once && question.enough)
                return;
        } else if (albw_f32_bits(behindFace(shape, f, face, at)) != albw_f32_bits(-FLT_MAX) && !gather(shape, number, way == Several, at.put)) {
            return;
        }
    }
}

// A bound's first bit is gone past, and it is brought into the lower or the upper half of the cube.
uint32_t half(uint32_t bound, bool upper) {
    bound <<= 1;
    if (bound & 0x80000000)
        return upper ? bound : 0xFFFFFFFF;
    return upper ? 0 : bound;
}

void checkDepth(uint32_t deep, uint32_t at) {
    if (deep >= kDeepest)   // FIX (A): docs/fixes.md
        originalFaults(at, "a collision file whose cubes lie in themselves: the stack ends");
}

// What 0x0043081C does, and 0x0042EFB0 with each of the largest cubes.
void visitPart(FileShape& shape, uint64_t cubes, uint32_t child, FaceVisitor& visitor, const CubePart& part, uint32_t deep, const PartReads& at) {
    const uint32_t *const low = part.low, *const high = part.high;
    const FileBytes f = bytesOf(shape);
    if ((low[0] | low[1] | low[2]) == 0 && (high[0] & high[1] & high[2]) == 0xFFFFFFFF) {
        const uint32_t word = f.read<uint32_t>(cubes + child, at.wholeWord);
        if (word & kList)
            return visitList(shape, f, cubes + (word & ~kList), visitor, at.whole, true);
        for (uint32_t i = 0; i < 8; ++i)
            visitWholeCube(shape, cubes + word, 4 * i, visitor, deep + 1);
        return;
    }
    for (uint32_t k = 0; k < 3; ++k)
        if (low[k] == 0xFFFFFFFF || high[k] == 0)
            return;
    const uint32_t word = f.read<uint32_t>(cubes + child, at.word);
    if (word & kList)
        return visitList(shape, f, cubes + (word & ~kList), visitor, at.part, true);
    for (uint32_t i = 0; i < 8; ++i) {
        CubePart of;
        for (uint32_t k = 0; k < 3; ++k) {
            of.low[k] = half(low[k], i >> k & 1);
            of.high[k] = half(high[k], i >> k & 1);
        }
        visitCubePart(shape, cubes + word, 4 * i, visitor, of, deep + 1);
    }
}

}  // namespace

// 0x0042E990
void visitCubeAt(FileShape& shape, const float place[3], uint32_t mask, FaceVisitor& visitor) {
    FileQuestion::sNow.mask = mask;
    const FileBytes f = bytesOf(shape);
    uint32_t at[3];
    for (uint32_t i = 0; i < 3; ++i) {
        at[i] = uint32_t(albw_f32_to_s32(place[i] - f.read<float>(0x14 + 4 * i, 0x0042E9B0)));
        if (at[i] & f.read<uint32_t>(0x20 + 4 * i, 0x0042E9B4))
            return;
    }
    uint32_t shift = f.read<uint32_t>(0x2C, 0x0042EA14);
    uint32_t child = 4 * (albw_lsl(albw_lsr(at[2], shift), f.read<uint32_t>(0x34, 0x0042EA14)) | albw_lsl(albw_lsr(at[1], shift), f.read<uint32_t>(0x30, 0x0042EA14))
                          | albw_lsr(at[0], shift));
    uint64_t cubes = shape.file->offsets[CollisionFile::Cells];
    uint32_t word, still = 0;
    while (((word = f.read<uint32_t>(cubes + child, 0x0042EA64)) & kList) == 0) {
        // The shifts come round again after 256: then the original never ends.
        still = word ? 0 : still + 1;
        if (still > 0x100)   // FIX (A): docs/fixes.md
            originalFaults(0x0042EA64, "a collision file whose cubes lie in themselves: the way down never ends");
        cubes += word;
        --shift;
        child = 4 * ((albw_lsr(at[2], shift) & 1) << 2 | (albw_lsr(at[1], shift) & 1) << 1 | (albw_lsr(at[0], shift) & 1));
    }
    const uint64_t list = cubes + (word & ~kList);
    shape.cube = f.get(list, 4, kAtPlace[wayNow(shape)].first);
    visitList(shape, f, list, visitor, kAtPlace, false);
}

// 0x004317D4
void visitWholeCube(FileShape& shape, uint64_t cubes, uint32_t child, FaceVisitor& visitor, uint32_t deep) {
    checkDepth(deep, 0x004317D4);
    const FileBytes f = bytesOf(shape);
    const uint32_t word = f.read<uint32_t>(cubes + child, 0x004317E8);
    if (word & kList)
        return visitList(shape, f, cubes + (word & ~kList), visitor, kWhole, true);
    for (uint32_t i = 0; i < 8; ++i)
        visitWholeCube(shape, cubes + word, 4 * i, visitor, deep + 1);
}

// 0x0043081C
void visitCubePart(FileShape& shape, uint64_t cubes, uint32_t child, FaceVisitor& visitor, const CubePart& part, uint32_t deep) {
    checkDepth(deep, 0x0043081C);
    visitPart(shape, cubes, child, visitor, part, deep, kPart);
}

// 0x0042EFB0
void visitBox(FileShape& shape, const float low[3], const float high[3], uint32_t mask, FaceVisitor& visitor) {
    FileQuestion::sNow.mask = mask;
    const FileBytes f = bytesOf(shape);
    int32_t from[3], to[3];
    for (uint32_t k = 0; k < 3; ++k) {
        const float start = f.read<float>(0x14 + 4 * k, 0x0042EFD4);
        const auto last = int32_t(~f.read<uint32_t>(0x20 + 4 * k, 0x0042EFE8));
        from[k] = std::max(albw_f32_to_s32(low[k] - start), 0);
        to[k] = std::min(albw_f32_to_s32(high[k] - start + 1.0f), last);
    }
    for (uint32_t k = 0; k < 3; ++k)
        if (from[k] >= to[k])
            return;
    const uint32_t size = f.read<uint32_t>(0x2C, 0x0042F0A8);
    const uint32_t yShift = f.read<uint32_t>(0x30, 0x0042F150), zShift = f.read<uint32_t>(0x34, 0x0042F150);
    // The largest cubes the box begins and ends in, and where in them.
    uint32_t first[3], end[3];
    CubePart ends;
    for (uint32_t k = 0; k < 3; ++k) {
        first[k] = albw_lsr(uint32_t(from[k]), size);
        end[k] = albw_lsr(uint32_t(to[k]), size);
        ends.low[k] = albw_lsl(uint32_t(from[k]), 31 - size);
        ends.high[k] = albw_lsl(uint32_t(to[k]), 31 - size);
    }
    uint32_t cube[3];
    for (cube[0] = first[0]; cube[0] <= end[0]; ++cube[0])
        for (cube[1] = first[1]; cube[1] <= end[1]; ++cube[1])
            for (cube[2] = first[2]; cube[2] <= end[2]; ++cube[2]) {
                CubePart part;
                for (uint32_t k = 0; k < 3; ++k) {
                    part.low[k] = cube[k] == first[k] ? ends.low[k] : 0;
                    part.high[k] = cube[k] == end[k] ? ends.high[k] : 0xFFFFFFFF;
                }
                const uint32_t child = 4 * (albw_lsl(cube[2], zShift) | albw_lsl(cube[1], yShift) | cube[0]);
                visitPart(shape, shape.file->offsets[CollisionFile::Cells], child, visitor, part, 0, kBox);
            }
    shape.touched.clear();
}

void visitGathered(FileShape& shape, uint32_t mask, FaceVisitor& visitor, const GatheredReads& at) {
    FileQuestion::sNow.mask = mask;
    for (uint32_t i = 0;; ++i) {
        if (i == FileShape::kMostNear)   // FIX (A): docs/fixes.md
            originalFaults(at.next, "a list of faces gathered that has no end");
        const uint16_t number = shape.nearFaces[i];
        if (number == 0)
            break;
        if (!shape.file)   // FIX (A): docs/fixes.md
            originalFaults(at.faces, "a shape with no collision file: a face it gathered read through null");
        const uint64_t face = shape.file->offsets[CollisionFile::Faces] + 16 * uint64_t(number);
        const FileBytes f = bytesOf(shape);
        shape.face = f.get(face, 16, at.kind);
        if (isThere(f.read<uint16_t>(face + 0xE, at.kind)))
            visitor.visit(shape);
    }
}

}  // namespace albw
