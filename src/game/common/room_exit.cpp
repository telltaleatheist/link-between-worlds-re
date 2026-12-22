// Where a way out of a room leads (room_exit.h).
#include "game/common/room_exit.h"

#include "game/common/stage_file.h"

namespace albw {

// 0x0052138C
bool exitRoom(Room* out, const Placement& exit) {
    const int16_t number = static_cast<int16_t>(exit.arg11);
    if (number == -1)
        return false;
    const int16_t entrance = static_cast<int16_t>(exit.arg0);
    out->kind = static_cast<int8_t>(exit.arg10);
    out->number = number;
    out->m08 = entrance;
    out->m0A = entrance >= 0;
    return out->kind != -1;
}

// 0x0045518C to 0x0045520C
bool mapLeavesOut(const Room& room) {
    if (room.kind == 0) {
        switch (room.number) {
        case 0x21: case 0x25: case 0x26: case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x2C:
            return true;
        default:
            return false;
        }
    }
    if (room.kind == 1)
        return room.number == 0x26;
    return true;
}

// 0x0037282C to 0x0037289C
Room rupeeRushRoom(const Room& now, int32_t m998) {
    const bool back = m998 == 10;
    Room to;
    to.kind = now.kind == 1;
    to.number = back ? 0x16 : now.kind == 1 ? 0x26 : 0x2C;
    to.m08 = back ? 9 : 10;
    to.m0A = 1;
    return to;
}

}  // namespace albw
