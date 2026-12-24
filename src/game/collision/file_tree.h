// Which faces of a collision file are near a place: the way down its tree of cubes (docs/collision.md, "Down the tree").
#ifndef ALBW_GAME_COLLISION_FILE_TREE_H
#define ALBW_GAME_COLLISION_FILE_TREE_H

#include <cstdint>

namespace albw {

class FileShape;
struct BallQuery;
struct LineQuery;
struct ShapeTransform;

// What is done with each face of the cubes gone through, when they aren't gathered: the shape's `face` is the one (slot +0x00 of what a
// question brings).
class FaceVisitor {
public:
    virtual void visit(FileShape& shape) = 0;

protected:
    ~FaceVisitor() = default;
};

// The question that is asked now, in the file's space (0x007307DC).
struct FileQuestion {
    const LineQuery* line = nullptr;   // +0x00: a line's (line.h), while it is asked
    const BallQuery* ball = nullptr;   // +0x04: a ball's (ball.h), while it is asked
    float place[3] = {};      // +0x08: a ball's
    float radius = 0.0f;      // +0x14
    float from[3] = {};       // +0x18: a line's start
    float to[3] = {};         // +0x24: its end
    float* push = nullptr;    // +0x30: as LineQuery::place, but a box of all the pushes, while it is asked; null when nobody wants it
    const ShapeTransform* transform = nullptr;   // +0x34: how the shape is turned and stretched out of the file's space; null: it isn't
    float depth = 0.0f;       // +0x38: the smallest depth of any file, brought into the file's space
    float way[3] = {};        // +0x48: from the start to the end
    float start[3] = {};      // +0x54: a ball's start
    float m60 = 0.0f;         // +0x60: the largest number there is, as each question begins; nothing that was read of a line's or a ball's asks it
    float length = 0.0f;      // +0x64: how far a ball goes, in the world
    uint32_t mask = 0;        // +0x68: a face whose kind's bit isn't in it isn't there
    uint8_t met = 0;          // +0x6C: a face was met, whatever its listener said of it
    uint8_t answered = 0;     // +0x6D: one was, and its listener took it
    uint8_t gathering = 0;    // +0x6E: the faces near the ball are put in the shape's `nearFaces`, and no visitor is told
    uint8_t enough = 0;       // +0x6F: a visitor wants no more

    static FileQuestion sNow;
};

// 0x00709C38: whether the walls with their fissures are there, or those without.
extern uint8_t gFissures;

// Whether a face of this kind is there for the question's mask, and with the fissures as they are (inlined in all that ask).
bool isThere(uint16_t kind);

// 0x0042E990: the faces of the one cube `place` is in, whatever is in the shape's `touched`; none outside the cubes. Up to a whole unit
// before their first corner still counts as in them.
void visitCubeAt(FileShape& shape, const float place[3], uint32_t mask, FaceVisitor& visitor);

// 0x004317D4: those of a cube and of all it is made of, each face once: one that is in a list of touched faces is left out, and the others
// go into the shape's. `cubes`: where in the file the cube's eight are; `child`: how many bytes past it its own word is.
void visitWholeCube(FileShape& shape, uint64_t cubes, uint32_t child, FaceVisitor& visitor, uint32_t deep = 0);

// The part of a cube a box covers, for each of x, y and z: where in the cube it begins and ends, as a binary fraction whose first bit is
// bit 30. `low` 0: from the cube's start on, all ones: past its end. `high` all ones: to its end, 0: before its start.
struct CubePart {
    uint32_t low[3];
    uint32_t high[3];
};

// 0x0043081C: the same for those of the cube's that the box reaches.
void visitCubePart(FileShape& shape, uint64_t cubes, uint32_t child, FaceVisitor& visitor, const CubePart& part, uint32_t deep = 0);

// 0x0042EFB0: those of all the cubes the box from `low` to `high` reaches, each face once; none when it reaches none, or when its end is
// before its start. `high` counts for a whole unit more. At the end the shape's `touched` is emptied, whatever was in it before; a box that
// reaches no cube leaves it. It isn't emptied at the start: a face that is in it, or in another shape's, is left out. The faces gathered are
// their asker's to begin and to end (0x0042E7F4).
void visitBox(FileShape& shape, const float low[3], const float high[3], uint32_t mask, FaceVisitor& visitor);

// Where a question for the faces gathered before reads what may not be there: the file's faces, a face, the next number of the list.
struct GatheredReads {
    uint32_t faces, kind, next;
};

// Inlined in 0x0042E4CC, 0x00431F44, 0x00433D60 and 0x00434558: the faces gathered before (the shape's `nearFaces`), in their order. That
// there are enough isn't asked.
void visitGathered(FileShape& shape, uint32_t mask, FaceVisitor& visitor, const GatheredReads& at);

}  // namespace albw

#endif
