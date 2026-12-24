// The faces near a place, handed over one by one to whoever asks, whatever collider they are of (docs/collision.md, "Faces near a place").
#ifndef ALBW_GAME_COLLISION_NEAR_FACES_H
#define ALBW_GAME_COLLISION_NEAR_FACES_H

#include <cstdint>

#include "game/collision/collision_mgr.h"

namespace albw {

class Collider;
class FaceVisitor;
class FileShape;
class Shape;
struct WallTriangle;

// The original's own, once made (0x00734498): one who asks for faces within another's asking writes over them.
extern CollisionMgr::CellLists gPlaceCells;

// 0x004AAD4C: the visitor told of the faces about `place` of each collider in the lists `layers` has a bit for, from 0 up to 5: of the squares
// that a box about the place, `radius` to each side, reaches in the room Link is in, then of the rooms that are asked. `mask`: a face whose kind's bit
// isn't in it isn't there. `gathered`: only those each shape has gathered. Nothing the visitor does ends the asking of colliders.
void facesNear(CollisionMgr* mgr, const float place[3], FaceVisitor& visitor, uint32_t mask, float reach, float radius, uint32_t layers, bool gathered);

// 0x004A9178: those of one collider, when it is on and the box of its shape from a file meets the one about the place, `radius` to each side. They
// are those of the one cube the place is in, when the file's cubes are made for more than `reach`, else of all the cubes that a box reaches,
// `reach` to each side; that box has no height. `reach` is brought into the file's space for the choice alone, not for the box.
void facesOfCollider(Collider& collider, const float place[3], FaceVisitor& visitor, uint32_t mask, float reach, float radius, bool gathered);

// 0x0042E8C8: those the shape gathered, as a question of its own. Whether the visitor said that it took one (FileQuestion::answered).
bool facesGathered(FileShape& shape, FaceVisitor& visitor, uint32_t mask);

// 0x004A9B88: the face a visitor is told of now, or was last told of while its collider is asked, brought into the world; false when there is
// none, and then `out` stays as it is.
bool askedFace(WallTriangle& out);

// Who is told of the plain shapes near a place, and whose each is.
class ShapeVisitor {
public:
    virtual void visit(const Shape& shape, uint32_t number) = 0;

protected:
    ~ShapeVisitor() = default;
};

// 0x004AAF44: the visitor told of each plain shape that a ball of `radius` about `place` touches (shapesTouch), of the same lists in the same order
// as facesNear's. Its collider is the one that is asked meanwhile (CollisionMgr::sAsked).
void shapesNear(CollisionMgr* mgr, const float place[3], ShapeVisitor& visitor, uint32_t mask, float radius, uint32_t layers);

extern CollisionMgr::CellLists gShapeCells;   // 0x00734634: as gPlaceCells, for shapesNear

}  // namespace albw

#endif
