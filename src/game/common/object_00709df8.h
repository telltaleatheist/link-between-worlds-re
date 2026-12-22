// The object the pointer at 0x00709DF8 points to. 293 places in the code read the pointer; what the object is has not
// been traced. Only the members ported code reads are here.
#ifndef ALBW_GAME_COMMON_OBJECT_00709DF8_H
#define ALBW_GAME_COMMON_OBJECT_00709DF8_H

#include <cstdint>

#include "game/common/state_mgr.h"

namespace albw {

// A room as the room music's choice (0x005382AC) reads it: its kind, its number among those of its kind, and +0x08,
// which the dark field's rule (0x0058843C) reads (docs/sound.md, "Room music").
struct Room {
    int8_t kind = 0;      // +0x00
    int32_t number = 0;   // +0x04
    int16_t m08 = 0;      // +0x08
    uint8_t m0A = 0;      // +0x0A: 1 in the room 0x001BAD4C gives a dungeon (what reads it is not checked)
};

// The object at +0x14's +0xF4 (0x0031D8CC asks for it while the staff credits play; what it is has not been traced).
// Its state machine's handlers are its class's, which is not ported: whoever makes one gives its machine the tables.
class Object00709DF8PartF4 {
public:
    // 0x0031D8CC: in state 3 with +0x169 set, changed to state 4 and true; otherwise false.
    bool leaveState3();

    StateMgr<Object00709DF8PartF4> state;   // +0x10
    uint8_t m169 = 0;                       // +0x169
};

struct Object00709DF8Part14 {
    // 0x0031D8C4 (falling into 0x0031D8CC): +0xF4's leaveState3.
    bool leaveState3();

    Object00709DF8PartF4* mF4 = nullptr;   // +0xF4
};

struct Object00709DF8 {
    Object00709DF8Part14* m14 = nullptr;   // +0x14
    Room room;                              // +0x18: the room the game is in
    Room room30;                            // +0x30: the room a dungeon's course sets (0x001BAD4C)
    uint8_t m60 = 0;                        // +0x60: either set, no scene is asked for (0x0014AA1C)
    uint8_t m61 = 0;                        // +0x61

    static Object00709DF8* sInstance;   // 0x00709DF8
};

// 0x004B083C: whether there is one and its +0x18 is 8 or 0x26.
bool object00709DF8Is8Or26();

}  // namespace albw

#endif
