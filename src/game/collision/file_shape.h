// A shape made of a collision file's triangles: a room's walls and floors, a door, a block, a platform (docs/collision.md, "A shape from
// a file").
#ifndef ALBW_GAME_COLLISION_FILE_SHAPE_H
#define ALBW_GAME_COLLISION_FILE_SHAPE_H

#include <cstdint>

#include "game/collision/shape.h"
#include "game/sead/list.h"

namespace albw {

class CollisionFile;
struct BallQuery;
struct LineQuery;

// How a shape is stretched and turned out of its file's own space, and the way back (0xAC bytes on the 3DS).
struct ShapeTransform {
    enum Flag : uint8_t { Stretched = 2, Turned = 4, Changed = 8 };

    explicit ShapeTransform(Shape* shape_) : shape(shape_) {}   // inlined in 0x004EDB28: neither stretched nor turned

    void setPlace(const float place[3]);     // 0x0043625C: the shape's
    // 0x0043610C and 0x00435ED0: unless it is that already, to within 2^-23 in each number; the matrices follow when they are next needed.
    void setStretch(const float by[3]);
    void setTurn(const float by[9]);
    // 0x0043627C, inlined in 0x00435C2C and in all that asks such a shape (0x00433D60, 0x00434558, 0x004342CC, 0x00434418): the matrices made
    // anew when it changed.
    void refresh();
    // 0x00435C2C: the box around a box of the file's space, stretched and turned.
    void turnBox(float boxMin[3], float boxMax[3]);

    Shape* shape;                            // +0x00: whose it is
    float stretch[3] = {1.0f, 1.0f, 1.0f};   // +0x04
    float perStretch = 1.0f;                 // +0x10: 1 over the next: a length brought into the file's space
    float leastStretch = 0.0f;               // +0x14: the least of the three; the original leaves it as the heap was until the first change
    float turn[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};      // +0x18
    float matrix[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};    // +0x3C: stretched, then turned: out of the file's space
    float inverse[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};   // +0x60: into it. As it was while it is neither
    float normals[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};   // +0x84: the inverse's transpose: a face's direction out of it
    uint8_t flags = 0;                       // +0xA8
};

// One that stands still: only its place counts (0x4A4 bytes on the 3DS, vtable 0x006F0E50). Nothing in its table ends it: it goes with
// the heap it is in, and its file stays with the resource manager.
class FileShape : public Shape {
public:
    static constexpr uint32_t k3dsSize = 0x4A4;
    static constexpr uint32_t kMostNear = 0x200;
    FileShape() : Shape(File) {}   // 0x0043227C

    void setFile(CollisionFile* from);   // 0x00431F28
    void updateBox() override;           // 0x004302B8
    // +0x14 (0x0042E4CC): whether the ball meets one of its faces (ball.h). `push`, when not null, is made to hold how far each pushes it out.
    virtual bool ball(float push[6], const BallQuery& query);
    // +0x18 (0x00431F44): whether the line meets one of its faces (line.h). `push`, when not null, is made to hold how far back each takes its end.
    virtual bool line(float push[6], const LineQuery& query);
    // 0x005706B0: the largest ball, by its radius, that is sure to meet only faces of the cube its middle is in: the file's word at +0x38.
    float mostAtPlace() const;

    CollisionFile* file = nullptr;         // +0x58
    const uint8_t* bytes = nullptr;        // +0x5C: the file's own
    uint32_t m60 = 0;                      // +0x60
    uint16_t kind = 0x1F;                  // +0x64: 0x1F: who asks is told each face's own kind, else this one
    uint32_t number = 0;                   // +0x68: its actor's
    uint16_t part = 0;                     // +0x6C: told to a ball that touches it
    const uint8_t* face = nullptr;         // +0x70: the one that is asked now
    const uint8_t* cube = nullptr;         // +0x74: the list of the cube a point was in, cleared before a ball or a line is tried; nothing
                                           // in the collision's code reads it
    sead::ListImpl touched;                // +0x78: the faces looked at, by their nodes (CollisionFile::nodes)
    // The faces gathered near a place, to be asked again (0x0042E7F4), ended by a 0. The original has at +0x48C where such a list is
    // read from, always two bytes before this one's first.
    uint16_t nearFaces[kMostNear] = {};    // +0x88
    // The original leaves these as the heap was until the first gathering. The last is read before it (0x0042E50C and its like) by one who
    // asks for the faces gathered when none were.
    uint16_t* nearEnd = nullptr;           // +0x488
    float nearPlace[3] = {};               // +0x490: the ball they were gathered for
    float nearRadius = 0.0f;               // +0x49C
    uint8_t nearSeveral = 0;               // +0x4A0: gathered for several: whether one lies in the ball isn't asked
};

// One that can be moved, turned and stretched (0x550 bytes, vtable 0x006F0F40).
class MovedFileShape final : public FileShape {
public:
    static constexpr uint32_t k3dsSize = 0x550;
    MovedFileShape() : transform(this) {}   // inlined in 0x004EDB28

    void updateBox() override;   // 0x0043422C
    bool ball(float push[6], const BallQuery& query) override;   // 0x00433D60
    bool line(float push[6], const LineQuery& query) override;   // 0x00434558

    void intoFile(float out[3], const float place[3]);   // 0x004342CC: a place of the world in the file's space
    float lengthIntoFile(float length);                  // 0x00434418: a length, by the way it is stretched least

    ShapeTransform transform;   // +0x4A4
};

}  // namespace albw

#endif
