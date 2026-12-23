// A collision file as a resource (collision_file.h), decompiled by hand.
#include "game/collision/collision_file.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "game/app/resource_root.h"
#include "game/collision/collision_mgr.h"
#include "game/common/not_ported.h"
#include "game/engine/vec_math.h"
#include "game/sead/heap.h"

namespace albw {

CollisionFile::Smallest CollisionFile::sSmallest;

namespace {

// The file's bytes. Its parts' places are the file's own words, so any of them may lie outside it.
struct FileBytes {
    const uint8_t* bytes;
    uint32_t size;

    // `count` bytes at `offset`, which the instruction at `at` reads.
    const uint8_t* get(uint64_t offset, uint32_t count, uint32_t at) const {
        if (!bytes || offset + count > size)   // FIX (A): docs/fixes.md
            originalFaults(at, "a collision file that ends before what is read of it");
        return bytes + offset;
    }
    template <class T>
    T read(uint64_t offset, uint32_t at) const {
        T value;
        std::memcpy(&value, get(offset, sizeof value, at), sizeof value);
        return value;
    }
    void vector(float out[3], uint64_t offset, uint32_t at) const { std::memcpy(out, get(offset, 12, at), 12); }
};

// Another corner of a face: along `way` from the first until the side across from it is reached; the first itself when `way`
// does not lead there.
void otherCorner(float out[3], const float corner[3], const float way[3], const float side[3], float height) {
    const float rate = albw_vfp_mla(albw_vfp_mla(way[0] * side[0], way[1], side[1]), way[2], side[2]);
    std::memcpy(out, corner, 12);
    if (!arm_fcmp(rate, 0.0f).gt())
        return;
    const float length = height / rate;
    for (int32_t i = 0; i < 3; ++i)
        out[i] = albw_vfp_mla(corner[i], way[i], length);
}

void lower(float& least, float value) {
    if (arm_fcmp(least, value).gt())
        least = value;
}

}  // namespace

// 0x004331F4
void CollisionFile::create_(uint8_t* bytes, uint32_t size, sead::Heap* heap) {
    const FileBytes f{bytes, size};
    file = bytes;
    for (uint32_t i = 0; i < 4; ++i)
        offsets[i] = f.read<uint32_t>(4 * i, 0x0043320C + 8 * i);
    const auto count = static_cast<int32_t>((offsets[Cells] - offsets[Faces]) >> 4);
    if (count > 0)
        if (void* const block = sead::allocFromHeap(uint32_t(count) * 8, heap, 4, sizeof(sead::ListNode) * uint32_t(count))) {
            nodes = new (block) sead::ListNode[uint32_t(count)];
            nodeCount = count;
        }
    for (int32_t i = 0; i < 3; ++i) {
        boxMin[i] = FLT_MAX;
        boxMax[i] = -FLT_MAX;
    }
    for (int32_t i = 1; i < nodeCount; ++i) {
        const uint64_t face = offsets[Faces] + 16 * uint64_t(i);
        const auto normalAt = [&](uint32_t n) { return offsets[Normals] + 12 * uint64_t(n); };
        const uint64_t normalPlace = normalAt(f.read<uint16_t>(face + 6, 0x004332E8));
        const uint64_t sidePlace = normalAt(f.read<uint16_t>(face + 8, 0x004332EC));
        const uint64_t lastPlace = normalAt(f.read<uint16_t>(face + 0xC, 0x004332F0));
        const uint64_t corner = offsets[Corners] + 12 * uint64_t(f.read<uint16_t>(face + 4, 0x004332F4));
        const uint64_t side2Place = normalAt(f.read<uint16_t>(face + 0xA, 0x00433334));
        float normal[3], side[3], side2[3], last[3], corners[3][3];
        f.vector(normal, normalPlace, 0x00433308);
        side[0] = f.read<float>(sidePlace, 0x00433314);
        side[1] = f.read<float>(sidePlace + 4, 0x0043331C);
        side[2] = f.read<float>(sidePlace + 8, 0x0043331C);
        f.vector(last, lastPlace, 0x00433328);
        for (uint32_t k = 0; k < 3; ++k)
            corners[0][k] = f.read<float>(corner + 4 * k, 0x00433338 + 4 * k);
        f.vector(side2, side2Place, 0x004333A0);
        const float height = f.read<float>(face, 0x00433370);
        float way[3];
        vec3_cross(way, side, normal);
        otherCorner(corners[1], corners[0], way, last, height);
        vec3_cross(way, normal, side2);
        otherCorner(corners[2], corners[0], way, last, height);
        for (const auto& c : corners)
            for (int32_t k = 0; k < 3; ++k) {
                lower(boxMin[k], c[k]);
                if (!arm_fcmp(boxMax[k], c[k]).gt())
                    boxMax[k] = c[k];
            }
    }
    const float radius = f.read<float>(0x38, 0x0043357C);
    radiusSquared = radius * radius;
    lower(sSmallest.radius, radius);
    lower(sSmallest.depth, f.read<float>(0x10, 0x004335A4));
}

// 0x004331CC
void CollisionFile::letGo() {
    if (!file)   // FIX (A): docs/fixes.md
        originalFaults(0x004331D4, "a collision file with no bytes: its first words written through null");
    for (uint32_t i = 0; i < 4; ++i)
        for (uint32_t b = 0; b < 4; ++b)
            file[4 * i + b] = uint8_t(offsets[i] >> (8 * b));
}

// 0x004A8EB4, 0x004A8D80
CollisionFile* CollisionFile::load(const sead::SafeString& path) {
    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString(path.cstr());
    arg.factory = CollisionMgr::sLoader;
    arg.archiveName = sead::SafeString("World");   // 0x0069476C
    if (!ResourceRoot::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x001E1F8C, "no resource root: its load reads its slot through null");
    return dynamic_cast<CollisionFile*>(ResourceRoot::sInstance->load(arg));   // 0x001E1EDC
}

// 0x00689510
sead::LoadedResource* CollisionFileFactory::newResource_(sead::Heap* heap, int32_t alignment) {
    return game_new_in<CollisionFile>(heap, alignment);
}

}  // namespace albw
