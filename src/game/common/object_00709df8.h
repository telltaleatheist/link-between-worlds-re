// The object the pointer at 0x00709DF8 points to. 293 places in the code read the pointer; what the object is has not
// been traced. Only the members ported code reads are here.
#ifndef ALBW_GAME_COMMON_OBJECT_00709DF8_H
#define ALBW_GAME_COMMON_OBJECT_00709DF8_H

#include <cstdint>

namespace albw {

// A room as the room music's choice (0x005382AC) reads it: its kind, its number among those of its kind, and +0x08,
// which the dark field's rule (0x0058843C) reads (docs/sound.md, "Room music").
struct Room {
    int8_t kind = 0;      // +0x00
    int32_t number = 0;   // +0x04
    int16_t m08 = 0;      // +0x08
};

struct Object00709DF8 {
    Room room;   // +0x18: the room the game is in

    static Object00709DF8* sInstance;   // 0x00709DF8
};

// 0x004B083C: whether there is one and its +0x18 is 8 or 0x26.
bool object00709DF8Is8Or26();

}  // namespace albw

#endif
