// What the actors ask of the stage Link is in (stage_lookups.h), decompiled by hand.
#include "game/common/stage_lookups.h"

#include "game/common/not_ported.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"

namespace albw {

StageRoom& stageRoom(const Object0070C8E0* map, int32_t room, uint32_t atMap, uint32_t atStage, uint32_t atRoom) {
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(atMap, "no object at 0x0070C8E0");
    if (!map->stage)   // FIX (A): docs/fixes.md
        originalFaults(atStage, "no stage");
    if (room < 0)
        room = map->stage->room;
    if (room < 0 || room >= StageObject::kRooms)   // FIX (A): docs/fixes.md
        originalFaults(atRoom, "a room outside the stage's 64");
    return map->stage->rooms[room];
}

// 0x00581C9C
bool roomShown(const Object0070C8E0* map, int32_t room) {
    if (room < 0)
        return true;
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x00581CA4, "no object at 0x0070C8E0");
    if (!map->stage)
        return false;
    if (map->stage->roomCount == 0)
        return true;
    if (map->stage->room < 0)   // FIX (A): docs/fixes.md
        originalFaults(0x00581CFC, "Link in no room: its number read through null");
    const StageRoom& here = stageRoom(map, -1, 0, 0, 0x00581CFC);
    const StageRoom& there = stageRoom(map, room, 0, 0, 0x00581D00);
    return here.number == there.number || int16_t(here.entry.arg1) == int16_t(there.entry.arg1) || there.state.current >= 1;
}

// 0x00581F54
bool findEntrance(const Object0070C8E0* map, StageEntrance* out, int32_t unique) {
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x00581F54, "no object at 0x0070C8E0");
    if (!map->stage || !out)
        return false;
    for (const StageEntrance& entrance : map->stage->entrances)   // 0x0053B6B0
        if (entrance.unique == unique) {
            *out = entrance;
            return true;
        }
    return false;
}

}  // namespace albw
