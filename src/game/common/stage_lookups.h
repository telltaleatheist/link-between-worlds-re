// What the actors ask of the stage Link is in (stage_object.h).
#ifndef ALBW_GAME_COMMON_STAGE_LOOKUPS_H
#define ALBW_GAME_COMMON_STAGE_LOOKUPS_H

#include <cstdint>

namespace albw {

struct Object0070C8E0;
struct StageEntrance;
struct StageRoom;
class StageRails;

// 0x00581C9C: whether what is in the room `room` is to be seen: it is the room Link is in, one of the same number or with the
// same "ARG" 1, or one that has left its state Sleep. True for a number below 0 and in a stage with no rooms; false with no
// stage.
bool roomShown(const Object0070C8E0* map, int32_t room);

// 0x00581F54 (0x0053B6B0): the entrance whose "UNQ" is `unique` copied to `out`; false, `out` left alone, when none is, or
// with no stage or no `out`.
bool findEntrance(const Object0070C8E0* map, StageEntrance* out, int32_t unique);

// 0x00581D48, a tail call of 0x0053B588: which of the stage's rooms `at` is in, -1 for none or with no stage. In several, the
// one whose corner at the greatest x and z is the nearest across the ground.
int32_t roomAt(const Object0070C8E0* map, const float at[3]);

// 0x00581B9C: whether the stage has rails; 0x00582250: they. False with no stage.
bool hasRails(const Object0070C8E0* map);
const StageRails& railsOf(const Object0070C8E0* map);

// The stage's room `room`, below 0 the one Link is in. The original reads through null with no map (`atMap`) or no stage
// (`atStage`), and past the stage's 64 rooms, or before them, whatever lies there (`atRoom`).
StageRoom& stageRoom(const Object0070C8E0* map, int32_t room, uint32_t atMap, uint32_t atStage, uint32_t atRoom);

}  // namespace albw

#endif
