#include "game/player/player_buttons.h"

#include "game/player/player.h"

#include <cstring>

#include "game/app/engine_singleton.h"
#include "game/common/world_objects.h"
#include "game/globals/globals.h"
#include "game/player/effect_slots.h"
#include "game/player/player_parts.h"
#include "game/sead/controller_mgr.h"

namespace albw::player {

namespace {

const sead::ControllerBase& pad(const PlayerPart5FC* part) {
    return *static_cast<const sead::ControllerBase*>(part->input);
}

// The pressed checks' common code: the item's bit in padTrig.
int32_t pressed(const PlayerPart5FC* part, int32_t item) {
    const uint32_t bit = itemButton(part, item);
    if (bit == 0)
        return 0;
    return (bit & pad(part).padTrig) != 0 ? 1 : 0;
}

// The let-go checks' common code.
int32_t up(const PlayerPart5FC* part, int32_t item) {
    const uint32_t bit = itemButton(part, item);
    if (bit == 0)
        return 0;
    if ((bit & pad(part).padHold) != 0)
        return 0;
    return EngineSingleton::sInstance->m23 == 0 ? 1 : 0;
}

// The let-go checks of 0x0054CDD4 and 0x0054CEC0: the same, then the object at 0x0070B728's +0x44.
int32_t upNotBusy(const PlayerPart5FC* part, int32_t item) {
    if (up(part, item) == 0)
        return 0;
    return Object0070B728::sInstance->m44 == nullptr ? 1 : 0;
}

// The word at 0x00710DBC (g_00710DA8's +0x14).
uint32_t word00710DBC() {
    uint32_t w;
    std::memcpy(&w, g_00710DA8 + 0x14, 4);
    return w;
}

int32_t ready(const PlayerPart5F8* part) {
    return part->m10 >= 0.0f ? 1 : 0;
}

}  // namespace

// 0x0054CE64
uint32_t itemButton(const PlayerPart5FC* part, int32_t item) {
    const Player* player = part->player;
    if (player->m694[1].m05 == item)
        return 0x10;
    return player->m694[2].m05 == item ? 8 : 0;
}

// 0x0054CD04
int32_t item2Pressed(const PlayerPart5FC* part) { return pressed(part, 2); }
// 0x0054CE94
int32_t item3Pressed(const PlayerPart5FC* part) { return pressed(part, 3); }
// 0x0054CA88
int32_t item4Pressed(const PlayerPart5FC* part) { return pressed(part, 4); }
// 0x0054CF70
int32_t item5Pressed(const PlayerPart5FC* part) { return pressed(part, 5); }
// 0x0054CB88
int32_t item6Pressed(const PlayerPart5FC* part) { return pressed(part, 6); }
// 0x0054CC78
int32_t item7Pressed(const PlayerPart5FC* part) { return pressed(part, 7); }
// 0x0054CD30
int32_t item8Pressed(const PlayerPart5FC* part) { return pressed(part, 8); }
// 0x0054CC00
int32_t item9Pressed(const PlayerPart5FC* part) { return pressed(part, 9); }
// 0x0054CCA4
int32_t item10Pressed(const PlayerPart5FC* part) { return pressed(part, 10); }
// 0x0054CE38
int32_t item11Pressed(const PlayerPart5FC* part) { return pressed(part, 11); }
// 0x0054CFC8
int32_t item12Pressed(const PlayerPart5FC* part) { return pressed(part, 12); }
// 0x0054CF9C
int32_t item13Pressed(const PlayerPart5FC* part) { return pressed(part, 13); }
// 0x0054D020
int32_t item14Pressed(const PlayerPart5FC* part) { return pressed(part, 14); }
// 0x0054CB5C
int32_t item16Pressed(const PlayerPart5FC* part) { return pressed(part, 16); }
// 0x0054CD5C
int32_t item17Pressed(const PlayerPart5FC* part) { return pressed(part, 17); }

// 0x0054CCD0
int32_t bottlePressed(const PlayerPart5FC* part, int32_t bottle) {
    return pressed(part, static_cast<int8_t>(bottle + 0x12));
}

// 0x0054CA0C
int32_t item1OrBit14Pressed(const PlayerPart5FC* part) {
    const uint32_t bits = itemButton(part, 1) | 0x4000;
    return (pad(part).padTrig & bits) != 0 ? 1 : 0;
}

// 0x0054CA3C
int32_t item4Up(const PlayerPart5FC* part) { return up(part, 4); }
// 0x0054CF24
int32_t item5Up(const PlayerPart5FC* part) { return up(part, 5); }
// 0x0054CD88
int32_t item6Up(const PlayerPart5FC* part) { return up(part, 6); }
// 0x0054CC2C
int32_t item7Up(const PlayerPart5FC* part) { return up(part, 7); }
// 0x0054CAB4
int32_t item8Up(const PlayerPart5FC* part) { return up(part, 8); }
// 0x0054CBB4
int32_t item9Up(const PlayerPart5FC* part) { return up(part, 9); }
// 0x0054CEC0
int32_t item10Up(const PlayerPart5FC* part) { return upNotBusy(part, 10); }
// 0x0054CDD4
int32_t item11Up(const PlayerPart5FC* part) { return upNotBusy(part, 11); }

// 0x0054CFF4
int32_t item6Held(const PlayerPart5FC* part) {
    const uint32_t bit = itemButton(part, 6);
    if (bit == 0)
        return 0;
    return (bit & pad(part).padHold) != 0 ? 1 : 0;
}

// 0x0054C970
int32_t dashHeld(const PlayerPart5FC* part) { return (pad(part).padHold & 0x2000) >> 13; }
// 0x0054C984
int32_t dashPressed(const PlayerPart5FC* part) { return (pad(part).padTrig & 0x2000) >> 13; }

// 0x0054C9CC
int32_t shieldPressed(const PlayerPart5FC* part) {
    const uint32_t hold = pad(part).padHold;
    return (hold & 0x4000) != 0 && (hold & 0x2000) == 0 ? 1 : 0;
}

// 0x0054C9F0
int32_t slotOrBit1Pressed(const PlayerPart5FC* part) {
    return (pad(part).padTrig & (0x10 | 8 | 2)) != 0 ? 1 : 0;
}

// 0x0054D108
int32_t slot2Pressed(const PlayerPart5FC* part) { return (pad(part).padTrig & 8) >> 3; }
// 0x0054D11C
int32_t slot1Pressed(const PlayerPart5FC* part) { return (pad(part).padTrig & 0x10) >> 4; }

// 0x0054C998
uint32_t stickWay(const PlayerPart5FC* part, uint32_t fallback) { return part->m24 > 0.0f ? part->m2C + word00710DBC() : fallback; }

// 0x0054CB00
int32_t bit1PressedWay(const PlayerPart5FC* part, uint32_t* way, uint32_t fallback, const Player* player) {
    if ((pad(part).padTrig & 2) == 0) {
        *way = fallback;
        return -1;
    }
    if (!player->m5AC.flat() && part->m24 > 0.0f)
        fallback = part->m2C + word00710DBC();
    *way = fallback;
    return 0;
}

// 0x005462AC
int32_t item2Ready(const PlayerPart5F8* part) { return ready(part); }
// 0x005462CC
int32_t item6Ready(const PlayerPart5F8* part) { return ready(part); }
// 0x0054630C
int32_t item4Ready(const PlayerPart5F8* part) { return ready(part); }
// 0x0054632C
int32_t item10Ready(const PlayerPart5F8* part) { return ready(part); }
// 0x0054634C
int32_t item8Ready(const PlayerPart5F8* part) { return ready(part); }
// 0x0054636C
int32_t gaugeReady36C(const PlayerPart5F8* part) { return ready(part); }
// 0x0054638C
int32_t item9Ready(const PlayerPart5F8* part) { return ready(part); }
// 0x005463AC
int32_t item7Ready(const PlayerPart5F8* part) { return ready(part); }
// 0x005463CC
int32_t item11Ready(const PlayerPart5F8* part) { return ready(part); }
// 0x005463EC
int32_t item3Ready(const PlayerPart5F8* part) { return ready(part); }
// 0x0054640C
int32_t item5Ready(const PlayerPart5F8* part) { return ready(part); }

}  // namespace albw::player
