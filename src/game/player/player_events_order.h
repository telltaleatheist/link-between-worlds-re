// The order Link's state machine makes its seven events in (inlined in 0x002933AC, from 0x00293454 to 0x00293544). `host` gives
// each its memory and makes it; an event whose memory wasn't to be had is null.
#ifndef ALBW_GAME_PLAYER_PLAYER_EVENTS_ORDER_H
#define ALBW_GAME_PLAYER_PLAYER_EVENTS_ORDER_H

#include <cstdint>

#include "game/sead/safe_string.h"

namespace albw::player {

constexpr int kLinkEvents = 7;

template <class Host>
void makeLinkEvents(Host& host, void* (&parts)[kLinkEvents]) {
    parts[0] = host.allocate(0x108);
    if (parts[0])   // "camera event", in Shift-JIS
        parts[0] = host.makeCameraEvent(parts[0], sead::SafeString("\x83\x4A\x83\x81\x83\x89\x83\x43\x83\x78\x83\x93\x83\x67"));
    parts[1] = host.allocate(0xB0);
    if (parts[1])
        parts[1] = host.makePart2FCDA0(parts[1]);
    parts[2] = host.allocate(0x334);
    if (parts[2])
        parts[2] = host.makePart502E5C(parts[2]);
    parts[3] = host.allocate(0x10C);
    if (parts[3])
        parts[3] = host.makePart1B687C(parts[3]);
    parts[4] = host.allocate(0x84);
    if (parts[4])
        parts[4] = host.makePart2FDFE8(parts[4]);
    parts[5] = host.allocate(0x28C);
    if (parts[5])
        parts[5] = host.makePart230174(parts[5]);
    parts[6] = host.allocate(0x2F8);
    if (parts[6])
        parts[6] = host.makePart2FCFC8(parts[6]);
}

}  // namespace albw::player

#endif
