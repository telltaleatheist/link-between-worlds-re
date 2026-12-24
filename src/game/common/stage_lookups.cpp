// What the actors ask of the stage Link is in (stage_lookups.h), decompiled by hand.
#include "game/common/stage_lookups.h"

#include <cfloat>

#include "crt/arm_arith.h"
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

// 0x00581B9C
bool hasRails(const Object0070C8E0* map) {
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x00581B9C, "no object at 0x0070C8E0");
    return map->stage && map->stage->rails.ptrs;
}

// 0x00582250. With no stage the original answers an address near null, which nobody reads: hasRails is asked first.
const StageRails& railsOf(const Object0070C8E0* map) {
    if (!map || !map->stage)   // FIX (A): docs/fixes.md
        originalFaults(0x00582250, "no stage");
    return map->stage->rails;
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

// 0x0053B588. No room holds a NaN.
int32_t roomAt(const Object0070C8E0* map, const float at[3]) {
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x00581D48, "no object at 0x0070C8E0");
    if (!map->stage)
        return -1;
    int32_t found = -1;
    float nearest = FLT_MAX;
    for (int32_t i = 0; i < map->stage->roomCount; ++i) {
        const StageRoom& room = stageRoom(map, i, 0, 0, 0x0053B5D0);
        const auto within = [&](int axis) { return room.boxMin[axis] <= at[axis] && at[axis] <= room.boxMax[axis]; };
        if (!within(0) || !within(1) || !within(2))
            continue;
        const float x = albw_vfp_nmls(at[0] - room.middle[0], room.boxMax[0] - room.boxMin[0], 0.5f);
        const float z = albw_vfp_nmls(at[2] - room.middle[2], room.boxMax[2] - room.boxMin[2], 0.5f);
        const float away = albw_vfp_mla(x * x, z, z);
        if (albw_fcmp_gt(nearest, away)) {
            nearest = away;
            found = i;
        }
    }
    return found;
}

}  // namespace albw
