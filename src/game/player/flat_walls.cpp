// The walls near someone flat (flat_walls.h), decompiled by hand.
#include "game/player/flat_walls.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/file_shape.h"
#include "game/collision/file_tree.h"
#include "game/collision/near_faces.h"
#include "game/collision/shape.h"
#include "game/collision/wall_shapes.h"
#include "game/common/not_ported.h"
#include "game/engine/camera_math.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"

namespace albw {
namespace player {

namespace {

constexpr float kUp[3] = {0.0f, 1.0f, 0.0f};     // sead's Vector3f::ey (0x007A923C)
constexpr uint32_t kFaces = 0x1F, kLists = 0xF;   // the kinds and the lists of colliders he asks for

float along(const float a[3], const float b[3]) { return albw_vfp_mla(albw_vfp_mla(a[0] * b[0], a[1], b[1]), a[2], b[2]); }

void grow(float low[3], const float by[3]) { grow_bounds(reinterpret_cast<uint8_t*>(low), reinterpret_cast<const uint8_t*>(by)); }

// Whether the middle of where he looks is within reach of the triangle: of its three sides, the sharp corners they make included, and in front of it or behind.
bool inReach(const PlayerContacts& contacts, const WallTriangle& wall) {
    const float reach = contacts.mA0;
    float from[3];
    vec3_sub(from, contacts.m94, wall.corner);
    if (arm_fcmp(along(from, wall.sides[0]), reach).gt() || arm_fcmp(along(from, wall.sides[1]), reach).gt()
        || arm_fcmp(along(from, wall.sides[2]), wall.height + reach).gt())
        return false;
    const float behind = -along(from, wall.normal);
    return !arm_fcmp(behind, -reach).lo() && !arm_fcmp(behind, reach).gt() && albw_f32_bits(behind) != 0xFF7FFFFFu;   // the lowest number there is
}

// The compares are of the bits, so a number that does not compare is above every other, or below when it is a negative one.
bool isWall(const WallTriangle& wall) {
    if ((1u << (wall.kind & 0x1F) & 9) == 0)
        return false;
    const uint32_t up = albw_f32_bits(along(wall.normal, kUp));
    return int32_t(up) < 0x3F34FDF4 && up < 0xBE99999Au;   // from -0.3 to 0.707
}

bool isFlat(const WallTriangle& wall) {
    const float up = wall.normal[1];
    return int32_t(albw_f32_bits(arm_fcmp(up, 0.0f).gt() ? up : -up)) > 0x3F7FFFEF;   // 0.999999
}

// The second half of 0x001E98DC and of 0x001E9E40: `lost`: where a wall there is no room for is written through null; `noCollider`: where the
// collider that is asked is read. FIX (A): docs/fixes.md
void add(PlayerContacts& contacts, const WallTriangle& wall, uint32_t number, uint32_t lost, uint32_t noCollider) {
    if (!inReach(contacts, wall))
        return;
    const uint32_t kind = wall.kind & 0x1F;
    if (kind == 4 && ((wall.kind & 0x7E0) == 0x260 || contacts.m3DC3))
        return;
    const bool goesAlong = isWall(wall);
    const Collider* const asked = CollisionMgr::sAsked;
    if (!asked)
        originalFaults(noCollider, "no collider is asked: its list read through null");
    const uint32_t layer = asked->layer;
    if (!goesAlong) {
        if (layer != 0 && layer != 2 && isFlat(wall))
            return;
        if (contacts.walls[1]->ptrNum >= contacts.walls[1]->ptrNumMax)
            return;
    }
    NearWall* const made = contacts.walls[goesAlong ? 0 : 1]->emplaceBack();
    if (!made)
        originalFaults(lost, "no room for another wall he can go along: written through null");
    made->triangle = wall;
    made->layer = layer;
    made->number = number;
    if (!contacts.on && goesAlong && number == contacts.m3BA4 && wall.number == uint32_t(contacts.m3BA8))
        contacts.on = made;
}

struct Gatherer final : FaceVisitor, ShapeVisitor {   // vtables 0x006F7AE8 and 0x006F7C44, two objects
    explicit Gatherer(PlayerContacts& to) : contacts(to) {}
    void visit(FileShape& shape) override { addFace(contacts, shape); }
    void visit(const Shape& shape, uint32_t number) override { addShape(contacts, shape, number); }
    PlayerContacts& contacts;
};

// How the triangles that stand for a plain shape are stretched and turned, and where they are put; false when it has none, or none he can go along.
bool placed(const Shape& shape, ShapeTransform& transform, float place[3]) {
    const bool walls = (shape.flags & 0x1F) == 4;
    std::memcpy(place, shape.position, sizeof(float) * 3);
    switch (shape.type) {
    case Shape::Box: {
        const auto& box = static_cast<const BoxShape&>(shape);
        transform.setStretch(box.size);
        transform.setTurn(box.matrix);
        return true;
    }
    case Shape::Cylinder:
        if (walls)
            transform.setStretch(static_cast<const CylinderShape&>(shape).size);
        return walls;
    case Shape::Capsule: {
        if (!walls)
            return false;
        const auto& capsule = static_cast<const CapsuleShape&>(shape);
        vec3_add(place, capsule.ends[0], capsule.ends[1]);
        vec3_scale(place, place, 0.5f);
        float between[3], way[3] = {}, turn[4];   // FIX (A): docs/fixes.md: with no length, `way` is what the stack held
        vec3_sub(between, capsule.ends[1], capsule.ends[0]);
        const float length = normalize_vector_into(reinterpret_cast<uint8_t*>(way), reinterpret_cast<const uint8_t*>(between));   // 0x0068906C
        float matrix[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};
        if (quat_between(turn, kUp, way))
            quat_to_mtx33(matrix, turn);
        transform.setTurn(matrix);
        const float wide = capsule.radius * 2.0f;
        const float stretch[3] = {wide, capsule.radius + length, wide};
        transform.setStretch(stretch);
        return true;
    }
    case Shape::Plane: {
        const auto& plane = static_cast<const PlaneShape&>(shape);
        vec3_scale(place, plane.normal, plane.distance);
        float out[3], over[3] = {0.0f, 1.0f, 0.0f}, side[3] = {1.0f, 0.0f, 0.0f};
        std::memcpy(out, plane.normal, sizeof out);
        vec3_normalize(out);
        vec3_cross(over, out, side);
        vec3_normalize(over);
        vec3_cross(side, over, out);
        const float matrix[9] = {side[0], over[0], out[0], side[1], over[1], out[1], side[2], over[2], out[2]};
        transform.setTurn(matrix);
        return true;
    }
    default: return false;
    }
}

}  // namespace

FlatWallParts gFlatWallParts = {
    [](PlayerContacts&, FlatWay&, const FlatQuestion&) -> int32_t { notPorted(0x00649E18); },
    [](PlayerContacts&, FlatWay&, const FlatQuestion&) -> int32_t { notPorted(0x0064B4A0); },
};

// 0x001E98DC
void addFace(PlayerContacts& contacts, FileShape& shape) {
    if (contacts.without && contacts.without->holds(shape.number))
        return;
    const auto* const moved = dynamic_cast<const MovedFileShape*>(&shape);
    WallTriangle wall;
    wall.take(shape, moved ? &moved->transform : nullptr);
    if ((shape.kind & 0x1F) != 0x1F)
        wall.kind = shape.kind;
    add(contacts, wall, shape.number, 0x001E9CF0, 0x001E9B7C);
}

// 0x001E9E40
void addShape(PlayerContacts& contacts, const Shape& shape, uint32_t number) {
    if (contacts.without && contacts.without->holds(number))
        return;
    ShapeTransform transform(nullptr);
    float place[3];
    if (!placed(shape, transform, place))
        return;
    transform.refresh();
    const WallShape& stands = gWallShapes[shape.type];
    WallTriangle wall;   // FIX (A): docs/fixes.md: the original leaves fileCorner as the stack had it
    for (int32_t i = 0; i < stands.count; ++i) {
        wall.put(stands.triangles[i], &transform, place);
        wall.number = uint32_t(i);
        wall.kind = shape.flags;
        add(contacts, wall, number, 0x001EA514, 0x001EA43C);
    }
}

// 0x001E9098
bool flatAhead(PlayerContacts& contacts, float out[3], int32_t corner, float far) {
    if (contacts.m3BAE == 0 || !contacts.on)
        return false;
    if (corner) {
        std::memcpy(out, arm_fcmp(far, 0.0f).le() ? contacts.m3B94 : contacts.m3B88, sizeof contacts.m3B88);
        return true;
    }
    const uint32_t number = contacts.on->number, face = contacts.on->triangle.number;   // its place in the memory is given back now
    WallMemory* const memory = WallMemory::sInstance;
    if (!memory)   // FIX (A): docs/fixes.md
        originalFaults(0x001E9154, "no memory for the walls: read through null");
    for (auto& walls : memory->things)
        walls.clear();
    memory->faceCount = 0;
    for (sead::OffsetList& list : contacts.lists08)
        list.clear();

    // Where he looks: from where he is, `far` ahead and as far to both sides of the wall
    for (int i = 0; i < 3; ++i) {
        contacts.m7C[i] = FLT_MAX;
        contacts.m88[i] = -FLT_MAX;
    }
    float to[3];
    vec3_scale(to, contacts.m48, far);
    grow(contacts.m7C, to);
    vec3_scale(to, contacts.m60, far);
    grow(contacts.m7C, to);
    const float in[3] = {-contacts.m60[0], -contacts.m60[1], -contacts.m60[2]};
    vec3_scale(to, in, far);
    grow(contacts.m7C, to);
    vec3_add(contacts.m7C, contacts.m7C, contacts.m30);
    vec3_add(contacts.m88, contacts.m88, contacts.m30);
    float middle[3];
    vec3_add(middle, contacts.m7C, contacts.m88);
    vec3_scale(middle, middle, 0.5f);
    std::memcpy(contacts.m94, middle, sizeof middle);
    const float wide = (contacts.m88[0] - contacts.m7C[0]) * 0.5f, deep = (contacts.m88[2] - contacts.m7C[2]) * 0.5f;
    contacts.mA0 = arm_fcmp(wide, deep).le() ? deep : wide;

    contacts.walls[0] = &memory->things[0];
    contacts.walls[1] = &memory->things[1];
    Gatherer gatherer(contacts);
    facesNear(CollisionMgr::sInstance, middle, gatherer, kFaces, contacts.mA0, contacts.mA0, kLists, false);
    shapesNear(CollisionMgr::sInstance, middle, gatherer, kFaces, contacts.mA0, kLists);

    sead::ObjArray<NearWall>& walls = *contacts.walls[0];
    NearWall* on = nullptr;
    for (int32_t i = 0; i < walls.ptrNum && !on; ++i)
        if (walls.at(i)->number == number && walls.at(i)->triangle.number == face)
            on = walls.at(i);
    if (!on)
        return false;

    const bool ahead = arm_fcmp(far, 0.0f).gt();
    FlatWay::Stretches stretches;
    FlatWay way;
    way.stretches = &stretches;
    FlatQuestion question;
    question.on = on;
    std::memcpy(question.place, contacts.m30, sizeof question.place);
    for (int i = 0; i < 3; ++i)
        question.along[i] = ahead ? contacts.m48[i] : -contacts.m48[i];
    std::memcpy(question.normal, on->triangle.normal, sizeof question.normal);
    question.up = kUp;
    question.length = arm_fcmp(far, 0.0f).le() ? -far : far;
    question.walls = &contacts.lists08[0];
    for (sead::OffsetList& list : contacts.lists08)
        list.clear();
    for (int32_t i = 0; i < walls.ptrNum; ++i)
        for (int k = 0; k < 2; ++k)
            contacts.lists08[k].pushBack(&walls.at(i)->nodes[k]);
    (ahead ? gFlatWallParts.along : gFlatWallParts.back)(contacts, way, question);
    if (stretches.count == 0)
        return false;

    // Each wall counts for as much as the stretch on it is long
    float whole = 0.0f;
    for (int32_t i = 0; i < stretches.count; ++i)
        whole = stretches.data[i].length + whole;
    out[0] = out[1] = out[2] = 0.0f;
    const float per = 1.0f / whole;
    for (int32_t i = 0; i < stretches.count; ++i) {
        float part[3];
        vec3_scale(part, stretches.data[i].normal, stretches.data[i].length);
        vec3_scale(part, part, per);
        vec3_add(out, out, part);
    }
    return int32_t(albw_f32_bits(vec3_normalize(out))) >= 0x3A83126F;   // 0.001
}

}  // namespace player
}  // namespace albw
