// Where a way out of a room leads, and which rooms the menu's map leaves out (docs/map.md, "What lies in a cave or a
// house").
#ifndef ALBW_GAME_COMMON_ROOM_EXIT_H
#define ALBW_GAME_COMMON_ROOM_EXIT_H

#include <cstdint>

#include "game/common/object_00709df8.h"

namespace albw {

struct Placement;

// Three of the numbers entryActor gives, by the actors' names (0x00729028, docs/actors.md).
constexpr int32_t kActorAreaChangeScene = 359;      // a door, a cave's mouth, a field's edge
constexpr int32_t kActorNpcGameGiriGiri = 476;      // the Rupee Rush man of Hyrule
constexpr int32_t kActorNpcGameGiriGiriUra = 477;   // and of Lorule

// 0x0052138C: the room an exit leads to, with the entrance Link comes in by (+0x08; +0x0A is 0 when that is below 0).
// False when it leads nowhere: its number is -1, and `out` is left alone, or its kind is.
bool exitRoom(Room* out, const Placement& exit);

// 0x0045518C to 0x0045520C, in the step of the map's mark of Link: whether the mark stays where it was while Link is in
// the room. So it does in every kind of room but the two worlds' own, and in nine rooms of those.
bool mapLeavesOut(const Room& room);

// 0x0037282C to 0x0037289C: the room the Rupee Rush man sends Link to from the room `now`: the game's own copy of the
// field, or back from it when his +0x998 is 10.
Room rupeeRushRoom(const Room& now, int32_t m998);

}  // namespace albw

#endif
