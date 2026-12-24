// One face of a collision file, as who asks it takes it out of the file (docs/collision.md, "The files").
#ifndef ALBW_GAME_COLLISION_FILE_FACE_H
#define ALBW_GAME_COLLISION_FILE_FACE_H

#include <cstdint>

#include "game/collision/file_bytes.h"

namespace albw {

class FileShape;
struct LineAnswer;

struct FileFace {
    // The places in a face's 16 bytes of the numbers of its four directions.
    enum Way : uint32_t { Normal = 6, FirstSide = 8, SecondSide = 0xA, ThirdSide = 0xC };

    explicit FileFace(const FileShape& shape);   // 0x00433ABC: the shape's `face`

    uint16_t half(uint32_t field) const;                       // of the 16 bytes
    float height() const;                                      // how far the third side is from the corner
    void way(float out[3], Way which, uint32_t at) const;      // read by the instruction at `at`

    FileBytes file;            // +0x00: the original's is where the file's bytes are
    const uint8_t* face;       // +0x04
    uint32_t number;           // +0x08: counted from 1
    float corner[3];           // +0x0C
    float depth;               // +0x18: how far behind it still counts

private:
    uint32_t normals;
};

// What a listener is told of a face met at `place` of the file's space, brought out of it; `push`: how far along its normal a ball is
// pushed out, 0 for a line. Inlined in 0x0043033C, 0x0068156C and 0x00681D10; `at`: where they read the normal.
LineAnswer answerFor(const FileShape& shape, const FileFace& face, const float place[3], float push, uint32_t at);

}  // namespace albw

#endif
