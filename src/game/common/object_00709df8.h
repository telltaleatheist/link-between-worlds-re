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

struct Object00709DF8Part14;

// The object at +0x14's +0x138 (what it is has not been traced; its first word leads back to the object that keeps it).
struct Object00709DF8Part138 {
    // 0x0029BD88: the story's flags as the room `room` is shown behind the file select for the save slot at +0x13C of its
    // owner: made up from the slot's own and the game's table (GameTables::fileRooms) into the live ones, with a few of
    // the kind's own flags (+0x11C's); then the slot's StreetPass part given to the StreetPass manager there is.
    // docs/stages.md, "The place behind the file select".
    void giveFlags(const Room& room);

    Object00709DF8Part14* m00 = nullptr;   // +0x00
};

struct Object00709DF8Part14 {
    // 0x0031D8C4 (falling into 0x0031D8CC): +0xF4's leaveState3.
    bool leaveState3();

    Room roomE0;                             // +0xE0: the room shown behind the file select
    Object00709DF8PartF4* mF4 = nullptr;     // +0xF4
    Object00709DF8Part138* m138 = nullptr;   // +0x138
    uint32_t slot13C = 0;                    // +0x13C: the save slot chosen
};

struct Object00709DF8 {
    Object00709DF8Part14* m14 = nullptr;   // +0x14
    Room room;                              // +0x18: the room the game is in
    Room room30;                            // +0x30: the room a dungeon's course sets (0x001BAD4C)
    Room next;                              // +0x48: the room the game goes to (docs/stages.md)
    uint8_t m60 = 0;                        // +0x60: either set, no scene is asked for (0x0014AA1C)
    uint8_t m61 = 0;                        // +0x61
    uint16_t m6A = 0;                       // +0x6A: each actor keeps its low byte (what writes it is not traced)

    static Object00709DF8* sInstance;   // 0x00709DF8
};

// 0x004B083C: whether there is one and its +0x18 is 8 or 0x26.
bool object00709DF8Is8Or26();

}  // namespace albw

#endif
