// The object the pointer at 0x00709DF8 points to. 293 places in the code read the pointer; what the object is has not
// been traced. Only the members ported code reads are here.
#ifndef ALBW_GAME_COMMON_OBJECT_00709DF8_H
#define ALBW_GAME_COMMON_OBJECT_00709DF8_H

#include <cstdint>

namespace albw {

struct Object00709DF8 {
    int8_t m18 = 0;   // +0x18: the room's kind, as docs/sound.md reads it ("The choice")

    static Object00709DF8* sInstance;   // 0x00709DF8
};

// 0x004B083C: whether there is one and its +0x18 is 8 or 0x26.
bool object00709DF8Is8Or26();

}  // namespace albw

#endif
