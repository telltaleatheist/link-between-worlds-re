// A collision file (.kcl) as a resource, and what makes one (docs/collision.md, "A collision file"). What reads its faces is not
// ported.
#ifndef ALBW_GAME_COLLISION_COLLISION_FILE_H
#define ALBW_GAME_COLLISION_COLLISION_FILE_H

#include <cfloat>
#include <cstdint>

#include "game/sead/list.h"
#include "game/sead/resource_mgr.h"

namespace albw {

// 0xEC bytes on the 3DS, vtable 0x006F0EF4 (0x004335D4).
class CollisionFile : public sead::NamedResource {
public:
    static constexpr uint32_t k3dsSize = 0xEC;

    // The parts a file has, in the order their places stand at its start.
    enum Part : uint32_t { Corners, Normals, Faces, Cells };

    // 0x004331F4: a node for each face from `heap` (with no room, none, and no box), and the box around the faces. FIX (A): a file
    // that ends before what is read of it stops (docs/fixes.md).
    void create_(uint8_t* bytes, uint32_t size, sead::Heap* heap) override;
    void letGo() override;   // 0x004331CC: the file's first four words as they were read

    // 0x004A8EB4 (and 0x004A8D80, with what it asks for): the file at `path` through the collision's own loader, from the newest of the
    // boot archives 4 to 0 that has it; the one there is when it was read before. Null when there is none, or when what was read is
    // no collision file.
    static CollisionFile* load(const sead::SafeString& path);

    uint8_t* file = nullptr;             // +0xB4
    uint32_t offsets[4] = {};            // +0xB8: where its four parts are: 0x004331F4 makes addresses of the file's own
    int32_t nodeCount = 0;               // +0xC8: the faces, and one: they are counted from 1
    sead::ListNode* nodes = nullptr;     // +0xCC: each face's place in the list of those that were touched
    float boxMin[3] = {FLT_MAX, FLT_MAX, FLT_MAX};      // +0xD0
    float boxMax[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};   // +0xDC
    float radiusSquared = 0.0f;          // +0xE8: of the largest ball that is tried in one step (the file's +0x38)

    // 0x00709CC8, set by the static initializer 0x005DE4A8: the least of any file read since the program began.
    struct Smallest {
        float radius = FLT_MAX;   // +0x00: a file's +0x38
        float depth = FLT_MAX;    // +0x04: a file's +0x10, how far behind a face still counts
    };
    static Smallest sSmallest;
};

// The factory of ".kcl" files (vtable 0x006F6F34, 0x4C bytes; its destructor 0x00689540 is 0x004929B8's).
class CollisionFileFactory final : public sead::ResourceFactory {
public:
    explicit CollisionFileFactory(uint32_t address3ds) : ResourceFactory(address3ds) {}
    sead::LoadedResource* newResource_(sead::Heap* heap, int32_t alignment) override;   // 0x00689510
};

}  // namespace albw

#endif
