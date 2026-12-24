// What the collision makes ready for those who go flat along walls (docs/collision.md, "Flat on a wall"): the triangles of the shapes
// that can be walked on, the memory the walls near someone flat are put together in, and the first numbers of their corners.
#ifndef ALBW_GAME_COLLISION_WALL_SHAPES_H
#define ALBW_GAME_COLLISION_WALL_SHAPES_H

#include <cstdint>

#include "game/sead/list.h"
#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"

namespace albw {

class FileShape;
struct ShapeTransform;

// A face with its sides' planes, 0x68 bytes on the 3DS (0x004355D4): what is said of a face of a collision file too.
struct WallTriangle {
    const uint8_t* file = nullptr;   // +0x00: with the next four, a file's face as the file has it (FileFace); of a plain shape's, nothing
    const uint8_t* face = nullptr;   // +0x04
    uint32_t number = 0;             // +0x08
    float fileCorner[3] = {};        // +0x0C
    float fileDepth = 1.0f;          // +0x18
    float corner[3] = {};    // +0x1C: the first
    float normal[3] = {};    // +0x28
    float sides[3][3] = {};  // +0x34: across the side of the third corner, of the second, and the one between those
    float depth = 0.0f;      // +0x58: how far behind it still counts
    float depthSquared = 0.0f;   // +0x5C
    float height = 0.0f;     // +0x60: from the first corner to the side across from it
    uint16_t kind = 0x1F;    // +0x64

    // 0x00434E18: made from its three corners and its normal. Those of a shape are as deep as the thinnest of the files read so far.
    void make(const float corners[3][3], const float normal_[3]);
    // 0x00434F68: the shape's `face`, brought out of the file's space; `transform`: how it is turned and stretched, null when it can't be. Its
    // matrices are taken as they are, not made anew when it changed since. How deep the face is isn't stretched with it.
    void take(const FileShape& shape, const ShapeTransform* transform);
    // 0x004352FC: `from`, a plain shape's, turned and stretched as `transform` says (null: as it is) and put at `place`. What a file's face
    // would have, up to `fileDepth`, stays as it was.
    void put(const WallTriangle& from, const ShapeTransform* transform, const float place[3]);
};

// A wall near someone flat (0x80 bytes on the 3DS): its place in a list of the memory at 0x00709C78 lasts until that is emptied.
struct NearWall {
    static constexpr uint32_t k3dsSize = 0x80;
    NearWall() = default;
    NearWall(const NearWall&) = delete;
    NearWall& operator=(const NearWall&) = delete;

    uint32_t number = 0;     // +0x00: whose it is: the actor's number
    uint32_t layer = 0;      // +0x04: of its collider
    WallTriangle triangle;   // +0x08; its `number`: which face of its file, or which of the triangles that stand for a plain shape
    // +0x70 and +0x78: in the two lists of PlayerContacts, which 0x00649E18 and 0x0064B4A0 take it out of
    sead::TListNode<NearWall> nodes[2] = {sead::TListNode<NearWall>{this}, sead::TListNode<NearWall>{this}};
};

// The triangles of a shape, by its type (Shape::Type).
struct WallShape {
    int32_t count = 0;                       // +0x00
    const WallTriangle* triangles = nullptr;   // +0x04
};

constexpr int32_t kWallShapes = 13;
extern WallShape gWallShapes[kWallShapes];   // 0x00734884
// 0x00435920: a plane's two triangles, 1000 each way, and the twelve of a box 1 by 1 by 1, which stand for a turned one and a capsule
// too; each once.
void makeWallShapes();

// 0x00733E3C: each corner its own number, what 0x0043285C starts from before it makes one of those that lie together.
extern int32_t gWallCorners[0x100];
void numberWallCorners();   // 0x0043283C

// The memory at 0x00709C78, 0x14858 bytes: the walls near someone flat, those he can go along and all others, which player/flat_walls.h
// gathers, and 0x100 faces, which 0x001EA96C fills (not ported). Each who has them gathered empties it when he is done.
class WallMemory {
public:
    static constexpr uint32_t k3dsSize = 0x14858;
    static constexpr int32_t kMost = 0x100;

    static WallMemory* sInstance;   // 0x00709C78
    static void create();           // 0x001E8E70: from the current heap, each time anew

    using Thing = NearWall;
    struct FaceSide {   // 0x4C bytes
        uint8_t bytes[0x48] = {};
        uint32_t m48 = 0;   // +0x48
    };
    struct Face {   // 0x148 bytes, 0x00436444
        WallTriangle triangle;          // +0x00
        uint8_t m68[0x3C] = {};         // +0x68
        int32_t sideCount = 0;          // +0xA4
        int32_t mostSides = 2;          // +0xA8
        FaceSide* sides = ownSides;     // +0xAC
        FaceSide ownSides[2];           // +0xB0
    };

    sead::ObjArray<Thing> things[2];    // +0x00: walls he can go along; +0x14: what is in the way
    int32_t faceCount = 0;              // +0x28
    int32_t mostFaces = kMost;          // +0x2C
    Face* faces = ownFaces;             // +0x30
    Face ownFaces[kMost];               // +0x34
    uint32_t m14834[9] = {};            // +0x14834
};

}  // namespace albw

#endif
