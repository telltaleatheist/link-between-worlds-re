// Which actor an entry of a stage file is (entry_actor.h).
#include "game/common/entry_actor.h"

#include "game/common/game_tables.h"
#include "game/common/not_ported.h"

namespace albw {

// 0x003C79C0
int32_t entryPlace(uint32_t id) {
    const uint16_t* const ids = gameTables().entryIds;
    if (ids[0] == id)
        return 0;
    // Two a step, so the places looked at are 0 to 0x238: the table's last entry, 0x239, never is.
    for (int32_t i = 1; i <= 0x238; i += 2) {
        if (ids[i] == id)
            return i;
        if (ids[i + 1] == id)
            return i + 1;
    }
    return -1;
}

// 0x003C5604
int32_t entryActor(int32_t place) {
    // The original fills its table on the first call (0x003C5620 to 0x003C75F8); ours is filled when the program starts.
    // At -1 it reads the word before the table (0x0070C994), which the static initializer 0x005A14A0 sets to 0.
    if (place == -1)
        return 0;
    // FIX (A): at any other place outside the table the original reads what lies beside it.
    if (place < 0 || place >= kEntryPlaces)
        originalFaults(0x003C7604, "an actor asked for at a place outside the table");
    return gameTables().entryActors[place];
}

// 0x00527AC0
bool actorMadeAtOnce(uint32_t actor) {
    switch (actor) {
    case 347:   // the word at 0x006935CC
    case 355:   // 0x006935EC
    case 348:   // 0x006935D0
    case 0:     // 0x00693060
    case 354:   // 0x006935E8
    case 196:   // 0x00693370
    case 359:   // 0x006935FC
        return true;
    default:
        return false;
    }
}

// 0x00527B5C
bool actorIsMapVR(uint32_t actor) {
    return actor == 351 || actor == 352 || actor == 353;   // the words at 0x006935DC, 0x006935E0 and 0x006935E4
}

int32_t actorOfEntryId(int32_t id) {
    if (id < 0)
        return -1;
    return entryActor(entryPlace(static_cast<uint16_t>(id)));
}

}  // namespace albw
