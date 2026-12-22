// Which actor an entry of a stage file is (docs/stages.md, "How an entry becomes an actor"): its ID's place in one table
// of the game's, then that place's word in another. Both tables are read from the player's code.bin when the program
// starts (game_tables.h, entryIds and entryActors); neither is in the repository.
#ifndef ALBW_GAME_COMMON_ENTRY_ACTOR_H
#define ALBW_GAME_COMMON_ENTRY_ACTOR_H

#include <cstdint>

namespace albw {

// Two of the numbers entryActor gives, by the actors' names (0x00729028, docs/actors.md).
constexpr int32_t kActorObjKinSta = 127;       // the Maiamai (docs/stages.md has the evidence)
constexpr int32_t kActorMojHeartPiece = 173;   // a heart piece lying in a room

// 0x003C79C0: the place of an ID in the table at 0x0069E248, or -1 when it isn't there.
int32_t entryPlace(uint32_t id);

// 0x003C5604: the number of the actor at a place of the table at 0x0070C998. -1, an unknown ID's place, gives 0.
int32_t entryActor(int32_t place);

// 0x00527AC0: an actor the loader makes at once instead of queueing it, when it does not wait for its room: MapFloatRoom,
// MojFloorBreakHera, MapField, MapDungeon, MapBlock, MapFixed and AreaChangeScene.
bool actorMadeAtOnce(uint32_t actor);
// 0x00527B5C: MapVRSimple, MapVRHera and MapVRSky.
bool actorIsMapVR(uint32_t actor);

// 0x003C79C0 and 0x003C5604 as the game's loader calls them for an `Objs` entry (0x0027B010 to 0x0027B038): -1 for a negative ID, which it
// passes over.
int32_t actorOfEntryId(int32_t id);

}  // namespace albw

#endif
