// The queue of the actors to be made, of the object at 0x00706E20 (actors.h). docs/stages.md, "What is in a room now".
#include "game/actor/actor_profile.h"
#include "game/common/actors.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/stage_file.h"

namespace albw {

// 0x004C43E0
void Object00706E20::queueRecord(Object00706E20* actors, const Placement& record) {
    ActorProfile* const profile = record.profile;
    if (!profile)   // FIX (A): docs/fixes.md
        originalFaults(0x004C43F0, "a record with no profile: its actor's number read through null");
    const uint32_t files = profile->id < kActorIds ? gameTables().actorModelCounts[profile->id] : 0;   // 0x002E01AC
    for (uint32_t i = 0; i < files; ++i)
        if (!profile->models[i]) {
            loadActorModels(*profile, false, nullptr);
            break;
        }
    if (!actors)   // FIX (A): docs/fixes.md
        originalFaults(0x004C4420, "no object at 0x00706E20: its queue read through null");
    if (actors->queueCount >= actors->queueRoom)
        return;
    int32_t at = actors->queueCount + actors->queueFirst;
    actors->queueCount += 1;
    if (at >= actors->queueRoom)
        at -= actors->queueRoom;
    if (!actors->queue)   // FIX (A): docs/fixes.md
        originalFaults(0x004C445C, "no memory for the queue: a record written through null");
    actors->queue[at] = record;
}

}  // namespace albw
