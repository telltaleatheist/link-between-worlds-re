// The shapes the actors touch things with (docs/stages.md, "Shapes, colliders and who touches whom"). The binary has no
// names for them: these follow what the code does with each.
#ifndef ALBW_GAME_COLLISION_SHAPE_H
#define ALBW_GAME_COLLISION_SHAPE_H

#include <cfloat>
#include <cstdint>

namespace albw {

struct ActorProfile;
struct ActorShape;
struct Placement;

// The base of every shape (0x58 bytes on the 3DS, vtable 0x006F0F64): where it is and the box around it.
class Shape {
public:
    // By the numbers 0x00435714 makes them from; any other makes none. A shape from a file (file_shape.h) is made apart.
    enum Type : int16_t { Point = 1, Plane = 5, Ball = 6, Cylinder = 7, Box = 8, Capsule = 9, File = 12 };

    virtual ~Shape() = default;
    // +0x10: the box around it made anew.
    virtual void updateBox() = 0;

    // 0x004356B4: moved to its place: the place it last came from becomes +0x10, then its box is made anew.
    void update();
    // 0x006824D4: put at `at` and made `size` big, as its type has a size: of a ball and a capsule x is how wide it is, and a capsule goes
    // y along the up of `matrix` both ways. A box is turned as `matrix`; a plane is only turned. Then its update. FIX (A): a plane, a box or
    // a capsule with no matrix.
    void place(const float size[3], const float* matrix, const float at[3]);

    float position[3] = {};    // +0x04
    float from[3] = {};        // +0x10: where it was at the update before
    float last[3] = {};        // +0x1C: where it was at the last
    uint16_t flags = 0;        // +0x28
    uint32_t m2C = 0;          // +0x2C
    uint8_t updated = 0;       // +0x30
    float boxMin[3] = {FLT_MAX, FLT_MAX, FLT_MAX};      // +0x34
    float boxMax[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};   // +0x40
    uint32_t m4C = 0;          // +0x4C
    uint32_t m50 = 0;          // +0x50
    int16_t type;              // +0x54

protected:
    explicit Shape(int16_t type_) : type(type_) {}   // 0x00435B54
};

class PointShape final : public Shape {   // vtable 0x006F0E90
public:
    static constexpr uint32_t k3dsSize = 0x58;
    PointShape() : Shape(Point) {}
    void updateBox() override;   // 0x0043244C
};

class PlaneShape final : public Shape {   // vtable 0x006F0E74
public:
    static constexpr uint32_t k3dsSize = 0x68;
    PlaneShape() : Shape(Plane) {}
    PlaneShape(const float normal_[3], float distance_) : Shape(Plane), normal{normal_[0], normal_[1], normal_[2]}, distance(distance_) {}   // 0x004323A0
    void updateBox() override;   // 0x00432374

    float normal[3] = {1.0f, 0.0f, 0.0f};   // +0x58
    float distance = 0.0f;                  // +0x64
};

class BallShape final : public Shape {   // vtable 0x006F0EAC
public:
    static constexpr uint32_t k3dsSize = 0x5C;
    BallShape() : Shape(Ball) {}
    void updateBox() override;   // 0x00432F48

    float half = 0.0f;   // +0x58
};

// It stands upright however its entry is turned: as wide as size[0] and as high as size[1]. size[2] counts for nothing.
class CylinderShape final : public Shape {   // vtable 0x006F0F20
public:
    static constexpr uint32_t k3dsSize = 0x6C;
    CylinderShape() : Shape(Cylinder) {}   // 0x004336CC
    void updateBox() override;   // 0x00433694

    float size[3] = {};            // +0x58: as the heap had it in the original until it is set
    float m64 = 1.0f, m68 = 1.0f;  // +0x64, +0x68: half of its width and of its height, from its last box on
};

class BoxShape final : public Shape {   // vtable 0x006F0F90
public:
    static constexpr uint32_t k3dsSize = 0x88;
    BoxShape() : Shape(Box) {}
    void updateBox() override;   // 0x004364B0

    float size[3] = {};      // +0x58: as the heap had it in the original until it is set, as the next
    float matrix[9] = {};    // +0x64: 3x3, how it is turned
};

class CapsuleShape final : public Shape {   // vtable 0x006F0ECC
public:
    static constexpr uint32_t k3dsSize = 0x74;
    CapsuleShape() : Shape(Capsule) {}
    void updateBox() override;   // 0x00433020

    float ends[2][3] = {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}};   // +0x58
    float radius = 0.0f;                                           // +0x70
};

// The box around the box from `low` to `high` turned by `matrix`, its eight corners in the order the original has them in (inlined in
// 0x004364B0 and 0x00435C2C).
void boxOfTurned(float boxMin[3], float boxMax[3], const float low[3], const float high[3], const float matrix[9]);

// 0x00435714: a shape of the type, from the current heap; null for no type, or with no room.
Shape* makeShape(int32_t type);

// 0x0054D978: the profile's shape `index` where the entry stands, as big as the entry's scale and turned by its first two
// angles; null when it has none of that number. For an entry of "TYP" 5 or 6 its flags are 0x224.
Shape* makeActorShape(const ActorProfile& profile, const Placement& record, uint32_t index);

// 0x0054D884: the profile's shape `index`; past its four a ball of no size.
const ActorShape& actorShape(const ActorProfile& profile, uint32_t index);

// 0x0054DE54: half of how big the profile's shape `index` is: `way` 0 along x, 1 along y, any other along z; 0 for a shape
// other than a ball, a cylinder or a box.
float halfSize(const ActorProfile& profile, const Placement& record, uint32_t index, int32_t way);

// 0x004D7E0C: the 3x3 of a turn by `x` about the x axis, then by `y` about the y axis. 0x004D8240: the vector of the length
// `length` that such a turn makes of the z axis.
void turnMatrix(float out[9], uint32_t x, uint32_t y);
void turnVector(float out[3], uint32_t x, uint32_t y, float length);

// 0x004D8054: a place moved `length` across the ground, toward `angle`; its height stays.
void moveAlong(float place[3], uint32_t angle, float length);

}  // namespace albw

#endif
